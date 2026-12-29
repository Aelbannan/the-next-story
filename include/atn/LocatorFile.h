#pragma once
#ifndef ATN_LOCATORFILE_H
#define ATN_LOCATORFILE_H

#include "atn/ChunkHeader.h"

#include "atn/Vector2.h"
#include "atn/Vector3.h"

namespace atn {

// Text and light map of a locator. The class name is in LastWorld_tools.rso, whose debug symbols have it directly
// behind LocatorNode, as the target of its last member; the names of the members are descriptive.
// Most of them follow a text in the file and are not aligned.
struct LocatorInstance {
    struct Offset {
        operator Vector2() const { return Vector2(x, y); }

        tns::UnalignedBE<float> x;  // +0x00
        tns::UnalignedBE<float> y;  // +0x04
    };

    tns::UnalignedOffsetPtr<const char> mText;  // +0x00: comma-separated values
    Offset mLightMapOffset;                     // +0x04
    tns::UnalignedBE<float> mLightMapScale;     // +0x0C
};

// One placed object, sizeof 0x30. The class name is in LastWorld_tools.rso, as the argument of the constructor of
// MapLocatorInstance; those of the members are descriptive.
struct LocatorNode {
    tns::OffsetPtr<const char> mName;      // +0x00: the kind of the object, like "gm010_013_001"
    BEVector3 mPosition;      // +0x04
    BEVector3 mRotation;      // +0x10: degrees
    BEVector3 mScale;         // +0x1C
    tns::BE<int> mParamNum;          // +0x28: elements of mParam (0x803EDB18)
    tns::OffsetPtr<LocatorInstance> mParam;  // +0x2C
};

// Element of a file of kind LocatorFile::KIND_LOCS, sizeof 0x3C.
struct LocatorEx : public LocatorNode {
    BEVector3 mShear;  // +0x30: xy, xz and yz of a shear matrix (0x80490BA8)
};

// Content of a file with placed objects; it follows 0x10 bytes in the file, and the pointers are valid after
// 0x804714B0. The names are descriptive.
struct LocatorFile {
    enum { KIND_LOCS = 'locs' };

    // Inlined in ChunkFile::FixLocatorFile, where one loop tests the kind for every element and the other one does not.
    LocatorNode* GetLocator(int index, bool isLocs = false) {
        return isLocs || mKind == KIND_LOCS ? &static_cast<LocatorEx*>(mLocators.get())[index] : &mLocators[index];
    }
    // 0x80498E7C
    const LocatorNode* GetLocator(int index) const {
        return mKind == KIND_LOCS ? &static_cast<const LocatorEx*>(mLocators.get())[index] : &mLocators[index];
    }

    tns::BE<unsigned int> mKind;        // +0x00
    tns::BE<int> mUnk04[3];             // +0x04: never used
    tns::OffsetPtr<const char> mTextureName;  // +0x10: light map
    tns::BE<int> mCount;                // +0x14
    tns::OffsetPtr<LocatorNode> mLocators;    // +0x18
};

static_assert(sizeof(LocatorInstance) == 0x10 && alignof(LocatorInstance) == 1, "layout of the file");
static_assert(sizeof(LocatorNode) == 0x30, "layout of the file");
static_assert(sizeof(LocatorEx) == 0x3C, "layout of the file");
static_assert(sizeof(LocatorFile) == 0x1C, "layout of the file");

}  // namespace atn

#endif  // ATN_LOCATORFILE_H
