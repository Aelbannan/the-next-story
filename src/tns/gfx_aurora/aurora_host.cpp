// See aurora_host.hpp. This file only sees Aurora's headers.

#include "aurora_host.hpp"
#include "../../../include/tns/config.hpp"
#include "../../../include/tns/coop.hpp"
#include "../audio/audio_output.hpp"
#include "ambient_occlusion.hpp"
#include "aurora_abi.hpp"
#include "button_prompts.hpp"
#include "fxaa.hpp"
#include "input_aurora.hpp"
#include "overlay_pipeline.hpp"
#include "picture_finish.hpp"
#include "resolution_scale.hpp"
#include "screenshot.hpp"
#include "smaa.hpp"
#include "video_capture.hpp"
#ifdef _WIN32
#include "timer_win32.hpp"
#endif
#include "../recording/recorder.hpp"
#include "../ui/tns_ui.hpp"
#include "../update/update_checker.hpp"
#ifdef TNS_HAS_TEST_RPC
#include "../test_rpc/test_rpc.hpp"
#endif

#include <aurora/aurora.h>
#include <aurora/event.h>
#include <aurora/gfx.h>
#include <aurora/gfx.hpp>
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>
#include <dolphin/vi.h>
#include <revolution/kpad.h>
#include <revolution/wpad.h>

// After dolphin/gx.h, whose types it uses
#include <aurora/texture.hpp>

#include <SDL3/SDL_error.h>

#include <backends/imgui_impl_wgpu.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

TNS_CHECK_SHARED_ABI();
static_assert(sizeof(GXTexObj) == 64 && sizeof(GXTlutObj) == 40 && sizeof(KPADStatus) == 132);

