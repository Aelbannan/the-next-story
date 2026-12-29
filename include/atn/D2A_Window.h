#ifndef ATN_D2A_WINDOW_H
#define ATN_D2A_WINDOW_H

#include "atn/D2A_Common.h"
#include "atn/Vector2.h"

namespace atn {

class D2A_Window : public D2A_Common {
public:
    D2A_Window(D2A_Data* data, int index);  // 0x801FF1B8
    virtual ~D2A_Window();
    virtual void Draw();

    // 0x801FF8F0, name descriptive: draws the frame with the two textures of a resource
    void DrawFrame(int resource, unsigned int color, float x, float y, float z, float w, float h, int blendMode);

    int mResource;    // +0x12C: first argument of D2A_Manager::GetWindowTexture
    Vector2 mScale;   // +0x130: scale of the textures
    Vector2 mBorder;  // +0x138: size of the border
};

} // namespace atn

#endif // ATN_D2A_WINDOW_H
