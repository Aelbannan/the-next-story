#include "atn/D2A_Reference.h"

namespace atn {

D2A_Reference::D2A_Reference(D2A_Data* data, int index) : D2A_Common(data, index) {
    mType = PART_REFERENCE;
    mPos.mValues[4] = -100.0f;
    mPos.mKeys[2].SetKeyValue(0, 1.0f, 1);
    mPos.mKeys[3].SetKeyValue(0, 1.0f, 1);
}

D2A_Reference::~D2A_Reference() {
}

void D2A_Reference::Draw() {
}

// Removed by the linker. Reconstructed from the two empty texts of SimpleArray<D2A_Common*>::Create at 0x8087DAF8: they
// stand between the texts of 0x801F3490 and those of D2A_Texture.cpp, and only this class has such an array. The name
// and body are not proven.
void D2A_Reference::CreateParts(unsigned int count) {
    mParts.Create(count, MEMORY_TAG_8);
}

} // namespace atn
