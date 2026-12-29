#ifndef ATN_WAITCALLBACK_H
#define ATN_WAITCALLBACK_H

#include "atn/SimpleVector.h"
#include "boost/function.h"

namespace atn {

// Functions that are called while the game waits, one object at 0x8087EE94. The name is descriptive. sizeof 0xC
class WaitCallback {
public:
    // Inlined in InitSystem, with two empty strings of its own at 0x8087E078.
    static void Create();
    // 0x8047AEBC, name descriptive, only called by InitSystem.
    void Add(boost::function<void()> callback) { mCallbacks.push_back(callback); }
    // Inlined in WaitDvdRead, LoadHandle::LoadRequestWait and main. Descriptive name.
    void CallAll() {
        for (unsigned int i = 0; i < mCallbacks.size(); i++) {
            mCallbacks[i]();
        }
    }

private:
    SimpleVector<boost::function<void()> > mCallbacks;  // +0x00
};

} // namespace atn

extern atn::WaitCallback* gWaitCallback;

namespace atn {

inline void WaitCallback::Create() {
    if (gWaitCallback == 0) {
        gWaitCallback = new (MEMORY_TAG_1, "", "", 0) WaitCallback;
    }
}

} // namespace atn

#endif // ATN_WAITCALLBACK_H
