// Texture and palette objects. They only describe an image in memory, so they do
// not depend on the graphics backend; GXLoadTexObj and GXLoadTlut do.

#include "gx_tex_obj.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

using namespace tns::gx;

namespace {

// Load and store the private layout of an opaque GX object
template <typename T, typename Obj>
T load(const Obj* obj) {
    static_assert(sizeof(T) <= sizeof(Obj), "layout does not fit the public object");
    T data;
    std::memcpy(&data, obj, sizeof(T));
    return data;
}

template <typename T, typename Obj>
void store(Obj* obj, const T& data) {
    static_assert(sizeof(T) <= sizeof(Obj), "layout does not fit the public object");
    std::memcpy(obj, &data, sizeof(T));
}

void packPointer(u32 (&out)[2], const void* ptr) {
    const u64 bits = reinterpret_cast<uintptr_t>(ptr);
    out[0] = static_cast<u32>(bits);
    out[1] = static_cast<u32>(bits >> 32);
}

u8 packWrap(GXTexWrapMode wrapS, GXTexWrapMode wrapT) {
    return static_cast<u8>((wrapS & 3) | (wrapT & 3) << 2);
}

// Magnification is either linear or not
u8 packFilter(GXTexFilter minFilter, GXTexFilter magFilter) {
    return static_cast<u8>((minFilter & 7) | (magFilter == GX_LINEAR ? 1 << 3 : 0));
}

GXTexRegionCallback s_texRegionCallback = nullptr;
GXTlutRegionCallback s_tlutRegionCallback = nullptr;

u32 log2Floor(u32 value) {
    u32 result = 0;
    while (value >>= 1) {
        result++;
    }
    return result;
}

} // namespace

TexObjData tns::gx::readTexObj(const GXTexObj* obj) {
    return load<TexObjData>(obj);
}

TlutObjData tns::gx::readTlutObj(const GXTlutObj* obj) {
    return load<TlutObjData>(obj);
}

