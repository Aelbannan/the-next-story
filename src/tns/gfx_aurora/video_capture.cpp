// See video_capture.hpp. This file only sees Aurora's headers.

#include "video_capture.hpp"

#include "aurora_host.hpp"
#include "overlay_pipeline.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace tns {
namespace video_capture {
namespace {

namespace gfx = aurora::gfx;

struct Uniforms {
    float rect[4]; // of the picture in the frame, from 0 to 1; black around it
    uint32_t size[2];
    uint32_t taps[2]; // for each pixel of the frame, to average the larger picture
    uint32_t black;
    uint32_t padding[3];
};

// Four bytes at a time: Y for the whole frame, then Cb and Cr for each 2x2 pixels.
constexpr const char* kShader = R"(
struct Uniforms { rect: vec4f, size: vec2u, taps: vec2u, black: u32 }
@group(0) @binding(0) var<uniform> u: Uniforms;
@group(0) @binding(1) var source: texture_2d<f32>;
@group(0) @binding(2) var linear: sampler;
@group(0) @binding(3) var<storage, read_write> frame: array<u32>;

fn getColor(pixel: vec2u) -> vec3f {
    if (u.black != 0u) {
        return vec3f(0.0);
    }
    var sum = vec3f(0.0);
    for (var y = 0u; y < u.taps.y; y++) {
        for (var x = 0u; x < u.taps.x; x++) {
            let place = (vec2f(pixel) + (vec2f(vec2u(x, y)) + 0.5) / vec2f(u.taps)) / vec2f(u.size);
            let uv = (place - u.rect.xy) / u.rect.zw;
            if (all(uv >= vec2f(0.0)) && all(uv <= vec2f(1.0))) {
                sum += textureSampleLevel(source, linear, uv, 0.0).rgb;
            }
        }
    }
    return sum / f32(u.taps.x * u.taps.y);
}

const kLuma = vec3f(0.2126, 0.7152, 0.0722); // BT.709

fn toByte(value: f32) -> u32 { return u32(clamp(value + 0.5, 0.0, 255.0)); }

@compute @workgroup_size(8, 8) fn main(@builtin(global_invocation_id) id: vec3u) {
    let corner = id.xy * vec2u(4u, 2u);
    if (any(corner >= u.size)) {
        return;
    }
    let stride = u.size.x / 4u;
    var colors = array<vec3f, 2>(vec3f(0.0), vec3f(0.0));
    for (var y = 0u; y < 2u; y++) {
        var bytes = 0u;
        for (var x = 0u; x < 4u; x++) {
            let color = getColor(corner + vec2u(x, y));
            colors[x / 2u] += color / 4.0;
            bytes |= toByte(16.0 + 219.0 * dot(color, kLuma)) << (8u * x);
        }
        frame[(corner.y + y) * stride + id.x] = bytes;
    }
    var bytes = 0u;
    for (var i = 0u; i < 2u; i++) {
        let luma = dot(colors[i], kLuma);
        let cb = toByte(128.0 + 224.0 * (colors[i].b - luma) / 1.8556);
        let cr = toByte(128.0 + 224.0 * (colors[i].r - luma) / 1.5748);
        bytes |= (cb | (cr << 8u)) << (16u * i);
    }
    frame[(u.size.y + id.y) * stride + id.x] = bytes;
}
)";

// Belongs to whoever `busy` was set for, on its way from the window's thread to the render thread and
// the encoder's, which sets it back.
struct Slot {
    std::atomic<bool> busy{false};
    uint32_t session = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    int64_t time = 0;
    wgpu::TextureView picture;
    gfx::Range uniforms;
    // Only for the render thread
    wgpu::Buffer buffer;
    uint64_t bufferSize = 0;
    std::vector<uint8_t> bytes;
};

// How long the GPU and the encoder may take for the last pictures when the game ends
constexpr std::chrono::seconds kMaxDrainTime{2};

// The GPU has up to three, and the encoder may need a moment
std::array<Slot, 6> s_slots;

uint32_t s_width = 0; // of the recording
uint32_t s_height = 0;

gfx::EncoderTaskId s_task = gfx::InvalidEncoderTask;

// Only for the render thread, until shutdown
struct Converter {
    wgpu::ComputePipeline pipeline;
    wgpu::Sampler sampler;
    wgpu::Buffer frame;
    uint64_t frameSize = 0;
} s_converter;

// The shader is compiled in the background when the first recording starts, which then waits for it:
// otherwise the game would stand still, with a gap in the video. With TimeSource::Frames that would do no
// harm, but the first pictures would be missing, so convert() compiles it.
enum class PipelineState { None, Compiling, Ready };
std::atomic<PipelineState> s_pipelineState{PipelineState::None};

std::atomic<bool> s_waitsForPipeline{false}; // the recording does
gfx::EncoderTaskId s_compileTask = gfx::InvalidEncoderTask;

wgpu::ComputePipelineDescriptor describePipeline(const wgpu::Device& device) {
    wgpu::ComputePipelineDescriptor descriptor;
    descriptor.label = "Video frame";
    descriptor.compute.module = host::createShader(device, kShader);
    descriptor.compute.entryPoint = "main";
    return descriptor;
}

// On the render thread, as nobody else may use the device meanwhile. Aurora calls the callback there, too.
void compile(const gfx::EncoderTaskContext& context, const wgpu::CommandEncoder&, const void*, size_t, void*) {
    const wgpu::ComputePipelineDescriptor descriptor = describePipeline(context.device);
    context.device.CreateComputePipelineAsync(
        &descriptor, wgpu::CallbackMode::AllowProcessEvents,
        [](wgpu::CreatePipelineAsyncStatus status, wgpu::ComputePipeline pipeline, wgpu::StringView message) {
            const bool done = status == wgpu::CreatePipelineAsyncStatus::Success;
            if (s_pipelineState.load(std::memory_order_acquire) != PipelineState::Compiling) {
                return; // after shutdown, or convert() was faster
            }
            if (done) {
                s_converter.pipeline = std::move(pipeline);
                s_pipelineState.store(PipelineState::Ready, std::memory_order_release);
            } else {
                s_pipelineState.store(PipelineState::None, std::memory_order_release);
                if (!s_waitsForPipeline) {
                    return; // the recording that needed it has ended
                }
                recording::fail("the shader does not work: " +
                                std::string(static_cast<std::string_view>(message)));
            }
        });
}

void release(uint32_t index) { s_slots[index].busy.store(false, std::memory_order_release); }

uint64_t getFrameSize(const Slot& slot) { return uint64_t{slot.width} * slot.height * 3 / 2; }

wgpu::Buffer createBuffer(const wgpu::Device& device, const char* label, wgpu::BufferUsage usage, uint64_t size) {
    wgpu::BufferDescriptor descriptor;
    descriptor.label = label;
    descriptor.usage = usage;
    descriptor.size = size;
    return device.CreateBuffer(&descriptor);
}

void convert(const gfx::EncoderTaskContext& context, const wgpu::CommandEncoder& encoder, const void* payload, size_t,
             void*) {
    Slot& slot = s_slots[*static_cast<const uint32_t*>(payload)];
    const uint64_t size = getFrameSize(slot);

    if (s_converter.pipeline == nullptr) {
        const wgpu::ComputePipelineDescriptor descriptor = describePipeline(context.device);
        s_converter.pipeline = context.device.CreateComputePipeline(&descriptor);
        s_pipelineState.store(PipelineState::Ready, std::memory_order_release);
    }
    if (s_converter.sampler == nullptr) {
        wgpu::SamplerDescriptor sampler;
        sampler.magFilter = wgpu::FilterMode::Linear;
        sampler.minFilter = wgpu::FilterMode::Linear;
        s_converter.sampler = context.device.CreateSampler(&sampler);
    }
    if (s_converter.frameSize != size) {
        s_converter.frame = createBuffer(context.device, "Video frame",
                                         wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc, size);
        s_converter.frameSize = size;
    }
    if (slot.bufferSize != size) {
        slot.buffer = createBuffer(context.device, "Video frame for the encoder",
                                   wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst, size);
        slot.bufferSize = size;
    }

    std::array<wgpu::BindGroupEntry, 4> entries;
    entries[0].binding = 0;
    entries[0].buffer = context.uniformBuffer;
    entries[0].offset = slot.uniforms.offset;
    entries[0].size = sizeof(Uniforms);
    entries[1].binding = 1;
    entries[1].textureView = slot.picture;
    entries[2].binding = 2;
    entries[2].sampler = s_converter.sampler;
    entries[3].binding = 3;
    entries[3].buffer = s_converter.frame;
    wgpu::BindGroupDescriptor descriptor;
    descriptor.layout = s_converter.pipeline.GetBindGroupLayout(0);
    descriptor.entryCount = entries.size();
    descriptor.entries = entries.data();

    const wgpu::ComputePassEncoder pass = encoder.BeginComputePass();
    pass.SetPipeline(s_converter.pipeline);
    pass.SetBindGroup(0, context.device.CreateBindGroup(&descriptor));
    pass.DispatchWorkgroups((slot.width / 4 + 7) / 8, (slot.height / 2 + 7) / 8);
    pass.End();
    encoder.CopyBufferToBuffer(s_converter.frame, 0, slot.buffer, 0, size);
    slot.picture = nullptr;
}

// Aurora calls this on the render thread as well, after one of the next frames.
void receive(uint32_t index, wgpu::MapAsyncStatus status) {
    Slot& slot = s_slots[index];
    const uint64_t size = getFrameSize(slot);
    // Without a buffer after shutdown
    const void* mapped = status == wgpu::MapAsyncStatus::Success && slot.buffer != nullptr ? slot.buffer.GetConstMappedRange(0, size) : nullptr;
    if (mapped == nullptr) {
        recording::noteDropped(slot.session);
        release(index);
        return;
    }
    // Aurora's device is not for several threads, so the encoder's cannot use the buffer itself
    const auto* bytes = static_cast<const uint8_t*>(mapped);
    slot.bytes.assign(bytes, bytes + size);
    slot.buffer.Unmap();

    recording::VideoFrame frame;
    frame.y = slot.bytes.data();
    frame.cbcr = frame.y + size_t{slot.width} * slot.height;
    frame.stride = slot.width;
    frame.time = slot.time;
    recording::addVideo(slot.session, frame, &release, index);
}

void fetch(const gfx::EncoderTaskCompletionContext&, const void* payload, size_t, void*) {
    const uint32_t index = *static_cast<const uint32_t*>(payload);
    s_slots[index].buffer.MapAsync(wgpu::MapMode::Read, 0, getFrameSize(s_slots[index]),
                                   wgpu::CallbackMode::AllowProcessEvents,
                                   [index](wgpu::MapAsyncStatus status, wgpu::StringView) { receive(index, status); });
}

// There are no more frames in which Aurora would do this.
void awaitPictures() {
    const wgpu::Device device = gfx::device();
    if (isDrained() || device == nullptr) {
        return;
    }
    const wgpu::Instance instance = device.GetAdapter().GetInstance();
    const auto end = std::chrono::steady_clock::now() + kMaxDrainTime;
    while (!isDrained() && std::chrono::steady_clock::now() < end) {
        gfx::synchronize(); // the render thread does nothing afterwards, so its device can be used here
        instance.ProcessEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

uint32_t roundTo(double value, uint32_t multiple) {
    return std::max<uint32_t>(static_cast<uint32_t>(std::lround(value / multiple)), 1) * multiple;
}

} // namespace

void start() {
    gfx::EncoderTaskDescriptor descriptor;
    descriptor.label = "Video frame";
    descriptor.callback = &convert;
    descriptor.afterSubmit = &fetch;
    s_task = gfx::register_encoder_task_type(descriptor);
    gfx::EncoderTaskDescriptor compileDescriptor;
    compileDescriptor.label = "Video frame shader";
    compileDescriptor.callback = &compile;
    s_compileTask = gfx::register_encoder_task_type(compileDescriptor);
}

void shutdown() {
    // The last pictures still belong to the video, and need their buffers
    holdRecording();
    awaitPictures();
    recording::shutdown(aurora_host::getRetraceCount());
    gfx::unregister_encoder_task_type(s_task);
    gfx::unregister_encoder_task_type(s_compileTask);
    s_converter = {};
    s_pipelineState = PipelineState::None;
    for (Slot& slot : s_slots) {
        if (slot.busy.load(std::memory_order_acquire)) {
            continue; // the GPU never gave it back. Its callback comes when the device ends
        }
        slot.picture = nullptr;
        slot.buffer = nullptr;
        slot.bufferSize = 0;
    }
}

std::string startRecording(const Request& request, uint32_t width, uint32_t height) {
    const recording::EncoderLimits limits = recording::getEncoderLimits();
    if (limits.maxWidth == 0) {
        return "there is no encoder for this system";
    }
    if (width == 0 || height == 0) {
        return "the window shows no picture";
    }
    const double scale = std::min({1.0, static_cast<double>(request.height) / height,
                                   static_cast<double>(limits.maxWidth) / width,
                                   static_cast<double>(limits.maxHeight) / height});
    // The shader needs multiples of 4 and 2
    const uint32_t widthMultiple = std::lcm(4u, limits.widthMultiple);
    const uint32_t heightMultiple = std::lcm(2u, limits.heightMultiple);
    recording::Options options;
    options.path = request.path;
    options.timeSource = request.timeSource;
    recording::VideoSettings& settings = options.settings;
    settings.width = std::min(roundTo(width * scale, widthMultiple), limits.maxWidth / widthMultiple * widthMultiple);
    settings.height =
        std::min(roundTo(height * scale, heightMultiple), limits.maxHeight / heightMultiple * heightMultiple);
    const double bitsPerPixel = request.quality == config::RecordingQuality::High ? 0.2 : 0.1;
    settings.videoBitRate =
        static_cast<uint32_t>(bitsPerPixel * settings.width * settings.height * settings.maxFps);
    settings.audioBitRate = request.sound ? 192000 : 0;
    settings.realTime = request.timeSource == recording::TimeSource::Clock;
    if (!recording::start(options)) {
        return "another recording has not ended yet";
    }
    s_width = settings.width;
    s_height = settings.height;
    s_waitsForPipeline = settings.realTime;
    return "";
}

void stopRecording() { recording::stop(aurora_host::getRetraceCount()); }

void holdRecording() { recording::hold(aurora_host::getRetraceCount()); }

bool isDrained() {
    return std::none_of(s_slots.begin(), s_slots.end(),
                        [](const Slot& slot) { return slot.busy.load(std::memory_order_acquire); });
}

bool wantsPicture() {
    if (!recording::wantsVideo()) {
        return false;
    }
    PipelineState expected = PipelineState::None;
    if (s_waitsForPipeline && s_pipelineState.compare_exchange_strong(expected, PipelineState::Compiling) &&
        !gfx::push_encoder_task(s_compileTask, nullptr, 0)) {
        s_pipelineState.store(PipelineState::None, std::memory_order_release); // with the next picture
    }
    return !s_waitsForPipeline || s_pipelineState.load(std::memory_order_acquire) == PipelineState::Ready;
}

void capture(const wgpu::TextureView& picture, uint32_t width, uint32_t height, bool black) {
    if (picture == nullptr || width == 0 || height == 0) {
        return;
    }
    const std::optional<int64_t> time = recording::placeVideo(aurora_host::getRetraceCount());
    if (!time) {
        return;
    }
    const auto free = std::find_if(s_slots.begin(), s_slots.end(),
                                   [](const Slot& slot) { return !slot.busy.load(std::memory_order_acquire); });
    if (free == s_slots.end()) {
        recording::noteDropped(recording::getSession());
        return;
    }

    // As large as it fits, in the shape that it has in the window
    const double scale = std::min(static_cast<double>(s_width) / width, static_cast<double>(s_height) / height);
    double shareX = std::min(1.0, width * scale / s_width);
    double shareY = std::min(1.0, height * scale / s_height);
    // No thin black lines from the rounding of the size
    shareX = shareX > 0.99 ? 1.0 : shareX;
    shareY = shareY > 0.99 ? 1.0 : shareY;
    const auto getTaps = [](double pixels, double share, uint32_t size) {
        return static_cast<uint32_t>(std::clamp(std::ceil(pixels / (share * size) - 0.01), 1.0, 4.0));
    };
    Uniforms uniforms = {};
    uniforms.rect[0] = static_cast<float>((1.0 - shareX) / 2.0);
    uniforms.rect[1] = static_cast<float>((1.0 - shareY) / 2.0);
    uniforms.rect[2] = static_cast<float>(shareX);
    uniforms.rect[3] = static_cast<float>(shareY);
    uniforms.size[0] = s_width;
    uniforms.size[1] = s_height;
    uniforms.taps[0] = getTaps(width, shareX, s_width);
    uniforms.taps[1] = getTaps(height, shareY, s_height);
    uniforms.black = black ? 1 : 0;

    Slot& slot = *free;
    slot.session = recording::getSession();
    slot.width = s_width;
    slot.height = s_height;
    slot.time = *time;
    slot.picture = picture;
    slot.uniforms = gfx::push_uniform(reinterpret_cast<const uint8_t*>(&uniforms), sizeof(uniforms));
    const auto index = static_cast<uint32_t>(free - s_slots.begin());
    slot.busy.store(true, std::memory_order_release);
    if (slot.uniforms.size == 0 || !gfx::push_encoder_task(s_task, &index, sizeof(index))) {
        slot.picture = nullptr;
        release(index);
        recording::noteDropped(recording::getSession());
    }
}

} // namespace video_capture
} // namespace tns
