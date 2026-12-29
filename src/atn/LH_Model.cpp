#include "atn/LH_Model.h"

#include "atn/ChunkFile.h"
#include "atn/GraphicsDevice.h"
#include "atn/LoadModel.h"
#include "atn/Loader.h"
#include "atn/NodeChunk.h"
#include "atn/NodeMatrixParam.h"
#include "atn/OccluderChunk.h"

#include <revolution/MTX.h>
#include <string.h>

namespace atn {

// Callback of the file: keeps the sections that the game uses.
static inline void OnChunk(void* arg, const ChunkHeader* header, void* data) {
    LoadModel* core = (LoadModel*)arg;
    if (header->mType == 'modl') {
        core->mChunk = (ModelChunk*)data;
    }
    if (header->mType == 'omdl') {
        core->mOccluderChunk = (OccluderChunk*)data;
    } else if (header->mType == 'occt') {
        core->mOccluderTree = (OccluderTree*)data;
    }
}

LoadModel::~LoadModel() {
    for (unsigned int i = 0; i < mDescriptorNos.size(); i++) {
        GraphicsDevice::instance_->ReleaseVertexDescriptor(mDescriptorNos[i]);
    }
}

void LoadModel::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        SetState(LoadHandle::STATE_READY);
        char* buffer = mBuffer;
        ChunkFile file;
        file.Fix(buffer, mBufferSize, OnChunk, this);

        ModelChunk* chunk = mChunk;
        if (chunk != 0) {
            mInverseBind.Create(chunk->mNodeCount, MEMORY_TAG_6);
            NodeMatrixParam param(chunk, mInverseBind.GetData(), 0, ModelBase::NodeCallback(), 0, 0);
            Matrix3x4 matrix;
            matrix.SetIdentity();
            CalcNodeMatrices(&param, &matrix);
            for (unsigned int i = 0; i < mInverseBind.size(); i++) {
                mInverseBind[i].Invert();
            }

            int count = 0;
            for (int i = 0; i < mChunk->mNodeCount; i++) {
                if (mChunk->mNodes[i]->mMeshNum > 0) {
                    count++;
                }
            }
            if (count > 0) {
                mMeshNodes.Create(count, MEMORY_TAG_6);
                int num = 0;
                for (int i = 0; i < mChunk->mNodeCount; i++) {
                    if (mChunk->mNodes[i]->mMeshNum > 0) {
                        mMeshNodes[num] = i;
                        num++;
                    }
                }
            }
            SetupMeshes(chunk);
            for (int i = 0; i < mChunk->mMeshNum; i++) {
                const MeshChunk* mesh = mChunk->mMeshes[i];
                if (mesh->mColorNos[0] != -1 || mesh->mColorNos[1] != -1) {
                    mHasColors = 1;
                    break;
                }
            }
        }
    }
}

// Component type and size in bytes for each StreamFormat.
// 0x80755DB4, name descriptive: GXCompType by the type of the file
static const GXCompType sCompTypes[11] = {
    GX_S8, GX_S16, GX_U8, GX_U16, GX_F32, GX_RGB8, GX_RGBA8, GX_RGB565, GX_RGBA4, GX_RGBA6, GX_RGBX8,
};
// 0x80755DE0, name descriptive: bytes of a component by the type of the file
static const int sCompSizes[11] = {
    1, 2, 1, 2, 4, 3, 4, 2, 2, 3, 4,
};

static StreamArrayDesc MakeStreamArray(GXAttr attr, const StreamChunk* stream, unsigned int stride) {
    return StreamArrayDesc{ attr, stream->mPositions, stride, stream->mCount * stride };
}

