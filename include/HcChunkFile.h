#ifndef HCCHUNKFILE_H
#define HCCHUNKFILE_H

#include <types.h>

namespace atn {

// Turns the byte order of a number. The names are descriptive.
inline unsigned int SwapEndian(unsigned int value) {
    return (value >> 24) | (value << 24) | ((value >> 8) & 0xFF00) | ((value << 8) & 0xFF0000);
}

// The other form: the readers of the chunk files use it for all types but unsigned numbers (0x8043F5C4). The compiler
// makes stwbrx out of it when the result is stored.
inline unsigned int ReverseBytes(unsigned int value) {
    value = __rlwinm(value, 8, 24, 31) | __rlwinm(value, 24, 0, 7) | __rlwinm(value, 24, 16, 23) |
            __rlwinm(value, 8, 8, 15);
    return value;
}

}  // namespace atn

// Pointer in a chunk file: the offset of the target from this word, in the byte order of the processor once the file has
// been read, 0 for none. The Wii put addresses in the place of the offsets, but these do not fit into 32 bits here.
template <typename T>
struct ChunkPointer {
    ChunkPointer() = default;
    // A copy would point somewhere else.
    ChunkPointer(const ChunkPointer&) = delete;
    ChunkPointer& operator=(const ChunkPointer&) = delete;

    T* get() const { return mOffset != 0 ? (T*)((char*)this + mOffset) : 0; }
    T* operator->() const { return get(); }
    operator T*() const { return get(); }

    int mOffset;  // +0x00
};

// Entry in the directory of a chunk file, sizeof 0x10. The names are descriptive.
struct ChunkEntry {
    int mId;             // +0x00
    int mUnk04;          // +0x04
    int mData;           // +0x08, offset of the data from this word, 0: none. The Wii put an address in its place.
    unsigned int mSize;  // +0x0C

    char* GetData() const { return mData != 0 ? (char*)&mData + mData : 0; }
};

// The directory of a chunk file. The names are descriptive.
struct ChunkDirectory {
    unsigned int mNum;       // +0x00
    unsigned int mRelocation;  // +0x04, offset of the list of the pointers
    ChunkEntry mEntries[1];  // +0x08, mNum entries
};

// List of the pointers in a chunk file. The Wii replaced the offsets in these words with addresses. The words have
// 32 bits, so here they stay offsets from their own place in the byte order of the processor.
// The names are descriptive.
struct ChunkRelocation {
    unsigned int mNum;         // +0x00
    unsigned int mDataOffset;  // +0x04, offset of the word that HcChunkFile::mDataOffset points to
    unsigned int mOffsets[1];  // +0x08, mNum offsets of words that hold an offset
};

// Start of a chunk file. The offsets are relative to the word they are in.
// The names of the members are descriptive, unless a comment says something else.
struct ChunkFileHeader {
    unsigned int mMagic;     // +0x00
    unsigned int mUnk04;     // +0x04, 0x00010000 in all files, never read
    unsigned int mFileSize;  // +0x08, size of the whole file in all files, never read
    unsigned int mFlags;     // +0x0C, bit flags (HcColliOctTreeReader::HcColliOctTreeReader)
    unsigned int mUnk10;     // +0x10, 0 in all files, never read
    int mDirectory;          // +0x14, offset of the directory
    int mUnk18;              // +0x18, 0 in all files, never read
    unsigned int mUnk1C;     // +0x1C, 0 in all files, never read
};

// Chunk file in memory, a member of the readers (0x8043F5C4, 0x8043FA08), sizeof 0x20. The names of the
// class and of its members are descriptive.
class HcChunkFile {
public:
    HcChunkFile(char* buffer, unsigned int magic);  // 0x80442B50
    ~HcChunkFile();                                 // 0x80442E64

    int IsSwapped() const;                                             // 0x80442EA4, name descriptive: gives mIsSwapped
    unsigned int GetChunkNum() const;                                  // 0x80442EAC, name descriptive: number of chunks
    // 0x80442ECC, name descriptive: null if there is none
    const ChunkEntry* FindChunk(int id, unsigned int index) const;

    void RelocateSwapped();  // inlined in HcChunkFile::HcChunkFile, the name is descriptive

    int mIsValid;                // +0x00
    int mIsSwapped;              // +0x04, the file has the other byte order
    unsigned int mMagic;         // +0x08
    ChunkFileHeader* mHeader;    // +0x0C
    ChunkDirectory* mDirectory;  // +0x10
    ChunkRelocation* mRelocation;  // +0x14
    unsigned int* mDataOffset;   // +0x18, the word behind the relocations: offset of the data
    char* mData;                 // +0x1C, start of the data of the first chunk, never read
};

// Write a number with the other byte order; inlined in the readers of all chunk files. The names are descriptive.
inline void WriteSwapped(unsigned int value, unsigned int* result) {
    *result = atn::SwapEndian(value);
}

template <class T>
inline void WriteSwapped(T value, T* result) {
    *(unsigned int*)result = atn::ReverseBytes(*(unsigned int*)&value);
}

#endif  // HCCHUNKFILE_H
