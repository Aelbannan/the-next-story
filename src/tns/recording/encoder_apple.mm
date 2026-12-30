// See encoder.hpp. Through AVAssetWriter, which uses the video hardware of the Mac.

#include "encoder.hpp"

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

#include <chrono>
#include <cstring>
#include <thread>

#if !__has_feature(objc_arc)
#error "needs -fobjc-arc"
#endif

namespace tns {
namespace recording {
namespace {

// How long the writer may take before it accepts more. It never should be this slow.
constexpr std::chrono::seconds kMaxWait{5};

std::string describe(NSError* error, const char* fallback) {
    return error != nil ? std::string(error.localizedDescription.UTF8String) : std::string(fallback);
}

class AppleEncoder : public Encoder {
public:
    ~AppleEncoder() override {
        @autoreleasepool {
            if (mWriter != nil && mWriter.status == AVAssetWriterStatusWriting) {
                [mWriter cancelWriting];
            }
        }
        if (mAudioFormat != nullptr) {
            CFRelease(mAudioFormat);
        }
    }

    bool start(const std::string& path, const VideoSettings& settings, std::string& error) override {
        @autoreleasepool {
            NSString* name = [NSString stringWithUTF8String:path.c_str()];
            if (name == nil) {
                error = "the path is not UTF-8";
                return false;
            }
            NSURL* url = [NSURL fileURLWithPath:name];
            NSError* problem = nil;
            mWriter = [AVAssetWriter assetWriterWithURL:url fileType:AVFileTypeMPEG4 error:&problem];
            if (mWriter == nil) {
                error = describe(problem, "cannot create the file");
                return false;
            }
            // What is written so far can be played even if the game crashes
            mWriter.movieFragmentInterval = CMTimeMake(5, 1);

            NSDictionary* video = @{
                AVVideoCodecKey : AVVideoCodecTypeH264,
                AVVideoWidthKey : @(settings.width),
                AVVideoHeightKey : @(settings.height),
                AVVideoColorPropertiesKey : @{
                    AVVideoColorPrimariesKey : AVVideoColorPrimaries_ITU_R_709_2,
                    AVVideoTransferFunctionKey : AVVideoTransferFunction_ITU_R_709_2,
                    AVVideoYCbCrMatrixKey : AVVideoYCbCrMatrix_ITU_R_709_2,
                },
                AVVideoCompressionPropertiesKey : @{
                    AVVideoAverageBitRateKey : @(settings.videoBitRate),
                    AVVideoExpectedSourceFrameRateKey : @(settings.maxFps),
                    AVVideoMaxKeyFrameIntervalDurationKey : @2,
                    AVVideoProfileLevelKey : AVVideoProfileLevelH264HighAutoLevel,
                },
            };
            const bool hasSound = settings.audioBitRate != 0;
            NSDictionary* audio = @{
                AVFormatIDKey : @(kAudioFormatMPEG4AAC),
                AVSampleRateKey : @(kAudioRate),
                AVNumberOfChannelsKey : @(kAudioChannels),
                AVEncoderBitRateKey : @(settings.audioBitRate),
            };
            if (![mWriter canApplyOutputSettings:video forMediaType:AVMediaTypeVideo] ||
                (hasSound && ![mWriter canApplyOutputSettings:audio forMediaType:AVMediaTypeAudio])) {
                error = "the Mac cannot encode this format";
                return false;
            }
            mVideo = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:video];
            mVideo.mediaTimeScale = 60000; // the pictures are 1001 of these apart, or multiples of it
            mVideo.expectsMediaDataInRealTime = settings.realTime;
            mPictures = [AVAssetWriterInputPixelBufferAdaptor
                assetWriterInputPixelBufferAdaptorWithAssetWriterInput:mVideo
                                           sourcePixelBufferAttributes:@{
                                               (id)kCVPixelBufferPixelFormatTypeKey :
                                                   @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
                                               (id)kCVPixelBufferWidthKey : @(settings.width),
                                               (id)kCVPixelBufferHeightKey : @(settings.height),
                                               (id)kCVPixelBufferIOSurfacePropertiesKey : @{},
                                           }];
            [mWriter addInput:mVideo];
            if (hasSound) {
                mAudio = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeAudio outputSettings:audio];
                mAudio.expectsMediaDataInRealTime = settings.realTime;
                [mWriter addInput:mAudio];
            }

            AudioStreamBasicDescription format = {};
            format.mSampleRate = kAudioRate;
            format.mFormatID = kAudioFormatLinearPCM;
            format.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
            format.mChannelsPerFrame = kAudioChannels;
            format.mBitsPerChannel = 16;
            format.mBytesPerFrame = kAudioChannels * sizeof(int16_t);
            format.mFramesPerPacket = 1;
            format.mBytesPerPacket = format.mBytesPerFrame;
            if (CMAudioFormatDescriptionCreate(kCFAllocatorDefault, &format, 0, nullptr, 0, nullptr, nullptr,
                                               &mAudioFormat) != noErr) {
                error = "cannot describe the sound";
                return false;
            }

            if (![mWriter startWriting]) {
                error = describe(mWriter.error, "cannot write the file");
                return false;
            }
            [mWriter startSessionAtSourceTime:kCMTimeZero];
            mWidth = settings.width;
            mHeight = settings.height;
            return true;
        }
    }

