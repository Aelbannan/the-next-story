#pragma once
#ifndef ATN_D2ARECT_H
#define ATN_D2ARECT_H

namespace atn {

// Placement of a layout part. The names of the members are descriptive, from the values of D2A_Task::SetVRect.
// Every user clears all five floats before filling it (0x801F4E8C).
struct D2ARect {
    D2ARect() : mX(0.0f), mY(0.0f), mWidth(0.0f), mHeight(0.0f), mZ(0.0f) {}

    float mX; // +0x00
    float mY; // +0x04
    float mWidth; // +0x08
    float mHeight; // +0x0C
    float mZ; // +0x10
};

} // namespace atn

#endif // ATN_D2ARECT_H
