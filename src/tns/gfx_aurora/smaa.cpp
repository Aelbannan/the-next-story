// See smaa.hpp. The shader is SMAA.hlsl of the reference in WGSL, with its "ultra" settings:
//
// 1. An encoder task finds the edges of the picture: to the left (red) and above (green) of each pixel,
// 2. and follows each edge to its ends. A table has how much of the pixel is on the other side of a line that
//    connects them: for the pixel above and below (red, green), and on the left and right (blue, alpha).
// 3. A draw into the picture blends each pixel with its neighbors by that.

#include "smaa.hpp"
#include "overlay_pipeline.hpp"
#include "../../../extern/smaa/AreaTex.h"
#include "../../../extern/smaa/SearchTex.h"

#include <aurora/gfx.hpp>
#include <dolphin/gx.h>

#include <array>

namespace tns {
namespace smaa {
namespace {

namespace gfx = aurora::gfx;

struct Frame {
    wgpu::TextureView picture;
    uint32_t width, height;
    host::NormalizedView view;
};

// A ring. The render thread is at most two frames behind, and few scenes are drawn in each.
std::array<Frame, 16> s_frames;
uint32_t s_nextFrame = 0;

gfx::EncoderTaskId s_task = gfx::InvalidEncoderTask;
gfx::DrawTypeId s_drawType = gfx::InvalidDrawType;

// Only for the render thread, until shutdown
struct {
    wgpu::RenderPipeline edgePipeline;
    wgpu::RenderPipeline weightPipeline;
    wgpu::RenderPipeline blendPipeline;
    uint64_t blendLayoutKey = 0;
    wgpu::Sampler sampler;
    wgpu::TextureView areas;
    wgpu::TextureView searches;
    uint32_t width = 0, height = 0; // of the two below
    wgpu::TextureView edges;
    wgpu::TextureView weights;
} s_render;

constexpr wgpu::TextureFormat kEdgeFormat = wgpu::TextureFormat::RG8Unorm;
constexpr wgpu::TextureFormat kWeightFormat = wgpu::TextureFormat::RGBA8Unorm;

constexpr const char* kShader = R"(
@group(0) @binding(0) var linear: sampler;
@group(0) @binding(1) var picture: texture_2d<f32>;
@group(0) @binding(2) var edgeTexture: texture_2d<f32>;
@group(0) @binding(3) var weightTexture: texture_2d<f32>;
@group(0) @binding(4) var areaTexture: texture_2d<f32>;
@group(0) @binding(5) var searchTexture: texture_2d<f32>;

const THRESHOLD = 0.05;
const CONTRAST_FACTOR = 2.0;
const STEPS = 32;
const DIAGONAL_STEPS = 16.0;
const CORNER_ROUNDING = 0.25;
const AREA_DISTANCE = 16.0;
const AREA_DISTANCE_DIAGONAL = 20.0;
const AREA_PIXEL = vec2f(1.0 / 160.0, 1.0 / 560.0);
const SEARCH_SIZE = vec2f(66.0, 33.0);
const SEARCH_PACKED_SIZE = vec2f(64.0, 16.0);

@vertex fn vs(@builtin(vertex_index) index: u32) -> @builtin(position) vec4f {
    let uv = vec2f(f32((index << 1u) & 2u), f32(index & 2u));
    return vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
}

// --- 1. Edges ---

fn load(pixel: vec2i) -> vec3f {
    return textureLoad(picture, clamp(pixel, vec2i(0), vec2i(textureDimensions(picture)) - 1), 0).rgb;
}

fn getContrast(a: vec3f, b: vec3f) -> f32 {
    let t = abs(a - b);
    return max(max(t.r, t.g), t.b);
}

@fragment fn edges(@builtin(position) position: vec4f) -> @location(0) vec2f {
    let p = vec2i(position.xy);
    let c = load(p);
    let left = load(p + vec2i(-1, 0));
    let top = load(p + vec2i(0, -1));
    let delta = vec2f(getContrast(c, left), getContrast(c, top));
    let found = step(vec2f(THRESHOLD), delta);
    if (found.x + found.y == 0.0) {
        return vec2f(0.0);
    }
    // Not beside a much stronger edge
    let others = vec2f(getContrast(c, load(p + vec2i(1, 0))), getContrast(c, load(p + vec2i(0, 1))));
    let further = vec2f(getContrast(left, load(p + vec2i(-2, 0))), getContrast(top, load(p + vec2i(0, -2))));
    let most = max(max(delta, others), further);
    return found * step(vec2f(max(most.x, most.y)), CONTRAST_FACTOR * delta);
}

// --- 2. Weights ---

fn sampleEdges(uv: vec2f) -> vec2f {
    return textureSampleLevel(edgeTexture, linear, uv, 0.0).rg;
}

// A sample between two pixels tells the edges of both apart.
fn decodeDiagonal(e: vec2f) -> vec2f {
    return round(vec2f(e.r * abs(5.0 * e.r - 3.75), e.g));
}

struct Diagonal {
    length: f32,
    goesOn: f32, // the search has ended before the line
    edges: vec2f,
}

fn searchDiagonal1(start: vec2f, direction: vec2f, pixel: vec2f) -> Diagonal {
    var uv = start;
    var result = Diagonal(-1.0, 1.0, vec2f(0.0));
    while (result.length < DIAGONAL_STEPS - 1.0 && result.goesOn > 0.9) {
        uv += pixel * direction;
        result.length += 1.0;
        result.edges = sampleEdges(uv);
        result.goesOn = dot(result.edges, vec2f(0.5));
    }
    return result;
}

fn searchDiagonal2(start: vec2f, direction: vec2f, pixel: vec2f) -> Diagonal {
    var uv = start + vec2f(0.25 * pixel.x, 0.0);
    var result = Diagonal(-1.0, 1.0, vec2f(0.0));
    while (result.length < DIAGONAL_STEPS - 1.0 && result.goesOn > 0.9) {
        uv += pixel * direction;
        result.length += 1.0;
        result.edges = decodeDiagonal(sampleEdges(uv));
        result.goesOn = dot(result.edges, vec2f(0.5));
    }
    return result;
}

fn getDiagonalArea(distances: vec2f, crossing: vec2f) -> vec2f {
    var uv = AREA_PIXEL * (AREA_DISTANCE_DIAGONAL * crossing + distances) + 0.5 * AREA_PIXEL;
    uv.x += 0.5; // the second half of the table
    return textureSampleLevel(areaTexture, linear, uv, 0.0).rg;
}

fn getDiagonalWeights(uv: vec2f, e: vec2f, pixel: vec2f) -> vec2f {
    var weights = vec2f(0.0);
    var a = Diagonal(0.0, 0.0, vec2f(0.0));
    if (e.r > 0.0) {
        a = searchDiagonal1(uv, vec2f(-1.0, 1.0), pixel);
        a.length += select(0.0, 1.0, a.edges.g > 0.9);
    }
    var b = searchDiagonal1(uv, vec2f(1.0, -1.0), pixel);
    if (a.length + b.length > 2.0) {
        let first = textureSampleLevel(edgeTexture, linear, uv + vec2f(-a.length + 0.25, a.length) * pixel, 0.0,
                                       vec2i(-1, 0)).rg;
        let second = textureSampleLevel(edgeTexture, linear, uv + vec2f(b.length, -b.length - 0.25) * pixel, 0.0,
                                        vec2i(1, 0)).rg;
        let c = decodeDiagonal(first);
        let d = decodeDiagonal(second);
        var crossing = 2.0 * vec2f(c.g, d.g) + vec2f(c.r, d.r);
        crossing = select(crossing, vec2f(0.0), vec2f(a.goesOn, b.goesOn) >= vec2f(0.9));
        weights += getDiagonalArea(vec2f(a.length, b.length), crossing);
    }

    a = searchDiagonal2(uv, vec2f(-1.0, -1.0), pixel);
    b = Diagonal(0.0, 0.0, vec2f(0.0));
    if (textureSampleLevel(edgeTexture, linear, uv, 0.0, vec2i(1, 0)).r > 0.0) {
        b = searchDiagonal2(uv, vec2f(1.0, 1.0), pixel);
        b.length += select(0.0, 1.0, b.edges.g > 0.9);
    }
    if (a.length + b.length > 2.0) {
        let start = uv - a.length * pixel;
        let c = vec2f(textureSampleLevel(edgeTexture, linear, start, 0.0, vec2i(-1, 0)).g,
                      textureSampleLevel(edgeTexture, linear, start, 0.0, vec2i(0, -1)).r);
        let d = textureSampleLevel(edgeTexture, linear, uv + b.length * pixel, 0.0, vec2i(1, 0)).gr;
        var crossing = 2.0 * vec2f(c.x, d.x) + vec2f(c.y, d.y);
        crossing = select(crossing, vec2f(0.0), vec2f(a.goesOn, b.goesOn) >= vec2f(0.9));
        weights += getDiagonalArea(vec2f(a.length, b.length), crossing).gr;
    }
    return weights;
}

// How far beyond the last sample the line goes, from a table.
fn getSearchLength(e: vec2f, offset: f32) -> f32 {
    let scale = SEARCH_SIZE * vec2f(0.5, -1.0) + vec2f(-1.0, 1.0);
    let bias = SEARCH_SIZE * vec2f(offset, 1.0) + vec2f(0.5, -0.5);
    return textureSampleLevel(searchTexture, linear, (scale * e + bias) / SEARCH_PACKED_SIZE, 0.0).r;
}

// Each step looks at two pixels. `along` is the direction in uv, for one pixel. The edges are given as (the line
// itself, what crosses it).
fn searchX(start: vec2f, along: f32, offset: f32) -> f32 {
    var uv = start;
    var e = vec2f(0.0, 1.0);
    for (var i = 0; i < STEPS && e.g > 0.8281 && e.r == 0.0; i++) {
        e = sampleEdges(uv);
        uv.x += 2.0 * along;
    }
    return uv.x - along * (3.25 - (255.0 / 127.0) * getSearchLength(e, offset));
}

fn searchY(start: vec2f, along: f32, offset: f32) -> f32 {
    var uv = start;
    var e = vec2f(1.0, 0.0);
    for (var i = 0; i < STEPS && e.r > 0.8281 && e.g == 0.0; i++) {
        e = sampleEdges(uv);
        uv.y += 2.0 * along;
    }
    return uv.y - along * (3.25 - (255.0 / 127.0) * getSearchLength(e.gr, offset));
}

fn getArea(distances: vec2f, e1: f32, e2: f32) -> vec2f {
    let place = AREA_DISTANCE * round(4.0 * vec2f(e1, e2)) + sqrt(distances);
    return textureSampleLevel(areaTexture, linear, AREA_PIXEL * place + 0.5 * AREA_PIXEL, 0.0).rg;
}

fn getRounding(d: vec2f) -> vec2f {
    let nearer = step(d.xy, d.yx);
    return (1.0 - CORNER_ROUNDING) * nearer / (nearer.x + nearer.y);
}

@fragment fn weights(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let pixel = 1.0 / vec2f(textureDimensions(edgeTexture));
    let uv = position.xy * pixel;
    var result = vec4f(0.0);
    var e = textureLoad(edgeTexture, vec2i(position.xy), 0).rg;

    if (e.g > 0.0) { // above
        let diagonal = getDiagonalWeights(uv, e, pixel);
        result = vec4f(diagonal, 0.0, 0.0);
        if (diagonal.r + diagonal.g == 0.0) {
            let left = searchX(uv + vec2f(-0.25, -0.125) * pixel, -pixel.x, 0.0);
            let right = searchX(uv + vec2f(1.25, -0.125) * pixel, pixel.x, 0.5);
            let y = uv.y - 0.25 * pixel.y;
            let d = abs(round(vec2f(left, right) / pixel.x - position.x));
            let e1 = sampleEdges(vec2f(left, y)).r;
            let e2 = textureSampleLevel(edgeTexture, linear, vec2f(right, y), 0.0, vec2i(1, 0)).r;
            var area = getArea(d, e1, e2);
            let rounding = getRounding(d);
            let a = vec2f(left, uv.y);
            let b = vec2f(right, uv.y);
            area *= saturate(vec2f(
                1.0 - rounding.x * textureSampleLevel(edgeTexture, linear, a, 0.0, vec2i(0, 1)).r
                    - rounding.y * textureSampleLevel(edgeTexture, linear, b, 0.0, vec2i(1, 1)).r,
                1.0 - rounding.x * textureSampleLevel(edgeTexture, linear, a, 0.0, vec2i(0, -2)).r
                    - rounding.y * textureSampleLevel(edgeTexture, linear, b, 0.0, vec2i(1, -2)).r));
            result = vec4f(area, 0.0, 0.0);
        } else {
            e.r = 0.0; // the diagonal has it already
        }
    }

    if (e.r > 0.0) { // on the left
        let top = searchY(uv + vec2f(-0.125, -0.25) * pixel, -pixel.y, 0.0);
        let bottom = searchY(uv + vec2f(-0.125, 1.25) * pixel, pixel.y, 0.5);
        let x = uv.x - 0.25 * pixel.x;
        let d = abs(round(vec2f(top, bottom) / pixel.y - position.y));
        let e1 = sampleEdges(vec2f(x, top)).g;
        let e2 = textureSampleLevel(edgeTexture, linear, vec2f(x, bottom), 0.0, vec2i(0, 1)).g;
        var area = getArea(d, e1, e2);
        let rounding = getRounding(d);
        let a = vec2f(uv.x, top);
        let b = vec2f(uv.x, bottom);
        area *= saturate(vec2f(
            1.0 - rounding.x * textureSampleLevel(edgeTexture, linear, a, 0.0, vec2i(1, 0)).g
                - rounding.y * textureSampleLevel(edgeTexture, linear, b, 0.0, vec2i(1, 1)).g,
            1.0 - rounding.x * textureSampleLevel(edgeTexture, linear, a, 0.0, vec2i(-2, 0)).g
                - rounding.y * textureSampleLevel(edgeTexture, linear, b, 0.0, vec2i(-2, 1)).g));
        result = vec4f(result.rg, area);
    }
    return result;
}

// --- 3. Blending ---

@fragment fn blend(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let p = vec2i(position.xy);
    let limits = vec2i(textureDimensions(weightTexture)) - 1;
    let own = textureLoad(weightTexture, p, 0);
    let right = textureLoad(weightTexture, min(p + vec2i(1, 0), limits), 0).a;
    let bottom = textureLoad(weightTexture, min(p + vec2i(0, 1), limits), 0).g;
    let top = own.r;
    let left = own.b;
    if (right + bottom + top + left < 0.00001) {
        return vec4f(0.0); // the picture stays
    }
    let isHorizontal = max(right, left) > max(bottom, top);
    let shifts = select(vec4f(0.0, bottom, 0.0, -top), vec4f(right, 0.0, -left, 0.0), isHorizontal);
    var shares = select(vec2f(bottom, top), vec2f(right, left), isHorizontal);
    shares /= shares.x + shares.y;
    let size = vec2f(textureDimensions(picture));
    let color = shares.x * textureSampleLevel(picture, linear, (position.xy + shifts.xy) / size, 0.0).rgb +
                shares.y * textureSampleLevel(picture, linear, (position.xy + shifts.zw) / size, 0.0).rgb;
    return vec4f(color, 1.0);
}
)";

wgpu::TextureView createTable(const wgpu::Device& device, const unsigned char* data, uint32_t width,
                              uint32_t height, uint32_t pixelSize, wgpu::TextureFormat format) {
    wgpu::TextureDescriptor descriptor;
    descriptor.label = "SMAA table";
    descriptor.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
    descriptor.size = {width, height, 1};
    descriptor.format = format;
    const wgpu::Texture texture = device.CreateTexture(&descriptor);
    wgpu::TexelCopyTextureInfo target;
    target.texture = texture;
    wgpu::TexelCopyBufferLayout layout;
    layout.bytesPerRow = width * pixelSize;
    layout.rowsPerImage = height;
    device.GetQueue().WriteTexture(&target, data, size_t{width} * height * pixelSize, &layout,
                                   &descriptor.size);
    return texture.CreateView();
}

wgpu::TextureView createTarget(const wgpu::Device& device, const Frame& frame, wgpu::TextureFormat format) {
    wgpu::TextureDescriptor descriptor;
    descriptor.label = "SMAA";
    descriptor.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    descriptor.size = {frame.width, frame.height, 1};
    descriptor.format = format;
    return device.CreateTexture(&descriptor).CreateView();
}

// Null for what the entry point does not use: the layout comes from the shader.
struct Bindings {
    bool sampler = false;
    wgpu::TextureView picture, edges, weights, areas, searches;
};

wgpu::BindGroup createBindGroup(const wgpu::Device& device, const wgpu::RenderPipeline& pipeline,
                                const Bindings& bindings) {
    std::array<wgpu::BindGroupEntry, 6> entries;
    size_t count = 0;
    if (bindings.sampler) {
        entries[count].binding = 0;
        entries[count++].sampler = s_render.sampler;
    }
    uint32_t binding = 1;
    for (const wgpu::TextureView* view :
         {&bindings.picture, &bindings.edges, &bindings.weights, &bindings.areas, &bindings.searches}) {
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

void findWeights(const gfx::EncoderTaskContext& context, const wgpu::CommandEncoder& encoder,
                 const void* payload, size_t, void*) {
    const Frame& frame = s_frames[*static_cast<const uint32_t*>(payload)];
    const wgpu::Device& device = context.device;
    auto& r = s_render;
    if (r.edgePipeline == nullptr) {
        const wgpu::ShaderModule shader = host::createShader(device, kShader);
        r.edgePipeline = host::createStepPipeline(device, "SMAA", shader, "edges", kEdgeFormat);
        r.weightPipeline = host::createStepPipeline(device, "SMAA", shader, "weights", kWeightFormat);
        r.areas = createTable(device, areaTexBytes, AREATEX_WIDTH, AREATEX_HEIGHT, 2, wgpu::TextureFormat::RG8Unorm);
        r.searches =
            createTable(device, searchTexBytes, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, 1, wgpu::TextureFormat::R8Unorm);
        wgpu::SamplerDescriptor sampler;
        sampler.magFilter = wgpu::FilterMode::Linear;
        sampler.minFilter = wgpu::FilterMode::Linear;
        r.sampler = device.CreateSampler(&sampler);
    }
    if (r.width != frame.width || r.height != frame.height) {
        r.width = frame.width;
        r.height = frame.height;
        r.edges = createTarget(device, frame, kEdgeFormat);
        r.weights = createTarget(device, frame, kWeightFormat);
    }
    host::drawStep(encoder, "SMAA", r.edgePipeline,
                   createBindGroup(device, r.edgePipeline, {false, frame.picture, nullptr, nullptr, nullptr, nullptr}),
                   r.edges);
    host::drawStep(encoder, "SMAA", r.weightPipeline,
                   createBindGroup(device, r.weightPipeline, {true, nullptr, r.edges, nullptr, r.areas, r.searches}),
                   r.weights);
}

void drawBlend(const gfx::DrawContext& context, const wgpu::RenderPassEncoder& pass, const void* payload,
               size_t, void*) {
    auto& r = s_render;
    const Frame& frame = s_frames[*static_cast<const uint32_t*>(payload)];
    if (r.weights == nullptr || !host::setOverlayArea(context, pass, frame.view)) {
        return;
    }
    if (r.blendPipeline == nullptr || r.blendLayoutKey != context.layout.key) {
        r.blendPipeline = host::createOverlayPipeline(context, "SMAA over the picture", kShader, "blend");
        r.blendLayoutKey = context.layout.key;
    }
    pass.SetPipeline(r.blendPipeline);
    pass.SetBindGroup(0, createBindGroup(context.device, r.blendPipeline,
                                         {true, frame.picture, nullptr, r.weights, nullptr, nullptr}));
    pass.Draw(3);
}

} // namespace

void start() {
    gfx::EncoderTaskDescriptor task;
    task.label = "SMAA";
    task.callback = &findWeights;
    s_task = gfx::register_encoder_task_type(task);
    gfx::DrawTypeDescriptor draw;
    draw.label = "SMAA";
    draw.draw = &drawBlend;
    s_drawType = gfx::register_draw_type(draw);
}

void shutdown() {
    gfx::unregister_encoder_task_type(s_task);
    gfx::unregister_draw_type(s_drawType);
    s_frames = {};
    s_render = {};
}

void draw(const host::NormalizedView& view) {
    // A resolve would close an offscreen pass
    if (view.isEmpty() || gfx::is_offscreen()) {
        return;
    }
    GXFlush();
    gfx::ResolvedTargets scene;
    if (!gfx::resolve_pass({.color = true, .depth = false}, scene) || scene.color == nullptr) {
        return;
    }
    const uint32_t index = s_nextFrame++ % s_frames.size();
    s_frames[index] = {scene.color, scene.width, scene.height, view};
    if (gfx::push_encoder_task(s_task, &index, sizeof(index))) {
        gfx::push_custom_draw(s_drawType, &index, sizeof(index));
    }
}

} // namespace smaa
} // namespace tns