namespace tns {
namespace aurora_host {
namespace {

uint64_t hashBytes(const void* data, size_t size) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    uint64_t hash = 0xCBF29CE484222325;
    for (size_t i = 0; i < size; i++) {
        hash = (hash ^ bytes[i]) * 0x100000001B3;
    }
    return hash ^ hash >> 32;
}

struct TextureSlot {
    uint64_t version;
    uint32_t key[kTextureKeySize];
    GXTexObj obj;
};

struct TlutSlot {
    const void* data;
    uint64_t contentHash;
    uint32_t format;
    uint16_t entries;
    GXTlutObj obj;
};

// Direct-mapped: a collision only costs a new object
TextureSlot s_textures[4096];
bool s_samplersChanged = false; // since the last texture was loaded
TlutSlot s_tluts[256];

uint32_t s_frame = 0; // finished frames, only for the display thread
uint32_t s_retraceCount = 0; // likewise

std::vector<AuroraEvent> s_events; // that wait for pollEvents()
bool s_isWindowClosed = false;

// While endRecording() waits for the last pictures
struct RecordingEnd {
    std::chrono::steady_clock::time_point time;
    uint32_t frame;
};
std::optional<RecordingEnd> s_recordingEnd;
// Both, because the game may stand still or run fast
constexpr std::chrono::seconds kMaxDrainTime{1};
constexpr uint32_t kMaxDrainFrames = 60;

// Large enough for four times the size of a 4K window
constexpr uint32_t kMaxFrameBufferSize = 16384;

Size s_window = {0, 0}; // in pixels
Size s_renderMode = {640, 480}; // Aurora's own until VIConfigure

// Vulkan only promises 4096, and many phones stop at 8192.
uint32_t getMaxFrameBufferSize() {
    wgpu::Limits limits{};
    const wgpu::Device device = aurora::gfx::device();
    if (device == nullptr || !device.GetLimits(&limits)) {
        return 4096;
    }
    return std::min(limits.maxTextureDimension2D, kMaxFrameBufferSize);
}

bool s_vsyncAllowed = true;
std::optional<bool> s_requestedFullscreen;

std::string s_defaultTexturePackDir;
bool s_reloadTexturePacks = false;
aurora::texture::ReplacementGroup s_texturePacks;

// Files that are named as in Dolphin, in any folder below. Aurora creates the folder.
void updateTexturePacks() {
    aurora::texture::unregister_replacements(s_texturePacks);
    s_texturePacks = {};
    const std::string directory = getTexturePackDir();
    if (config::get().texturePacks && !directory.empty()) {
        s_texturePacks = aurora::texture::load_replacement_directory(
            std::filesystem::path(reinterpret_cast<const char8_t*>(directory.c_str())));
    }
}

bool s_drawsWait = false; // Aurora's default

int s_blockingDepth = 0; // how many scopes of tns/blocking_draws.hpp there are

// Whether a draw waits for its shader, or is left out until that is ready. A command of the graphics FIFO, so only
// within a frame.
void updateDrawsBlocking() {
    const bool wait = s_blockingDepth > 0 || !config::get().asyncShaders;
    if (wait != s_drawsWait) {
        AuroraSetDrawsBlocking(wait);
        s_drawsWait = wait;
    }
}

// What applySettings last passed on
struct Applied {
    int resScale;
    bool vsync;
    int volume;
    bool mute;
    int windowWidth;
    int windowHeight;
    bool texturePacks;
    std::string texturePackDir;
    config::AnisotropicFiltering anisotropicFiltering;
    int drawBufferScale;
};
std::optional<Applied> s_applied;

int getPictureMultiple() {
    return config::getResolutionScale(config::get().resScale, static_cast<int>(s_window.width),
                                      static_cast<int>(s_window.height));
}

// Aurora's frame buffer has the size of the window unless it is given a scale, which is relative to
// the render mode. So the scale depends on both, and has to follow their changes. The picture of
// res_scale 1 is Aurora's own: it has no scale.
void updateResolutionScale() {
    const int multiple = getPictureMultiple();
    // Averages all the pixels of a larger picture. The bilinear filter reads 2x2 of them at most:
    // enough for 2x, but only the middle one counts at 3x, and 4 of 16 at 4x.
    aurora_set_resampler(multiple > 1 ? SAMPLER_AREA : SAMPLER_BILINEAR);
    if (multiple <= 1) {
        VISetFrameBufferScale(0.0f);
        return;
    }
    if (s_window.width == 0 || s_window.height == 0 || s_renderMode.width == 0 ||
        s_renderMode.height == 0) {
        return;
    }
    VISetFrameBufferScale(
        getFrameBufferScale(s_window, s_renderMode, multiple, getMaxFrameBufferSize()));
}

// Passes the settings that have changed on to Aurora and SDL. Those that are not here are read
// where they matter.
void applySettings() {
    ui::applyChanges();
    const config::Config& config = config::get();
    const Applied wanted = {config.resScale,  config.vsync && s_vsyncAllowed, config.volume,
                            config.mute,      config.windowWidth,             config.windowHeight,
                            config.texturePacks, getTexturePackDir(), config.anisotropicFiltering,
                            config::getDrawBufferScale(config)};

    if (s_window.width != 0 && s_window.height != 0) {
        config::setRuntimeAspect(static_cast<float>(s_window.width) /
                                 static_cast<float>(s_window.height));
    }
    // The window has its first size from aurora_initialize
    if (s_applied && (s_applied->windowWidth != wanted.windowWidth ||
                      s_applied->windowHeight != wanted.windowHeight)) {
        VISetWindowSize(static_cast<uint32_t>(wanted.windowWidth),
                        static_cast<uint32_t>(wanted.windowHeight));
    }
    if (!s_applied || s_applied->resScale != wanted.resScale) {
        updateResolutionScale();
    }
    if (!s_applied || s_applied->vsync != wanted.vsync) {
        aurora_enable_vsync(wanted.vsync);
    }
    if (!s_applied || s_applied->volume != wanted.volume || s_applied->mute != wanted.mute) {
        audio::updateOutputVolume();
    }
    if (s_applied && s_applied->anisotropicFiltering != wanted.anisotropicFiltering) {
        s_samplersChanged = true;
    }
    if (!s_applied || s_applied->drawBufferScale != wanted.drawBufferScale) {
        aurora_reserve_draw_buffers(static_cast<uint32_t>(wanted.drawBufferScale));
    }
    // Between frames, so that no picture is drawn with half of them
    const bool hadTexturePacks = s_applied && s_applied->texturePacks;
    if (hadTexturePacks != wanted.texturePacks ||
        (wanted.texturePacks &&
         (s_reloadTexturePacks || !s_applied || s_applied->texturePackDir != wanted.texturePackDir))) {
        updateTexturePacks();
    }
    s_reloadTexturePacks = false;
    s_applied = wanted;

    if (s_requestedFullscreen) {
        if (*s_requestedFullscreen != VIGetWindowFullscreen()) {
            VISetWindowFullscreen(*s_requestedFullscreen);
        }
        s_requestedFullscreen.reset();
    }
}

// ---------------------------------------------------------------------------
// Drawing over the finished picture
// ---------------------------------------------------------------------------

namespace gfx = aurora::gfx;

// Of the frame buffer, from 0 to 1
struct Rect {
    float x, y, width, height;
};
constexpr Rect kFullRect = {0.0f, 0.0f, 1.0f, 1.0f};

// The uniforms of the shader
struct BlitUniforms {
    Rect rect;
    float opaque; // 1: no transparency in the rectangle
    float border; // 1: black around it
    float padding[2];
};

// Draws `source` into a rectangle. The render thread does it later, with what is in s_blits.
struct Blit {
    wgpu::TextureView source;
    gfx::Range uniforms;
};

// The user interface, for a texture of the size of the window
struct UiImage {
    ImDrawData data;
    std::vector<std::unique_ptr<ImDrawList>> lists;
    wgpu::Texture texture;
};

// Rings. The render thread is at most two frames behind, with up to three blits in each, and two more for each picture
// of a split screen, of which "frame_rate" shows some in the same frame.
std::array<Blit, 64> s_blits;
uint32_t s_nextBlit = 0;
std::array<std::unique_ptr<UiImage>, 4> s_uiImages;
uint32_t s_nextUiImage = 0;

gfx::DrawTypeId s_blitType = gfx::InvalidDrawType;
gfx::EncoderTaskId s_uiImageTask = gfx::InvalidEncoderTask;

// Only for the render thread, until shutdown
struct BlitPipeline {
    uint64_t layoutKey = 0;
    wgpu::RenderPipeline pipeline;
    wgpu::Sampler sampler;
} s_blitPipeline;

constexpr const char* kBlitShader = R"(
struct Uniforms { rect: vec4f, opaque: f32, border: f32 }
@group(0) @binding(0) var<uniform> u: Uniforms;
@group(0) @binding(1) var source: texture_2d<f32>;
@group(0) @binding(2) var linear: sampler;

struct Vertex { @builtin(position) position: vec4f, @location(0) uv: vec2f }

@vertex fn vs(@builtin(vertex_index) index: u32) -> Vertex {
    let uv = vec2f(f32((index << 1u) & 2u), f32(index & 2u));
    return Vertex(vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0), uv);
}

@fragment fn fs(in: Vertex) -> @location(0) vec4f {
    let uv = (in.uv - u.rect.xy) / u.rect.zw;
    let color = textureSampleLevel(source, linear, uv, 0.0);
    let inside = all(uv >= vec2f(0.0)) && all(uv <= vec2f(1.0));
    return vec4f(select(vec3f(0.0), color.rgb, inside),
                 select(u.border, max(u.opaque, color.a), inside));
}
)";

