// Second part of atn::ChunkFile: turns the offsets of the larger sections into pointers. The name of the file is
// descriptive. It is not the file of ChunkFile::FixSection: with the inline functions that both use, the compiler would
// inline 0x804707D4, 0x80470C20, 0x80470FA4, 0x80471078 and 0x804711B0 there.
#include "atn/ChunkFile.h"

#include "atn/LocatorFile.h"
#include "atn/Material.h"
#include "atn/ModelChunk.h"
#include "atn/AnimationChunk.h"
#include "atn/OccluderChunk.h"
#include "atn/SceneChunk.h"

// The elements of an AnimationNodeChunk and of a LocatorFile stand right behind the structure.

namespace atn {

// Value that the user gave to a node. The name is in LastWorld_tools.rso, assigned by elimination.
struct UserDataEntry {
    tns::BE<int> mUnk00;     // +0x00, never used
    tns::OffsetPtr<char> mUnk04;   // +0x04, only made a pointer
    tns::BE<int> mUnk08[2];  // +0x08, never used
    tns::OffsetPtr<char> mUnk10;   // +0x10, only made a pointer
};

// All values of a node. The class name is in LastWorld_tools.rso, the names of the members are descriptive.
struct UserDataChunk {
    ChunkHeader mHeader;        // +0x00
    tns::BE<int> mCount;                 // +0x10
    UserDataEntry mEntries[1];  // +0x14: mCount entries
};

void ChunkFile::FixAnimationNode(const ChunkHeader* header, AnimationNodeChunk* node) {
    FixPointer(node->mName);
    node->mCurves.set((AnimationCurve*)(node + 1));
    int count = 0;
    for (int i = 0; i < 3; i++) {
        if (node->mFlags & (1 << i)) {
            count += 3;
        }
    }
    for (int i = 0; i < count; i++) {
        FixPointer(node->GetCurve(i)->mValues);
    }
}

void ChunkFile::FixScene(const ChunkHeader* header, SceneChunk* scene) {
    FixPointer(scene->mCameras);
    for (int i = 0; i < scene->mCameraNum; i++) {
        FixPointer(scene->mCameras[i]);
    }
    FixPointer(scene->mAmbientLights);
    for (int i = 0; i < scene->mAmbientLightNum; i++) {
        FixPointer(scene->mAmbientLights[i]);
    }
    FixPointer(scene->mLights);
    for (int i = 0; i < scene->mLightNum; i++) {
        FixPointer(scene->mLights[i]);
    }
}

inline void ChunkFile::FixLocator(LocatorNode* locator) const {
    FixUnaligned(locator->mName);
    FixUnaligned(locator->mParam);
    for (int j = 0; j < locator->mParamNum; j++) {
        FixUnaligned(locator->mParam[j].mText);
    }
}

void ChunkFile::FixLocatorFile(const ChunkHeader* header, LocatorFile* file) {
    bool isLocs = header->mType == LocatorFile::KIND_LOCS;
    file->mLocators.set((LocatorNode*)(file + 1));
    FixUnaligned(file->mTextureName);
    if (isLocs) {
        for (int i = 0; i < file->mCount; i++) {
            FixLocator(file->GetLocator(i, true));
        }
    } else {
        for (int i = 0; i < file->mCount; i++) {
            FixLocator(file->GetLocator(i));
        }
    }
}

void ChunkFile::FixOccluderTree(const ChunkHeader* header, OccluderTree* tree) {
    FixPointer(tree->mNodes);
    FixPointer(tree->mIndices);
    FixPointer(tree->mPositions);
}

void ChunkFile::FixModel(const ChunkHeader* header, ModelChunk* model) {
    FixPointer(model->mStreams);
    for (int i = 0; i < model->mVertexCount; i++) {
        FixPointer(model->mStreams[i]);
    }
    FixPointer(model->mMaterials);
    if (model->mMaterials != 0) {
        for (int i = 0; i < model->mMaterialCount; i++) {
            FixPointer(model->mMaterials[i]);
        }
    }
    for (int i = 0; i < model->mMaterialCount; i++) {
        FixUnaligned(model->mMaterialNames[i].name);
    }
    FixPointer(model->mMatrixChunk);
    FixPointer(model->mMeshes);
    for (int i = 0; i < model->mMeshNum; i++) {
        FixPointer(model->mMeshes[i]);
    }
    FixPointer(model->mNodes);
    FixPointer(model->mNodeCRCTable);
    for (int i = 0; i < model->mNodeCount; i++) {
        FixPointer(model->mNodes[i]);
    }
}

void ChunkFile::FixMatrices(const ChunkHeader* header, MatrixChunk* matrices) {
    FixPointer(matrices->mWeight1s);
    FixPointer(matrices->mWeight2s);
    FixPointer(matrices->mWeight3s);
    FixPointer(matrices->mWeight4s);
}

void ChunkFile::FixMesh(const ChunkHeader* header, MeshChunk* mesh) {
    FixPointer(mesh->mName);
    FixPointer(mesh->mDescriptor);
    FixPointer(mesh->mSubMeshes);
    for (int i = 0; i < mesh->mSubMeshNum; i++) {
        FixPointer(mesh->mSubMeshes[i]);
    }
    if (mesh->mHeader.mVersion >= 2) {
        FixPointer(mesh->mArrays);
    }
}

void ChunkFile::FixUserData(const ChunkHeader* header, UserDataChunk* data) {
    UserDataEntry* entries = data->mEntries;
    for (int i = 0; i < data->mCount; i++) {
        FixPointer(entries[i].mUnk04);
        FixPointer(entries[i].mUnk10);
    }
}

void ChunkFile::FixMaterial(const ChunkHeader* header, MaterialChunk* material) {
    FixPointer(material->mName);
    FixPointer(material->mTexMaps);
    for (int i = 0; i < material->mTexMapNum; i++) {
        FixPointer(material->mTexMaps[i]);
    }
    FixPointer(material->mTexCoords);
    for (int i = 0; i < material->mTexCoordNum; i++) {
        FixPointer(material->mTexCoords[i]);
    }
    FixPointer(material->mTexMatrices);
    for (int i = 0; i < material->mTexMatrixNum; i++) {
        FixPointer(material->mTexMatrices[i]);
    }
    FixPointer(material->mTextureNames);
    for (int i = 0; i < material->mTextureNameNum; i++) {
        FixPointer(material->mTextureNames[i]);
    }
}

}  // namespace atn
