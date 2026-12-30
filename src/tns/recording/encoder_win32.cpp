// See encoder.hpp. Through the sink writer of Media Foundation, which uses the video hardware if it can.

#include "encoder.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <codecapi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace tns {
namespace recording {
namespace {

using Microsoft::WRL::ComPtr;

// How long the encoder may take before it accepts more. It never should be this slow.
constexpr std::chrono::seconds kMaxWait{5};

// Pictures that the sink writer may keep, as it takes all it is given. Encoders look some ahead.
constexpr uint64_t kMaxQueued = 60;

constexpr uint32_t kKeyFrameDistance = 120; // two seconds

// Media Foundation counts in 100 ns
constexpr LONGLONG toTicks(int64_t nanoseconds) { return (nanoseconds + 50) / 100; }

bool fail(std::string& error, const char* what, HRESULT result) {
    char code[16];
    std::snprintf(code, sizeof(code), "0x%08lX", static_cast<unsigned long>(result));
    error = std::string(what) + " (" + code + ")";
    return false;
}

std::wstring toWide(const std::string& text) {
    const int size =
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<size_t>(std::max(size, 0)), L'\0');
    if (size > 0) {
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    }
    return result;
}

// The systems of the "N" editions come without Media Foundation, so the program loads it late (CMakeLists.txt).
bool hasMediaFoundation() {
    for (const wchar_t* name : {L"mfplat.dll", L"mfreadwrite.dll"}) {
        const HMODULE library = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (library == nullptr) {
            return false;
        }
        FreeLibrary(library);
    }
    return true;
}

HRESULT setColors(IMFMediaType* type) {
    HRESULT result = type->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
    if (SUCCEEDED(result)) {
        result = type->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
    }
    if (SUCCEEDED(result)) {
        result = type->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
    }
    if (SUCCEEDED(result)) {
        result = type->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
    }
    return result;
}

HRESULT makeVideoType(const VideoSettings& settings, const GUID& format, ComPtr<IMFMediaType>& type) {
    HRESULT result = MFCreateMediaType(&type);
    if (SUCCEEDED(result)) {
        result = type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    }
    if (SUCCEEDED(result)) {
        result = type->SetGUID(MF_MT_SUBTYPE, format);
    }
    if (SUCCEEDED(result)) {
        result = MFSetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, settings.width, settings.height);
    }
    if (SUCCEEDED(result)) {
        // 59.94, as the game's display
        result = MFSetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, settings.maxFps * 1000, 1001);
    }
    if (SUCCEEDED(result)) {
        result = MFSetAttributeRatio(type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    }
    if (SUCCEEDED(result)) {
        result = type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    }
    return SUCCEEDED(result) ? setColors(type.Get()) : result;
}

HRESULT makeAudioType(const GUID& format, uint32_t bytesPerSecond, uint32_t blockSize, ComPtr<IMFMediaType>& type) {
    HRESULT result = MFCreateMediaType(&type);
    if (SUCCEEDED(result)) {
        result = type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    }
    if (SUCCEEDED(result)) {
        result = type->SetGUID(MF_MT_SUBTYPE, format);
    }
    const std::pair<const GUID&, UINT32> values[] = {
        {MF_MT_AUDIO_BITS_PER_SAMPLE, 16},
        {MF_MT_AUDIO_SAMPLES_PER_SECOND, kAudioRate},
        {MF_MT_AUDIO_NUM_CHANNELS, kAudioChannels},
        {MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytesPerSecond},
        {MF_MT_AUDIO_BLOCK_ALIGNMENT, blockSize},
    };
    for (const auto& [key, value] : values) {
        if (SUCCEEDED(result) && value != 0) {
            result = type->SetUINT32(key, value);
        }
    }
    return result;
}

// The encoder has these four rates.
uint32_t getAacBytesPerSecond(uint32_t bitRate) {
    for (const uint32_t bytes : {12000u, 16000u, 20000u}) {
        if (bitRate <= bytes * 8) {
            return bytes;
        }
    }
    return 24000;
}

