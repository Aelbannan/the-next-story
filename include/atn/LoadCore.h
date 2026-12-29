#ifndef ATN_LOADCORE_H
#define ATN_LOADCORE_H

#include <stdio.h>

namespace atn {

class PackFile;

// Concrete base of the 12 atn::Load* core loader classes.
// Layout verified from the base constructor at 0x80472FAC:
//   +0x04 state byte (init 1), +0x05 flag byte (init 0),
//   +0x06 inline name buffer (0x42 bytes), +0x48 name CRC,
//   +0x4C reference count (init 1), +0x50 buffer size,
//   +0x54 buffer pointer, +0x58 archive that owns the buffer.
class LoadCore {
public:
    explicit LoadCore(const char* name);
    virtual ~LoadCore();
    virtual void Setup();  // name descriptive
    virtual void GetInfoText(char* dest) { sprintf(dest, "size=%d", mBufferSize); }  // name descriptive

    void AddRef();
    void Release();
    void SetState(int state);
    int GetState() const { return mState; }  // inlined in Loader::Execute, the name is that of LoadHandle
    void Clear();
    void ConvertText();  // not in the game: turns a .u16 file into the characters of the host
    const char* GetName() const { return mName; }  // inlined in 0x804732DC, the name is that of Texture in the RSO
    // The two are inlined in LoadMotionSet::Parse, the names are those of LH_Binary.
    char* GetBuffer() const { return mBuffer; }
    unsigned int GetSize() const { return mBufferSize; }

    // The volatile of mState shows in LoadCore::LoadCore, SetState, LoadHandle::IsLoading and others, that of
    // mReadSkipped only in the constructor (0x80472FAC).
    volatile unsigned char mState; // +0x04
    volatile unsigned char mReadSkipped; // +0x05, nobody wanted the file any more when its turn came (0x8046BF88)
    char mName[0x42];          // +0x06..+0x47
    unsigned int mNameCrc;     // +0x48
    int mRefCount;             // +0x4C
    unsigned int mBufferSize;  // +0x50
    char* mBuffer;             // +0x54
    PackFile* mPack;           // +0x58: the buffer belongs to this archive (Loader::LoadFromPack), null if it is owned
};

} // namespace atn

#endif // ATN_LOADCORE_H