void createBlitPipeline(const gfx::DrawContext& context) {
    s_blitPipeline.pipeline =
        host::createOverlayPipeline(context, "Picture blit", kBlitShader, "fs");
    s_blitPipeline.layoutKey = context.layout.key;

    wgpu::SamplerDescriptor samplerDescriptor;
    samplerDescriptor.magFilter = wgpu::FilterMode::Linear;
    samplerDescriptor.minFilter = wgpu::FilterMode::Linear;
    s_blitPipeline.sampler = context.device.CreateSampler(&samplerDescriptor);
}

void drawBlit(const gfx::DrawContext& context, const wgpu::RenderPassEncoder& pass,
              const void* payload, size_t, void*) {
    if (s_blitPipeline.pipeline == nullptr || s_blitPipeline.layoutKey != context.layout.key) {
        createBlitPipeline(context);
    }
    const Blit& blit = s_blits[*static_cast<const uint32_t*>(payload)];

    std::array<wgpu::BindGroupEntry, 3> entries;
    entries[0].binding = 0;
    entries[0].buffer = context.uniformBuffer;
    entries[0].offset = blit.uniforms.offset;
    entries[0].size = sizeof(BlitUniforms);
    entries[1].binding = 1;
    entries[1].textureView = blit.source;
    entries[2].binding = 2;
    entries[2].sampler = s_blitPipeline.sampler;
    wgpu::BindGroupDescriptor descriptor;
    descriptor.layout = s_blitPipeline.pipeline.GetBindGroupLayout(0);
    descriptor.entryCount = entries.size();
    descriptor.entries = entries.data();

    const auto& target = context.layout.colorAttachments[gfx::SceneColorAttachmentIndex];
    pass.SetViewport(0.0f, 0.0f, static_cast<float>(target.width),
                     static_cast<float>(target.height), 0.0f, 1.0f);
    pass.SetScissorRect(0, 0, target.width, target.height);
    pass.SetPipeline(s_blitPipeline.pipeline);
    pass.SetBindGroup(0, context.device.CreateBindGroup(&descriptor));
    pass.Draw(3);
}

