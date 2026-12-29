#pragma once
#ifndef MP_SAVELOAD_H
#define MP_SAVELOAD_H

#include <boost/scoped_array.hpp>
#include <boost/scoped_ptr.hpp>

#include "GameSaveData.h"
#include "atn/Task.h"
#include "atn/static_deque.h"

class GameLoadBackground;
class GameSaveBackground;
struct GameSaveWriteBuffer;

namespace MP {

// Loads and saves files one after the other in the background, for the multiplayer mode. sizeof 0x378, constructor
// 0x80502154, vtable 0x80792AA8. The names of the members and of the requests are descriptive.
class SaveLoad : public atn::Task {
public:
    enum RequestType {
        REQUEST_LOAD = 0,       // reads the system file into the buffer
        REQUEST_SAVE = 1,       // writes the buffer to the system file
        REQUEST_SAVE_SLOT = 2,  // writes a GameSaveWriteBuffer to a slot
        REQUEST_NONE = 3
    };
    enum State { STATE_IDLE = 0, STATE_LOAD = 1, STATE_SAVE = 2, STATE_ERROR = 3 };

    // sizeof 0x10.
    struct Request {
        Request() : mType(REQUEST_NONE), mUnk04(REQUEST_NONE), mBuffer(0), mSize(0) {}
        Request(RequestType type, void* buffer, int size) : mType(type), mUnk04(type), mBuffer(buffer), mSize(size) {}

        RequestType mType;   // +0x00
        RequestType mUnk04;  // +0x04, set to the same value as the type; only set by the constructor
        void* mBuffer;       // +0x08
        int mSize;           // +0x0C, the slot for REQUEST_SAVE_SLOT
    };

    explicit SaveLoad(atn::Task* parent);
    virtual ~SaveLoad();         // slot 0, 0x80502368
    virtual void Execute();  // slot 2, 0x80502460

    static SaveLoad* SetTask(atn::Task* parent);  // 0x80502100, the name follows the other tasks
    // 0x8050270C, name descriptive: takes over the save data for the next GameTask
    void TakeSaveData();
    void WriteSaveData();                         // 0x80502730, name descriptive: writes the save data back to its slot
    int IsProcessing() const;                     // 0x8050284C, name descriptive: is something being loaded or saved
    int AddRequest(RequestType type, void* buffer, int size);  // 0x80502874, name descriptive

    GameSaveData* GetSaveData() const { return mSaveData; }  // 0x804D610C

    GameSaveData* mSaveData;                              // +0x48, deleted by the destructor
    int mSlot;                                            // +0x4C, -1 for none
    int mVersion;                                         // +0x50, -1 for none
    boost::scoped_ptr<GameSaveWriteBuffer> mWriteBuffer;  // +0x54, 0x13560 bytes
    GameLoadBackground* mLoad;                            // +0x58
    GameSaveBackground* mSave;                            // +0x5C
    boost::scoped_array<signed char> mTransferBuffer;  // +0x60, copy of the data of the current request
    atn::static_deque<Request, 48> mRequests;         // +0x64
    int mState;                                       // +0x36C, State
    int mLastError;                                   // +0x370, last error, 0 for none
    unsigned char mUnk374[0x4];                       // +0x374, never used
};

}  // namespace MP

#endif  // MP_SAVELOAD_H
