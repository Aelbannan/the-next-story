#pragma once
#ifndef ATN_XSFFILE_H
#define ATN_XSFFILE_H

namespace atn {

// Block of an xsf file: a tree, stored in the order parent, children, next block. The name is descriptive.
struct XSFBlock {
    // Bit of mFlags. The name is descriptive.
    enum { FLAG_NAME = 1 };
    unsigned int mSize;        // +0x00: to the next block, 0 at the end of the file
    unsigned short mDepth;     // +0x04
    unsigned short mFlags;     // +0x06: 1 the block has a name
    unsigned int mNameLength;  // +0x08: only with a name, which follows
};

// Pointer to a block, sizeof 4. All names are descriptive.
class XSFNode {
public:
    XSFNode(const XSFBlock* block);  // 0x805BEC6C

    bool HasName() const;              // 0x805BEC74
    XSFNode GetNext() const;           // 0x805BECA4: next block with the same parent, 0 if there is none
    XSFNode GetChild() const;          // 0x805BED54: first child, 0 if there is none
    unsigned int GetChildNum() const;  // 0x805BEE08

    // Contents of the block.
    const char* GetData() const {
        unsigned int offset = 8;
        if (HasName()) {
            offset = ((mBlock->mNameLength + 3) & ~3) + 12;
        }
        const char* data = (const char*)mBlock;
        return data + offset;
    }

    const XSFBlock* mBlock;  // +0x00

private:
    bool IsValid() const { return mBlock != 0 && mBlock->mSize != 0; }
    int IsNull() const { return mBlock == 0; }
    unsigned int GetSize() const { return !IsNull() ? mBlock->mSize : 0; }
    unsigned short GetDepth() const { return mBlock != 0 ? mBlock->mDepth : 0; }
};

// File with the magic number "XSF@", sizeof 0x14. The names are descriptive.
class XSFFile {
public:
    explicit XSFFile(char* buffer);  // 0x805BEAD0
    ~XSFFile();                      // 0x805BEB18

    char* mBuffer;            // +0x00
    char* mUnk04;             // +0x04: the same pointer, only set by the constructor
    int mIsValid;             // +0x08
    int mIsSwapped;           // +0x0C: the file has the other byte order; only the heads of the blocks are changed
    XSFNode mRoot;    // +0x10

private:
    void Setup();  // 0x805BEB58, name descriptive: checks the magic number and corrects the byte order
};

// Turns the byte order of a number. The compiler makes stwbrx and sthbrx out of it when the result is stored.
// The name is descriptive.
template <class T>
inline T SwapEndian(T number) {
    unsigned int value = *(unsigned int*)&number;
    value = (value >> 24) | (value << 24) | ((value >> 8) & 0xFF00) | ((value << 8) & 0xFF0000);
    return *(T*)&value;
}

inline unsigned short SwapEndian(unsigned short value) {
    return ((value >> 8) & 0xFF) | ((value << 8) & 0xFF00);
}

}  // namespace atn

#endif  // ATN_XSFFILE_H