// Lives on the encoder's thread, with COM and Media Foundation.
class WindowsEncoder : public Encoder {
public:
    ~WindowsEncoder() override {
        release();
        if (mIsMfStarted) {
            MFShutdown();
        }
        if (mIsComStarted) {
            CoUninitialize();
        }
        if (mHasFile && !mIsComplete) {
            DeleteFileW(mPath.c_str()); // nothing can play it
        }
    }

    bool start(const std::string& path, const VideoSettings& settings, std::string& error) override {
        mPath = toWide(path);
        if (mPath.empty()) {
            error = "the path is not UTF-8";
            return false;
        }
        HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        mIsComStarted = SUCCEEDED(result);
        if (FAILED(result) && result != RPC_E_CHANGED_MODE) {
            return fail(error, "COM does not start", result);
        }
        result = MFStartup(MF_VERSION, MFSTARTUP_LITE);
        mIsMfStarted = SUCCEEDED(result);
        if (FAILED(result)) {
            return fail(error, "Media Foundation does not start", result);
        }
        mWidth = settings.width;
        mHeight = settings.height;
        // The hardware can refuse a size, or be busy with other programs
        if (open(settings, true, error)) {
            return true;
        }
        release();
        return open(settings, false, error);
    }

    bool addVideo(const VideoFrame& frame, std::string& error) override {
        // A picture is written with the next one, which says how long it stays
        if (!writePicture(toTicks(frame.time), error) || !awaitQueue(error)) {
            return false;
        }
        const DWORD size = mWidth * mHeight * 3 / 2;
        ComPtr<IMFMediaBuffer> buffer;
        BYTE* bytes = nullptr;
        HRESULT result = MFCreateMemoryBuffer(size, &buffer);
        if (SUCCEEDED(result)) {
            result = buffer->Lock(&bytes, nullptr, nullptr);
        }
        if (FAILED(result)) {
            return fail(error, "no memory for a picture", result);
        }
        copyPlane(bytes, frame.y, frame.stride, mHeight);
        copyPlane(bytes + size_t{mWidth} * mHeight, frame.cbcr, frame.stride, mHeight / 2);
        buffer->Unlock();
        result = makeSample(buffer.Get(), size, toTicks(frame.time), mPicture);
        if (FAILED(result)) {
            return fail(error, "no memory for a picture", result);
        }
        mPictureTime = toTicks(frame.time);
        return true;
    }

    bool addAudio(const int16_t* samples, uint32_t frames, std::string& error) override {
        const DWORD size = frames * kAudioChannels * sizeof(int16_t);
        ComPtr<IMFMediaBuffer> buffer;
        ComPtr<IMFSample> sample;
        BYTE* bytes = nullptr;
        HRESULT result = MFCreateMemoryBuffer(size, &buffer);
        if (SUCCEEDED(result)) {
            result = buffer->Lock(&bytes, nullptr, nullptr);
        }
        if (SUCCEEDED(result)) {
            std::memcpy(bytes, samples, size);
            buffer->Unlock();
            // From the count, so that rounding does not add up
            const LONGLONG time = getAudioTime(mAudioFrames);
            result = makeSample(buffer.Get(), size, time, sample);
            if (SUCCEEDED(result)) {
                result = sample->SetSampleDuration(getAudioTime(mAudioFrames + frames) - time);
            }
        }
        if (SUCCEEDED(result)) {
            result = mWriter->WriteSample(mAudioStream, sample.Get());
        }
        mAudioFrames += frames;
        return SUCCEEDED(result) || fail(error, "cannot write the sound", result);
    }