void LoadModel::SetupMeshes(ModelChunk* chunk) {
    mDescriptorNos.Create(chunk->mMeshNum, MEMORY_TAG_6, 0);

    for (int i = 0; i < chunk->mMeshNum; i++) {
        GXVtxAttrFmtList formats[GX_VA_MAX_ATTR + 1];
        for (int j = 0; j < GX_VA_MAX_ATTR + 1; j++) {
            GXVtxAttrFmtList attribute = { GX_VA_NULL, (GXCompCnt)0, (GXCompType)0, 0 };
            formats[j] = attribute;
        }

        GXVtxDescList types[GX_VA_MAX_ATTR + 1];
        for (int j = 0; j < GX_VA_MAX_ATTR + 1; j++) {
            types[j].attr = GX_VA_NULL;
            types[j].type = GX_NONE;
        }

        MeshChunk* mesh = chunk->mMeshes[i];
        // On the Wii the meshes of version 2 used the list in the file, with the addresses of the data put into it. These
        // do not fit there, so all meshes have their list in mStreamArrays.
        if (i == 0) {
            mStreamArrays.Create(chunk->mMeshNum, MEMORY_TAG_6);
        }
        if (mesh->mHeader.mVersion >= 2) {
            StreamArrayDesc* arrays = mStreamArrays[i].mArrays;
            for (int j = 0; j < GX_VA_MAX_ATTR + 1; j++) {
                arrays[j] = StreamArrayDesc{ GX_VA_NULL, 0, 0, 0 };
            }
            int idx = 0;
            auto addArray = [&](int streamNo) {
                if (streamNo != -1) {
                    const StreamArrayRecord& record = mesh->mArrays[idx];
                    arrays[idx] = MakeStreamArray(record.mAttr, chunk->mStreams[streamNo], record.mStride);
                    idx++;
                }
            };
            addArray(mesh->mPositionNo);
            addArray(mesh->mNormalNo);
            for (int j = 0; j < 2; j++) {
                addArray(mesh->mColorNos[j]);
            }
            for (int j = 0; j < 8; j++) {
                addArray(mesh->mTexCoordNos[j]);
            }
        } else {
            StreamArrayDesc* arrays = mStreamArrays[i].mArrays;
            for (int j = 0; j < GX_VA_MAX_ATTR + 1; j++) {
                StreamArrayDesc empty = { GX_VA_NULL, 0, 0, 0 };
                arrays[j] = empty;
            }
            int idx = 0;
            if (mesh->mPositionNo != -1) {
                StreamChunk* stream = chunk->mStreams[mesh->mPositionNo];
                const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
                GXCompType compType = sCompTypes[attribute->mFormat];
                unsigned int stride = sCompSizes[attribute->mFormat] * 3;
                formats[idx] = GXVtxAttrFmtList{ GX_VA_POS, GX_POS_XYZ, compType,
                                                 static_cast<u8>(attribute->mFraction) };
                arrays[idx] = MakeStreamArray(GX_VA_POS, stream, stride);
                idx++;
            }
            if (mesh->mNormalNo != -1) {
                StreamChunk* stream = chunk->mStreams[mesh->mNormalNo];
                const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
                GXCompType compType = sCompTypes[attribute->mFormat];
                unsigned int stride = sCompSizes[attribute->mFormat] * 3;
                formats[idx] = GXVtxAttrFmtList{ GX_VA_NRM, GX_NRM_XYZ, compType,
                                                 static_cast<u8>(attribute->mFraction) };
                arrays[idx] = MakeStreamArray(GX_VA_NRM, stream, stride);
                idx++;
            }
            for (int j = 0; j < 2; j++) {
                if (mesh->mColorNos[j] != -1) {
                    StreamChunk* stream = chunk->mStreams[mesh->mColorNos[j]];
                    const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
                    int format = attribute->mFormat;
                    formats[idx] = GXVtxAttrFmtList{ (GXAttr)(GX_VA_CLR0 + j), GX_CLR_RGBA,
                                                       sCompTypes[format], static_cast<u8>(attribute->mFraction) };
                    arrays[idx] = MakeStreamArray((GXAttr)(GX_VA_CLR0 + j), stream, sCompSizes[format]);
                    idx++;
                }
            }
            for (int j = 0; j < 8; j++) {
                if (mesh->mTexCoordNos[j] != -1) {
                    StreamChunk* stream = chunk->mStreams[mesh->mTexCoordNos[j]];
                    const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
                    int format = attribute->mFormat;
                    formats[idx] = GXVtxAttrFmtList{ (GXAttr)(GX_VA_TEX0 + j), GX_TEX_ST,
                                                       sCompTypes[format], static_cast<u8>(attribute->mFraction) };
                    arrays[idx] = MakeStreamArray((GXAttr)(GX_VA_TEX0 + j), stream, sCompSizes[format] * 2);
                    idx++;
                }
            }
            StreamArrayDesc endArr = { GX_VA_NULL, 0, 0, 0 };
            arrays[idx] = endArr;
        }

        StreamDescriptorChunk* desc = mesh->mDescriptor;
        for (int j = 0; j < desc->mAttributeNum; j++) {
            GXAttrType attrType = desc->mAttributes[j].mFormat == STREAM_FORMAT_U8 ? GX_INDEX8 : GX_INDEX16;
            switch (desc->mAttributes[j].mType) {
            case STREAM_TYPE_MATRIX_INDEX:
                types[j].attr = GX_VA_PNMTXIDX;
                types[j].type = GX_DIRECT;
                break;
            case STREAM_TYPE_TEXCOORD_MATRIX_INDEX:
                types[j].attr = (GXAttr)(GX_VA_TEX0MTXIDX + desc->mAttributes[j].mIndex);
                types[j].type = GX_DIRECT;
                break;
            case STREAM_TYPE_POSITION:
                types[j].attr = GX_VA_POS;
                types[j].type = attrType;
                break;
            case STREAM_TYPE_NORMAL:
                types[j].attr = GX_VA_NRM;
                types[j].type = attrType;
                break;
            case STREAM_TYPE_TEXCOORD:
                types[j].attr = (GXAttr)(GX_VA_TEX0 + desc->mAttributes[j].mIndex);
                types[j].type = attrType;
                break;
            case STREAM_TYPE_COLOR:
                types[j].attr = (GXAttr)(GX_VA_CLR0 + desc->mAttributes[j].mIndex);
                types[j].type = attrType;
                break;
            }
        }

        int fmtIdx = 0;
        if (mesh->mPositionNo != -1) {
            StreamChunk* stream = chunk->mStreams[mesh->mPositionNo];
            const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
            formats[fmtIdx] =
                GXVtxAttrFmtList{GX_VA_POS, GX_POS_XYZ, sCompTypes[attribute->mFormat],
                                 static_cast<u8>(attribute->mFraction)};
            fmtIdx++;
        }
        if (mesh->mNormalNo != -1) {
            StreamChunk* stream = chunk->mStreams[mesh->mNormalNo];
            const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
            formats[fmtIdx] =
                GXVtxAttrFmtList{GX_VA_NRM, GX_NRM_XYZ, sCompTypes[attribute->mFormat],
                                 static_cast<u8>(attribute->mFraction)};
            fmtIdx++;
        }
        for (int j = 0; j < 2; j++) {
            if (mesh->mColorNos[j] != -1) {
                StreamChunk* stream = chunk->mStreams[mesh->mColorNos[j]];
                const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
                formats[fmtIdx] = GXVtxAttrFmtList{ (GXAttr)(GX_VA_CLR0 + j), GX_CLR_RGBA,
                                                      sCompTypes[attribute->mFormat],
                                                      static_cast<u8>(attribute->mFraction) };
                fmtIdx++;
            }
        }
        for (int j = 0; j < 8; j++) {
            if (mesh->mTexCoordNos[j] != -1) {
                StreamChunk* stream = chunk->mStreams[mesh->mTexCoordNos[j]];
                const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
                formats[fmtIdx] = GXVtxAttrFmtList{ (GXAttr)(GX_VA_TEX0 + j), GX_TEX_ST,
                                                      sCompTypes[attribute->mFormat],
                                                      static_cast<u8>(attribute->mFraction) };
                fmtIdx++;
            }
        }
        GXVtxAttrFmtList endFmt = { GX_VA_NULL, (GXCompCnt)0, (GXCompType)0, 0 };
        formats[fmtIdx] = endFmt;

        types[desc->mAttributeNum].attr = GX_VA_NULL;
        types[desc->mAttributeNum].type = GX_NONE;
        mDescriptorNos[i] = GraphicsDevice::Order()->AddVertexDescriptor(VertexDescriptor(types, formats));
    }
}

