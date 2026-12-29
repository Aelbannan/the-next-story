#ifndef NW4R_G3D_RES_RES_VTX_H
#define NW4R_G3D_RES_RES_VTX_H
#include <nw4r/types_nw4r.h>

#include <nw4r/g3d/res/g3d_rescommon.h>

#include <nw4r/math.h>

#include <revolution/GX.h>

namespace nw4r {
namespace g3d {

/******************************************************************************
 *
 * ResVtxPos
 *
 ******************************************************************************/
struct ResVtxPosData {
    be_u32 size;                   // at 0x0
    be_s32 toResMdlData;           // at 0x4
    be_s32 toVtxPosArray;          // at 0x8
    be_s32 name;                   // at 0xC
    be_u32 id;                     // at 0x10
    ut::ResEnum<GXCompCnt> cmpcnt; // at 0x14
    ut::ResEnum<GXCompType> tp;    // at 0x18
    u8 frac;                       // at 0x1C
    u8 stride;                     // at 0x1D
    be_u16 numPos;                 // at 0x1E
    ut::ResVec3 min;               // at 0x20
    ut::ResVec3 max;               // at 0x2C
};
static_assert(sizeof(ResVtxPosData) == 0x38);

class ResVtxPos : public ResCommon<ResVtxPosData> {
public:
    NW4R_G3D_RESOURCE_FUNC_DEF(ResVtxPos);

    void Init() {
        DCStore(false);
    }

    void SetArray();
    void GetArray(const void** ppBase, u8* pStride) const;

    void CopyTo(void* pDst) const;
    void DCStore(bool sync);

    u32 GetSize() const {
        return ref().size;
    }

    void* GetData() {
        return ofs_to_ptr<void>(ref().toVtxPosArray);
    }
    const void* GetData() const {
        return ofs_to_ptr<void>(ref().toVtxPosArray);
    }

    u32 GetID() const {
        return ref().id;
    }

    u16 GetNumVtxPos() const {
        return ref().numPos;
    }
};

/******************************************************************************
 *
 * ResVtxNrm
 *
 ******************************************************************************/
struct ResVtxNrmData {
    be_u32 size;                   // at 0x0
    be_s32 toResMdlData;           // at 0x4
    be_s32 toVtxNrmArray;          // at 0x8
    be_s32 name;                   // at 0xC
    be_u32 id;                     // at 0x10
    ut::ResEnum<GXCompCnt> cmpcnt; // at 0x14
    ut::ResEnum<GXCompType> tp;    // at 0x18
    u8 frac;                       // at 0x1C
    u8 stride;                     // at 0x1D
    be_u16 numNrm;                 // at 0x1E
};
static_assert(sizeof(ResVtxNrmData) == 0x20);

class ResVtxNrm : public ResCommon<ResVtxNrmData> {
public:
    NW4R_G3D_RESOURCE_FUNC_DEF(ResVtxNrm);

    void Init() {
        DCStore(false);
    }

    void SetArray();
    void GetArray(const void** ppBase, u8* pStride) const;

    void CopyTo(void* pDst) const;
    void DCStore(bool);

    u32 GetSize() const {
        return ref().size;
    }

    void* GetData() {
        return ofs_to_ptr<void>(ref().toVtxNrmArray);
    }
    const void* GetData() const {
        return ofs_to_ptr<void>(ref().toVtxNrmArray);
    }

    u32 GetID() const {
        return ref().id;
    }

    u16 GetNumVtxNrm() const {
        return ref().numNrm;
    }
};

/******************************************************************************
 *
 * ResVtxClr
 *
 ******************************************************************************/
struct ResVtxClrData {
    be_u32 size;                   // at 0x0
    be_s32 toResMdlData;           // at 0x4
    be_s32 toVtxClrArray;          // at 0x8
    be_s32 name;                   // at 0xC
    be_u32 id;                     // at 0x10
    ut::ResEnum<GXCompCnt> cmpcnt; // at 0x14
    ut::ResEnum<GXCompType> tp;    // at 0x18
    u8 stride;                     // at 0x1C
    u8 PADDING_0x1D;               // at 0x1D
    be_u16 numClr;                 // at 0x1E
};
static_assert(sizeof(ResVtxClrData) == 0x20);

class ResVtxClr : public ResCommon<ResVtxClrData> {
public:
    NW4R_G3D_RESOURCE_FUNC_DEF(ResVtxClr);

