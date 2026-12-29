#ifndef NW4R_LYT_RESOURCES_H
#define NW4R_LYT_RESOURCES_H
#include <nw4r/types_nw4r.h>

#include <nw4r/lyt/lyt_types.h>
#include <nw4r/ut/ut_ResEndian.h>

namespace nw4r {
namespace lyt {

// Forward declarations
class ResourceAccessor;

namespace res {

/******************************************************************************
 *
 * BinaryFileHeader
 *
 ******************************************************************************/
struct BinaryFileHeader {
    char signature[4]; // at 0x0
    be_u16 byteOrder;     // at 0x4
    be_u16 version;       // at 0x6
    be_u32 fileSize;      // at 0x8
    be_u16 headerSize;    // at 0xC
    be_u16 dataBlocks;    // at 0xE
};

static_assert(sizeof(BinaryFileHeader) == 0x10);

/******************************************************************************
 *
 * DataBlockHeader
 *
 ******************************************************************************/
struct DataBlockHeader {
    char kind[4]; // at 0x0
    be_u32 size;     // at 0x4
};

/******************************************************************************
 *
 * Texture
 *
 ******************************************************************************/
struct Texture {
    be_u32 nameStrOffset;         // at 0x0
    u8 type;                   // at 0x4
    u8 PADDING_0x5[0x8 - 0x5]; // at 0x5
};
/******************************************************************************
 *
 * TextureList
 *
 ******************************************************************************/
struct TextureList {
    res::DataBlockHeader blockHeader; // at 0x0
    be_u16 texNum;                       // at 0x8
    u8 PADDING_0xA[0xC - 0xA];        // at 0xA
};

/******************************************************************************
 *
 * Font
 *
 ******************************************************************************/
struct Font {
    be_u32 nameStrOffset;         // at 0x0
    u8 type;                   // at 0x4
    u8 PADDING_0x5[0x8 - 0x5]; // at 0x5
};
/******************************************************************************
 *
 * FontList
 *
 ******************************************************************************/
struct FontList {
    res::DataBlockHeader blockHeader; // at 0x0
    be_u16 fontNum;                      // at 0x8
    u8 PADDING_0xA[0xC - 0xA];        // at 0xA
};

/******************************************************************************
 *
 * MaterialList
 *
 ******************************************************************************/
struct MaterialList {
    res::DataBlockHeader blockHeader; // at 0x0
    be_u16 materialNum;                  // at 0x8
    u8 PADDING_0xA[0xC - 0xA];        // at 0xA
};

/******************************************************************************
 *
 * TexMap
 *
 ******************************************************************************/
struct TexMap {
    be_u16 texIdx; // at 0x0
    u8 wrapS;   // at 0x2: wrap S (2 bits), min filter (3 bits, biased by one)
    u8 wrapT;   // at 0x3: wrap T (2 bits), mag filter (1 bit, biased by one)

    GXTexWrapMode GetWarpModeS() const {
        return static_cast<GXTexWrapMode>(detail::GetBits(wrapS, 0, 2));
    }
    GXTexWrapMode GetWarpModeT() const {
        return static_cast<GXTexWrapMode>(detail::GetBits(wrapT, 0, 2));
    }
    GXTexFilter GetMinFilter() const {
        return static_cast<GXTexFilter>((detail::GetBits(wrapS, 2, 3) + GX_LINEAR) & 0x7);
    }
    GXTexFilter GetMagFilter() const {
        return static_cast<GXTexFilter>((detail::GetBits(wrapT, 2, 1) + GX_LINEAR) & 0x1);
    }
};

/******************************************************************************
 *
 * MaterialResourceNum
 *
 ******************************************************************************/
struct MaterialResourceNum {
    be_u32 bits; // at 0x0

    u8 GetTexMapNum() const {
        return detail::GetBits(bits.get(), 0, 4);
    }
    u8 GetTexSRTNum() const {
        return detail::GetBits(bits.get(), 4, 4);
    }
    u8 GetTexCoordGenNum() const {
        return detail::GetBits(bits.get(), 8, 4);
    }
    bool HasTevSwapTable() const {
        return detail::TestBit(bits.get(), 12);
    }
    u8 GetIndTexSRTNum() const {
        return detail::GetBits(bits.get(), 13, 2);
    }
    u8 GetIndTexStageNum() const {
        return detail::GetBits(bits.get(), 15, 3);
    }
    u8 GetTevStageNum() const {
        return detail::GetBits(bits.get(), 18, 5);
    }
    bool HasAlphaCompare() const {
        return detail::TestBit(bits.get(), 23);
    }
    bool HasBlendMode() const {
        return detail::TestBit(bits.get(), 24);
    }
    u8 GetChanCtrlNum() const {
        return detail::GetBits(bits.get(), 25, 1);
    }
    u8 GetMatColNum() const {
        return detail::GetBits(bits.get(), 27, 1);
    }
};

/******************************************************************************
 *
 * Size
 *
 ******************************************************************************/
struct Size {
    be_f32 width;  // at 0x0
    be_f32 height; // at 0x4

    operator lyt::Size() const {
        return lyt::Size(width, height);
    }
};

/******************************************************************************
 *
 * TexSRT
 *
 ******************************************************************************/
struct TexSRT {
    ut::ResVec2 translate; // at 0x0
    be_f32 rotate;         // at 0x8
    ut::ResVec2 scale;     // at 0xC

    operator lyt::TexSRT() const {
        lyt::TexSRT srt;
        srt.translate = translate;
        srt.rotate = rotate;
        srt.scale = scale;
        return srt;
    }
};

static_assert(sizeof(DataBlockHeader) == 0x8);
static_assert(sizeof(Texture) == 0x8);
static_assert(sizeof(TextureList) == 0xC);
static_assert(sizeof(Font) == 0x8);
static_assert(sizeof(FontList) == 0xC);
static_assert(sizeof(MaterialList) == 0xC);
static_assert(sizeof(TexMap) == 0x4);
static_assert(sizeof(MaterialResourceNum) == 0x4);
static_assert(sizeof(Size) == 0x8);
static_assert(sizeof(TexSRT) == 0x14);

} // namespace res

/******************************************************************************
 *
 * ResBlockSet
 *
 ******************************************************************************/
struct ResBlockSet {
    const res::TextureList* pTextureList;   // at 0x0
    const res::FontList* pFontList;         // at 0x4
    const res::MaterialList* pMaterialList; // at 0x8
    ResourceAccessor* pResAccessor;         // at 0xC
};

} // namespace lyt
} // namespace nw4r

#endif
