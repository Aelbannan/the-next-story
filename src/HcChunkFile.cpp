#include "atn/Endian.h"
#include "HcChunkFile.h"

#include <stddef.h>

// All names but the addresses are descriptive, also that of the file.

enum ByteOrder {
    ORDER_LITTLE = 0,
    ORDER_BIG = 1,
    ORDER_UNKNOWN = 2
};

static inline ByteOrder GetByteOrder(unsigned int fileMagic, unsigned int magic) {
    if (fileMagic == magic) {
        return ORDER_LITTLE;
    }
    if (fileMagic == atn::SwapEndian(magic)) {
        return ORDER_BIG;
    }
    return ORDER_UNKNOWN;
}

// Address that an offset in the file stands for. It is relative to the place of the offset itself, which is a member of
// the structure at base or the word at base.
static inline char* GetTarget(char* base, int offset, size_t position = 0) {
    return base + offset + position;
}

// The same for an offset in the other byte order.
static inline char* GetSwappedTarget(char* base, unsigned int offset, size_t position = 0) {
    return base + atn::SwapEndian(offset) + position;
}

// Turn the offsets in the list into the byte order of the processor, and the offsets that they lead to into addresses.
static inline void RelocateSwappedPointers(ChunkRelocation* relocation) {
    unsigned int* offset = relocation->mOffsets;
    unsigned int num = atn::SwapEndian(relocation->mNum);
    for (unsigned int i = 0; i < num; i++, offset++) {
        WriteSwapped(*offset, offset);
        int* pointer = (int*)GetTarget((char*)offset, *offset);
        if (*pointer != 0) {
            *pointer = (int)GetSwappedTarget((char*)pointer, *pointer);
        }
    }
}

// Find the parts of a file in the other byte order.
inline void HcChunkFile::RelocateSwapped() {
    mDirectory = (ChunkDirectory*)GetSwappedTarget((char*)mHeader, mHeader->mDirectory,
                                                   offsetof(ChunkFileHeader, mDirectory));
    mRelocation = (ChunkRelocation*)GetSwappedTarget((char*)mDirectory, mDirectory->mRelocation,
                                                     offsetof(ChunkDirectory, mRelocation));
    mDataOffset = (unsigned int*)GetSwappedTarget((char*)mRelocation, mRelocation->mDataOffset,
                                                  offsetof(ChunkRelocation, mDataOffset));
    mData = GetSwappedTarget((char*)mDataOffset, *mDataOffset);
    RelocateSwappedPointers(mRelocation);
}

// 0x80442B50
HcChunkFile::HcChunkFile(char* buffer, unsigned int magic)
    : mIsValid(0),
      mIsSwapped(0),
      mMagic(magic),
      mHeader((ChunkFileHeader*)buffer),
      mDirectory(0),
      mRelocation(0),
      mDataOffset(0),
      mData(0) {
    ByteOrder order = GetByteOrder(mHeader->mMagic, mMagic);
    if ((IsLittleEndian() && order == ORDER_LITTLE) || (IsBigEndian() && order == ORDER_BIG)) {
        mDirectory = (ChunkDirectory*)GetTarget((char*)mHeader, mHeader->mDirectory,
                                                offsetof(ChunkFileHeader, mDirectory));
        mRelocation =
            (ChunkRelocation*)GetTarget((char*)mDirectory, mDirectory->mRelocation,
                                        offsetof(ChunkDirectory, mRelocation));
        mDataOffset = (unsigned int*)GetTarget((char*)mRelocation, mRelocation->mDataOffset,
                                               offsetof(ChunkRelocation, mDataOffset));
        mData = GetTarget((char*)mDataOffset, *mDataOffset);
        unsigned int* offset = mRelocation->mOffsets;
        unsigned int num = mRelocation->mNum;
        for (unsigned int i = 0; i < num; i++, offset++) {
            int* pointer = (int*)GetTarget((char*)offset, *offset);
            if (*pointer != 0) {
                *pointer = (int)GetTarget((char*)pointer, *pointer);
            }
        }
        mIsValid = 1;
    } else {
        mIsSwapped = 1;
        RelocateSwapped();
        WriteSwapped(mHeader->mMagic, &mHeader->mMagic);
        WriteSwapped(mHeader->mUnk04, &mHeader->mUnk04);
        WriteSwapped(mHeader->mFileSize, &mHeader->mFileSize);
        WriteSwapped(mHeader->mFlags, &mHeader->mFlags);
        WriteSwapped(mHeader->mUnk10, &mHeader->mUnk10);
        WriteSwapped(mHeader->mDirectory, &mHeader->mDirectory);
        WriteSwapped(mHeader->mUnk18, &mHeader->mUnk18);
        WriteSwapped(mHeader->mUnk1C, &mHeader->mUnk1C);
        WriteSwapped(mDirectory->mNum, &mDirectory->mNum);
        WriteSwapped(mDirectory->mRelocation, &mDirectory->mRelocation);
        ChunkEntry* entry = mDirectory->mEntries;
        for (unsigned int i = 0; i < mDirectory->mNum; i++, entry++) {
            WriteSwapped(entry->mId, &entry->mId);
            WriteSwapped(entry->mSize, &entry->mSize);
        }
        WriteSwapped(*mDataOffset, mDataOffset);
        mIsValid = 1;
    }
}

// 0x80442E64
HcChunkFile::~HcChunkFile() {}

// 0x80442EA4
int HcChunkFile::IsSwapped() const {
    return mIsSwapped;
}

// 0x80442EAC
unsigned int HcChunkFile::GetChunkNum() const {
    return mIsValid ? mDirectory->mNum : 0;
}

// 0x80442ECC
const ChunkEntry* HcChunkFile::FindChunk(int id, unsigned int index) const {
    const ChunkEntry* entry = mDirectory->mEntries;
    unsigned int count = 0;
    for (unsigned int i = 0; i < mDirectory->mNum; i++, entry++) {
        if (entry->mId == id) {
            if (count == index) {
                return entry;
            }
            count++;
        }
    }
    return 0;
}
