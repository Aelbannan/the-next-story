// See picture_finish.hpp.
//
// 1. For the glow, an encoder task takes the bright parts of the picture, in linear light, at half its size or less.
// 2. It shrinks them again and again, and then blurs its way back from the smallest to the largest: each size adds a
//    glow twice as wide as the one before, so together they fade out softly.
// 3. A draw sharpens the picture, adds the glow and changes the colors.
//
// The picture has 8 bits for each color, so what is brighter than white is lost before this: a lamp glows by its size
// and color, not by how strong it is.

#include "picture_finish.hpp"
#include "overlay_pipeline.hpp"
#include "../../../include/tns/config.hpp"

#include <aurora/gfx.hpp>
#include <dolphin/gx.h>

#include <algorithm>
#include <array>

namespace tns {
namespace picture_finish {
namespace {

namespace gfx = aurora::gfx;

// As in the shader
struct Uniforms {
    float rect[4]; // the viewport: x, y, width and height in pixels of the frame buffer
    float brightStep[2]; // pixels of the picture for each of the largest size of the glow
    float glow;    // these from 0 to 1
    float sharpening;
    float brightness; // these three are 1 for no change
    float contrast;
    float saturation;
    float padding;
};

struct Frame {
    wgpu::TextureView picture;
    gfx::Range uniforms;
    uint32_t width, height; // of the viewport in pixels
    bool hasGlow;
    host::NormalizedView view;
};

// A ring. The render thread is at most two frames behind, and few scenes are drawn in each.
std::array<Frame, 16> s_frames;
uint32_t s_nextFrame = 0;

gfx::EncoderTaskId s_task = gfx::InvalidEncoderTask;
gfx::DrawTypeId s_drawType = gfx::InvalidDrawType;

constexpr size_t MAX_SIZES = 10;
// The smallest size has this many rows, whatever the resolution is: so the glow is as wide in all of them
constexpr uint32_t LEAST_ROWS = 11;
constexpr wgpu::TextureFormat GLOW_FORMAT = wgpu::TextureFormat::RGBA16Float;

// The textures of the glow for viewports of one size
struct GlowTextures {
    uint32_t width = 0, height = 0; // of the viewport
    uint64_t lastUse = 0;
    size_t sizeCount = 0;
    std::array<wgpu::TextureView, MAX_SIZES> shrunk; // the largest first
    std::array<wgpu::TextureView, MAX_SIZES> grown;  // the last one is the same as in `shrunk`
};

// Only for the render thread, until shutdown
struct {
    wgpu::RenderPipeline brightPipeline;
    wgpu::RenderPipeline shrinkPipeline;
    wgpu::RenderPipeline growPipeline;
    wgpu::RenderPipeline averagePipeline;
    wgpu::RenderPipeline applyPipeline;
    uint64_t applyLayoutKey = 0;
    wgpu::Sampler sampler;
    std::array<GlowTextures, 4> glows; // for viewports that differ in size
    uint64_t glowUses = 0;
    wgpu::TextureView glow;    // of the last glow: the picture of it,
    wgpu::TextureView average; // and one pixel with its average
    wgpu::TextureView black;
} s_render;

constexpr const char* kShader = R"(
struct Uniforms {
    rect: vec4f,
    brightStep: vec2f,
    glow: f32,
    sharpening: f32,
    brightness: f32,
    contrast: f32,
    saturation: f32,
}
@group(0) @binding(0) var<uniform> uniforms: Uniforms;
@group(0) @binding(1) var linear: sampler;
@group(0) @binding(2) var picture: texture_2d<f32>;
@group(0) @binding(3) var source: texture_2d<f32>;
@group(0) @binding(4) var smaller: texture_2d<f32>;

const GLOW_START = 0.55;  // the brightness from which on something glows,
const GLOW_FULL = 0.95;   // and that of its full glow
const GLOW_SPREAD = 0.68; // the share of the wider glow in each size
const SPREAD_ROWS = 352u; // larger sizes add no glow of their own: it would be narrower the higher the resolution is
const GLOW_STRENGTH = 3.0;
const GLOW_LIMIT = 1.0;   // how much less large bright areas glow than small ones
// How much of the picture is bright: up to the first it glows in full, from the second on not at all. Night, caves and
// villages with lamps have up to 0.035, places in daylight 0.13 and more. There a glow would only make it pale.
const DAYLIGHT_START = 0.045;
const DAYLIGHT_FULL = 0.12;

@vertex fn vs(@builtin(vertex_index) index: u32) -> @builtin(position) vec4f {
    let uv = vec2f(f32((index << 1u) & 2u), f32(index & 2u));
    return vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
}

fn toLinear(color: vec3f) -> vec3f {
    return pow(max(color, vec3f(0.0)), vec3f(2.2));
}

fn fromLinear(color: vec3f) -> vec3f {
    return pow(max(color, vec3f(0.0)), vec3f(1.0 / 2.2));
}

fn getLuma(color: vec3f) -> f32 {
    return dot(color, vec3f(0.299, 0.587, 0.114));
}

fn getHighest(color: vec3f) -> f32 {
    return max(color.r, max(color.g, color.b));
}

// Not from beyond the viewport
fn samplePicture(position: vec2f) -> vec3f {
    let inside = clamp(position, uniforms.rect.xy + 0.5, uniforms.rect.xy + uniforms.rect.zw - 0.5);
    return textureSampleLevel(picture, linear, inside / vec2f(textureDimensions(picture)), 0.0).rgb;
}

// Single bright pixels weigh less, since they would flicker
fn getBrightPart(position: vec2f) -> vec4f {
    let color = samplePicture(position);
    let share = smoothstep(GLOW_START, GLOW_FULL, getHighest(color));
    let light = toLinear(color) * share;
    let weight = 1.0 / (1.0 + getHighest(light));
    return vec4f(light * weight, weight);
}

@fragment fn bright(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let center = uniforms.rect.xy + position.xy * uniforms.brightStep;
    let sum = getBrightPart(center + vec2f(-1.0, -1.0)) + getBrightPart(center + vec2f(1.0, -1.0)) +
              getBrightPart(center + vec2f(-1.0, 1.0)) + getBrightPart(center + vec2f(1.0, 1.0));
    return vec4f(sum.rgb / sum.a, 1.0);
}

fn sampleSource(uv: vec2f) -> vec3f {
    return textureSampleLevel(source, linear, uv, 0.0).rgb;
}

// After Marius Bjorge, "Bandwidth-efficient rendering", 2015
@fragment fn shrink(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let pixel = 1.0 / vec2f(textureDimensions(source));
    let uv = position.xy * 2.0 * pixel;
    let sum = 4.0 * sampleSource(uv) + sampleSource(uv + vec2f(-pixel.x, -pixel.y)) +
              sampleSource(uv + vec2f(pixel.x, -pixel.y)) + sampleSource(uv + vec2f(-pixel.x, pixel.y)) +
              sampleSource(uv + pixel);
    return vec4f(sum / 8.0, 1.0);
}

fn sampleSmaller(uv: vec2f) -> vec3f {
    return textureSampleLevel(smaller, linear, uv, 0.0).rgb;
}

fn blurSmaller(uv: vec2f) -> vec3f {
    let pixel = 1.0 / vec2f(textureDimensions(smaller));
    let near = sampleSmaller(uv + vec2f(-pixel.x, 0.0)) + sampleSmaller(uv + vec2f(pixel.x, 0.0)) +
               sampleSmaller(uv + vec2f(0.0, -pixel.y)) + sampleSmaller(uv + vec2f(0.0, pixel.y));
    let far = sampleSmaller(uv + vec2f(-pixel.x, -pixel.y)) + sampleSmaller(uv + vec2f(pixel.x, -pixel.y)) +
              sampleSmaller(uv + vec2f(-pixel.x, pixel.y)) + sampleSmaller(uv + pixel);
    return (4.0 * sampleSmaller(uv) + 2.0 * near + far) / 16.0;
}

@fragment fn grow(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let uv = position.xy / vec2f(textureDimensions(source));
    let spread = select(GLOW_SPREAD, 1.0, textureDimensions(source).y > SPREAD_ROWS);
    return vec4f(mix(sampleSource(uv), blurSmaller(uv), spread), 1.0);
}

// Of what is bright in the whole picture. `source` is the smallest size here
@fragment fn average() -> @location(0) vec4f {
    var sum = vec3f(0.0);
    for (var i = 0; i < 16; i++) {
        sum += sampleSource((vec2f(f32(i % 4), f32(i / 4)) + 0.5) / 4.0);
    }
    return vec4f(sum / 16.0, 1.0);
}

// After AMD's contrast adaptive sharpening: less where the contrast is high already
fn sharpen(position: vec2f) -> vec3f {
    let color = samplePicture(position);
    if (uniforms.sharpening <= 0.0) {
        return color;
    }
    let n = samplePicture(position + vec2f(0.0, -1.0));
    let s = samplePicture(position + vec2f(0.0, 1.0));
    let w = samplePicture(position + vec2f(-1.0, 0.0));
    let e = samplePicture(position + vec2f(1.0, 0.0));
    let low = min(color, min(min(n, s), min(w, e)));
    let high = max(color, max(max(n, s), max(w, e)));
    let room = sqrt(clamp(min(low, 1.0 - high) / max(high, vec3f(0.001)), vec3f(0.0), vec3f(1.0)));
    let weight = room * -0.2;
    let sharp = (color + (n + s + w + e) * weight) / (1.0 + 4.0 * weight);
    return mix(color, clamp(sharp, vec3f(0.0), vec3f(1.0)), uniforms.sharpening);
}

@fragment fn apply(@builtin(position) position: vec4f) -> @location(0) vec4f {
    var color = sharpen(position.xy);
    if (uniforms.glow > 0.0) {
        let uv = (position.xy - uniforms.rect.xy) / uniforms.rect.zw;
        var glow = blurSmaller(uv) * GLOW_STRENGTH;
        let average = getHighest(textureLoad(source, vec2i(0), 0).rgb);
        let daylight = smoothstep(DAYLIGHT_START, DAYLIGHT_FULL, average);
        glow *= uniforms.glow * (1.0 - daylight) / (1.0 + GLOW_LIMIT * getHighest(glow));
        // Both together get close to white, but not flat
        color = fromLinear(1.0 - (1.0 - toLinear(color)) * (1.0 - glow));
    }
    color = pow(color, vec3f(1.0 / uniforms.brightness));
    if (uniforms.contrast > 1.0) {
        color = mix(color, color * color * (3.0 - 2.0 * color), 2.0 * (uniforms.contrast - 1.0));
    } else {
        color = 0.5 + (color - 0.5) * uniforms.contrast;
    }
    color = mix(vec3f(getLuma(color)), color, uniforms.saturation);
    // Hides the steps between the 256 shades. A color that has not changed stays exactly the same
    let noise = fract(52.9829189 * fract(dot(floor(position.xy), vec2f(0.06711056, 0.00583715)))) - 0.5;
    return vec4f(clamp(color + noise * 0.98 / 255.0, vec3f(0.0), vec3f(1.0)), 1.0);
}
)";

wgpu::TextureView createTexture(const wgpu::Device& device, uint32_t width, uint32_t height) {
    wgpu::TextureDescriptor descriptor;
    descriptor.label = "Glow";
    descriptor.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    descriptor.size = {width, height, 1};
    descriptor.format = GLOW_FORMAT;
    return device.CreateTexture(&descriptor).CreateView();
}

// Null for what the entry point does not use: the layout comes from the shader.
wgpu::BindGroup createBindGroup(const wgpu::Device& device, const wgpu::RenderPipeline& pipeline,
                                const wgpu::Buffer& uniformBuffer, const gfx::Range& uniforms,
                                const wgpu::TextureView& picture, const wgpu::TextureView& source,
                                const wgpu::TextureView& smaller) {
    std::array<wgpu::BindGroupEntry, 5> entries;
    size_t count = 0;
    if (uniformBuffer != nullptr) {
        entries[count].binding = 0;
        entries[count].buffer = uniformBuffer;
        entries[count].offset = uniforms.offset;
        entries[count++].size = sizeof(Uniforms);
    }
    entries[count].binding = 1;
    entries[count++].sampler = s_render.sampler;
    uint32_t binding = 2;
    for (const wgpu::TextureView* view : {&picture, &source, &smaller}) {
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

void createSampler(const wgpu::Device& device) {
    if (s_render.sampler == nullptr) {
        wgpu::SamplerDescriptor sampler;
        sampler.magFilter = wgpu::FilterMode::Linear;
        sampler.minFilter = wgpu::FilterMode::Linear;
        s_render.sampler = device.CreateSampler(&sampler);
    }
}

struct Size {
    uint32_t width, height;
};

// The largest one of the glow: the smallest doubled as often as it stays within half the picture. Each pixel then
// covers less than 4x4 of the picture, which is what the shader reads.
Size getLargestSize(uint32_t width, uint32_t height) {
    Size size = {std::max(1u, (width * LEAST_ROWS + height / 2) / height), LEAST_ROWS};
    for (size_t i = 1; i < MAX_SIZES && size.height * 4 <= height; i++) {
        size = {size.width * 2, size.height * 2};
    }
    return size;
}

GlowTextures& getGlowTextures(const wgpu::Device& device, const Frame& frame) {
    auto& r = s_render;
    r.glowUses++;
    GlowTextures* oldest = &r.glows[0];
    GlowTextures* match = nullptr;
    for (GlowTextures& glow : r.glows) {
        if (glow.width == frame.width && glow.height == frame.height) {
            glow.lastUse = r.glowUses;
            match = &glow;
        }
        if (glow.lastUse < oldest->lastUse) {
            oldest = &glow;
        }
    }
    // After a change of the window's size, those of before are not needed any more
    constexpr uint64_t KEPT_USES = 8;
    for (GlowTextures& glow : r.glows) {
        if (glow.lastUse + KEPT_USES < r.glowUses) {
            glow = {};
        }
    }
    if (match != nullptr) {
        return *match;
    }
    GlowTextures& glow = *oldest;
    glow = {};
    glow.width = frame.width;
    glow.height = frame.height;
    glow.lastUse = r.glowUses;
    for (Size size = getLargestSize(frame.width, frame.height);; size = {size.width / 2, size.height / 2}) {
        const bool isSmallest = size.height == LEAST_ROWS;
        const size_t i = glow.sizeCount++;
        glow.shrunk[i] = createTexture(device, size.width, size.height);
        glow.grown[i] = isSmallest ? glow.shrunk[i] : createTexture(device, size.width, size.height);
        if (isSmallest) {
            return glow;
        }
    }
}

void makeGlow(const gfx::EncoderTaskContext& context, const wgpu::CommandEncoder& encoder, const void* payload, size_t,
              void*) {
    const Frame& frame = s_frames[*static_cast<const uint32_t*>(payload)];
    const wgpu::Device& device = context.device;
    auto& r = s_render;
    if (r.brightPipeline == nullptr) {
        const wgpu::ShaderModule shader = host::createShader(device, kShader);
        r.brightPipeline = host::createStepPipeline(device, "Glow", shader, "bright", GLOW_FORMAT);
        r.shrinkPipeline = host::createStepPipeline(device, "Glow", shader, "shrink", GLOW_FORMAT);
        r.growPipeline = host::createStepPipeline(device, "Glow", shader, "grow", GLOW_FORMAT);
        r.averagePipeline = host::createStepPipeline(device, "Glow", shader, "average", GLOW_FORMAT);
        r.average = createTexture(device, 1, 1);
    }
    createSampler(device);
    GlowTextures& glow = getGlowTextures(device, frame);
    const size_t last = glow.sizeCount - 1;

    host::drawStep(encoder, "Glow", r.brightPipeline,
                   createBindGroup(device, r.brightPipeline, context.uniformBuffer, frame.uniforms, frame.picture,
                                   nullptr, nullptr),
                   glow.shrunk[0]);
    for (size_t i = 1; i <= last; i++) {
        host::drawStep(encoder, "Glow", r.shrinkPipeline,
                       createBindGroup(device, r.shrinkPipeline, nullptr, {}, nullptr, glow.shrunk[i - 1], nullptr),
                       glow.shrunk[i]);
    }
    for (size_t i = last; i-- > 0;) {
        host::drawStep(encoder, "Glow", r.growPipeline,
                       createBindGroup(device, r.growPipeline, nullptr, {}, nullptr, glow.shrunk[i], glow.grown[i + 1]),
                       glow.grown[i]);
    }
    host::drawStep(encoder, "Glow", r.averagePipeline,
                   createBindGroup(device, r.averagePipeline, nullptr, {}, nullptr, glow.shrunk[last], nullptr),
                   r.average);
    r.glow = glow.grown[0];
}

void drawFinish(const gfx::DrawContext& context, const wgpu::RenderPassEncoder& pass, const void* payload, size_t,
                void*) {
    auto& r = s_render;
    const Frame& frame = s_frames[*static_cast<const uint32_t*>(payload)];
    if (!host::setOverlayArea(context, pass, frame.view)) {
        return;
    }
    if (r.applyPipeline == nullptr || r.applyLayoutKey != context.layout.key) {
        r.applyPipeline = host::createOverlayPipeline(context, "Finish of the picture", kShader, "apply");
        r.applyLayoutKey = context.layout.key;
    }
    createSampler(context.device);
    if (r.black == nullptr) {
        r.black = createTexture(context.device, 1, 1);
    }
    pass.SetPipeline(r.applyPipeline);
    pass.SetBindGroup(0, createBindGroup(context.device, r.applyPipeline, context.uniformBuffer, frame.uniforms,
                                         frame.picture, frame.hasGlow ? r.average : r.black,
                                         frame.hasGlow ? r.glow : r.black));
    pass.Draw(3);
}

} // namespace

void start() {
    gfx::EncoderTaskDescriptor task;
    task.label = "Glow";
    task.callback = &makeGlow;
    s_task = gfx::register_encoder_task_type(task);
    gfx::DrawTypeDescriptor draw;
    draw.label = "Finish of the picture";
    draw.draw = &drawFinish;
    s_drawType = gfx::register_draw_type(draw);
}

void shutdown() {
    gfx::unregister_encoder_task_type(s_task);
    gfx::unregister_draw_type(s_drawType);
    s_frames = {};
    s_render = {};
}

void draw(const host::NormalizedView& view) {
    const config::PictureFinish settings = config::getPictureFinish();
    // A resolve would close an offscreen pass
    if (settings.isVanilla() || view.isEmpty() || gfx::is_offscreen()) {
        return;
    }
    GXFlush();
    gfx::ResolvedTargets scene;
    if (!gfx::resolve_pass({.color = true, .depth = false}, scene) || scene.color == nullptr) {
        return;
    }
    const host::ViewUniforms area = host::toUniforms(view, scene.width, scene.height);
    Uniforms uniforms = {};
    std::copy(std::begin(area.rect), std::end(area.rect), uniforms.rect);
    uniforms.glow = 0.01f * static_cast<float>(settings.glow);
    uniforms.sharpening = 0.01f * static_cast<float>(settings.sharpening);
    uniforms.brightness = 0.01f * static_cast<float>(settings.brightness);
    uniforms.contrast = 0.01f * static_cast<float>(settings.contrast);
    uniforms.saturation = 0.01f * static_cast<float>(settings.saturation);

    const uint32_t width = std::max(1u, static_cast<uint32_t>(area.rect[2] + 0.5f));
    const uint32_t height = std::max(1u, static_cast<uint32_t>(area.rect[3] + 0.5f));
    const Size largest = getLargestSize(width, height);
    uniforms.brightStep[0] = area.rect[2] / static_cast<float>(largest.width);
    uniforms.brightStep[1] = area.rect[3] / static_cast<float>(largest.height);

    const uint32_t index = s_nextFrame++ % s_frames.size();
    Frame& frame = s_frames[index];
    frame.picture = scene.color;
    frame.uniforms = gfx::push_uniform(reinterpret_cast<const uint8_t*>(&uniforms), sizeof(uniforms));
    frame.width = width;
    frame.height = height;
    frame.view = view;
    if (frame.uniforms.size == 0) {
        return;
    }
    frame.hasGlow = settings.glow > 0;
    if (frame.hasGlow && !gfx::push_encoder_task(s_task, &index, sizeof(index))) {
        return;
    }
    gfx::push_custom_draw(s_drawType, &index, sizeof(index));
}

} // namespace picture_finish
} // namespace tns
