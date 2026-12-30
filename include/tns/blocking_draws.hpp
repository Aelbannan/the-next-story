#pragma once

// With the setting "async_shaders" a draw whose shader is not ready yet is left out. That is fine for one object of a
// scene, but not for a picture that is all there is on the screen, like that of a movie.

namespace tns {

// Counts, so scopes may be nested. Of the thread that draws. Does nothing in the headless build.
void setDrawsBlocking(bool blocking);

// While it lives, draws wait for their shaders.
class BlockingDraws {
public:
    BlockingDraws() { setDrawsBlocking(true); }
    ~BlockingDraws() { setDrawsBlocking(false); }
    BlockingDraws(const BlockingDraws&) = delete;
    BlockingDraws& operator=(const BlockingDraws&) = delete;
};

}  // namespace tns