void blit(const wgpu::TextureView& source, const Rect& rect, bool opaque, bool border) {
    const BlitUniforms uniforms = {rect, opaque ? 1.0f : 0.0f, border ? 1.0f : 0.0f, {}};
    const uint32_t index = s_nextBlit++ % s_blits.size();
    s_blits[index] = {source, gfx::push_uniform(reinterpret_cast<const uint8_t*>(&uniforms),
                                                sizeof(uniforms))};
    if (s_blits[index].uniforms.size != 0) {
        gfx::push_custom_draw(s_blitType, &index, sizeof(index));
    }
}

void drawUiImage(const gfx::EncoderTaskContext&, const wgpu::CommandEncoder& encoder,
                 const void* payload, size_t, void*) {
    UiImage& image = *s_uiImages[*static_cast<const uint32_t*>(payload)];

    wgpu::RenderPassColorAttachment attachment;
    attachment.view = image.texture.CreateView();
    attachment.loadOp = wgpu::LoadOp::Clear;
    attachment.storeOp = wgpu::StoreOp::Store;
    attachment.clearValue = {0.0, 0.0, 0.0, 0.0};
    wgpu::RenderPassDescriptor descriptor;
    descriptor.label = "User interface for a screenshot";
    descriptor.colorAttachmentCount = 1;
    descriptor.colorAttachments = &attachment;
    const wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&descriptor);
    ImGui_ImplWGPU_RenderDrawData(&image.data, pass.Get());
    pass.End();
}

// Aurora draws the user interface directly into the window, where nothing can read it back. For
// TNS_SCREENSHOT_PATH this puts it into the frame buffer as well.
bool blitUi() {
    // Without a device for WebGPU Aurora draws with SDL's renderer. The name goes on with the WebGPU
    // library, e.g. "_dawn".
    const char* backend = ImGui::GetIO().BackendRendererName;
    constexpr const char* kWebGpuBackend = "imgui_impl_webgpu";
    if (ImGui::GetIO().BackendRendererUserData == nullptr || backend == nullptr ||
        std::strncmp(backend, kWebGpuBackend, std::strlen(kWebGpuBackend)) != 0) {
        return false;
    }
    ImGui::Render(); // Aurora does it again at the end of the frame, which changes nothing
    const ImDrawData* data = ImGui::GetDrawData();
    if (data == nullptr || data->CmdListsCount == 0) {
        return false;
    }
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    if (!(data->DisplaySize.x > 0.0f && data->DisplaySize.y > 0.0f && scale.x > 0.0f &&
          scale.y > 0.0f)) {
        return false;
    }

    auto image = std::make_unique<UiImage>();
    image->data = *data;
    image->data.FramebufferScale = scale;
    for (ImDrawList*& list : image->data.CmdLists) {
        image->lists.emplace_back(list->CloneOutput());
        list = image->lists.back().get();
    }

    wgpu::TextureDescriptor descriptor;
    descriptor.label = "User interface for a screenshot";
    descriptor.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    descriptor.size = {static_cast<uint32_t>(data->DisplaySize.x * scale.x),
                       static_cast<uint32_t>(data->DisplaySize.y * scale.y), 1};
    descriptor.format = gfx::color_format();
    if (descriptor.size.width == 0 || descriptor.size.height == 0) {
        return false;
    }
    image->texture = gfx::device().CreateTexture(&descriptor);
    const wgpu::TextureView view = image->texture.CreateView();

    const uint32_t index = s_nextUiImage++ % s_uiImages.size();
    s_uiImages[index] = std::move(image);
    if (!gfx::push_encoder_task(s_uiImageTask, &index, sizeof(index))) {
        return false;
    }
    blit(view, kFullRect, false, false);
    return true;
}

// Where the picture belongs in the window. Nothing if it fills the window.
std::optional<Rect> getPictureRect() {
    double wanted = 0.0;
    switch (config::get().aspect) {
    case config::AspectMode::Vanilla:
        wanted = 16.0 / 9.0;
        break;
    case config::AspectMode::Ultrawide:
        wanted = 21.0 / 9.0;
        break;
    case config::AspectMode::Standard:
        wanted = 4.0 / 3.0;
        break;
    case config::AspectMode::Auto:
        return std::nullopt;
    }
    if (s_window.width == 0 || s_window.height == 0) {
        return std::nullopt;
    }
    // How much of the window's width the picture needs if it has the window's height
    const double share = wanted * s_window.height / s_window.width;
    if (std::abs(share - 1.0) < 0.005) {
        return std::nullopt; // no more than the rounding of the window's size
    }
    if (share < 1.0) {
        const float width = static_cast<float>(share);
        return Rect{(1.0f - width) / 2.0f, 0.0f, width, 1.0f};
    }
    const float height = static_cast<float>(1.0 / share);
    return Rect{0.0f, (1.0f - height) / 2.0f, 1.0f, height};
}

