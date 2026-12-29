#pragma once

// What GXTexObj and GXTlutObj hold on a PC, for every graphics backend.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/GX.h>

namespace tns {
namespace gx {

// The SDK's GXTexObjImpl has a pointer member and 24 bits of an address, so it
// neither fits the 32 bytes of GXTexObj nor finds the image on 64-bit hosts.
// This layout has two whole pointers and no padding, so that texture objects can
// be compared word by word.
struct TexObjData {
    u32 image[2];    // pointer, low half first
    u32 userData[2]; // pointer, low half first
    u16 width;
    u16 height;
    u16 tlut; // GXTlut, of which there are 20
    u8 format;
    u8 wrap;   // wrapS in the bits 0 and 1, wrapT in 2 and 3
    u8 filter; // minFilter in the bits 0 to 2, magFilter in 3
    u8 flags;  // TexObjFlag
    u8 anisotropy;
    u8 minLod;  // 4.4 fixed point
    u8 maxLod;  // 4.4 fixed point
    s8 lodBias; // 2.5 fixed point
    u16 reserved;

    GXTexWrapMode wrapS() const { return static_cast<GXTexWrapMode>(wrap & 3); }
    GXTexWrapMode wrapT() const { return static_cast<GXTexWrapMode>(wrap >> 2 & 3); }
    GXTexFilter minFilter() const { return static_cast<GXTexFilter>(filter & 7); }
    GXTexFilter magFilter() const { return static_cast<GXTexFilter>(filter >> 3 & 1); }
};
static_assert(sizeof(TexObjData) == 32);
static_assert(sizeof(TexObjData) <= sizeof(GXTexObj));

enum TexObjFlag : u8 {
    kTexObjMipmap = 1 << 0,
    kTexObjBiasClamp = 1 << 1,
    kTexObjEdgeLod = 1 << 2,
};

struct TlutObjData {
    u32 lut[2]; // pointer, low half first
    u16 entries;
    u16 format;
};
static_assert(sizeof(TlutObjData) == 12);
static_assert(sizeof(TlutObjData) <= sizeof(GXTlutObj));

TexObjData readTexObj(const GXTexObj* obj);
TlutObjData readTlutObj(const GXTlutObj* obj);

inline void* unpackPointer(const u32 (&words)[2]) {
    return reinterpret_cast<void*>(
        static_cast<uintptr_t>(words[0] | static_cast<u64>(words[1]) << 32));
}

} // namespace gx
} // namespace tns
