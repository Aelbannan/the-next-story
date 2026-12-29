#ifndef GMK_RECYCLEBUFFER_H
#define GMK_RECYCLEBUFFER_H

#include <string.h>

#include "GameCamera.h"
#include "MemoryTag.h"
#include "atn/Task.h"

// One bit for each number. Like atn::DynamicBitArray, but over a plain array of bytes that its owner makes: the
// size of the array is read from the owner again for the memset (0x8044D9BC). The names are descriptive.
class BitArray {
public:
    BitArray() : mBits(0) {}

    void Clear() {
        if (mBits != 0) {
            delete[] mBits;
            mBits = 0;
        }
    }
    bool Test(unsigned int no) const { return (GetByte(no) & GetMask(no)) == GetMask(no); }
    void Set(unsigned int no) { GetByte(no) |= GetMask(no); }
    void Reset(unsigned int no) { GetByte(no) &= ~GetMask(no); }

    unsigned char* mBits;  // +0x00

private:
    unsigned char& GetByte(unsigned int no) const { return mBits[no / 8]; }
    static int GetMask(unsigned int no) { return 1 << (no % 8); }
};

// Fixed number of objects that are lent out and given back. The class name is in the type information, the names of the
// methods are descriptive.
template <typename T>
class RecycleBuffer : public atn::Task {
public:
    explicit RecycleBuffer(atn::Task* parent) : atn::Task(parent), mCount(0), mEntries(0) {}
    virtual ~RecycleBuffer() { Clear(); }  // 0x8044E0A8

    void Clear() {
        mCount = 0;
        mUsed.Clear();
        if (mEntries != 0) {
            delete[] mEntries;
            mEntries = 0;
        }
    }

    // Inlined in 0x8044D9BC.
    void Create(unsigned int count) {
        if (mCount == count) {
            return;
        }
        Clear();
        mCount = count;
        // BUG: rounds down, for the 12 objects of ItemSlotAnimeBuffer the bits of the last 4 are behind the array.
        mUsed.mBits = new (MEMORY_TAG_1, "", "", 0) unsigned char[MAX(mCount / 8, 1)];
        memset(mUsed.mBits, 0, MAX(mCount / 8, 1));
        mEntries = new (MEMORY_TAG_1, "", "", 0) T[mCount];
    }

    // The registers of the bits in ItemSlot::StartSlot and StopSlot need this accessor.
    BitArray& GetUsed() { return mUsed; }

    // Lends out a free object, the last one if there is none. Inlined in ItemSlot::SetItem.
    T* Get() {
        if (mCount == 0) {
            return 0;
        }
        for (unsigned int i = 0; i < mCount; i++) {
            if (!GetUsed().Test(i)) {
                GetUsed().Set(i);
                return &mEntries[i];
            }
        }
        return &mEntries[mCount - 1];
    }

    // Inlined in ItemSlot::ItemSlot.
    void Release(T* entry) {
        for (unsigned int i = 0; i < mCount; i++) {
            if (&mEntries[i] == entry) {
                GetUsed().Reset(i);
                break;
            }
        }
    }

    unsigned int mCount;  // +0x48
    BitArray mUsed;       // +0x4C, set for the objects that are lent out
    T* mEntries;          // +0x50
};

#endif // GMK_RECYCLEBUFFER_H