// Of the picture in the frame buffer, without the black around it
Size getShownPictureSize() {
    const PictureSize size = getPictureSize();
    const Rect rect = getPictureRect().value_or(kFullRect);
    return {static_cast<uint32_t>(std::lround(size.width * rect.width)),
            static_cast<uint32_t>(std::lround(size.height * rect.height))};
}

void updateRecordingEnd() {
    if (!s_recordingEnd) {
        return;
    }
    const bool isLate = std::chrono::steady_clock::now() - s_recordingEnd->time >= kMaxDrainTime &&
                        s_frame - s_recordingEnd->frame >= kMaxDrainFrames;
    if (video_capture::isDrained() || isLate) {
        video_capture::stopRecording();
        s_recordingEnd.reset();
    }
}

std::string startRecording(const video_capture::Request& request) {
    const Size size = getShownPictureSize();
    const std::string error = video_capture::startRecording(request, size.width, size.height);
    if (error.empty()) {
        s_recordingEnd.reset(); // of one that has failed meanwhile
    }
    return error;
}

} // namespace

// ---------------------------------------------------------------------------
// Frames
// ---------------------------------------------------------------------------

void start(uint32_t windowWidth, uint32_t windowHeight) {
    s_window = {windowWidth, windowHeight};

    gfx::DrawTypeDescriptor blitDescriptor;
    blitDescriptor.label = "Picture blit";
    blitDescriptor.draw = &drawBlit;
    s_blitType = gfx::register_draw_type(blitDescriptor);
    gfx::EncoderTaskDescriptor uiDescriptor;
    uiDescriptor.label = "User interface for a screenshot";
    uiDescriptor.callback = &drawUiImage;
    s_uiImageTask = gfx::register_encoder_task_type(uiDescriptor);
    ambient_occlusion::start();
    fxaa::start();
    smaa::start();
    picture_finish::start();
    video_capture::start();
#ifdef _WIN32
    timer_win32::keepResolution();
#endif

    applySettings();
}

bool pumpEvents() {
    for (const AuroraEvent* event = aurora_update(); event != nullptr && event->type != AURORA_NONE;
         event++) {
        if (event->type == AURORA_EXIT) {
            s_isWindowClosed = true;
        } else {
            s_events.push_back(*event);
        }
    }
    return !s_isWindowClosed;
}

bool pollEvents() {
    pumpEvents();
    for (const AuroraEvent& event : std::exchange(s_events, {})) {
        if (event.type == AURORA_WINDOW_RESIZED || event.type == AURORA_DISPLAY_SCALE_CHANGED) {
            s_window = {event.windowSize.native_fb_width, event.windowSize.native_fb_height};
            updateResolutionScale();
        } else if (event.type == AURORA_SDL_EVENT) {
            input_aurora::noteEvent(event.sdl);
        }
    }
    applySettings();
    button_prompts::update();
    return !s_isWindowClosed && !ui::wantsQuit();
}

static uint8_t getLightOptions() { return config::getPerPixelLighting() ? AURORA_LIGHT_PER_PIXEL : 0; }

void requestShaders() {
    const uint8_t options = getLightOptions();
    AuroraPrecompileLightOptions(options, options);
}

bool beginFrame() {
    requestShaders(); // before the frame, which is where Aurora looks at it
    if (!aurora_begin_frame()) {
        return false;
    }
    updateDrawsBlocking();
    ui::draw();
    return true;
}

void endFrame() {
    aurora_end_frame();
    s_frame++;
    screenshot::update();
    updateRecordingEnd();
}

void noteRetrace() {
    s_retraceCount++;
    recording::awaitEncoder();
}

uint32_t getRetraceCount() { return s_retraceCount; }

void setVsyncAllowed(bool allowed) { s_vsyncAllowed = allowed; }

void requestFullscreen(bool fullscreen) { s_requestedFullscreen = fullscreen; }

bool isFullscreen() { return VIGetWindowFullscreen(); }

