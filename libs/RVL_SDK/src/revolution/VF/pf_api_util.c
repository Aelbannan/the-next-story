#include <revolution/VF/VFInternal.h>

// 0x806A6590: the result of the public functions
int VFiPFAPI_convertReturnValue(int error) {
    return error != 0 ? -1 : 0;
}
