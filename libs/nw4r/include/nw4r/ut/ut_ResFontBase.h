#ifndef NW4R_UT_RES_FONT_BASE_H
#define NW4R_UT_RES_FONT_BASE_H
#include <nw4r/types_nw4r.h>

#include <nw4r/ut/ut_Font.h>
#include <nw4r/ut/ut_ResEndian.h>

namespace nw4r {
namespace ut {

enum FontMapMethod {
    FONT_MAPMETHOD_DIRECT,
    FONT_MAPMETHOD_TABLE,
    FONT_MAPMETHOD_SCAN
};

// The structures below are parts of the font file. The offsets are from the
// start of the resource buffer (0 = none) and stay offsets: a pointer would not
// fit the field.
struct FontTextureGlyph {
    u8 cellWidth;    // at 0x0
    u8 cellHeight;   // at 0x1
    s8 baselinePos;  // at 0x2
    u8 maxCharWidth; // at 0x3
    be_u32 sheetSize;   // at 0x4
    be_u16 sheetNum;    // at 0x8
    be_u16 sheetFormat; // at 0xA
    be_u16 sheetRow;    // at 0xC
    be_u16 sheetLine;   // at 0xE
    be_u16 sheetWidth;  // at 0x10
    be_u16 sheetHeight; // at 0x12
    be_u32 ofsImage;    // at 0x14: u8[], the sheets
};

struct FontWidth {
    be_u16 indexBegin;       // at 0x0
    be_u16 indexEnd;         // at 0x2
    be_u32 ofsNext;          // at 0x4: FontWidth
    CharWidths widthTable[]; // at 0x8
};

struct FontCodeMap {
    be_u16 ccodeBegin;    // at 0x0
    be_u16 ccodeEnd;      // at 0x2
    be_u16 mappingMethod; // at 0x4
    be_u16 reserved;      // at 0x6
    be_u32 ofsNext;       // at 0x8: FontCodeMap
    be_u16 mapInfo[];     // at 0xC
};

struct FontInformation {
    u8 fontType;             // at 0x0
    s8 linefeed;             // at 0x1
    be_u16 alterCharIndex;   // at 0x2
    CharWidths defaultWidth; // at 0x4
    u8 encoding;             // at 0x7
    be_u32 ofsGlyph;         // at 0x8: FontTextureGlyph
    be_u32 ofsWidth;         // at 0xC: FontWidth
    be_u32 ofsMap;           // at 0x10: FontCodeMap
    u8 height;               // at 0x14
    u8 width;                // at 0x15
    u8 ascent;               // at 0x16
};

static_assert(sizeof(FontTextureGlyph) == 0x18);
static_assert(sizeof(FontWidth) == 0x8);
static_assert(sizeof(FontCodeMap) == 0xC);
static_assert(sizeof(FontInformation) == 0x18);

namespace detail {

/******************************************************************************
 *
 * ResFontBase
 *
 ******************************************************************************/
class ResFontBase : public Font {
public:
    static const u16 GLYPH_INDEX_NOT_FOUND = 0xFFFF;

public:
    ResFontBase();
    virtual ~ResFontBase(); // at 0x8

    virtual int GetWidth() const;  // at 0xC
    virtual int GetHeight() const; // at 0x10

    virtual int GetAscent() const;      // at 0x14
    virtual int GetDescent() const;     // at 0x18
    virtual int GetBaselinePos() const; // at 0x1C

    virtual int GetCellHeight() const;   // at 0x20
    virtual int GetCellWidth() const;    // at 0x24
    virtual int GetMaxCharWidth() const; // at 0x28

    virtual Type GetType() const;              // at 0x2C
    virtual GXTexFmt GetTextureFormat() const; // at 0x30
    virtual int GetLineFeed() const;           // at 0x34

    virtual CharWidths GetDefaultCharWidths() const;              // at 0x38
    virtual void SetDefaultCharWidths(const CharWidths& rWidths); // at 0x3C

    virtual bool SetAlternateChar(u16 ch); // at 0x40
    virtual void SetLineFeed(int lf);      // at 0x44

    virtual int GetCharWidth(u16 ch) const;             // at 0x48
    virtual CharWidths GetCharWidths(u16 ch) const;     // at 0x4C
    virtual void GetGlyph(Glyph* pGlyph, u16 ch) const; // at 0x50
    virtual bool HasGlyph(u16 ch) const;                // at 0x54
    virtual FontEncoding GetEncoding() const;           // at 0x58

protected:
    bool IsManaging(const void* pBuffer) const {
        return mResource == pBuffer;
    }

    void SetResourceBuffer(void* pBuffer, FontInformation* pInfo);
    void* RemoveResourceBuffer();

    // Part of the resource buffer (NULL for offset 0)
    template <typename T> T* GetResourcePtr(u32 offset) const {
        return offset != 0 ? reinterpret_cast<T*>(static_cast<u8*>(mResource) +
                                                  offset)
                           : NULL;
    }

    FontTextureGlyph* GetTextureGlyph() const {
        return GetResourcePtr<FontTextureGlyph>(mFontInfo->ofsGlyph);
    }

private:
    u16 GetGlyphIndex(u16 ch) const;

    u16 FindGlyphIndex(u16 ch) const;
    u16 FindGlyphIndex(const FontCodeMap* pMap, u16 ch) const;

    const CharWidths& GetCharWidthsFromIndex(u16 index) const;

    void GetGlyphFromIndex(Glyph* pGlyph, u16 index) const;

private:
    void* mResource;            // at 0x10
    FontInformation* mFontInfo; // at 0x14
    mutable u16 mLastCharCode;  // at 0x18
    mutable u16 mLastGlyphIndex;// at 0x1A
};

} // namespace detail
} // namespace ut
} // namespace nw4r

#endif
