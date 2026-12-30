// See ambient_occlusion.hpp. All but the last step work on at most about 1080 lines, however large the
// picture is: the effect is soft, and its samples are far apart in a large depth buffer.
//
// 1. An encoder task copies the distance of each point into a texture of its own,
// 2. finds how open each point is, from a few points around it. Their pattern is turned differently for
//    each pixel of a 4x4 block. The setting chooses between two ways to do this step,
// 3. and averages blocks of 4x4 pixels, which removes the pattern.
// 4. A draw into the picture scales that up along the edges of the depth buffer, and darkens the picture.

#include "ambient_occlusion.hpp"
#include "overlay_pipeline.hpp"
#include "../../../include/tns/config.hpp"

#include <aurora/gfx.hpp>
#include <dolphin/gx.h>

#include <algorithm>
#include <array>

namespace tns {
namespace ambient_occlusion {
namespace {

namespace gfx = aurora::gfx;

// The uniforms of the shaders
struct Uniforms {
    host::ViewUniforms view;
    float strength;
    uint32_t pixelSize; // of the first steps, in pixels of the frame buffer
    uint32_t method; // 1 for GTAO
    float padding;
};

struct Frame {
    wgpu::TextureView depth;
    gfx::Range uniforms;
    uint32_t width, height; // of the first steps
};

// A ring. The render thread is at most two frames behind, and few scenes are drawn in each.
std::array<Frame, 16> s_frames;
uint32_t s_nextFrame = 0;

gfx::EncoderTaskId s_task = gfx::InvalidEncoderTask;
gfx::DrawTypeId s_drawType = gfx::InvalidDrawType;

// Only for the render thread, until shutdown
struct {
    wgpu::RenderPipeline distancePipeline;
    wgpu::RenderPipeline occlusionPipeline;
    wgpu::RenderPipeline blurPipeline;
    wgpu::RenderPipeline applyPipeline;
    uint64_t applyLayoutKey = 0;
    uint32_t width = 0, height = 0; // of the textures
    wgpu::TextureView distance;
    wgpu::TextureView occlusion;
    wgpu::TextureView blurred;
} s_render;

constexpr wgpu::TextureFormat kDistanceFormat = wgpu::TextureFormat::R32Float;
constexpr wgpu::TextureFormat kOcclusionFormat = wgpu::TextureFormat::R8Unorm;

// From 0 to 1. The standard way finds too much in places with many small things, so it gets less.
constexpr float kStandardStrength = 0.6f;
constexpr float kGtaoStrength = 1.0f;

// Above this height the first steps take fewer pixels than the picture has.
constexpr uint32_t kFullHeight = 1080;

constexpr const char* kShader = R"(
struct Uniforms {
    rect: vec4f,
    projection: vec4f,
    strength: f32,
    pixelSize: u32,
    method: u32,
}
@group(0) @binding(0) var<uniform> u: Uniforms;
@group(0) @binding(1) var depthTexture: texture_2d<f32>;
@group(0) @binding(2) var distanceTexture: texture_2d<f32>;
@group(0) @binding(3) var occlusionTexture: texture_2d<f32>;

const METERS_PER_UNIT = 0.1; // of the game. All distances here are in meters
const RADIUS = 1.5;
const MAX_HEIGHT = 0.25;     // the same on the screen, of its height
const INTENSITY = 5.0;
const DARKEST = 0.7;         // corners still get some light
const SAMPLES = 14;
const GTAO_SLICES = 2;
const GTAO_STEPS = 4;        // to each side
const GTAO_POWER = 2.2;
// Both against too much darkness from thin things such as grass, which would count as endlessly thick
const GTAO_THINNESS = 0.2;   // how much of the light comes in again with each step behind a thing
const GTAO_FRONT = 0.8;      // how much further away what is in front counts
const PI = 3.14159265;
const FADE_START = 35.0;     // the distance over which it fades out
const FADE_END = 80.0;

@vertex fn vs(@builtin(vertex_index) index: u32) -> @builtin(position) vec4f {
    let uv = vec2f(f32((index << 1u) & 2u), f32(index & 2u));
    return vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
}

// The pixel of the frame buffer that one of the first steps stands for.
fn getSource(pixel: vec2i) -> vec2i {
    return pixel * i32(u.pixelSize) + i32(u.pixelSize / 2u);
}

// Aurora's depth is 1 at the near plane and 0 at the far one. Where nothing is drawn it is 0.
fn readDepth(source: vec2i) -> f32 {
    let limits = vec2i(textureDimensions(depthTexture)) - 1;
    let depth = textureLoad(depthTexture, min(source, limits), 0).r;
    if (depth <= 0.0) {
        return FADE_END; // also if the far plane is closer
    }
    return u.projection.w / (u.projection.z - depth) * METERS_PER_UNIT;
}

@fragment fn distances(@builtin(position) position: vec4f) -> @location(0) f32 {
    return readDepth(getSource(vec2i(position.xy)));
}

// From 0 to 1 in the viewport.
fn getPlace(pixel: vec2i) -> vec2f {
    return (vec2f(getSource(pixel)) + 0.5 - u.rect.xy) / u.rect.zw;
}

// Whether the picture has this pixel.
fn isInside(pixel: vec2i) -> bool {
    let place = getPlace(pixel);
    return all(place >= vec2f(0.0)) && all(place <= vec2f(1.0)) &&
           all(pixel < vec2i(textureDimensions(distanceTexture)));
}

// In view space, with the distance as z. Only for pixels inside.
fn getPosition(pixel: vec2i) -> vec3f {
    let ndc = getPlace(pixel) * 2.0 - 1.0;
    return vec3f(ndc.x / u.projection.x, -ndc.y / u.projection.y, 1.0) *
           textureLoad(distanceTexture, pixel, 0).r;
}

// The difference to the neighbor on the side that is more likely on the same surface.
fn getSlope(center: vec3f, pixel: vec2i, step: vec2i) -> vec3f {
    if (!isInside(pixel + step)) {
        return center - getPosition(pixel - step);
    }
    let after = getPosition(pixel + step) - center;
    if (!isInside(pixel - step)) {
        return after;
    }
    let before = center - getPosition(pixel - step);
    return select(after, before, abs(before.z) < abs(after.z));
}

fn getNormal(center: vec3f, pixel: vec2i) -> vec3f {
    let normal = normalize(cross(getSlope(center, pixel, vec2i(1, 0)),
                                 getSlope(center, pixel, vec2i(0, 1))));
    return select(normal, -normal, dot(normal, center) > 0.0); // towards the camera
}

// A number from 0 to 15 for each pixel of a 4x4 block, with close ones far apart.
fn getTurn(pixel: vec2i) -> f32 {
    var bayer = array<f32, 16>(0., 8., 2., 10., 12., 4., 14., 6., 3., 11., 1., 9., 15., 7., 13., 5.);
    return bayer[(pixel.y & 3) * 4 + (pixel.x & 3)];
}

// Adds up how far the points around rise over the surface.
fn findStandard(pixel: vec2i, center: vec3f, normal: vec3f, bias: f32, radius: f32,
                radiusPixels: f32) -> f32 {
    let turn = getTurn(pixel) / 16.0;
    var sum = 0.0;
    for (var i = 0; i < SAMPLES; i++) {
        let share = (f32(i) + turn) / f32(SAMPLES);
        let angle = f32(i) * 2.399963 + turn * 2.0 * PI;
        let offset = vec2f(cos(angle), sin(angle)) * max(sqrt(share) * radiusPixels, 1.0);
        let other = pixel + vec2i(round(offset));
        if (!isInside(other)) {
            continue;
        }
        let to = getPosition(other) - center;
        let squared = dot(to, to);
        // Nothing beyond the radius counts, so that things do not darken what is far behind them
        let near = max(1.0 - squared / (radius * radius), 0.0);
        let above = max(dot(to, normal) - bias, 0.0);
        sum += near * above / sqrt(squared + 0.0001);
    }
    return clamp(1.0 - sum * INTENSITY / f32(SAMPLES), 0.0, 1.0);
}

// The cosine of the horizon's angle to `view` on one side, from the points in the direction `step`.
fn findHorizon(pixel: vec2i, center: vec3f, view: vec3f, step: vec2f, jitter: f32, radius: f32,
               lowest: f32) -> f32 {
    var horizon = lowest;
    for (var i = 0; i < GTAO_STEPS; i++) {
        let share = (f32(i) + jitter) / f32(GTAO_STEPS);
        // Squared: more of the points are close. Never the pixel itself
        let other = pixel + vec2i(round(step * share * share + normalize(step) * 1.3));
        if (!isInside(other)) {
            break;
        }
        let to = getPosition(other) - center;
        let distance = length(to);
        // The outer part of the radius counts less and less, for the same reason as above
        let reach = length(to + view * dot(to, view) * GTAO_FRONT);
        let near = clamp((radius - reach) / (0.6 * radius), 0.0, 1.0);
        let height = mix(lowest, dot(to, view) / distance, near);
        horizon = select(mix(horizon, height, GTAO_THINNESS), height, height >= horizon);
    }
    return horizon;
}

// Ground truth ambient occlusion, by Jimenez and others, 2016: finds the horizon to both sides in a few
// slices through the view, and from it exactly how much light comes in between.
fn findGtao(pixel: vec2i, surface: vec3f, normal: vec3f, bias: f32, radius: f32,
            radiusPixels: f32) -> f32 {
    let center = surface + normal * bias;
    let view = -normalize(center);
    let turn = getTurn(pixel);
    let jitter = (f32((pixel.y - pixel.x) & 3) + 0.5) / 4.0;
    var open = 0.0;
    var all = 0.0;
    for (var i = 0; i < GTAO_SLICES; i++) {
        let angle = (f32(i) + turn / 16.0) * PI / f32(GTAO_SLICES);
        let direction = vec2f(cos(angle), sin(angle));
        // In view space, where y is up
        let along = vec3f(direction.x, -direction.y, 0.0);
        let side = along - view * dot(along, view);
        let axis = normalize(cross(side, view));
        let projected = normal - axis * dot(normal, axis); // onto the slice
        let size = max(length(projected), 0.0001);
        let cosine = clamp(dot(projected, view) / size, 0.0, 1.0);
        let tilt = select(-1.0, 1.0, dot(side, projected) >= 0.0) * acos(cosine);

        let step = direction * radiusPixels;
        let after = acos(clamp(findHorizon(pixel, center, view, step, jitter, radius,
                                           cos(tilt + PI / 2.0)), -1.0, 1.0));
        let before = -acos(clamp(findHorizon(pixel, center, view, -step, jitter, radius,
                                             cos(tilt - PI / 2.0)), -1.0, 1.0));
        open += size * (2.0 * cosine + 2.0 * (after + before) * sin(tilt) -
                        cos(2.0 * after - tilt) - cos(2.0 * before - tilt)) / 4.0;
        all += size * (cosine + tilt * sin(tilt)); // the same with nothing in the way
    }
    return pow(clamp(open / all, 0.0, 1.0), GTAO_POWER);
}

@fragment fn occlusion(@builtin(position) position: vec4f) -> @location(0) f32 {
    let pixel = vec2i(position.xy);
    if (!isInside(pixel)) {
        return 1.0;
    }
    let center = getPosition(pixel);
    if (center.z >= FADE_END || center.z <= 0.0) {
        return 1.0;
    }

    let height = u.rect.w / f32(u.pixelSize);
    let pixelsPerUnit = u.projection.y * height * 0.5 / center.z;
    let radius = min(RADIUS, MAX_HEIGHT * height / pixelsPerUnit);
    let radiusPixels = radius * pixelsPerUnit;
    if (radiusPixels < 1.5) {
        return 1.0;
    }
    let normal = getNormal(center, pixel);

    // Depth is not exact enough for flat ground to be flat
    let bias = 0.02 + 0.002 * center.z;
    if (u.method == 1u) {
        return findGtao(pixel, center, normal, bias, radius, radiusPixels);
    }
    return findStandard(pixel, center, normal, bias, radius, radiusPixels);
}

// How much a point counts for one at `distance`: not across the edges of things.
fn getWeight(pixel: vec2i, distance: f32) -> f32 {
    let difference = abs(textureLoad(distanceTexture, pixel, 0).r - distance);
    return max(1.0 - difference / (0.1 + 0.03 * distance), 0.0);
}

@fragment fn blur(@builtin(position) position: vec4f) -> @location(0) f32 {
    let center = vec2i(position.xy);
    let distance = textureLoad(distanceTexture, center, 0).r;
    if (distance >= FADE_END) {
        return 1.0;
    }
    let limits = vec2i(textureDimensions(distanceTexture)) - 1;
    var sum = 0.0;
    var weights = 0.0;
    for (var y = -1; y < 3; y++) {
        for (var x = -1; x < 3; x++) {
            let pixel = clamp(center + vec2i(x, y), vec2i(0), limits);
            let weight = getWeight(pixel, distance);
            sum += textureLoad(occlusionTexture, pixel, 0).r * weight;
            weights += weight;
        }
    }
    return sum / weights; // the center always counts
}

@fragment fn apply(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let source = vec2i(position.xy);
    let distance = readDepth(source);
    if (distance >= FADE_END) {
        return vec4f(0.0);
    }
    var open = 1.0;
    if (u.pixelSize == 1u) {
        open = textureLoad(occlusionTexture, source, 0).r;
    } else {
        // Bilinear, but only from the points on the same surface
        let place = (position.xy - vec2f(getSource(vec2i(0))) - 0.5) / f32(u.pixelSize);
        let first = vec2i(floor(place));
        let share = place - floor(place);
        let limits = vec2i(textureDimensions(distanceTexture)) - 1;
        var sum = 0.0;
        var weights = 0.0;
        for (var i = 0; i < 4; i++) {
            let corner = vec2i(i & 1, i >> 1u);
            let pixel = clamp(first + corner, vec2i(0), limits);
            let near = mix(1.0 - share, share, vec2f(corner));
            let weight = (near.x * near.y + 0.001) * getWeight(pixel, distance);
            sum += textureLoad(occlusionTexture, pixel, 0).r * weight;
            weights += weight;
        }
        if (weights > 0.00001) {
            open = sum / weights;
        }
    }
    // The fog over what is far away must stay as it is
    let fade = 1.0 - smoothstep(FADE_START, FADE_END, distance);
    return vec4f(0.0, 0.0, 0.0, (1.0 - open) * DARKEST * u.strength * fade);
}
)";

wgpu::TextureView createTexture(const wgpu::Device& device, const Frame& frame,
                                wgpu::TextureFormat format) {
    wgpu::TextureDescriptor descriptor;
    descriptor.label = "Ambient occlusion";
    descriptor.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    descriptor.size = {frame.width, frame.height, 1};
    descriptor.format = format;
    return device.CreateTexture(&descriptor).CreateView();
}

void createApplyPipeline(const gfx::DrawContext& context) {
    s_render.applyPipeline =
        host::createOverlayPipeline(context, "Ambient occlusion over the picture", kShader, "apply");
    s_render.applyLayoutKey = context.layout.key;
}

// Null for what the entry point does not use: the layout comes from the shader.
wgpu::BindGroup createBindGroup(const wgpu::Device& device, const wgpu::RenderPipeline& pipeline,
                                const wgpu::Buffer& uniformBuffer, const gfx::Range& uniforms,
                                const wgpu::TextureView& depth, const wgpu::TextureView& distance,
                                const wgpu::TextureView& occlusion) {
    std::array<wgpu::BindGroupEntry, 4> entries;
    size_t count = 0;
    if (uniformBuffer != nullptr) {
        entries[count].binding = 0;
        entries[count].buffer = uniformBuffer;
        entries[count].offset = uniforms.offset;
        entries[count++].size = sizeof(Uniforms);
    }
    uint32_t binding = 1;
    for (const wgpu::TextureView* view : {&depth, &distance, &occlusion}) {
        if (*view != nullptr) {
            entries[count].binding = binding;
            entries[count++].textureView = *view;
        }
        binding++;
    }
    wgpu::BindGroupDescriptor descriptor;
    descriptor.layout = pipeline.GetBindGroupLayout(0);
    descriptor.entryCount = count;
    descriptor.entries = entries.data();
    return device.CreateBindGroup(&descriptor);
}

void findOcclusion(const gfx::EncoderTaskContext& context, const wgpu::CommandEncoder& encoder,
                   const void* payload, size_t, void*) {
    const Frame& frame = s_frames[*static_cast<const uint32_t*>(payload)];
    const wgpu::Device& device = context.device;
    auto& r = s_render;
    if (r.distancePipeline == nullptr) {
        const wgpu::ShaderModule shader = host::createShader(device, kShader);
        r.distancePipeline = host::createStepPipeline(device, "Ambient occlusion", shader, "distances", kDistanceFormat);
        r.occlusionPipeline = host::createStepPipeline(device, "Ambient occlusion", shader, "occlusion", kOcclusionFormat);
        r.blurPipeline = host::createStepPipeline(device, "Ambient occlusion", shader, "blur", kOcclusionFormat);
    }
    if (r.width != frame.width || r.height != frame.height) {
        r.width = frame.width;
        r.height = frame.height;
        r.distance = createTexture(device, frame, kDistanceFormat);
        r.occlusion = createTexture(device, frame, kOcclusionFormat);
        r.blurred = createTexture(device, frame, kOcclusionFormat);
    }
    const wgpu::Buffer& buffer = context.uniformBuffer;
    host::drawStep(encoder, "Ambient occlusion", r.distancePipeline,
             createBindGroup(device, r.distancePipeline, buffer, frame.uniforms, frame.depth, nullptr,
                             nullptr),
             r.distance);
    host::drawStep(encoder, "Ambient occlusion", r.occlusionPipeline,
             createBindGroup(device, r.occlusionPipeline, buffer, frame.uniforms, nullptr, r.distance,
                             nullptr),
             r.occlusion);
    host::drawStep(encoder, "Ambient occlusion", r.blurPipeline,
             createBindGroup(device, r.blurPipeline, nullptr, {}, nullptr, r.distance, r.occlusion),
             r.blurred);
}

struct DrawPayload {
    uint32_t frame;
    host::NormalizedView view;
};

void drawOcclusion(const gfx::DrawContext& context, const wgpu::RenderPassEncoder& pass,
                   const void* payload, size_t, void*) {
    if (s_render.applyPipeline == nullptr || s_render.applyLayoutKey != context.layout.key) {
        createApplyPipeline(context);
    }
    if (s_render.blurred == nullptr) {
        return;
    }
    const DrawPayload& draw = *static_cast<const DrawPayload*>(payload);
    if (!host::setOverlayArea(context, pass, draw.view)) {
        return;
    }
    pass.SetPipeline(s_render.applyPipeline);
    const Frame& frame = s_frames[draw.frame];
    pass.SetBindGroup(0, createBindGroup(context.device, s_render.applyPipeline, context.uniformBuffer,
                                         frame.uniforms, frame.depth, s_render.distance,
                                         s_render.blurred));
    pass.Draw(3);
}

} // namespace

void start() {
    gfx::EncoderTaskDescriptor task;
    task.label = "Ambient occlusion";
    task.callback = &findOcclusion;
    s_task = gfx::register_encoder_task_type(task);
    gfx::DrawTypeDescriptor draw;
    draw.label = "Ambient occlusion";
    draw.draw = &drawOcclusion;
    s_drawType = gfx::register_draw_type(draw);
}

void shutdown() {
    gfx::unregister_encoder_task_type(s_task);
    gfx::unregister_draw_type(s_drawType);
    s_frames = {};
    s_render = {};
}

void draw(const host::NormalizedView& view, const gfx::ResolvedTargets& scene) {
    if (view.isEmpty()) {
        return;
    }
    Uniforms uniforms = {};
    uniforms.view = host::toUniforms(view, scene.width, scene.height);
    const bool isGtao = config::getAmbientOcclusion() == config::AmbientOcclusion::Gtao;
    uniforms.strength = isGtao ? kGtaoStrength : kStandardStrength;
    uniforms.method = isGtao ? 1 : 0;
    uniforms.pixelSize = std::max(1u, (scene.height + kFullHeight / 2) / kFullHeight);

    const uint32_t index = s_nextFrame++ % s_frames.size();
    Frame& frame = s_frames[index];
    frame.depth = scene.depth;
    frame.uniforms = gfx::push_uniform(reinterpret_cast<const uint8_t*>(&uniforms), sizeof(uniforms));
    frame.width = (scene.width + uniforms.pixelSize - 1) / uniforms.pixelSize;
    frame.height = (scene.height + uniforms.pixelSize - 1) / uniforms.pixelSize;
    if (frame.uniforms.size == 0 || !gfx::push_encoder_task(s_task, &index, sizeof(index))) {
        return;
    }
    const DrawPayload payload = {index, view};
    gfx::push_custom_draw(s_drawType, &payload, sizeof(payload));
}

} // namespace ambient_occlusion
} // namespace tns
