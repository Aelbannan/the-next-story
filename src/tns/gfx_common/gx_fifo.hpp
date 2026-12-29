#pragma once

// The commands that the game waits for: draw sync tokens, GXSetDrawDone and the
// breakpoints of the FIFO. A GPU without a picture executes them in order and
// stops at breakpoints, for every graphics backend. A backend that draws passes
// the other commands on by itself.
//
// atn::GraphicsDevice needs that to show its pictures: it puts a breakpoint before
// the copy of each one, and moves it when a retrace has shown the one before.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/GX.h>

namespace tns {
namespace gx {

struct Command {
    enum Kind { Other, DrawSync, DrawDone };

    Kind kind;
    u16 token;
    u8* end; // read pointer after the command
};

// Executes the command at once, unless the GPU is stopped. The callbacks run
// inside, with interrupts disabled.
void writeCommand(Command::Kind kind, u16 token = 0);

// Lets time pass until every command is executed. Returns without that if the GPU
// is still stopped after some retraces.
void awaitGpu();

// Drops what is not executed yet, and the breakpoint
void abortCommands();

// GXInit, as far as it concerns the FIFO
GXFifoObj* initFifo(void* base, u32 size);

} // namespace gx
} // namespace tns