    void Init() {
        DCStore(false);
    }

    void SetArray(GXAttr attr);
    void GetArray(const void** ppBase, u8* pStride) const;

    void CopyTo(void* pDst) const;
    void DCStore(bool sync);

    u32 GetSize() const {
        return ref().size;
    }

    void* GetData() {
        return ofs_to_ptr<void>(ref().toVtxClrArray);
    }
    const void* GetData() const {
        return ofs_to_ptr<void>(ref().toVtxClrArray);
    }

    u32 GetID() const {
        return ref().id;
    }

    u16 GetNumVtxClr() const {
        return ref().numClr;
    }
};

/******************************************************************************
 *
 * ResVtxTexCoord
 *
 ******************************************************************************/
struct ResVtxTexCoordData {
    be_u32 size;                   // at 0x0
    be_s32 toResMdlData;           // at 0x4
    be_s32 toTexCoordArray;        // at 0x8
    be_s32 name;                   // at 0xC
    be_u32 id;                     // at 0x10
    ut::ResEnum<GXCompCnt> cmpcnt; // at 0x14
    ut::ResEnum<GXCompType> tp;    // at 0x18
    u8 frac;                       // at 0x1C
    u8 stride;                     // at 0x1D
    be_u16 numTexCoord;            // at 0x1E
    ut::ResVec2 min;               // at 0x20
    ut::ResVec2 max;               // at 0x28
};
static_assert(sizeof(ResVtxTexCoordData) == 0x30);

class ResVtxTexCoord : public ResCommon<ResVtxTexCoordData> {
public:
    NW4R_G3D_RESOURCE_FUNC_DEF(ResVtxTexCoord);

    void Init() {
        DCStore(false);
    }

    void GetArray(const void** ppBase, u8* pStride) const;
    void DCStore(bool sync);

    u32 GetSize() const {
        return ref().size;
    }

    void* GetData() {
        return ofs_to_ptr<void>(ref().toTexCoordArray);
    }
    const void* GetData() const {
        return ofs_to_ptr<void>(ref().toTexCoordArray);
    }

    u32 GetID() const {
        return ref().id;
    }

    u16 GetNumTexCoord() const {
        return ref().numTexCoord;
    }
};

/******************************************************************************
 *
 * ResVtxTexCoord
 *
 ******************************************************************************/
struct ResVtxFurPosData {
    be_u32 size;                   // at 0x0
    be_s32 toResMdlData;           // at 0x4
    be_s32 toFurPosArray;          // at 0x8
    be_s32 name;                   // at 0xC
    be_u32 id;                     // at 0x10
    ut::ResEnum<GXCompCnt> cmpcnt; // at 0x14
    ut::ResEnum<GXCompType> tp;    // at 0x18
    u8 frac;                       // at 0x1C
    u8 stride;                     // at 0x1D
    be_u16 numFurPos;              // at 0x1E
    be_u32 numLayer;               // at 0x20
    be_u32 ofsLayer;               // at 0x24
};
static_assert(sizeof(ResVtxFurPosData) == 0x28);

class ResVtxFurPos : public ResCommon<ResVtxFurPosData> {
public:
    NW4R_G3D_RESOURCE_FUNC_DEF(ResVtxFurPos);

    void Init() {
        DCStore(false);
    }

    void SetArray(unsigned short idx);
    void DCStore(bool sync);
};

/******************************************************************************
 *
 * ResVtxFurVec
 *
 ******************************************************************************/
struct ResVtxFurVecData {
    be_u32 size;          // at 0x0
    be_s32 toResMdlData;  // at 0x4
    be_s32 toFurVecArray; // at 0x8
    be_s32 name;          // at 0xC
    be_u32 id;            // at 0x10
    be_u16 numFurVec;     // at 0x14
};

class ResVtxFurVec : ResCommon<ResVtxFurVecData> {
public:
    NW4R_G3D_RESOURCE_FUNC_DEF(ResVtxFurVec);

    void Init() {
        DCStore(false);
    }

    void DCStore(bool sync);
};

} // namespace g3d
} // namespace nw4r

#endif
