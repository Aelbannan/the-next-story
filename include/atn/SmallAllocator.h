#pragma once
#ifndef ATN_SMALLALLOCATOR_H
#define ATN_SMALLALLOCATOR_H

#include "atn/IAllocator.h"

#include <string.h>

namespace atn {

// Allocator for N block sizes with one bitmap per size, part of MemoryManager (constructors inlined in 0x80082970).
// Instances: SmallAllocator<8> (primary vtable 0x80778598, sizeof 0x90) and SmallAllocator<6> (0x80778560, 0x70).
template <int N>
class SmallAllocator : public IAllocator {
public:
    // Entry of the tables 0x80732048 and 0x80732088.
    struct BlockSize {
        unsigned int mSize;     // +0x00: bytes per block
        unsigned int mWordNum;  // +0x04: words in the bitmap; one word stands for 32 blocks
        unsigned int GetBlockBytes() const { return mWordNum * (mSize * 32); }
    };

    // The blocks of one size.
    struct Pool {
        Pool() {
            mUsedNum = 0;
            mUsedNumMax = 0;
            mUsedBits = 0;
            mBlocks = 0;
        }

        unsigned int* mUsedBits;  // +0x00
        unsigned char* mBlocks;   // +0x04
        int mUsedNum;             // +0x08
        int mUsedNumMax;          // +0x0C
    };

    explicit SmallAllocator(const BlockSize* sizes) : mMemory(0), mSizes(sizes), mNum(N) {}

    // Bytes for the bitmaps and the blocks. Inlined at 0x80082D84 like Init; the names are descriptive.
    unsigned int GetMemorySize() {
        unsigned int size = 0;
        for (int i = 0; i < mNum; i++) {
            size += mSizes[i].GetBlockBytes();
            size += mSizes[i].mWordNum * sizeof(unsigned int);
        }
        return size;
    }

    // Divides a block of that size.
    void Init(unsigned char* memory) {
        mMemory = memory;
        unsigned char* pos = memory;
        for (int i = 0; i < mNum; i++) {
            mPools[i].mUsedBits = (unsigned int*)pos;
            memset(pos, 0, mSizes[i].mWordNum * sizeof(unsigned int));
            pos += mSizes[i].mWordNum * sizeof(unsigned int);
        }
        for (int i = 0; i < mNum; i++) {
            mPools[i].mBlocks = pos;
            pos += mSizes[i].GetBlockBytes();
        }
    }

    bool IsValid() const { return mMemory != 0; }

    virtual unsigned char* Alloc(unsigned long size, unsigned long align, MemoryTag tag, const char* name) {  // slot 1
        const BlockSize* blockSize = mSizes;
        while (blockSize->mSize < size) {
            blockSize++;
        }
        BlockPosition position;
        position.mWord = mPools[blockSize - mSizes].mUsedBits;
        const BlockSize& lastSize = mSizes[mNum - 1];
        const Pool& lastPool = mPools[mNum - 1];
        unsigned int* last = lastPool.mUsedBits + lastSize.mWordNum;
        for (; position.mWord != last; position.mWord++) {
            unsigned int used = *position.mWord;
            if (used == 0xFFFFFFFF) {
                continue;
            }
            for (position.mBit = 0; position.mBit < 32; position.mBit++) {
                unsigned int mask = 1 << position.mBit;
                if ((mask & used) != mask) {
                    *position.mWord |= mask;
                    return TakeBlock(position);
                }
            }
        }
        return 0;
    }

    virtual void Free(unsigned char* block) {  // slot 2
        for (int i = mNum - 1; i >= 0; i--) {
            if (mPools[i].mBlocks <= block) {
                int index = (block - mPools[i].mBlocks) / mSizes[i].mSize;
                BlockPosition position;
                position.mWord = &mPools[i].mUsedBits[index / 32];
                position.mBit = index % 32;
                *position.mWord &= ~(1 << position.mBit);
                mPools[i].mUsedNum--;
                return;
            }
        }
    }

    virtual unsigned char* GetEnd() const {                                                                 // slot 3
        return mPools[mNum - 1].mBlocks + mSizes[mNum - 1].GetBlockBytes();
    }
    virtual unsigned char* GetBegin() const { return mPools[0].mBlocks; }  // slot 4
    virtual void GetInfo() {}                                              // slot 5

private:
    // The place of a block in the bitmaps: the word and the bit in it. Inferred from the registers of Alloc; the names are
    // descriptive.
    struct BlockPosition {
        unsigned int* mWord;
        int mBit;
    };

    // Finds the pool of a block that is taken, counts the block and returns its address. Inlined in Alloc, the name is
    // descriptive.
    unsigned char* TakeBlock(const BlockPosition& position) {
        unsigned int word = position.mWord - mPools[0].mUsedBits;
        int index = 0;
        while (word >= mSizes[index].mWordNum) {
            word -= mSizes[index].mWordNum;
            index++;
        }
        Pool& pool = mPools[index];
        const BlockSize& size = mSizes[index];
        unsigned char* result = pool.mBlocks + position.mBit * size.mSize + word * (size.mSize * 32);
        pool.mUsedNum++;
        pool.mUsedNumMax = pool.mUsedNumMax > pool.mUsedNum ? pool.mUsedNumMax : pool.mUsedNum;
        return result;
    }

    unsigned char* mMemory;    // +0x04
    const BlockSize* mSizes;   // +0x08: sorted by size
    int mNum;                  // +0x0C: N
    Pool mPools[N];            // +0x10
};

}  // namespace atn

#endif  // ATN_SMALLALLOCATOR_H
