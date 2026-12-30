#pragma once

// Pipelines that draw a shader over the whole picture. Only for the files that see Aurora's headers.

#include <aurora/gfx.hpp>

#include "normalized_view.hpp"

#include <algorithm>
#include <array>

namespace tns {
namespace host {

inline wgpu::ShaderModule createShader(const wgpu::Device& device, const char* code) {
    wgpu::ShaderSourceWGSL source;
    source.code = code;
    wgpu::ShaderModuleDescriptor descriptor;
    descriptor.nextInChain = &source;
    return device.CreateShaderModule(&descriptor);
}

// What the shader of an overlay writes: over the colors, or the alpha of the frame buffer, which it replaces.
enum class OverlayTarget { Colors, Alpha };

// For the passes with the layout of `context`. The vertex shader is `vs`. Colors are premultiplied, the
// frame buffer keeps its alpha unless that is the target, and depth is not changed. It is not tested either,
// unless `depthCompare` says so.
inline wgpu::RenderPipeline createOverlayPipeline(const aurora::gfx::DrawContext& context,
                                                  const char* label, const char* code,
                                                  const char* fragmentEntryPoint,
                                                  OverlayTarget target = OverlayTarget::Colors,
                                                  const wgpu::VertexBufferLayout* vertices = nullptr,
                                                  wgpu::CompareFunction depthCompare = wgpu::CompareFunction::Always) {
    const wgpu::ShaderModule shader = createShader(context.device, code);

    wgpu::BlendState blend;
    blend.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                   wgpu::BlendFactor::OneMinusSrcAlpha};
    blend.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};

    std::array<wgpu::ColorTargetState, aurora::gfx::MaxColorAttachments> targets{};
    for (uint32_t i = 0; i < context.layout.colorAttachmentCount; i++) {
        targets[i].format = context.layout.colorAttachments[i].format;
        targets[i].writeMask = wgpu::ColorWriteMask::None;
    }
    wgpu::ColorTargetState& scene = targets[aurora::gfx::SceneColorAttachmentIndex];
    if (target == OverlayTarget::Alpha) {
        scene.writeMask = wgpu::ColorWriteMask::Alpha;
    } else {
        scene.blend = &blend;
        scene.writeMask =
            wgpu::ColorWriteMask::Red | wgpu::ColorWriteMask::Green | wgpu::ColorWriteMask::Blue;
    }

    wgpu::FragmentState fragment;
    fragment.module = shader;
    fragment.entryPoint = fragmentEntryPoint;
    fragment.targetCount = context.layout.colorAttachmentCount;
    fragment.targets = targets.data();

    wgpu::DepthStencilState depth;
    depth.format = context.layout.depthStencilFormat;
    depth.depthWriteEnabled = wgpu::OptionalBool::False;
    depth.depthCompare = depthCompare;

    wgpu::RenderPipelineDescriptor descriptor;
    descriptor.label = label;
    descriptor.vertex.module = shader;
    descriptor.vertex.entryPoint = "vs";
    descriptor.vertex.bufferCount = vertices != nullptr ? 1 : 0;
    descriptor.vertex.buffers = vertices;
    descriptor.fragment = &fragment;
    if (depth.format != wgpu::TextureFormat::Undefined) {
        descriptor.depthStencil = &depth;
    }
    descriptor.multisample.count = context.layout.sampleCount;
    return context.device.CreateRenderPipeline(&descriptor);
}

// For a step of an effect that draws into a texture of its own. The vertex shader is `vs`.
inline wgpu::RenderPipeline createStepPipeline(const wgpu::Device& device, const char* label,
                                               const wgpu::ShaderModule& shader, const char* fragmentEntryPoint,
                                               wgpu::TextureFormat format) {
    wgpu::ColorTargetState target;
    target.format = format;
    wgpu::FragmentState fragment;
    fragment.module = shader;
    fragment.entryPoint = fragmentEntryPoint;
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor descriptor;
    descriptor.label = label;
    descriptor.vertex.module = shader;
    descriptor.vertex.entryPoint = "vs";
    descriptor.fragment = &fragment;
    return device.CreateRenderPipeline(&descriptor);
}

inline void drawStep(const wgpu::CommandEncoder& encoder, const char* label, const wgpu::RenderPipeline& pipeline,
                     const wgpu::BindGroup& bindGroup, const wgpu::TextureView& target) {
    wgpu::RenderPassColorAttachment attachment;
    attachment.view = target;
    attachment.loadOp = wgpu::LoadOp::Clear;
    attachment.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor descriptor;
    descriptor.label = label;
    descriptor.colorAttachmentCount = 1;
    descriptor.colorAttachments = &attachment;
    const wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&descriptor);
    pass.SetPipeline(pipeline);
    pass.SetBindGroup(0, bindGroup);
    pass.Draw(3);
    pass.End();
}

// For a shader over the whole picture that may only change what is in the viewport. False if that is empty.
inline bool setOverlayArea(const aurora::gfx::DrawContext& context, const wgpu::RenderPassEncoder& pass,
                           const NormalizedView& view) {
    const auto& target = context.layout.colorAttachments[aurora::gfx::SceneColorAttachmentIndex];
    const float width = static_cast<float>(target.width), height = static_cast<float>(target.height);
    const auto toPixels = [](float share, float size) {
        return static_cast<uint32_t>(std::clamp(share, 0.0f, 1.0f) * size + 0.5f);
    };
    const uint32_t left = toPixels(view.x, width), right = toPixels(view.x + view.width, width);
    const uint32_t top = toPixels(view.y, height), bottom = toPixels(view.y + view.height, height);
    if (left >= right || top >= bottom) {
        return false;
    }
    pass.SetViewport(0.0f, 0.0f, width, height, 0.0f, 1.0f);
    pass.SetScissorRect(left, top, right - left, bottom - top);
    return true;
}

} // namespace host
} // namespace tns
