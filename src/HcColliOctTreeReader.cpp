#include "HcColliOctTreeReader.h"

// All names but the addresses are descriptive, also that of the file (see the header).

static const char sMagic[] = "@HOC";

// The files have offsets in the place of the pointers, relative to the address of the pointer itself.
// TODO: they have 32 bits, but the structures of ColliData.h that lie over the file have pointers of the host. The
// files cannot be read on a 64-bit host before these structures hold offsets or are built apart from the file.
template <typename T>
static inline void Relocate(T** pointer) {
    *pointer = (T*)((intptr_t)pointer + (intptr_t)*pointer);
}

inline void HcColliOctTreeReader::SwapTree(HC_COLLI_OCT_TREE_IMAGE* tree) {
    WriteSwapped(tree->mUnk00, &tree->mUnk00);
    WriteSwapped(tree->mUnk04, &tree->mUnk04);
    for (int i = 0; i < 3; i++) {
        WriteSwapped(tree->mCenter[i], &tree->mCenter[i]);
    }
    if (mIsOffsetSwapped != 0) {
        WriteSwapped(tree->mRoot, &tree->mRoot);
    }
}

inline void HcColliOctTreeReader::SwapAttributes(atn::ColliAttribute* attributes, unsigned int num) {
    for (unsigned int i = 0; i < num; i++, attributes++) {
        WriteSwapped(attributes->mId, &attributes->mId);
        WriteSwapped(attributes->mColor, &attributes->mColor);
        WriteSwapped(attributes->mFlags, &attributes->mFlags);
    }
}

inline void HcColliOctTreeReader::RelocateTree(HC_COLLI_OCT_TREE_IMAGE* tree) {
    if (tree == 0) {
        return;
    }
    if (mIsSwapNeeded != 0) {
        SwapTree(tree);
    }
    if (tree->mRoot != 0) {
        Relocate(&tree->mRoot);
        RelocateNode(tree->mRoot);
    }
}

inline void HcColliOctTreeReader::RelocateItems(atn::ColliTreeItem* items, unsigned int num) {
    if (items == 0) {
        return;
    }
    if (mIsSwapNeeded != 0) {
        SwapItems((atn::ColliTreeItemData*)items, num);
    }
    for (unsigned int i = 0; i < num; i++, items++) {
        if ((uintptr_t)items->mAttribute != 1) {
            Relocate(&items->mAttribute);
        }
    }
}

inline void HcColliOctTreeReader::RelocateChunks() {
    const ChunkEntry* entry = mFile.FindChunk(CHUNK_TREE, 0);
    if (entry != 0) {
        mTreeData = (HC_COLLI_OCT_TREE_IMAGE*)entry->GetData();
    }
    if (mTreeData != 0) {
        RelocateTree(mTreeData);
        entry = mFile.FindChunk(CHUNK_ITEM, 0);
        if (entry != 0) {
            mItems = (atn::ColliTreeItem*)entry->GetData();
            mItemNum = entry->mSize / sizeof(atn::ColliTreeItem);
            RelocateItems(mItems, mItemNum);
        }
        entry = mFile.FindChunk(CHUNK_ATTRIBUTE, 0);
        if (entry != 0) {
            atn::ColliAttribute* attributes = (atn::ColliAttribute*)entry->GetData();
            unsigned int num = entry->mSize / sizeof(atn::ColliAttribute);
            if (attributes != 0 && mIsSwapNeeded != 0) {
                SwapAttributes(attributes, num);
            }
        }
    }
}

// 0x8043FA08
HcColliOctTreeReader::HcColliOctTreeReader(char* buffer)
    : mFile(buffer, *(const unsigned int*)sMagic),
      mTreeData(0),
      mItems(0),
      mItemNum(0),
      mIsOffsetSwapped(mFile.mHeader->mFlags & 4),
      mIsSwapNeeded(mFile.IsSwapped()) {
    if (mIsOffsetSwapped == 0 && mIsSwapNeeded != 0) {
        SwapChunks();
    }
    RelocateChunks();
}

// 0x8043FE90
HcColliOctTreeReader::~HcColliOctTreeReader() {}