    bool finish(int64_t endTime, std::string& error) override {
        if (!writePicture(toTicks(endTime), error)) {
            return false;
        }
        if (mHasSound && mAudioFrames == 0) {
            // The file cannot be completed with a stream that is empty
            const int16_t silence[1024 * kAudioChannels] = {};
            if (!addAudio(silence, 1024, error)) {
                return false;
            }
        }
        const HRESULT result = mWriter->Finalize();
        if (FAILED(result)) {
            return fail(error, "cannot complete the file", result);
        }
        mIsComplete = true;
        return true;
    }

private:
    static LONGLONG getAudioTime(int64_t frames) { return frames * 10000000 / kAudioRate; }

    bool open(const VideoSettings& settings, bool withHardware, std::string& error) {
        ComPtr<IMFByteStream> file;
        HRESULT result = MFCreateFile(MF_ACCESSMODE_READWRITE, MF_OPENMODE_DELETE_IF_EXIST, MF_FILEFLAGS_NONE,
                                      mPath.c_str(), &file);
        if (FAILED(result)) {
            return fail(error, "cannot create the file", result);
        }
        mHasFile = true;

        ComPtr<IMFAttributes> attributes;
        result = MFCreateAttributes(&attributes, 3);
        if (SUCCEEDED(result)) {
            result = attributes->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
        }
        if (SUCCEEDED(result)) {
            result = attributes->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, withHardware ? TRUE : FALSE);
        }
        if (SUCCEEDED(result)) {
            // It would block a stream that is ahead of the other one, but both come from this thread
            result = attributes->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
        }
        if (SUCCEEDED(result)) {
            result = MFCreateSinkWriterFromURL(nullptr, file.Get(), attributes.Get(), &mWriter);
        }
        if (FAILED(result)) {
            return fail(error, "cannot write the file", result);
        }

        ComPtr<IMFMediaType> output, input;
        result = makeVideoType(settings, MFVideoFormat_H264, output);
        if (SUCCEEDED(result)) {
            result = output->SetUINT32(MF_MT_AVG_BITRATE, settings.videoBitRate);
        }
        if (SUCCEEDED(result)) {
            result = output->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
        }
        if (SUCCEEDED(result)) {
            result = output->SetUINT32(MF_MT_MAX_KEYFRAME_SPACING, kKeyFrameDistance);
        }
        if (SUCCEEDED(result)) {
            result = mWriter->AddStream(output.Get(), &mVideoStream);
        }
        if (SUCCEEDED(result)) {
            result = makeVideoType(settings, MFVideoFormat_NV12, input);
        }
        if (SUCCEEDED(result)) {
            result = input->SetUINT32(MF_MT_DEFAULT_STRIDE, settings.width);
        }
        if (SUCCEEDED(result)) {
            result = mWriter->SetInputMediaType(mVideoStream, input.Get(), nullptr);
        }
        if (FAILED(result)) {
            return fail(error, "the system cannot encode this video", result);
        }

