// See fxaa.hpp. After FXAA 3.11 by Timothy Lottes: where the brightness changes suddenly, it follows the
// edge in both directions to its ends, and shifts each pixel towards the other side by how close an end is.

#include "fxaa.hpp"
#include "overlay_pipeline.hpp"

#include <aurora/gfx.hpp>
#include <dolphin/gx.h>

#include <array>

namespace tns {
namespace fxaa {
namespace {

namespace gfx = aurora::gfx;

struct Frame {
    wgpu::TextureView picture;
    host::NormalizedView view;
};

// A ring. The render thread is at most two frames behind, and few scenes are drawn in each.
std::array<Frame, 16> s_frames;
uint32_t s_nextFrame = 0;

gfx::DrawTypeId s_drawType = gfx::InvalidDrawType;

// Only for the render thread, until shutdown
wgpu::RenderPipeline s_pipeline;
wgpu::Sampler s_sampler;
uint64_t s_layoutKey = 0;

constexpr const char* kShader = R"(
@group(0) @binding(0) var picture: texture_2d<f32>;
@group(0) @binding(1) var linear: sampler;

const LEAST_CONTRAST = 0.04;     // of an edge
const RELATIVE_CONTRAST = 0.125; // the same, of the brightest pixel around it
const STEPS = 10;                // along the edge to each side
const DOTS = 0.6;                // how much single pixels are blended with those around them

@vertex fn vs(@builtin(vertex_index) index: u32) -> @builtin(position) vec4f {
    let uv = vec2f(f32((index << 1u) & 2u), f32(index & 2u));
    return vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
}

fn getBrightness(color: vec3f) -> f32 {
    return sqrt(dot(color, vec3f(0.299, 0.587, 0.114)));
}

fn load(pixel: vec2i) -> f32 {
    let limits = vec2i(textureDimensions(picture)) - 1;
    return getBrightness(textureLoad(picture, clamp(pixel, vec2i(0), limits), 0).rgb);
}

fn sample(position: vec2f) -> vec3f {
    return textureSampleLevel(picture, linear, position / vec2f(textureDimensions(picture)), 0.0).rgb;
}

@fragment fn apply(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let p = vec2i(position.xy);
    let color = textureLoad(picture, p, 0).rgb;
    let m = getBrightness(color);
    let n = load(p + vec2i(0, -1));
    let s = load(p + vec2i(0, 1));
    let w = load(p + vec2i(-1, 0));
    let e = load(p + vec2i(1, 0));
    let high = max(m, max(max(n, s), max(w, e)));
    let contrast = high - min(m, min(min(n, s), min(w, e)));
    if (contrast < max(LEAST_CONTRAST, high * RELATIVE_CONTRAST)) {
        return vec4f(0.0);
    }
    let nw = load(p + vec2i(-1, -1));
    let ne = load(p + vec2i(1, -1));
    let sw = load(p + vec2i(-1, 1));
    let se = load(p + vec2i(1, 1));

    let horizontal = abs(nw + ne - 2.0 * n) + 2.0 * abs(w + e - 2.0 * m) + abs(sw + se - 2.0 * s);
    let vertical = abs(nw + sw - 2.0 * w) + 2.0 * abs(n + s - 2.0 * m) + abs(ne + se - 2.0 * e);
    // The edge runs along x where the brightness changes along y
    let alongX = vertical >= horizontal;
    let before = select(w, n, alongX);
    let after = select(e, s, alongX);
    let toBefore = abs(before - m) >= abs(after - m);
    let slope = max(abs(before - m), abs(after - m));
    let across = select(vec2f(1.0, 0.0), vec2f(0.0, 1.0), alongX) * select(1.0, -1.0, toBefore);
    let along = select(vec2f(0.0, 1.0), vec2f(1.0, 0.0), alongX);
    let middle = 0.5 * (m + select(after, before, toBefore));

    // Between the pixels of both sides
    let start = position.xy + 0.5 * across;
    var distances = vec2f(0.0);
    var ends = vec2f(0.0);
    var done = vec2<bool>(false, false);
    for (var i = 1; i <= STEPS; i++) {
        let step = select(f32(i), f32(i) * 2.0 - 5.0, i > 5);
        if (!done.x) {
            distances.x = step;
            ends.x = getBrightness(sample(start - along * step)) - middle;
            done.x = abs(ends.x) >= 0.25 * slope;
        }
        if (!done.y) {
            distances.y = step;
            ends.y = getBrightness(sample(start + along * step)) - middle;
            done.y = abs(ends.y) >= 0.25 * slope;
        }
        if (all(done)) {
            break;
        }
    }
    let nearest = select(ends.y, ends.x, distances.x < distances.y);
    let isOnOtherSide = (nearest < 0.0) != (m - middle < 0.0);
    let edgeShift = select(0.0, 0.5 - min(distances.x, distances.y) / (distances.x + distances.y), isOnOtherSide);

    let average = (2.0 * (n + s + w + e) + nw + ne + sw + se) / 12.0;
    let dotShare = smoothstep(0.0, 1.0, clamp(abs(average - m) / contrast, 0.0, 1.0));
    let shift = max(edgeShift, dotShare * dotShare * DOTS);
    return vec4f(sample(position.xy + shift * across), 1.0);
}
)";

void drawEdges(const gfx::DrawContext& context, const wgpu::RenderPassEncoder& pass, const void* payload,
               size_t, void*) {
    if (s_pipeline == nullptr || s_layoutKey != context.layout.key) {
        s_pipeline = host::createOverlayPipeline(context, "FXAA", kShader, "apply");
        s_layoutKey = context.layout.key;
        wgpu::SamplerDescriptor sampler;
        sampler.magFilter = wgpu::FilterMode::Linear;
        sampler.minFilter = wgpu::FilterMode::Linear;
        s_sampler = context.device.CreateSampler(&sampler);
    }
    const Frame& frame = s_frames[*static_cast<const uint32_t*>(payload)];
    if (!host::setOverlayArea(context, pass, frame.view)) {
        return;
    }
    std::array<wgpu::BindGroupEntry, 2> entries;
    entries[0].binding = 0;
    entries[0].textureView = frame.picture;
    entries[1].binding = 1;
    entries[1].sampler = s_sampler;
    wgpu::BindGroupDescriptor descriptor;
    descriptor.layout = s_pipeline.GetBindGroupLayout(0);
    descriptor.entryCount = entries.size();
    descriptor.entries = entries.data();
    pass.SetPipeline(s_pipeline);
    pass.SetBindGroup(0, context.device.CreateBindGroup(&descriptor));
    pass.Draw(3);
}

} // namespace

void start() {
    gfx::DrawTypeDescriptor draw;
    draw.label = "FXAA";
    draw.draw = &drawEdges;
    s_drawType = gfx::register_draw_type(draw);
}

void shutdown() {
    gfx::unregister_draw_type(s_drawType);
    s_frames = {};
    s_pipeline = nullptr;
    s_sampler = nullptr;
    s_layoutKey = 0;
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
    s_frames[index] = {scene.color, view};
    gfx::push_custom_draw(s_drawType, &index, sizeof(index));
}

} // namespace fxaa
} // namespace tns
