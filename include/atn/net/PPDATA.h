#ifndef ATN_NET_PPDATA_H
#define ATN_NET_PPDATA_H

#include <string.h>

extern int gPPDATARType;  // calls between two sends of the reliable data
extern int gPPDATAUType;  // and of the unreliable data, changed by net::PacketPack::SetDataUType

namespace atn {
namespace net {

// Messages that wait until they are sent. The class names are in the RTTI, the names of the methods and members are
// descriptive.
class PPDATA {
public:
    enum { BUFFER_SIZE = 0x440 };

    int mTimer;  // +0x00: calls until the data is sent
    int mSize;   // +0x04
    char mBuffer[BUFFER_SIZE] __attribute__((aligned(32)));  // +0x20

    PPDATA() { Clear(); }

    char* GetBuffer() { return mBuffer; }  // inlined in net::PacketPack::AddMessage

    virtual void Clear() {  // slot 0, 0x8050DBD0
        mSize = 0;
        mTimer = 0;
        memset(mBuffer, 0, sizeof(mBuffer));
    }
    virtual void InitType() = 0;  // slot 1: starts the timer
};

// Data that may be lost.
class PPDATAU : public PPDATA {
public:
    virtual void Clear() {  // 0x8050DB78
        PPDATA::Clear();
        InitType();
    }
    virtual void InitType() { mTimer = gPPDATAUType; }  // 0x8050DBEC
};

// Data that must arrive.
class PPDATAR : public PPDATA {
public:
    virtual void Clear() {  // 0x8050DBF8
        PPDATA::Clear();
        InitType();
    }
    virtual void InitType() { mTimer = gPPDATARType; }  // 0x8050DC50
};

}  // namespace net
}  // namespace atn

#endif  // ATN_NET_PPDATA_H
