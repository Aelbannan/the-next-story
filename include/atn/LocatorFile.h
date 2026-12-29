#pragma once
#ifndef ATN_LOCATORFILE_H
#define ATN_LOCATORFILE_H

#include "atn/Vector2.h"
#include "atn/Vector3.h"

namespace atn {

// Text and light map of a locator. The class name is in LastWorld_tools.rso, whose debug symbols have it directly
// behind LocatorNode, as the target of its last member; the names of the members are descriptive.
struct LocatorInstance {
    const char* mText;        // +0x00: comma-separated values
    Vector2 mLightMapOffset;  // +0x04
    float mLightMapScale;     // +0x0C
};

// One placed object, sizeof 0x30. The class name is in LastWorld_tools.rso, as the argument of the constructor of
// MapLocatorInstance; those of the members are descriptive.
struct LocatorNode {
    const char* mName;      // +0x00: the kind of the object, like "gm010_013_001"
    Vector3 mPosition;      // +0x04
    Vector3 mRotation;      // +0x10: degrees
    Vector3 mScale;         // +0x1C
    int mParamNum;          // +0x28: elements of mParam (0x803EDB18)
    LocatorInstance* mParam;  // +0x2C
};

// Element of a file of kind LocatorFile::KIND_LOCS, sizeof 0x3C.
struct LocatorEx : public LocatorNode {
    Vector3 mShear;  // +0x30: xy, xz and yz of a shear matrix (0x80490BA8)
};

// Content of a file with placed objects; it follows 0x10 bytes in the file, and the pointers are valid after
// 0x804714B0. The names are descriptive.
struct LocatorFile {
    enum { KIND_LOCS = 'locs' };

    // Inlined in ChunkFile::FixLocatorFile, where one loop tests the kind for every element and the other one does not.
    LocatorNode* GetLocator(int index, bool isLocs = false) {
        return isLocs || mKind == KIND_LOCS ? &static_cast<LocatorEx*>(mLocators)[index] : &mLocators[index];
    }
    // 0x80498E7C
    const LocatorNode* GetLocator(int index) const {
        return mKind == KIND_LOCS ? &static_cast<const LocatorEx*>(mLocators)[index] : &mLocators[index];
    }

    unsigned int mKind;        // +0x00
    int mUnk04[3];             // +0x04: never used
    const char* mTextureName;  // +0x10: light map
    int mCount;                // +0x14
    LocatorNode* mLocators;    // +0x18
};

}  // namespace atn

#endif  // ATN_LOCATORFILE_H