PictureSize getPictureSize() {
    Size size = s_window;
    const int multiple = getPictureMultiple();
    // As updateResolutionScale
    if (multiple > 1 && s_window.width != 0 && s_window.height != 0 && s_renderMode.width != 0 &&
        s_renderMode.height != 0) {
        size = getFrameBufferSize(
            s_window, s_renderMode,
            getFrameBufferScale(s_window, s_renderMode, multiple, getMaxFrameBufferSize()));
    }
    return {s_window.width, s_window.height, size.width, size.height};
}

void setDefaultTexturePackDir(const std::string& path) { s_defaultTexturePackDir = path; }

std::string getTexturePackDir() {
    const std::string& path = config::get().texturePackDir;
    return path.empty() ? s_defaultTexturePackDir : path;
}

size_t getTexturePackSize() { return s_texturePacks.registrations.size(); }

void requestTexturePackReload() { s_reloadTexturePacks = true; }

void toggleRecording() {
    const recording::State state = recording::getStatus().state;
    if (state == recording::State::Recording) {
        endRecording();
        return;
    }
    if (!recording::isSupported() || state == recording::State::Saving) {
        return;
    }
    video_capture::Request request;
    request.path = screenshot::makePath("recordings", "mp4");
    request.height = config::get().recordingHeight;
    request.quality = config::get().recordingQuality;
    const std::string error = request.path.empty() ? std::string("no directory to save to: ") + SDL_GetError()
                                                   : startRecording(request);
    if (!error.empty()) {
        std::fprintf(stderr, "[recording] %s\n", error.c_str());
    }
}

std::string startRecording(const std::string& path, int height, const bool* highQuality, bool sound) {
    video_capture::Request request;
    request.path = path;
    request.height = height != 0 ? height : config::get().recordingHeight;
    request.quality = highQuality == nullptr ? config::get().recordingQuality
                      : *highQuality         ? config::RecordingQuality::High
                                             : config::RecordingQuality::Normal;
    request.sound = sound;
    request.timeSource = sound ? recording::TimeSource::Clock : recording::TimeSource::Frames;
    return startRecording(request);
}

void holdRecording() { video_capture::holdRecording(); }

bool finishRecording() {
    if (!video_capture::isDrained()) {
        return false;
    }
    video_capture::stopRecording();
    recording::awaitEnd();
    return true;
}

void endRecording() {
    if (!s_recordingEnd) {
        video_capture::holdRecording();
        s_recordingEnd = RecordingEnd{std::chrono::steady_clock::now(), s_frame};
    }
}

void stopRecording() { video_capture::stopRecording(); }

std::string getRecordingDir() {
    const std::string& directory = screenshot::getUserDirectory();
    return directory.empty() ? "" : directory + "recordings";
}

void shutdown() {
    ui::shutdown();
    update::shutdown();
    audio::shutdown(); // before SDL_Quit takes the device away
    button_prompts::shutdown();
    aurora::texture::unregister_replacements(s_texturePacks);
    s_texturePacks = {};

    gfx::synchronize();
    video_capture::shutdown(); // also completes a video
    gfx::unregister_draw_type(s_blitType);
    gfx::unregister_encoder_task_type(s_uiImageTask);
    ambient_occlusion::shutdown();
    fxaa::shutdown();
    smaa::shutdown();
    picture_finish::shutdown();
    s_blits = {};
    s_uiImages = {};
    s_blitPipeline = {};

    aurora_shutdown();
}

void shutdownAndExit(int code) {
    shutdown();
    std::fflush(stdout);
    std::fflush(stderr);
    // Without static destructors: other threads of the game still run
    std::_Exit(code);
}

void configureVideo(const void* renderMode) {
    const auto* mode = static_cast<const GXRenderModeObj*>(renderMode);
    VIConfigure(mode);
    s_renderMode = {mode->fbWidth, mode->efbHeight};
    updateResolutionScale();
}

// ---------------------------------------------------------------------------
// Graphics FIFO
// ---------------------------------------------------------------------------

void initGraphics() { GXInit(nullptr, 0); }

void drawDone() { GXDrawDone(); }

void setDrawsBlocking(bool blocking) {
    if (blocking) {
        s_blockingDepth++;
    } else if (s_blockingDepth > 0) {
        s_blockingDepth--;
    }
    updateDrawsBlocking();
}

void write8(uint8_t value) { GXCmd1u8(value); }
void write16(uint16_t value) { GXCmd1u16(value); }
void write32(uint32_t value) { GXCmd1u32(value); }

