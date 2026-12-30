#pragma once

// The calls into Aurora that need its own headers, in plain types. Neither the
// game's SDK headers nor Aurora's are visible here: they declare the same names.

#include <cstddef>
#include <cstdint>
#include <string>

namespace tns {
namespace aurora_host {

// --- Frames. Only for the thread that runs the window. ---

// Once, after aurora_initialize: the size of the window in pixels, which the internal resolution
// depends on.
void start(uint32_t windowWidth, uint32_t windowHeight);
// Also handles the hotkeys (input_aurora.hpp), and applies the settings that have changed since.
// False once the user asked to close the window.
bool pollEvents();
// False while there is nothing to draw to.
bool beginFrame();
void endFrame();
// Only takes the events of the window from the system, for the next pollEvents(). While the game draws, when a frame
// cannot begin without them. False if the window was closed.
bool pumpEvents();
// A retrace of the game's display has happened. With frame_rate = uncapped there are more frames than that.
void noteRetrace();
uint32_t getRetraceCount();

// --- Texture packs. Only for the thread that runs the window. ---

// Where they are if the setting "texture_pack_dir" is empty. UTF-8. Before start().
void setDefaultTexturePackDir(const std::string& path);
// The folder that is used now. Empty if there is none.
std::string getTexturePackDir();
// How many textures of the game the packs have replacements for. 0 while they are off.
size_t getTexturePackSize();
// Looks for new and removed files with the next frame.
void requestTexturePackReload();

// Saves the settings and closes the window and the audio device.
void shutdown();
[[noreturn]] void shutdownAndExit(int code);

// Off while the game runs faster than a console, whatever the setting is.
void setVsyncAllowed(bool allowed);
// With the next frame. Not a setting that applies by itself: F11 changes it too.
void requestFullscreen(bool fullscreen);
bool isFullscreen();

struct PictureSize {
    uint32_t windowWidth, windowHeight;
    uint32_t width, height; // of the frame buffer
};
PictureSize getPictureSize();

// --- Videos, see recording/recorder.hpp. Only for the thread that runs the window. ---

// Starts one with the settings of the user, or ends it. F9.
void toggleRecording();
// For the test RPC. A height of 0 and no `highQuality` stand for the settings. Without sound the video follows the
// retraces of the game instead of the clock. Returns an error, or an empty string.
std::string startRecording(const std::string& path, int height, const bool* highQuality, bool sound);
// The video ends here, but some more frames have to pass before finishRecording() returns true.
void holdRecording();
// False while the GPU still has pictures. Otherwise completes the file.
bool finishRecording();
// Like these two, but later frames complete the file by themselves.
void endRecording();
void stopRecording(); // without the pictures that the GPU still has. Does not wait
std::string getRecordingDir(); // empty if there is no place for it

// Takes a GXRenderModeObj.
void configureVideo(const void* renderMode);

// --- Graphics FIFO ---

// GXInit, whose FIFO of the Wii Aurora has no use for.
void initGraphics();
// Waits until Aurora has read everything that the commands so far refer to.
void drawDone();
// For tns/blocking_draws.hpp.
void setDrawsBlocking(bool blocking);

void write8(uint8_t value);
void write16(uint16_t value);
void write32(uint32_t value);
void beginDraw(uint8_t opcode, uint16_t vertexCount);
void copyDisplay(void* xfb, bool clear);
uint32_t getNumXfbLines(uint16_t efbHeight, float scaleY);
void drawSphere(uint8_t stacks, uint8_t sectors);

// --- Effects over what is drawn so far, by the settings. Only for the game's thread, and nothing while they are off. ---

// Of a GX perspective projection: [0][0], [1][1], [2][2] and [2][3]. The viewport is that of GXSetViewport.
struct View {
    float projection[4];
    float x, y, width, height;
};
// Needs the depth of what it darkens.
void drawAmbientOcclusion(const View& view);
void antiAlias(const View& view);
void finishPicture(const View& view);

// For a split screen (atn/PictureEffects.h): keeps what the frame buffer has as the picture of player 0 or 1. With that
// of player 1 it draws both, each in its part of the frame buffer.
void finishView(int player);

// Whether the lighting of the draws from now on follows the setting "per_pixel_lighting", or is that of the Wii.
void setSmoothLighting(bool smooth);
// Tells Aurora which shaders the settings need. Once before aurora_initialize, so that it compiles them before the
// first frame.
void requestShaders();

void setArray(uint32_t attr, const void* data, uint32_t size, uint8_t stride, bool littleEndian);

// --- Textures ---

// Words of the game's texture objects
constexpr size_t kTextureKeySize = 8;

struct Texture {
    const void* image;
    uint32_t tlut;
    uint32_t format;
    uint16_t width, height;
    uint8_t wrapS, wrapT;
    uint8_t minFilter, magFilter;
    float minLod, maxLod, lodBias;
    uint8_t anisotropy;
    bool mipmap, biasClamp, edgeLod;
};

// An Aurora texture object is an identity: Aurora keeps what it uploaded for one
// until the object changes. `key` identifies the description (it is compared,
// not dereferenced later), so that equal descriptions share an object. With a new
// object Aurora hashes the image again, but only uploads it if it does not know the
// contents. So `version` has to change with the image, and should not without it.
void loadTexture(const uint32_t (&key)[kTextureKeySize], uint64_t version, const Texture& texture,
                 uint32_t map);
void loadTlut(const void* data, uint32_t format, uint16_t entries, uint32_t slot);

// --- Wii Remotes ---

void initPads();
bool isPadConnected(int32_t chan);
// Writes up to `count` samples, `stride` bytes apart. Returns their number.
int32_t readPad(int32_t chan, void* samples, size_t stride, int32_t count);

} // namespace aurora_host
} // namespace tns