// 0x8043FEE8
void HcColliOctTreeReader::SwapChunks() {
    ChunkEntry* entry = mFile.mDirectory->mEntries;
    unsigned int num = mFile.GetChunkNum();
    for (unsigned int i = 0; i < num; i++, entry++) {
        switch (entry->mId) {
            case CHUNK_NODE:
                SwapNode((atn::ColliTreeNode*)entry->GetData());
                break;
            case CHUNK_TREE:
                SwapTree((HC_COLLI_OCT_TREE_IMAGE*)entry->GetData());
                break;
            case CHUNK_ITEM: {
                unsigned int itemNum = entry->mSize / sizeof(atn::ColliTreeItemData);
                SwapItems((atn::ColliTreeItemData*)entry->GetData(), itemNum);
                break;
            }
            case CHUNK_ATTRIBUTE:
                SwapAttributes((atn::ColliAttribute*)entry->GetData(), entry->mSize / sizeof(atn::ColliAttribute));
                break;
        }
    }
}

// 0x80440184
void HcColliOctTreeReader::SwapNode(atn::ColliTreeNode* node) {
    WriteSwapped(node->mItemNum, &node->mItemNum);
    for (int i = 0; i < 3; i++) {
        WriteSwapped(node->mBox.mMin[i], &node->mBox.mMin[i]);
        WriteSwapped(node->mBox.mMax[i], &node->mBox.mMax[i]);
    }
    if (mIsOffsetSwapped != 0) {
        for (int i = 0; i < 8; i++) {
            WriteSwapped(node->mChildren[i], &node->mChildren[i]);
        }
        WriteSwapped(node->mItems, &node->mItems);
    }
}

// 0x80440280
void HcColliOctTreeReader::SwapItems(atn::ColliTreeItemData* items, unsigned int num) {
    for (unsigned int i = 0; i < num; i++) {
        WriteSwapped(items[i].mAttribute, &items[i].mAttribute);
        WriteSwapped(items[i].mUnk04, &items[i].mUnk04);
        for (int j = 0; j < 3; j++) {
            WriteSwapped(items[i].mTriangle.mVertex0[j], &items[i].mTriangle.mVertex0[j]);
            WriteSwapped(items[i].mTriangle.mVertex1[j], &items[i].mTriangle.mVertex1[j]);
            WriteSwapped(items[i].mTriangle.mVertex2[j], &items[i].mTriangle.mVertex2[j]);
            WriteSwapped(items[i].mTriangle.mNormal[j], &items[i].mTriangle.mNormal[j]);
            WriteSwapped(items[i].mTriangle.mCenter[j], &items[i].mTriangle.mCenter[j]);
        }
        WriteSwapped(items[i].mTriangle.mRadius, &items[i].mTriangle.mRadius);
    }
}

// 0x80440360
void HcColliOctTreeReader::RelocateNode(atn::ColliTreeNode* node) {
    if (node == 0) {
        return;
    }
    if (mIsSwapNeeded != 0) {
        SwapNode(node);
    }
    for (int i = 0; i < 8; i++) {
        if (node->mChildren[i] != 0) {
            Relocate(&node->mChildren[i]);
            RelocateNode(node->mChildren[i]);
        }
    }
    if (node->mItems != 0) {
        Relocate(&node->mItems);
        RelocateItemList(node->mItems, node->mItemNum);
    }
}

// 0x8044058C
void HcColliOctTreeReader::RelocateItemList(atn::ColliTreeItem** items, unsigned int num) {
    if (items == 0) {
        return;
    }
    for (unsigned int i = 0; i < num; i++, items++) {
        if (mIsSwapNeeded != 0) {
            WriteSwapped(*items, items);
        }
        Relocate(items);
    }
}

// Removed by the linker. Reconstructed from the guards of the num_put and numpunct facets in 0x804405CC, which a file
// only gets when it writes a number to a stream; the name and body are not proven. Which number it was is unknown.
void HcColliOctTreeReader::PrintItemNum(std::basic_ostream<char, std::char_traits<char> >& os) const {
    os << mItemNum;
}