        mHasSound = settings.audioBitRate != 0;
        if (mHasSound) {
            constexpr uint32_t kBlockSize = kAudioChannels * sizeof(int16_t);
            result = makeAudioType(MFAudioFormat_AAC, getAacBytesPerSecond(settings.audioBitRate), 0, output);
            if (SUCCEEDED(result)) {
                result = mWriter->AddStream(output.Get(), &mAudioStream);
            }
            if (SUCCEEDED(result)) {
                result = makeAudioType(MFAudioFormat_PCM, kAudioRate * kBlockSize, kBlockSize, input);
            }
            if (SUCCEEDED(result)) {
                result = mWriter->SetInputMediaType(mAudioStream, input.Get(), nullptr);
            }
            if (FAILED(result)) {
                return fail(error, "the system cannot encode the sound", result);
            }
        }
        result = mWriter->BeginWriting();
        return SUCCEEDED(result) || fail(error, "the encoder does not start", result);
    }

    void release() {
        // The encoder of the video hardware keeps its threads and memory until it is told. There can be converters
        // before it.
        std::vector<ComPtr<IMFShutdown>> transforms;
        ComPtr<IMFSinkWriterEx> writer;
        if (mWriter != nullptr && SUCCEEDED(mWriter.As(&writer))) {
            for (DWORD index = 0;; index++) {
                GUID category;
                ComPtr<IMFTransform> transform;
                if (FAILED(writer->GetTransformForStream(mVideoStream, index, &category, &transform))) {
                    break; // that was the last one
                }
                ComPtr<IMFShutdown> shutdown;
                if (SUCCEEDED(transform.As(&shutdown))) {
                    transforms.push_back(std::move(shutdown));
                }
            }
        }
        writer.Reset();
        mPicture.Reset();
        mWriter.Reset();
        for (const ComPtr<IMFShutdown>& transform : transforms) {
            transform->Shutdown();
        }
    }

    static HRESULT makeSample(IMFMediaBuffer* buffer, DWORD size, LONGLONG time, ComPtr<IMFSample>& sample) {
        HRESULT result = buffer->SetCurrentLength(size);
        if (SUCCEEDED(result)) {
            result = MFCreateSample(sample.ReleaseAndGetAddressOf());
        }
        if (SUCCEEDED(result)) {
            result = sample->AddBuffer(buffer);
        }
        if (SUCCEEDED(result)) {
            result = sample->SetSampleTime(time);
        }
        return result;
    }

    // The one that waits, if any. It stays until `endTime`.
    bool writePicture(LONGLONG endTime, std::string& error) {
        if (mPicture == nullptr) {
            return true;
        }
        HRESULT result = mPicture->SetSampleDuration(std::max<LONGLONG>(endTime - mPictureTime, 1));
        if (SUCCEEDED(result)) {
            result = mWriter->WriteSample(mVideoStream, mPicture.Get());
        }
        mPicture.Reset();
        return SUCCEEDED(result) || fail(error, "cannot write a picture", result);
    }

    bool awaitQueue(std::string& error) {
        const auto end = std::chrono::steady_clock::now() + kMaxWait;
        for (;;) {
            MF_SINK_WRITER_STATISTICS statistics = {};
            statistics.cb = sizeof(statistics);
            const HRESULT result = mWriter->GetStatistics(mVideoStream, &statistics);
            if (FAILED(result)) {
                return fail(error, "the encoder has stopped", result);
            }
            if (statistics.qwNumSamplesReceived < statistics.qwNumSamplesEncoded + kMaxQueued) {
                return true;
            }
            if (std::chrono::steady_clock::now() > end) {
                error = "the encoder has stopped";
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    void copyPlane(BYTE* to, const uint8_t* from, uint32_t stride, uint32_t rows) const {
        for (uint32_t row = 0; row < rows; row++) {
            std::memcpy(to + size_t{row} * mWidth, from + size_t{row} * stride, mWidth);
        }
    }

    std::wstring mPath;
    ComPtr<IMFSinkWriter> mWriter;
    ComPtr<IMFSample> mPicture; // the last one, not written yet
    LONGLONG mPictureTime = 0;
    DWORD mVideoStream = 0;
    DWORD mAudioStream = 0;
    int64_t mAudioFrames = 0;
    uint32_t mWidth = 0;
    uint32_t mHeight = 0;
    bool mHasSound = false;
    bool mHasFile = false;
    bool mIsComplete = false;
    bool mIsComStarted = false;
    bool mIsMfStarted = false;
};

} // namespace

EncoderLimits getEncoderLimits() {
    // Of H.264 up to level 5.1, which the encoder of Windows has
    static const EncoderLimits limits = hasMediaFoundation() ? EncoderLimits{4096, 2304} : EncoderLimits{};
    return limits;
}

std::unique_ptr<Encoder> createEncoder() {
    return getEncoderLimits().maxWidth != 0 ? std::make_unique<WindowsEncoder>() : nullptr;
}

} // namespace recording
} // namespace tns
