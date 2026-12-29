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

// TODO(M1): all functions here patch pointers into fields of the file that have 32 bits, see ChunkFile::FixPointer. Two
// also expect the elements right behind a structure: FixAnimationNode (node + 1) and FixLocatorFile (file + 1).

namespace atn {

// Value that the user gave to a node. The name is in LastWorld_tools.rso, assigned by elimination.
struct UserDataEntry {
    int mUnk00;     // +0x00, never used
    char* mUnk04;   // +0x04, only made a pointer
    int mUnk08[2];  // +0x08, never used
    char* mUnk10;   // +0x10, only made a pointer
};

// All values of a node. The class name is in LastWorld_tools.rso, the names of the members are descriptive.
struct UserDataChunk {
    ChunkHeader mHeader;        // +0x00
    int mCount;                 // +0x10
    UserDataEntry mEntries[1];  // +0x14: mCount entries
};

void ChunkFile::FixAnimationNode(const ChunkHeader* header, AnimationNodeChunk* node) {
    node->mName = FixPointer(node->mName);
    node->mCurves = (AnimationCurve*)(node + 1);
    int count = 0;
    for (int i = 0; i < 3; i++) {
        if (node->mFlags & (1 << i)) {
            count += 3;
        }
    }
    for (int i = 0; i < count; i++) {
        node->GetCurve(i)->mValues = FixPointer(node->GetCurve(i)->mValues);
    }
}

void ChunkFile::FixScene(const ChunkHeader* header, SceneChunk* scene) {
    scene->mCameras = FixPointer(scene->mCameras);
    for (int i = 0; i < scene->mCameraNum; i++) {
        scene->mCameras[i] = FixPointer(scene->mCameras[i]);
    }
    scene->mAmbientLights = FixPointer(scene->mAmbientLights);
    for (int i = 0; i < scene->mAmbientLightNum; i++) {
        scene->mAmbientLights[i] = FixPointer(scene->mAmbientLights[i]);
    }
    scene->mLights = FixPointer(scene->mLights);
    for (int i = 0; i < scene->mLightNum; i++) {
        scene->mLights[i] = FixPointer(scene->mLights[i]);
    }
}

inline void ChunkFile::FixLocator(LocatorNode* locator) const {
    locator->mName = FixUnaligned(locator->mName);
    locator->mParam = FixUnaligned(locator->mParam);
    for (int j = 0; j < locator->mParamNum; j++) {
        locator->mParam[j].mText = FixUnaligned(locator->mParam[j].mText);
    }
}

void ChunkFile::FixLocatorFile(const ChunkHeader* header, LocatorFile* file) {
    bool isLocs = header->mType == LocatorFile::KIND_LOCS;
    file->mLocators = (LocatorNode*)(file + 1);
    file->mTextureName = FixUnaligned(file->mTextureName);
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
    tree->mNodes = FixPointer(tree->mNodes);
    tree->mIndices = FixPointer(tree->mIndices);
    tree->mPositions = FixPointer(tree->mPositions);
}

void ChunkFile::FixModel(const ChunkHeader* header, ModelChunk* model) {
    model->mStreams = FixPointer(model->mStreams);
    for (int i = 0; i < model->mVertexCount; i++) {
        model->mStreams[i] = FixPointer(model->mStreams[i]);
    }
    model->mMaterials = FixPointer(model->mMaterials);
    if (model->mMaterials != 0) {
        for (int i = 0; i < model->mMaterialCount; i++) {
            model->mMaterials[i] = FixPointer(model->mMaterials[i]);
        }
    }
    for (int i = 0; i < model->mMaterialCount; i++) {
        model->mMaterialNames[i].name = FixUnaligned(model->mMaterialNames[i].name);
    }
    model->mMatrixChunk = FixPointer(model->mMatrixChunk);
    model->mMeshes = FixPointer(model->mMeshes);
    for (int i = 0; i < model->mMeshNum; i++) {
        model->mMeshes[i] = FixPointer(model->mMeshes[i]);
    }
    model->mNodes = FixPointer(model->mNodes);
    model->mNodeCRCTable = FixPointer(model->mNodeCRCTable);
    for (int i = 0; i < model->mNodeCount; i++) {
        model->mNodes[i] = FixPointer(model->mNodes[i]);
    }
}

void ChunkFile::FixMatrices(const ChunkHeader* header, MatrixChunk* matrices) {
    matrices->mWeight1s = FixPointer(matrices->mWeight1s);
    matrices->mWeight2s = FixPointer(matrices->mWeight2s);
    matrices->mWeight3s = FixPointer(matrices->mWeight3s);
    matrices->mWeight4s = FixPointer(matrices->mWeight4s);
}

void ChunkFile::FixMesh(const ChunkHeader* header, MeshChunk* mesh) {
    mesh->mName = FixPointer(mesh->mName);
    mesh->mDescriptor = FixPointer(mesh->mDescriptor);
    mesh->mSubMeshes = FixPointer(mesh->mSubMeshes);
    for (int i = 0; i < mesh->mSubMeshNum; i++) {
        mesh->mSubMeshes[i] = FixPointer(mesh->mSubMeshes[i]);
    }
    if (mesh->mHeader.mVersion >= 2) {
        mesh->mArrays = FixPointer(mesh->mArrays);
    }
}

void ChunkFile::FixUserData(const ChunkHeader* header, UserDataChunk* data) {
    UserDataEntry* entries = data->mEntries;
    for (int i = 0; i < data->mCount; i++) {
        entries[i].mUnk04 = FixPointer(entries[i].mUnk04);
        entries[i].mUnk10 = FixPointer(entries[i].mUnk10);
    }
}

void ChunkFile::FixMaterial(const ChunkHeader* header, MaterialChunk* material) {
    material->mName = FixPointer(material->mName);
    material->mTexMaps = FixPointer(material->mTexMaps);
    for (int i = 0; i < material->mTexMapNum; i++) {
        material->mTexMaps[i] = FixPointer(material->mTexMaps[i]);
    }
    material->mTexCoords = FixPointer(material->mTexCoords);
    for (int i = 0; i < material->mTexCoordNum; i++) {
        material->mTexCoords[i] = FixPointer(material->mTexCoords[i]);
    }
    material->mTexMatrices = FixPointer(material->mTexMatrices);
    for (int i = 0; i < material->mTexMatrixNum; i++) {
        material->mTexMatrices[i] = FixPointer(material->mTexMatrices[i]);
    }
    material->mTextureNames = FixPointer(material->mTextureNames);
    for (int i = 0; i < material->mTextureNameNum; i++) {
        material->mTextureNames[i] = FixPointer(material->mTextureNames[i]);
    }
}

}  // namespace atn
