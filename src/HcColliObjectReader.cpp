#include "HcColliObjectReader.h"

// All names but the addresses are descriptive, also that of the file (see the header).

static const char sMagic[] = "@HCB";

// 0x8043F5C4
HcColliObjectReader::HcColliObjectReader(char* buffer) : mFile(buffer, *(const unsigned int*)sMagic), mObjectData(0) {
    if (mFile.IsSwapped() != 0) {
        SwapChunks();
    }
    const ChunkEntry* entry = mFile.FindChunk(CHUNK_OBJECT, 0);
    if (entry != 0) {
        mObjectData = (HC_COLLI_OBJECT*)entry->GetData();
    }
}

// 0x8043F63C
HcColliObjectReader::~HcColliObjectReader() {}

inline void HcColliObjectReader::SwapTriangles(atn::ColliMeshTriangleData* triangles, unsigned int num) {
    for (unsigned int i = 0; i < num; i++, triangles++) {
        for (int j = 0; j < 3; j++) {
            WriteSwapped(triangles->mVertex0[j], &triangles->mVertex0[j]);
            WriteSwapped(triangles->mVertex1[j], &triangles->mVertex1[j]);
            WriteSwapped(triangles->mVertex2[j], &triangles->mVertex2[j]);
            WriteSwapped(triangles->mNormal[j], &triangles->mNormal[j]);
            WriteSwapped(triangles->mCenter[j], &triangles->mCenter[j]);
        }
        WriteSwapped(triangles->mRadius, &triangles->mRadius);
    }
}

inline void HcColliObjectReader::SwapMesh(atn::ColliMesh* mesh) {
    WriteSwapped(mesh->mUnk00, &mesh->mUnk00);
    WriteSwapped(mesh->mTriangleNum, &mesh->mTriangleNum);
    WriteSwapped(mesh->mRadius, &mesh->mRadius);
    for (int i = 0; i < 3; i++) {
        WriteSwapped(mesh->mCenter[i], &mesh->mCenter[i]);
    }
}

inline void HcColliObjectReader::SwapObjectData(HC_COLLI_OBJECT* data) {
    WriteSwapped(data->mUnk00, &data->mUnk00);
    WriteSwapped(data->mUnk04, &data->mUnk04);
    WriteSwapped(data->mNodeIdNum, &data->mNodeIdNum);
}

inline void HcColliObjectReader::SwapAttributes(atn::ColliAttribute* attributes, unsigned int num) {
    for (unsigned int i = 0; i < num; i++, attributes++) {
        WriteSwapped(attributes->mId, &attributes->mId);
        WriteSwapped(attributes->mFlags, &attributes->mFlags);
        WriteSwapped(attributes->mColor, &attributes->mColor);
        for (int j = 0; j < sizeof(attributes->mField0C) / sizeof(attributes->mField0C[0]); j++) {
            WriteSwapped(attributes->mField0C[j], &attributes->mField0C[j]);
        }
    }
}

// 0x8043F694
void HcColliObjectReader::SwapChunks() {
    ChunkEntry* entry = mFile.mDirectory->mEntries;
    unsigned int num = mFile.GetChunkNum();
    for (unsigned int i = 0; i < num; i++, entry++) {
        switch (entry->mId) {
            case CHUNK_TRIANGLE:
                SwapTriangles((atn::ColliMeshTriangleData*)entry->GetData(),
                              entry->mSize / sizeof(atn::ColliMeshTriangleData));
                break;
            case CHUNK_MESH:
                SwapMesh((atn::ColliMesh*)entry->GetData());
                break;
            case CHUNK_NODE:
                SwapNode((atn::ColliNode*)entry->GetData());
                break;
            case CHUNK_OBJECT:
                SwapObjectData((HC_COLLI_OBJECT*)entry->GetData());
                break;
            case CHUNK_ATTRIBUTE:
                SwapAttributes((atn::ColliAttribute*)entry->GetData(), entry->mSize / sizeof(atn::ColliAttribute));
                break;
        }
    }
}

// 0x8043F908
void HcColliObjectReader::SwapNode(atn::ColliNode* node) {
    WriteSwapped(node->mId, &node->mId);
    WriteSwapped(node->mUnk04, &node->mUnk04);
    WriteSwapped(node->mFlags, &node->mFlags);
    for (int i = 0; i < 3; i++) {
        WriteSwapped(node->mTranslation[i], &node->mTranslation[i]);
        WriteSwapped(node->mScale[i], &node->mScale[i]);
        WriteSwapped(node->mBoxMin[i], &node->mBoxMin[i]);
        WriteSwapped(node->mBoxMax[i], &node->mBoxMax[i]);
    }
    for (int i = 0; i < 4; i++) {
        WriteSwapped(node->mRotation[i], &node->mRotation[i]);
    }
}
