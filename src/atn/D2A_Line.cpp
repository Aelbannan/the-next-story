#include "atn/D2A_Line.h"

#include "atn/DrawHelper.h"

namespace atn {

D2A_Line::D2A_Line(D2A_Data* data, int index) : D2A_Common(data, index) {
    mType = PART_LINE;
}

D2A_Line::~D2A_Line() {
}

void D2A_Line::Draw() {
    if (!CheckRange()) {
        return;
    }

    D2ARect rect;
    D2AOutTransform outTransform;
    Color color;
    D2AParam param;

    CalcPlacement(&rect, &color, &param, &outTransform);

    float x0 = rect.mX;
    float y0 = rect.mY;
    float x1 = x0 + rect.mWidth;
    float y1 = y0 + rect.mHeight;

    unsigned int packed = color.ToArgb();
    DrawHelper::instance_->DrawD2Line(x0, y0, x1, y1, rect.mZ, packed);
}

} // namespace atn