    bool addVideo(const VideoFrame& frame, std::string& error) override {
        @autoreleasepool {
            if (!await(mVideo, error)) {
                return false;
            }
            CVPixelBufferRef buffer = nullptr;
            CVPixelBufferPoolRef pool = mPictures.pixelBufferPool;
            if (pool == nullptr ||
                CVPixelBufferPoolCreatePixelBuffer(kCFAllocatorDefault, pool, &buffer) != kCVReturnSuccess) {
                error = describe(mWriter.error, "no memory for a picture");
                return false;
            }
            CVPixelBufferLockBaseAddress(buffer, 0);
            copyPlane(buffer, 0, frame.y, frame.stride, mHeight);
            copyPlane(buffer, 1, frame.cbcr, frame.stride, mHeight / 2);
            CVPixelBufferUnlockBaseAddress(buffer, 0);
            CVBufferSetAttachment(buffer, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2,
                                  kCVAttachmentMode_ShouldPropagate);
            CVBufferSetAttachment(buffer, kCVImageBufferTransferFunctionKey,
                                  kCVImageBufferTransferFunction_ITU_R_709_2, kCVAttachmentMode_ShouldPropagate);
            CVBufferSetAttachment(buffer, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2,
                                  kCVAttachmentMode_ShouldPropagate);
            const BOOL added = [mPictures appendPixelBuffer:buffer
                                       withPresentationTime:CMTimeMake(frame.time, 1000000000)];
            CVPixelBufferRelease(buffer);
            if (!added) {
                error = describe(mWriter.error, "cannot write a picture");
            }
            return added;
        }
    }

    bool addAudio(const int16_t* samples, uint32_t frames, std::string& error) override {
        @autoreleasepool {
            if (!await(mAudio, error)) {
                return false;
            }
            const size_t size = size_t{frames} * kAudioChannels * sizeof(int16_t);
            CMBlockBufferRef block = nullptr;
            CMSampleBufferRef sample = nullptr;
            bool added = false;
            if (CMBlockBufferCreateWithMemoryBlock(kCFAllocatorDefault, nullptr, size, kCFAllocatorDefault, nullptr, 0,
                                                   size, kCMBlockBufferAssureMemoryNowFlag, &block) == noErr &&
                CMBlockBufferReplaceDataBytes(samples, block, 0, size) == noErr &&
                CMAudioSampleBufferCreateReadyWithPacketDescriptions(kCFAllocatorDefault, block, mAudioFormat, frames,
                                                                     CMTimeMake(mAudioFrames, kAudioRate), nullptr,
                                                                     &sample) == noErr) {
                added = [mAudio appendSampleBuffer:sample];
            }
            if (sample != nullptr) {
                CFRelease(sample);
            }
            if (block != nullptr) {
                CFRelease(block);
            }
            mAudioFrames += frames;
            if (!added) {
                error = describe(mWriter.error, "cannot write the sound");
            }
            return added;
        }
    }

    bool finish(int64_t endTime, std::string& error) override {
        @autoreleasepool {
            // It can have failed since the last call, and would raise an exception now
            if (mWriter.status != AVAssetWriterStatusWriting) {
                error = describe(mWriter.error, "cannot complete the file");
                return false;
            }
            if (mAudio != nil && mAudioFrames == 0) {
                // As in encoder_win32.cpp: no stream without anything in it
                const int16_t silence[1024 * kAudioChannels] = {};
                if (!addAudio(silence, 1024, error)) {
                    return false;
                }
            }
            [mVideo markAsFinished];
            [mAudio markAsFinished];
            [mWriter endSessionAtSourceTime:CMTimeMake(endTime, 1000000000)];
            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            [mWriter finishWritingWithCompletionHandler:^{
              dispatch_semaphore_signal(done);
            }];
            dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
            if (mWriter.status != AVAssetWriterStatusCompleted) {
                error = describe(mWriter.error, "cannot complete the file");
                return false;
            }
            return true;
        }
    }

private:
    bool await(AVAssetWriterInput* input, std::string& error) {
        const auto end = std::chrono::steady_clock::now() + kMaxWait;
        while (!input.readyForMoreMediaData) {
            if (mWriter.status != AVAssetWriterStatusWriting || std::chrono::steady_clock::now() > end) {
                error = describe(mWriter.error, "the encoder has stopped");
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return true;
    }

    void copyPlane(CVPixelBufferRef buffer, size_t plane, const uint8_t* from, uint32_t stride, uint32_t rows) {
        auto* to = static_cast<uint8_t*>(CVPixelBufferGetBaseAddressOfPlane(buffer, plane));
        const size_t toStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, plane);
        for (uint32_t row = 0; row < rows; row++) {
            std::memcpy(to + row * toStride, from + size_t{row} * stride, mWidth);
        }
    }

    AVAssetWriter* mWriter = nil;
    AVAssetWriterInput* mVideo = nil;
    AVAssetWriterInput* mAudio = nil;
    AVAssetWriterInputPixelBufferAdaptor* mPictures = nil;
    CMAudioFormatDescriptionRef mAudioFormat = nullptr;
    int64_t mAudioFrames = 0;
    uint32_t mWidth = 0;
    uint32_t mHeight = 0;
};

} // namespace

EncoderLimits getEncoderLimits() { return {4096, 2304}; } // of H.264 in the hardware

std::unique_ptr<Encoder> createEncoder() { return std::make_unique<AppleEncoder>(); }

} // namespace recording
} // namespace tns
