// Ported from https://github.com/kiwi515/ogws/blob/master/src/nw4r/ut/ut_IOStream.cpp

#include "nw4r/ut.h"

namespace nw4r {
namespace ut {

NW4R_UT_RTTI_DEF_BASE(IOStream);

IOStream::~IOStream() {}

bool IOStream::ReadAsync(void *dst, u32 size, StreamCallback callback, void *arg) {
    return false;
}

bool IOStream::Write(const void *src, u32 size) {
    return false;
}

bool IOStream::WriteAsync(const void *src, u32 size, StreamCallback callback, void *arg) {
    return false;
}

bool IOStream::IsBusy() const {
    return false;
}

u32 IOStream::GetOffsetAlign() const {
    return 1;
}

u32 IOStream::GetSizeAlign() const {
    return 1;
}

u32 IOStream::GetBufferAlign() const {
    return 1;
}

} // namespace ut
} // namespace nw4r
