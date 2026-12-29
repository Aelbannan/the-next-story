#include "atn/D2A_Var.h"

// The file has the name of its only class, which is in LastWorld_tools.rso (atn::d2a::KeyList). In the link order it
// stands between D2A_Frame.cpp and D2A_Line.cpp, where that name belongs.

namespace atn {

namespace d2a {

template <typename T, typename K>
void KeyList<T, K>::SetKeyValue(int frame, T value, int unused) {
    for (int i = 0; i < mSize; i++) {
        if (frame == mKeys[i].mFrame) {
            mKeys[i].mValue = value;
            break;
        }
    }
}

template <typename T, typename K>
T KeyList<T, K>::GetKeyValue(int frame) {
    if (mSize == 0) {
        return T();
    }
    if (mSize <= 1 || frame <= mKeys[0].mFrame) {
        return mKeys[0].mValue;
    }

    K* previous = 0;
    K* next = &mKeys[0];
    bool found = false;
    for (int i = 0; i < mSize; i++) {
        previous = next;
        next = &mKeys[i];
        if (frame <= next->mFrame) {
            found = true;
            break;
        }
    }
    if (!found) {
        return next->mValue;
    }

    T value;
    K::Interpolate(value, previous, next, frame);
    return value;
}

template class KeyList<int, KeyInt>;
template class KeyList<float, KeyFloat>;
template class KeyList<std::wstring, KeyWstr>;

}  // namespace d2a

}  // namespace atn
