#ifndef HCCOLLIOBJECTREADER_H
#define HCCOLLIOBJECTREADER_H

#include "HcChunkFile.h"
#include "atn/ColliData.h"

// Reader of the files of ColliObject, sizeof 0x34 (0x8047239C). It corrects the byte order; the offsets in these files
// are all in the list that HcChunkFile works through. The names of the class, its members and the header are
// descriptive. The files begin with "@HCB", and the source stands between Gun.cpp and HomeButtonMenu.cpp.
class HcColliObjectReader {
public:
    explicit HcColliObjectReader(char* buffer);  // 0x8043F5C4
    ~HcColliObjectReader();                      // 0x8043F63C

    HcChunkFile mFile;                  // +0x00
    HC_COLLI_OBJECT* mObjectData;       // +0x20
    int mUnk24[4];                      // +0x24, not set by the constructor, never used

private:
    enum ChunkId {
        CHUNK_TRIANGLE = 0x205,
        CHUNK_MESH = 0x206,
        CHUNK_NODE = 0x207,
        CHUNK_OBJECT = 0x208,
        CHUNK_ATTRIBUTE = 0x209
    };

    void SwapChunks();                       // 0x8043F694, name descriptive: corrects the byte order of all chunks
    void SwapNode(atn::ColliNode* node);     // 0x8043F908, name descriptive: corrects the byte order

    // Inlined, the names are descriptive.
    void SwapTriangles(atn::ColliMeshTriangleData* triangles, unsigned int num);
    void SwapMesh(atn::ColliMesh* mesh);
    void SwapObjectData(HC_COLLI_OBJECT* data);
    void SwapAttributes(atn::ColliAttribute* attributes, unsigned int num);
};

#endif  // HCCOLLIOBJECTREADER_H
