#pragma once
#ifndef STD_MUTEX_H
#define STD_MUTEX_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <mutex>
#else

namespace std {
namespace {

// The library is built for one thread: the mutex is empty and a lock does nothing (0x8068BA70, 0x8068BA80). Not shared
// between the files: the same destructor is there twice, 0x8068BA80 and 0x80691EE4. Descriptive names.
class mutex {
public:
    mutex() {}
    void lock() {}
    void unlock() {}
};

// sizeof 0x8. A template, like the lock of Boost.Thread: its functions come after those of ios_base (0x8068BA70).
template <class Mutex>
class scoped_lock {
public:
    explicit scoped_lock(Mutex& m) : mMutex(m), mLocked(true) { mMutex.lock(); }
    ~scoped_lock() {
        if (mLocked) {
            mMutex.unlock();
        }
    }

private:
    Mutex& mMutex;  // +0x0
    bool mLocked;   // +0x4
};

// Calls the function at the first use of the flag. A function of its own: the locale functions that use it (0x80691F24,
// 0x806926D4) have the two expansions of the mutex function at different depths.
inline void call_once(bool& flag, void (*function)()) {
    if (!flag) {
        function();
    }
    flag = true;
}

}  // namespace
}  // namespace std

#endif  // __MWERKS__

#endif  // STD_MUTEX_H
