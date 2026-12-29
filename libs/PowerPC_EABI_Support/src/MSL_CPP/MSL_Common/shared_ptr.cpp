#include <tr1/memory>

namespace std {
namespace tr1 {
namespace detail {

void shared_ptr_deleter_common::release() {
    if (--mUseCount == 0) {
        __dispose();
        if (--mWeakCount == 0) {
            delete this;
        }
    }
}

}  // namespace detail
}  // namespace tr1
}  // namespace std