ModelChunk* LH_Model::GetChunk() const {
    return mCore != 0 ? ((LoadModel*)mCore)->mChunk : 0;
}

void LH_Model::LoadRequest(const char* name) {
    char nameBuffer[264];
    const char* targetName = name;
    const char* dot = strstr(name, ".");
    if (dot == 0) {
        unsigned int length = strlen(name);
        memcpy(nameBuffer, name, length);
        nameBuffer[length] = 0;
        strcat(nameBuffer, ".model");
        targetName = nameBuffer;
    } else if (strcmp(dot, ".model") != 0 && strcmp(dot, ".shader") != 0) {
        unsigned int length = dot - name;
        memcpy(nameBuffer, name, length);
        nameBuffer[length] = 0;
        strcat(nameBuffer, ".model");
        targetName = nameBuffer;
    }
    Release();
    mCore = Loader::sInstance->Request<LoadModel>(targetName, 1);
}

Matrix3x4* LH_Model::GetInverseBind() const {
    return mCore != 0 ? ((LoadModel*)mCore)->mInverseBind.GetData() : 0;
}

const StreamArrayDesc* LH_Model::GetStreamArrays(int meshNo) const {
    return mCore != 0 ? ((LoadModel*)mCore)->mStreamArrays[meshNo].mArrays : 0;
}

const VertexDescriptor* LH_Model::GetVertexDescriptor(int meshNo) const {
    return GraphicsDevice::instance_->mDescriptors[((LoadModel*)mCore)->mDescriptorNos[meshNo]].mDescriptor;
}

const OccluderChunk* LH_Model::GetOccluder() const {
    return mCore != 0 ? ((LoadModel*)mCore)->mOccluderChunk : 0;
}

const OccluderTree* LH_Model::GetOccluderTree() const {
    return mCore != 0 ? ((LoadModel*)mCore)->mOccluderTree : 0;
}

short* LH_Model::GetMeshNodes() const {
    return mCore != 0 ? ((LoadModel*)mCore)->mMeshNodes.GetData() : 0;
}

unsigned int LH_Model::GetMeshNodeNum() const {
    return mCore != 0 ? ((LoadModel*)mCore)->mMeshNodes.size() : 0;
}

int LH_Model::HasColors() const {
    return mCore != 0 ? ((LoadModel*)mCore)->mHasColors : 0;
}

} // namespace atn
