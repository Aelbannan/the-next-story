#pragma once
#ifndef ATN_OCCLUDERCHUNK_H
#define ATN_OCCLUDERCHUNK_H

#include "atn/AABB.h"
#include "atn/ChunkHeader.h"

namespace atn {

// Vertices of a model file and the parts that LayerOcclusionCPU reads. The names of the types with Stream are in
// LastWorld_tools.rso, assigned by the four letters of the sections ('strm' and 'sdsc') and by elimination; the other
// names are descriptive. Only the members used so far are listed.

// What a list of vertex data is.
enum StreamType {
    STREAM_TYPE_POSITION,
    STREAM_TYPE_NORMAL,
    STREAM_TYPE_TEXCOORD,
    STREAM_TYPE_COLOR,
    STREAM_TYPE_MATRIX_INDEX,          // of the positions and normals
    STREAM_TYPE_TEXCOORD_MATRIX_INDEX
};

// Type of the numbers; the size and the GXCompType of each one are in LH_Model.cpp.
enum StreamFormat {
    STREAM_FORMAT_S8,
    STREAM_FORMAT_S16,
    STREAM_FORMAT_U8,
    STREAM_FORMAT_U16,
    STREAM_FORMAT_F32,
    STREAM_FORMAT_RGB8,
    STREAM_FORMAT_RGBA8,
    STREAM_FORMAT_RGB565,
    STREAM_FORMAT_RGBA4,
    STREAM_FORMAT_RGBA6,
    STREAM_FORMAT_RGBX8
};

// How one attribute is stored, sizeof 0x1C.
struct StreamAttribute {
    unsigned char mUnk00[4];  // +0x00, never used
    tns::BE<StreamType> mType;         // +0x04
    tns::BE<int> mIndex;               // +0x08: number of the color or of the texture coordinates
    tns::BE<StreamFormat> mFormat;     // +0x0C: of the data, or of the numbers in a display list
    unsigned char mUnk10[4];    // +0x10, never used
    tns::BE<int> mFraction;              // +0x14: bits behind the point
    unsigned char mUnk18[4];          // +0x18, never used
};

// The attributes of the vertices of a mesh (MeshChunk) or of one list of vertex data (StreamChunk).
struct StreamDescriptorChunk {
    ChunkHeader mHeader;           // +0x00
    unsigned char mUnk10[8];       // +0x10, never used
    tns::BE<int> mAttributeNum;             // +0x18
    tns::OffsetPtr<StreamAttribute> mAttributes;  // +0x1C
};

// One list of vertex data, element of ModelChunk::mStreams.
class StreamChunk {
public:
    ChunkHeader mHeader;                   // +0x00
    tns::OffsetPtr<const char> mName;                     // +0x10
    tns::OffsetPtr<const StreamDescriptorChunk> mDescriptor;  // +0x14
    tns::BE<int> mCount;                   // +0x18, name descriptive: elements in the list; the Wii never used it
    tns::OffsetPtr<const unsigned char> mPositions;       // +0x1C
};

// Triangles that hide what is behind them, LoadModel +0x60 (0x800B4694).
class OccluderChunk {
public:
    struct Part {
        ChunkHeader mHeader;             // +0x00
        tns::OffsetPtr<const char> mName;               // +0x10
        tns::BE<int> mNodeNo;                     // +0x14: node that moves it, -1 for none
        tns::BE<int> mMeshNo;                     // +0x18: mesh with the vertices
        tns::BE<int> mIndexCount;                 // +0x1C
        tns::OffsetPtr<const tns::BE<unsigned short>> mIndices;  // +0x20
    };

    ChunkHeader mHeader;         // +0x00
    tns::BE<int> mPartCount;              // +0x10
    tns::OffsetPtr<tns::OffsetPtr<Part>> mParts;               // +0x14
};

// The same as a tree of boxes in the world, for maps, LoadModel +0x64 (0x800B448C).
class OccluderTree {
public:
    struct BEAABB {
        operator AABB() const {
            AABB box;
            box.mMin = mMin;
            box.mMax = mMax;
            return box;
        }

        BEVector3 mMin;  // +0x00
        BEVector3 mMax;  // +0x0C
    };

    struct Node {
        BEAABB mBox;                   // +0x00
        tns::BE<short> mChildren[4];          // +0x18: numbers of the nodes, -1 for none
        tns::BE<unsigned short> mStart;       // +0x20: triangles of the node and all below it
        tns::BE<unsigned short> mCount;       // +0x22
        tns::BE<unsigned short> mOwnStart;    // +0x24: triangles that belong to none of the children
        tns::BE<unsigned short> mOwnCount;    // +0x26
    };

    ChunkHeader mHeader;              // +0x00
    unsigned char mUnk10[4];          // +0x10, never used
    tns::OffsetPtr<Node> mNodes;                     // +0x14
    unsigned char mUnk18[4];          // +0x18, never used
    tns::OffsetPtr<const tns::BE<unsigned short>> mIndices;   // +0x1C: three for each triangle
    unsigned char mUnk20[4];          // +0x20, never used
    tns::BE<int> mFraction;                    // +0x24: bits behind the point of the vertices, -1 for floats
    tns::OffsetPtr<const unsigned char> mPositions;  // +0x28
};

static_assert(sizeof(StreamAttribute) == 0x1C, "layout of the file");
static_assert(sizeof(StreamDescriptorChunk) == 0x20, "layout of the file");
static_assert(sizeof(StreamChunk) == 0x20, "layout of the file");
static_assert(sizeof(OccluderChunk::Part) == 0x24, "layout of the file");
static_assert(sizeof(OccluderChunk) == 0x18, "layout of the file");
static_assert(sizeof(OccluderTree::Node) == 0x28, "layout of the file");
static_assert(sizeof(OccluderTree) == 0x2C, "layout of the file");

}  // namespace atn

#endif  // ATN_OCCLUDERCHUNK_H
