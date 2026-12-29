#pragma once
#ifndef ATN_CHUNKHEADER_H
#define ATN_CHUNKHEADER_H

#include "atn/Vector2.h"
#include "atn/Vector3.h"

#include <tns/endian.hpp>

namespace atn {

// Vectors in a file. All sections lie over the file as it is on the disc: numbers of more than a byte are tns::BE, and
// what was a pointer on the Wii is a tns::OffsetPtr, which has 32 bits too.
struct BEVector2 {
    operator Vector2() const { return Vector2(x, y); }

    tns::BE<float> x;  // +0x00
    tns::BE<float> y;  // +0x04
};

struct BEVector3 {
    operator Vector3() const { return Vector3(x, y, z); }
    Vector3 operator+(const Vector3& other) const { return Vector3(*this) + other; }

    tns::BE<float> x;  // +0x00
    tns::BE<float> y;  // +0x04
    tns::BE<float> z;  // +0x08
};

// Start of each section of a binary file. The class name is in the RTTI of the callback of LoadModel (0x80755D80).
struct ChunkHeader {
    tns::BE<unsigned int> mType;     // +0x00: four letters, 'modl'; 'fixd' once the offsets of the file are pointers
    tns::BE<unsigned int> mVersion;  // +0x04: compared with 2 for a mesh (0x8047116C)
    tns::BE<unsigned int> mOffset;   // +0x08: place of the section in the file, never used
    tns::BE<unsigned int> mSize;     // +0x0C: distance to the next section (0x80471FB0)
};

}  // namespace atn

#endif  // ATN_CHUNKHEADER_H