// Like GXBegin, but without the bookkeeping for GXEnd, which the game rarely
// calls. The draw is published with the next display list, copy or GXDrawDone.
void beginDraw(uint8_t opcode, uint16_t vertexCount) {
    GXFlush();
    GXCmd1u8(opcode);
    GXCmd1u16(vertexCount);
}

void copyDisplay(void* xfb, bool clear) {
    const std::optional<Rect> rect = getPictureRect();
    const bool withUi = screenshot::willCapture(s_frame) && ui::isVisible();
    const bool withVideo = video_capture::wantsPicture();

    // Everything from here on is drawn over a copy of the game's own picture
    gfx::ResolvedTargets picture;
    if (rect || withUi || withVideo) {
        GXFlush();
        if (!gfx::resolve_pass({}, picture)) {
            picture = {};
        }
    }
    if (withVideo && picture.color != nullptr) {
        const Size size = getShownPictureSize();
        video_capture::capture(picture.color, size.width, size.height, false);
    }
    if (rect && picture.color != nullptr) {
        blit(picture.color, *rect, true, true);
    }
    screenshot::captureRequested(s_frame);
#ifdef TNS_HAS_TEST_RPC
    test_rpc::beforeDisplayCopy();
#endif
    const bool hasUiImage = withUi && blitUi();
    screenshot::capture(s_frame);

    GXCopyDisp(xfb, clear ? GX_TRUE : GX_FALSE);
    if (hasUiImage) {
        // drawUiImage uses ImGui's renderer without Aurora's lock, so it has to be done before this thread
        // starts the next frame of ImGui.
        gfx::synchronize();
    }

    if (!clear && picture.color != nullptr) {
        blit(picture.color, kFullRect, true, true); // the game goes on drawing on it
    }
}

uint32_t getNumXfbLines(uint16_t efbHeight, float scaleY) {
    return GXGetNumXfbLines(efbHeight, scaleY);
}

void drawSphere(uint8_t stacks, uint8_t sectors) { GXDrawSphere(stacks, sectors); }

void setArray(uint32_t attr, const void* data, uint32_t size, uint8_t stride, bool littleEndian) {
    GXSetArray(static_cast<GXAttr>(attr), data, size, stride, littleEndian);
}

// ---------------------------------------------------------------------------
// Effects
// ---------------------------------------------------------------------------

namespace {

host::NormalizedView normalizeView(const View& view) {
    const float width = static_cast<float>(s_renderMode.width);
    const float height = static_cast<float>(s_renderMode.height);
    return {view.projection[0], view.projection[1], view.projection[2], view.projection[3],
            view.x / width,     view.y / height,    view.width / width, view.height / height};
}

} // namespace

void drawAmbientOcclusion(const View& view) {
    // A resolve would close an offscreen pass
    if (config::getAmbientOcclusion() == config::AmbientOcclusion::Off || gfx::is_offscreen()) {
        return;
    }
    const auto normalized = normalizeView(view);
    if (normalized.isEmpty()) {
        return;
    }
    GXFlush();
    gfx::ResolvedTargets scene;
    if (gfx::resolve_pass({.color = false, .depth = true}, scene) && scene.depth != nullptr) {
        ambient_occlusion::draw(normalized, scene);
    }
}

void antiAlias(const View& view) {
    switch (config::getAntiAliasing()) {
    case config::AntiAliasing::Off:
        break;
    case config::AntiAliasing::Fxaa:
        fxaa::draw(normalizeView(view));
        break;
    case config::AntiAliasing::Smaa:
        smaa::draw(normalizeView(view));
        break;
    }
}

void finishPicture(const View& view) { picture_finish::draw(normalizeView(view)); }

void finishView(int player) {
    static gfx::ResolvedTargets s_first; // of the same frame
    const config::Coop split = config::getSplit();
    const auto getRect = [split](int index) {
        const coop::Area area = coop::getArea(split, index);
        return Rect{area.x, area.y, area.width, area.height};
    };
    GXFlush();
    gfx::ResolvedTargets picture;
    if (!gfx::resolve_pass({}, picture)) {
        picture = {};
    }
    if (player == 0) {
        s_first = picture;
        return;
    }
    if (s_first.color != nullptr && picture.color != nullptr) {
        blit(s_first.color, getRect(0), true, true);
        blit(picture.color, getRect(1), true, false);
    }
    s_first = {};
}

