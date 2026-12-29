#include "atn/XSFFile.h"
#include "atn/Endian.h"

namespace atn {

// Turn the byte order of the start of a block; the name is descriptive.
static inline void SwapBlock(XSFBlock* block) {
    unsigned int* size = &block->mSize;
    unsigned short* depth = &block->mDepth;
    unsigned short* flags = &block->mFlags;
    *size = SwapEndian(*size);
    *depth = SwapEndian(*depth);
    *flags = SwapEndian(*flags);
}

static const char sMagic[] = "XSF@";
static const char sMagicSwapped[] = "@FSX";

// 0x805BEAD0
XSFFile::XSFFile(char* buffer) : mBuffer(buffer), mUnk04(buffer), mIsValid(0), mIsSwapped(0), mRoot(0) {
    Setup();
}

// 0x805BEB18
XSFFile::~XSFFile() {}

// 0x805BEB58
void XSFFile::Setup() {
    unsigned int magic;
    unsigned int magicSwapped;
    unsigned int fileMagic;
    fileMagic = *(const unsigned int*)mBuffer;
    magic = *(const unsigned int*)sMagic;
    magicSwapped = *(const unsigned int*)sMagicSwapped;
    if (IsBigEndian()) {
        magic = SwapEndian(magic);
        magicSwapped = SwapEndian(magicSwapped);
    }
    if (fileMagic == magic) {
        mIsValid = 1;
        mIsSwapped = 0;
    } else if (fileMagic == magicSwapped) {
        mIsValid = 1;
        mIsSwapped = 1;
        char* position = mBuffer + 4;
        while (((const XSFBlock*)position)->mSize != 0) {
            SwapBlock((XSFBlock*)position);
            position += ((const XSFBlock*)position)->mSize;
        }
    } else {
        mIsValid = 0;
    }
    mRoot.mBlock = (const XSFBlock*)(mBuffer + 4);
}

// 0x805BEC6C
XSFNode::XSFNode(const XSFBlock* block) : mBlock(block) {}

// 0x805BEC74
bool XSFNode::HasName() const {
    unsigned short flags = mBlock != 0 ? mBlock->mFlags : 0;
    if (flags & XSFBlock::FLAG_NAME) {
        return true;
    }
    return false;
}

// 0x805BECA4
XSFNode XSFNode::GetNext() const {
    XSFNode node(*this);
    if (node.IsValid()) {
        unsigned int depth = node.GetDepth();
        do {
            node.mBlock = (const XSFBlock*)((const char*)node.mBlock + node.mBlock->mSize);
            if (!node.IsValid()) {
                break;
            }
            if (depth == node.GetDepth()) {
                return node;
            }
            if (depth > node.GetDepth()) {
                break;
            }
        } while (node.mBlock->mSize != 0);
    }
    return XSFNode(0);
}

// 0x805BED54
XSFNode XSFNode::GetChild() const {
    XSFNode node(*this);
    if (node.IsValid()) {
        unsigned int depth = node.GetDepth() + 1;
        do {
            node.mBlock = (const XSFBlock*)((const char*)node.mBlock + node.mBlock->mSize);
            if (!node.IsValid()) {
                break;
            }
            if (depth == node.GetDepth()) {
                return node;
            }
            if (depth > node.GetDepth()) {
                break;
            }
        } while (node.mBlock->mSize != 0);
    }
    return XSFNode(0);
}

// 0x805BEE08
unsigned int XSFNode::GetChildNum() const {
    const char* position = (const char*)mBlock;
    unsigned int depth = GetDepth() + 1;
    unsigned int num = 0;
    while (true) {
        XSFNode node((const XSFBlock*)(position + GetSize()));
        if (!node.IsValid()) {
            return num;
        }
        if (depth > node.GetDepth()) {
            return num;
        }
        if (depth == node.GetDepth()) {
            num++;
        }
        position += node.GetSize();
    }
}

}  // namespace atn
