// The name of the file is descriptive. The callback of ChunkFile and CalcCurveValue are in one file: the weak function
// of the callback (0x80472340) follows CalcCurveValue,
// and its constant (0x8078FBE0) stands before the one of HermitePS.
#include "atn/ChunkFile.h"

#include "atn/MathUtil.h"
#include "atn/ModelChunk.h"
#include "atn/AnimationChunk.h"
#include "atn/NodeChunk.h"
#include "atn/OccluderChunk.h"
#include "atn/SceneChunk.h"
#include "atn/TextureChunk.h"

#include <revolution/OS.h>

namespace atn {

// Sections of which only the pointers are known. The names are descriptive.
struct PrimitiveChunk {
    ChunkHeader mHeader;  // +0x00
    tns::BE<int> mUnk10[2];        // +0x10, never used
    tns::OffsetPtr<char> mUnk18;         // +0x18, only made a pointer
};

struct TextureMapChunk {
    ChunkHeader mHeader;  // +0x00
    tns::BE<int> mUnk10;           // +0x10, never used
    tns::OffsetPtr<char> mUnk14;         // +0x14, only made a pointer
};

inline void ChunkFile::FixStream(StreamChunk* stream) {
    FixPointer(stream->mName);
    FixPointer(stream->mDescriptor);
    FixPointer(stream->mPositions);
}

inline void ChunkFile::FixStreamDescriptor(StreamDescriptorChunk* descriptor) {
    FixPointer(descriptor->mAttributes);
}

inline void ChunkFile::FixSubMesh(SubMeshChunk* mesh) {
    FixPointer(mesh->mDisplayList);
}

inline void ChunkFile::FixPrimitive(PrimitiveChunk* primitive) {
    FixPointer(primitive->mUnk18);
}

inline void ChunkFile::FixNode(NodeChunk* node) {
    FixPointer(node->mName);
    FixPointer(node->mDisplayLists);
    FixPointer(node->mUserData);
}

inline void ChunkFile::FixTextureMap(TextureMapChunk* map) {
    FixPointer(map->mUnk14);
}

inline void ChunkFile::FixDisplayList(DisplayListChunk* list) {
    FixPointer(list->mData);
}

inline void ChunkFile::FixAnimation(AnimationChunk* motion) {
    FixPointer(motion->mNodes);
    for (int i = 0; i < motion->mNodeCount; i++) {
        FixPointer(motion->mNodes[i]);
    }
}

inline void ChunkFile::FixCamera(CameraChunk* camera) {
    FixPointer(camera->mName);
    AnimationCurve* curves = camera->mCurves;
    for (int i = 0; i < 15; i++) {
        FixPointer(curves[i].mValues);
    }
}

inline void ChunkFile::FixAmbientLight(AmbientLightChunk* light) {
    FixPointer(light->mName);
    AnimationCurve* curves = light->mCurves;
    for (int i = 0; i < 4; i++) {
        FixPointer(curves[i].mValues);
    }
}

inline void ChunkFile::FixLight(LightChunk* light) {
    FixPointer(light->mName);
    AnimationCurve* curves = light->mCurves;
    for (int i = 0; i < 17; i++) {
        FixPointer(curves[i].mValues);
    }
}

inline void ChunkFile::FixTexture(TextureChunk* texture) {
    FixPointer(texture->mUnk20);
    FixPointer(texture->mImage);
}

inline void ChunkFile::FixOccluder(OccluderChunk* occluder) {
    FixPointer(occluder->mParts);
    for (int i = 0; i < occluder->mPartCount; i++) {
        FixPointer(occluder->mParts[i]);
    }
}

inline void ChunkFile::FixOccluderPart(OccluderChunk::Part* part) {
    FixPointer(part->mName);
    FixPointer(part->mIndices);
}

ChunkFile::ChunkFile() : mBuffer(0) {}

void ChunkFile::Fix(char* buffer, unsigned int size, Callback callback, void* arg) {
    mBuffer = buffer;
    ChunkHeader* file = (ChunkHeader*)buffer;
    if (file->mType != 'fixd') {
        char* end = buffer + size;
        char* chunk = buffer + sizeof(ChunkHeader);
        while (chunk < end) {
            if ((uintptr_t)chunk % 16 != 0) {
                chunk += (16 - (uintptr_t)chunk) % 16;
            }
            char* next = FixSection((const ChunkHeader*)chunk, chunk);
            if (callback) {
                callback(arg, (const ChunkHeader*)chunk, chunk);
            }
            chunk = next;
        }
        file->mType = 'fixd';
    }
}

char* ChunkFile::FixSection(const ChunkHeader* header, char* data) {
    switch (header->mType) {
    case 'modl':
        FixModel(header, (ModelChunk*)data);
        break;
    case 'strm':
        FixStream((StreamChunk*)data);
        break;
    case 'sdsc':
        FixStreamDescriptor((StreamDescriptorChunk*)data);
        break;
    case 'mtrx':
        FixMatrices(header, (MatrixChunk*)data);
        break;
    case 'mesh':
        FixMesh(header, (MeshChunk*)data);
        break;
    case 'subm':
        FixSubMesh((SubMeshChunk*)data);
        break;
    case 'prim':
        FixPrimitive((PrimitiveChunk*)data);
        break;
    case 'node':
        FixNode((NodeChunk*)data);
        break;
    case 'data':
        FixUserData(header, (UserDataChunk*)data);
        break;
    case 'matr':
        FixMaterial(header, (MaterialChunk*)data);
        break;
    case 'tmap':
        FixTextureMap((TextureMapChunk*)data);
        break;
    case 'dlst':
        FixDisplayList((DisplayListChunk*)data);
        break;
    case 'anim':
        FixAnimation((AnimationChunk*)data);
        break;
    case 'anmn':
        FixAnimationNode(header, (AnimationNodeChunk*)data);
        break;
    case 'camr':
        FixCamera((CameraChunk*)data);
        break;
    case 'lita':
        FixAmbientLight((AmbientLightChunk*)data);
        break;
    case 'lite':
        FixLight((LightChunk*)data);
        break;
    case 'scen':
        FixScene(header, (SceneChunk*)data);
        break;
    case 'text':
        FixTexture((TextureChunk*)data);
        break;
    case 'loct':
    case 'locs':
        FixLocatorFile(header, (LocatorFile*)data);
        break;
    case 'omdl':
        FixOccluder((OccluderChunk*)data);
        break;
    case 'occl':
        FixOccluderPart((OccluderChunk::Part*)data);
        break;
    case 'occt':
        FixOccluderTree(header, (OccluderTree*)data);
        break;
    }
    return data + header->mSize;
}

// Keys of an AnimationCurve, with values in the fixed point format of the curve. The names are descriptive.
struct LinearKey {
    tns::BE<short> mFrame;  // +0x00
    tns::BE<short> mValue;  // +0x02
};

struct HermiteKey {
    tns::BE<short> mFrame;    // +0x00
    tns::BE<short> mValue;    // +0x02
    tns::BE<short> mTangent;  // +0x04
};

static inline float ReadFrame(const tns::BE<short>* frame) {
    return frame->get();
}

// Hermite interpolation between two keys. start and end point to a value and its tangent, both in the format of GQR6.
// The original does this with paired singles; the sums have the same order here.
static float HermitePS(const tns::BE<short>* start, const tns::BE<short>* end, float frame, float length) {
    float t = frame * __fres(length);
    float t2 = t * t;
    float t3 = t2 * t;
    float startValue = -3.0f * t2 + (2.0f * t3 + 1.0f);
    float startTangent = -2.0f * t2 + (t3 + t);
    float endValue = 3.0f * t2 + -2.0f * t3;
    float endTangent = -1.0f * t2 + t3;
    float value = ReadScaledValue(&end[0]) * endValue + ReadScaledValue(&start[0]) * startValue;
    float tangent = ReadScaledValue(&end[1]) * endTangent + ReadScaledValue(&start[1]) * startTangent;
    return value + tangent * length;
}

float CalcCurveValue(const AnimationCurve* curve, short* lastKey, float frame) {
    if (curve->mType == AnimationCurve::TYPE_CONSTANT) {
        return curve->mValues[0];
    }
    if (curve->mType == AnimationCurve::TYPE_LINEAR) {
        OSSetGQR6(OS_GQR_TYPE_S16, curve->mScale);
        const LinearKey* keys = (const LinearKey*)curve->mValues.get();
        int count = curve->mCount;
        if (frame <= ReadFrame(&keys[0].mFrame)) {
            return ReadScaledValue(&keys[0].mValue);
        }
        const LinearKey* last = &keys[count - 1];
        if (frame >= ReadFrame(&last->mFrame)) {
            return ReadScaledValue(&last->mValue);
        }
        if (*lastKey > count - 2 || *lastKey < 0) {
            *lastKey = 0;
        }
        if (frame < ReadFrame(&keys[*lastKey].mFrame)) {
            *lastKey = 0;
        }
        while (frame >= ReadFrame(&keys[*lastKey + 1].mFrame) && *lastKey < count - 1) {
            (*lastKey)++;
        }
        short next = *lastKey + 1;
        const LinearKey* a = &keys[*lastKey];
        const LinearKey* b = &keys[next];
        float start = ReadFrame(&a->mFrame);
        float end = ReadFrame(&b->mFrame);
        float startValue = ReadScaledValue(&a->mValue);
        float endValue = ReadScaledValue(&b->mValue);
        float length = end - start;
        float rate = (frame - start) / length;
        return endValue * rate + (1.0f - rate) * startValue;
    }
    if (curve->mType == AnimationCurve::TYPE_FRAMES) {
        OSSetGQR6(OS_GQR_TYPE_S16, curve->mScale);
        const tns::BE<short>* values = (const tns::BE<short>*)curve->mValues.get();
        if (frame < 0.0f) {
            return ReadScaledValue(values);
        }
        int key = (int)frame;
        if (key >= curve->mCount - 1) {
            return ReadScaledValue(values + curve->mCount - 1);
        }
        float rate = frame - (float)key;
        const tns::BE<short>* start = values + key;
        float startValue = ReadScaledValue(start);
        float endValue = ReadScaledValue(start + 1);
        return endValue * rate + (1.0f - rate) * startValue;
    }
    OSSetGQR6(OS_GQR_TYPE_S16, curve->mScale);
    const HermiteKey* keys = (const HermiteKey*)curve->mValues.get();
    int count = curve->mCount;
    if (frame <= ReadFrame(&keys[0].mFrame)) {
        return ReadScaledValue(&keys[0].mValue);
    }
    const HermiteKey* last = &keys[count - 1];
    if (frame >= ReadFrame(&last->mFrame)) {
        return ReadScaledValue(&last->mValue);
    }
    if (*lastKey > count - 2 || *lastKey < 0) {
        *lastKey = 0;
    }
    if (frame < ReadFrame(&keys[*lastKey].mFrame)) {
        *lastKey = 0;
    }
    while (frame >= ReadFrame(&keys[*lastKey + 1].mFrame) && *lastKey < count - 1) {
        (*lastKey)++;
    }
    short next = *lastKey + 1;
    const HermiteKey* a = &keys[*lastKey];
    const HermiteKey* b = &keys[next];
    float start = ReadFrame(&a->mFrame);
    float end = ReadFrame(&b->mFrame);
    return HermitePS(&a->mValue, &b->mValue, frame - start, end - start);
}

}  // namespace atn
