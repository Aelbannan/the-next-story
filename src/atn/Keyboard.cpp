#include "atn/Keyboard.h"

namespace atn {

Keyboard* Keyboard::instance_;

int Keyboard::CheckKeyState(const KeyState& state, unsigned short key) const {
    for (int i = 0; i < 8; i++) {
        if ((state.mValid & (1 << i)) == (1 << i) && key == state.mKey[i]) {
            return 1;
        }
    }
    return 0;
}

}  // namespace atn
