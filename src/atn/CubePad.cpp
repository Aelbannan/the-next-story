#include "atn/CubePad.h"

namespace atn {

CubePad* CubePad::instance_;

bool CubePad::On(Port port, Key key) const {
    unsigned int mask = 1 << key;
    return (mButtons[port] & mask) == mask;
}

}  // namespace atn