extern "C" {

void GXInitTexObj(GXTexObj* obj, void* image, u16 width, u16 height, GXTexFmt format,
                  GXTexWrapMode wrapS, GXTexWrapMode wrapT, GXBool mipmap) {
    TexObjData tex = {};
    packPointer(tex.image, image);
    tex.width = width;
    tex.height = height;
    tex.format = static_cast<u8>(format);
    tex.wrap = packWrap(wrapS, wrapT);
    tex.filter = packFilter(GX_LINEAR, GX_LINEAR);
    tex.flags = kTexObjEdgeLod;

    if (mipmap) {
        const u32 fmt = static_cast<u32>(format);
        const bool indexed = fmt >= GX_TF_C4 && fmt <= GX_TF_C14X2;
        tex.flags |= kTexObjMipmap;
        tex.filter = packFilter(indexed ? GX_LIN_MIP_NEAR : GX_LIN_MIP_LIN, GX_LINEAR);
        tex.maxLod = static_cast<u8>(log2Floor(std::max(width, height)) * 16);
    }
    store(obj, tex);
}

void GXInitTexObjCI(GXTexObj* obj, void* image, u16 width, u16 height, GXTexFmt format,
                    GXTexWrapMode wrapS, GXTexWrapMode wrapT, GXBool mipmap, u32 tlut) {
    GXInitTexObj(obj, image, width, height, format, wrapS, wrapT, mipmap);
    GXInitTexObjTlut(obj, tlut);
}

void GXInitTexObjLOD(GXTexObj* obj, GXTexFilter minFilter, GXTexFilter magFilter, f32 minLod,
                     f32 maxLod, f32 lodBias, GXBool biasClamp, GXBool edgeLod,
                     GXAnisotropy anisotropy) {
    if (lodBias < -4.0f) {
        lodBias = -4.0f;
    } else if (lodBias >= 4.0f) {
        lodBias = 3.99f;
    }

    TexObjData tex = load<TexObjData>(obj);
    tex.filter = packFilter(minFilter, magFilter);
    tex.minLod = static_cast<u8>(16.0f * std::clamp(minLod, 0.0f, 10.0f));
    tex.maxLod = static_cast<u8>(16.0f * std::clamp(maxLod, 0.0f, 10.0f));
    tex.lodBias = static_cast<s8>(32.0f * lodBias);
    tex.flags = static_cast<u8>((tex.flags & kTexObjMipmap) | (biasClamp ? kTexObjBiasClamp : 0) |
                                (edgeLod ? kTexObjEdgeLod : 0));
    tex.anisotropy = static_cast<u8>(anisotropy);
    store(obj, tex);
}

void GXInitTexObjFilter(GXTexObj* obj, GXTexFilter minFilter, GXTexFilter magFilter) {
    TexObjData tex = load<TexObjData>(obj);
    tex.filter = packFilter(minFilter, magFilter);
    store(obj, tex);
}

void GXInitTexObjWrapMode(GXTexObj* obj, GXTexWrapMode wrapS, GXTexWrapMode wrapT) {
    TexObjData tex = load<TexObjData>(obj);
    tex.wrap = packWrap(wrapS, wrapT);
    store(obj, tex);
}

void GXInitTexObjTlut(GXTexObj* obj, u32 tlut) {
    TexObjData tex = load<TexObjData>(obj);
    tex.tlut = static_cast<u16>(tlut);
    store(obj, tex);
}

void GXInitTexObjUserData(GXTexObj* obj, void* userData) {
    TexObjData tex = load<TexObjData>(obj);
    packPointer(tex.userData, userData);
    store(obj, tex);
}

void GXGetTexObjLODAll(GXTexObj* obj, GXTexFilter* minFilter, GXTexFilter* magFilter, f32* minLod,
                       f32* maxLod, f32* lodBias, GXBool* biasClamp, GXBool* edgeLod,
                       GXAnisotropy* anisotropy) {
    const TexObjData tex = load<TexObjData>(obj);
    *minFilter = tex.minFilter();
    *magFilter = tex.magFilter();
    *minLod = tex.minLod / 16.0f;
    *maxLod = tex.maxLod / 16.0f;
    *lodBias = tex.lodBias / 32.0f;
    *biasClamp = (tex.flags & kTexObjBiasClamp) != 0;
    *edgeLod = (tex.flags & kTexObjEdgeLod) != 0;
    *anisotropy = static_cast<GXAnisotropy>(tex.anisotropy);
}

// The whole address. The Wii gives the physical one, which has no meaning here.
void* GXGetTexObjData(const GXTexObj* obj) {
    return unpackPointer(load<TexObjData>(obj).image);
}

void* GXGetTexObjUserData(GXTexObj* obj) {
    return unpackPointer(load<TexObjData>(obj).userData);
}

u16 GXGetTexObjWidth(const GXTexObj* obj) {
    return load<TexObjData>(obj).width;
}

u16 GXGetTexObjHeight(const GXTexObj* obj) {
    return load<TexObjData>(obj).height;
}

GXTexFmt GXGetTexObjFmt(const GXTexObj* obj) {
    return static_cast<GXTexFmt>(load<TexObjData>(obj).format);
}

GXBool GXGetTexObjMipMap(const GXTexObj* obj) {
    return (load<TexObjData>(obj).flags & kTexObjMipmap) != 0;
}

GXTexWrapMode GXGetTexObjWrapS(GXTexObj* obj) {
    return load<TexObjData>(obj).wrapS();
}

GXTexWrapMode GXGetTexObjWrapT(GXTexObj* obj) {
    return load<TexObjData>(obj).wrapT();
}

u32 GXGetTexObjTlut(GXTexObj* obj) {
    return load<TexObjData>(obj).tlut;
}

void GXInitTlutObj(GXTlutObj* obj, void* lut, GXTlutFmt format, u16 entries) {
    TlutObjData tlut = {};
    packPointer(tlut.lut, lut);
    tlut.entries = entries;
    tlut.format = static_cast<u16>(format);
    store(obj, tlut);
}

// The regions of the texture memory only go into the FIFO of the Wii.

void GXInitTlutRegion(GXTlutRegion* region, u32, u32) {
    store(region, GXTlutRegionImpl{});
}

// The callbacks only choose a region, so no texture needs to ask them
GXTexRegionCallback GXSetTexRegionCallback(GXTexRegionCallback callback) {
    return std::exchange(s_texRegionCallback, callback);
}

GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback callback) {
    return std::exchange(s_tlutRegionCallback, callback);
}

} // extern "C"