void setSmoothLighting(bool smooth) {
    static uint8_t s_lightOptions = 0; // Aurora's default
    const uint8_t options = smooth ? getLightOptions() : 0;
    if (options != s_lightOptions) {
        AuroraSetLightOptions(options);
        s_lightOptions = options;
    }
}

// ---------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------

namespace {

// Aurora takes 8 samples for GX_ANISO_2 and 16 for GX_ANISO_4, and has no use for them without mipmaps.
GXAnisotropy getAnisotropy(const Texture& texture) {
    const auto own = static_cast<GXAnisotropy>(texture.anisotropy);
    switch (config::get().anisotropicFiltering) {
    case config::AnisotropicFiltering::Off:
        break;
    case config::AnisotropicFiltering::X8:
        return std::max(own, GX_ANISO_2);
    case config::AnisotropicFiltering::X16:
        return GX_ANISO_4;
    }
    return own;
}

} // namespace

void loadTexture(const uint32_t (&key)[kTextureKeySize], uint64_t version, const Texture& texture,
                 uint32_t map) {
    if (std::exchange(s_samplersChanged, false)) {
        for (TextureSlot& slot : s_textures) {
            std::memset(slot.key, 0, sizeof(slot.key));
        }
    }
    TextureSlot& slot = s_textures[hashBytes(key, sizeof(key)) % std::size(s_textures)];

    // No key is all zeros, as an unused slot is: it contains the address
    if (slot.version != version || std::memcmp(slot.key, key, sizeof(key)) != 0) {
        const auto wrapS = static_cast<GXTexWrapMode>(texture.wrapS);
        const auto wrapT = static_cast<GXTexWrapMode>(texture.wrapT);
        const GXBool mipmap = texture.mipmap ? GX_TRUE : GX_FALSE;

        if (texture.format >= GX_TF_C4 && texture.format <= GX_TF_C14X2) {
            GXInitTexObjCI(&slot.obj, texture.image, texture.width, texture.height,
                           static_cast<GXCITexFmt>(texture.format), wrapS, wrapT, mipmap,
                           texture.tlut);
        } else {
            GXInitTexObj(&slot.obj, texture.image, texture.width, texture.height,
                         static_cast<GXTexFmt>(texture.format), wrapS, wrapT, mipmap);
        }
        GXInitTexObjLOD(&slot.obj, static_cast<GXTexFilter>(texture.minFilter),
                        static_cast<GXTexFilter>(texture.magFilter), texture.minLod, texture.maxLod,
                        texture.lodBias, texture.biasClamp, texture.edgeLod,
                        getAnisotropy(texture));

        std::memcpy(slot.key, key, sizeof(key));
        slot.version = version;
    }
    GXLoadTexObj(&slot.obj, static_cast<GXTexMapID>(map));
}

// GXLoadTlut reads the palette from memory each time, so a changed palette needs
// no invalidation.
void loadTlut(const void* data, uint32_t format, uint16_t entries, uint32_t index) {
    const uint64_t contentHash = hashBytes(data, entries * sizeof(uint16_t));
    TlutSlot& slot = s_tluts[(contentHash ^ hashBytes(&data, sizeof(data))) % std::size(s_tluts)];

    if (slot.data != data || slot.contentHash != contentHash || slot.format != format ||
        slot.entries != entries) {
        GXInitTlutObj(&slot.obj, data, static_cast<GXTlutFmt>(format), entries);
        slot.data = data;
        slot.contentHash = contentHash;
        slot.format = format;
        slot.entries = entries;
    }
    GXLoadTlut(&slot.obj, index);
}

// ---------------------------------------------------------------------------
// Wii Remotes
// ---------------------------------------------------------------------------

void initPads() {
    KPADInit();
    input_aurora::init();
}

bool isPadConnected(int32_t chan) {
    // The game calls Aurora's KPADInit itself, before it first reads a controller
    input_aurora::init();
    return WPADProbe(chan, nullptr) == WPAD_ERR_NONE;
}

int32_t readPad(int32_t chan, void* samples, size_t stride, int32_t count) {
    KPADStatus read[16];
    const int32_t wanted = std::min<int32_t>(count, std::size(read));
    const int32_t got = KPADRead(chan, read, wanted);

    for (int32_t i = 0; i < got; i++) {
        uint8_t* sample = static_cast<uint8_t*>(samples) + i * stride;
        std::memset(sample, 0, stride);
        std::memcpy(sample, &read[i], sizeof(read[i]));
    }
    return got;
}

} // namespace aurora_host
} // namespace tns
