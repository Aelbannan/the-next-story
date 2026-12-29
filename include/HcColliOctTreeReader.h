#ifndef HCCOLLIOCTTREEREADER_H
#define HCCOLLIOCTTREEREADER_H

#include "HcChunkFile.h"
#include "atn/ColliData.h"
#include "std/ostream.h"

// Reader of the files of ColliTree, sizeof 0x34 (0x80472CDC). It corrects the byte order, also of the offsets
// (see ChunkPointer). The names of the class, its members and the header are descriptive.
// The files begin with "@HOC".
class HcColliOctTreeReader {
public:
    explicit HcColliOctTreeReader(char* buffer);  // 0x8043FA08
    ~HcColliOctTreeReader();                      // 0x8043FE90

    void PrintItemNum(std::basic_ostream<char, std::char_traits<char> >& os) const;  // removed by the linker

    HcChunkFile mFile;              // +0x00
    HC_COLLI_OCT_TREE_IMAGE* mTreeData;  // +0x20
    atn::ColliTreeItem* mItems;     // +0x24
    unsigned int mItemNum;          // +0x28
    int mIsOffsetSwapped;           // +0x2C, the offsets have the byte order of the other numbers
    int mIsSwapNeeded;              // +0x30

private:
    enum ChunkId {
        CHUNK_TREE = 0x200,
        CHUNK_NODE = 0x201,
        CHUNK_ITEM = 0x203,
        CHUNK_ATTRIBUTE = 0x204
    };

    void SwapChunks();                        // 0x8043FEE8, name descriptive: corrects the byte order of all chunks
    void SwapNode(atn::ColliTreeNode* node);  // 0x80440184, name descriptive: corrects the byte order
    // 0x80440280, name descriptive: corrects the byte order
    void SwapItems(atn::ColliTreeItemData* items, unsigned int num);
    void RelocateNode(atn::ColliTreeNode* node);  // 0x80440360, name descriptive: offsets of the node and its children
    // 0x8044058C, name descriptive: offsets of the list
    void RelocateItemList(ChunkPointer<atn::ColliTreeItem>* items, unsigned int num);

    void SwapTree(HC_COLLI_OCT_TREE_IMAGE* tree);
    void SwapAttributes(atn::ColliAttribute* attributes, unsigned int num);
    void RelocateTree(HC_COLLI_OCT_TREE_IMAGE* tree);
    void RelocateItems(atn::ColliTreeItem* items, unsigned int num);
    void RelocateChunks();
};

#endif  // HCCOLLIOCTTREEREADER_H
