// Audio output through SDL3 (audio_output.hpp).

#include "audio_output.hpp"

#include <SDL3/SDL.h>

#include <mutex>
#include <new>

namespace {

// Never destroyed: the audio thread still uses it while the process exits. Not
// from the global operator new, which belongs to the game (atn/MemoryManager.cpp).
std::mutex& outputMutex() {
    alignas(std::mutex) static unsigned char storage[sizeof(std::mutex)];
    static std::mutex* const mutex = ::new (static_cast<void*>(storage)) std::mutex;
    return *mutex;
}

SDL_AudioStream* sStream; // protected by outputMutex

constexpr int FRAME_BYTES =
    tns::audio::OUTPUT_CHANNELS * static_cast<int>(sizeof(Sint16));

// SDL_Quit destroys the stream whoever opened it.
bool isOpen() {
    if (sStream != nullptr && !SDL_WasInit(SDL_INIT_AUDIO)) {
        sStream = nullptr;
    }
    return sStream != nullptr;
}

} // namespace

namespace tns {
namespace audio {

bool openOutput(int sampleRate) {
    std::lock_guard<std::mutex> lock(outputMutex());
    if (isOpen()) {
        return true;
    }

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_Log("audio: %s", SDL_GetError());
        return false;
    }

    SDL_AudioSpec spec;
    spec.format = SDL_AUDIO_S16;
    spec.channels = OUTPUT_CHANNELS;
    spec.freq = sampleRate;
    sStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                        &spec, nullptr, nullptr);
    if (sStream == nullptr || !SDL_ResumeAudioStreamDevice(sStream)) {
        SDL_Log("audio: %s", SDL_GetError());
        SDL_DestroyAudioStream(sStream);
        sStream = nullptr;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }

    return true;
}

void closeOutput() {
    std::lock_guard<std::mutex> lock(outputMutex());
    if (isOpen()) {
        SDL_DestroyAudioStream(sStream);
        sStream = nullptr;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}

int queuedOutputFrames() {
    std::lock_guard<std::mutex> lock(outputMutex());
    if (!isOpen()) {
        return -1;
    }
    const int bytes = SDL_GetAudioStreamQueued(sStream);
    return bytes < 0 ? -1 : bytes / FRAME_BYTES;
}

void pushOutput(const std::int16_t* samples, int frames) {
    std::lock_guard<std::mutex> lock(outputMutex());
    if (isOpen()) {
        SDL_PutAudioStreamData(sStream, samples, frames * FRAME_BYTES);
    }
}

} // namespace audio
} // namespace tns
