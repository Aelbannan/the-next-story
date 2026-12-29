#pragma once
#ifndef ATN_FONT_H
#define ATN_FONT_H

#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/Texture.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"
#include "atn/static_vector.h"
#include "std/basic_string.h"

namespace atn {

class RenderManager;

// Bitmap font, sizeof 0x34AA4. A font has a table (.gly) and textures for every language, size and page.
class Font {
public:
    // Position and size of a character in its texture, in parts of 32767, sizeof 0x0E. The name is in
    // LastWorld_tools.rso, whose debug symbols have it directly behind TableInfo. The names of the types without an
    // entry there are descriptive.
    struct Info {
        // The names of the methods are descriptive. Inlined in Font::GetFontSizeUnicode.
        float GetU() const {
            float u = mU / 32767.0f;
            return u;
        }
        float GetV() const {
            float v = mV / 32767.0f;
            return v;
        }
        float GetUWidth() const { return mUWidth / 32767.0f; }
        float GetLeft() const { return mLeft / 32767.0f; }
        float GetWidth() const { return mWidth / 32767.0f; }
        float GetRight() const { return mRight / 32767.0f; }

        unsigned short mCode;  // +0x00: UTF-16
        short mU;              // +0x02
        short mV;              // +0x04
        short mUWidth;         // +0x06
        short mLeft;           // +0x08: free space on the left, half of the value
        short mWidth;          // +0x0A: width, half of the value
        short mRight;          // +0x0C: free space on the right, half of the value
    };

    // Corner of a texture, sizeof 0x20. The name is in LastWorld_tools.rso, whose debug symbols have it at the place of
    // mVertices. DrawHelper uses it too: its constructor (0x8005ED68) is one function for both.
    struct VertexPosColorUV2 {
        VertexPosColorUV2() {}  // 0x8005ED68
        void Set(const Vector3& position, unsigned int color, const Vector4& uv) {  // 0x804ABF4C
            mPosition = position;
            mColor = color;
            mUv = uv;
        }

        Vector3 mPosition;    // +0x00
        unsigned int mColor;  // +0x0C
        Vector4 mUv;          // +0x10
    };

    // Glyphs of one texture, sorted by their code, sizeof 0x1C. The type name is in LastWorld_tools.rso.
    struct TableInfo {
        TableInfo() : mGlyphs(0) {}        // 0x8006CA14
        ~TableInfo() {  // 0x8006CA20
            if (mGlyphs != 0) {
                delete[] mGlyphs;
            }
        }

        void Release() {
            if (mGlyphs != 0) {
                delete[] mGlyphs;
            }
            mGlyphs = 0;
        }

        unsigned short mFirstCode;  // +0x00
        unsigned short mLastCode;   // +0x02
        float mHeight;              // +0x04
        float mUnk08;               // +0x08, never read
        float mVHeight;             // +0x0C: height of the characters in the texture
        unsigned short mNum;        // +0x10
        float mTop;                 // +0x14: distance to the top of the line
        Info* mGlyphs;              // +0x18
    };

    // Result of the search for a character.
    struct GlyphIndex {
        int mPage;   // +0x00
        int mIndex;  // +0x04: in TableInfo::mGlyphs
        int mSize;   // +0x08
        int mLang;   // +0x0C
    };

    // One character of a text that fades out at the sides, written by DrawHelper::ComDrawFontSideFade. The type name is
    // in LastWorld_tools.rso.
    struct FontParts {
        wchar_t mText[2];     // +0x00: the character and a terminator
        float mX;             // +0x04
        unsigned int mAlpha;  // +0x08: in the highest byte
    };

    enum { LANG_NUM = 7, SIZE_NUM = 2, PAGE_NUM = 4, BUFFER_CHARA_NUM = 64 };

    // Flags of DrawText.
    enum {
        DRAW_PROPORTIONAL = 0x01,
        DRAW_SHADOW = 0x02,
        DRAW_3D = 0x04,        // the vertices have a z
        DRAW_OUTLINE4 = 0x08,  // outline of four copies
        DRAW_OUTLINE8 = 0x10   // outline of eight copies
    };

    Font();  // 0x8006C8F8
    ~Font();

    static void CreateInstance();  // 0x8006C7FC, name descriptive: creates the instance
    static void DeleteInstance();  // 0x8006C858, name descriptive: deletes it

    int LoadFiles(const std::string& path);  // 0x8006CABC, name descriptive: loads all files of a directory
    // 0x8006D0C8, name descriptive: requests the normal files again after the ones of the town, town is not used
    void LoadNormalFiles(int town);
    int IsLoading();             // 0x8006D3F8, name descriptive: is LoadNormalFiles still loading
    // 0x8006D54C, name descriptive: reads a .gly
    int ReadGlyphs(int lang, int size, int page, const char* data, unsigned int dataSize);
    // 0x8006D680, name descriptive: searches a character
    int FindGlyph(float size, wchar_t code, int lang, GlyphIndex* result);

    // 0x8006D7B0, name descriptive: draws a text. The offset belongs to the shadow and the outline.
    void DrawText(RenderManager* manager, float x, float y, float width, float height, const wchar_t* text,
                  unsigned int color, unsigned int flags, int lang, float spacing, unsigned int offsetColor,
                  float offsetX, float offsetY);

    // Width of a text in pixels.
    // 0x8006EF48
    float GetFontSizeUnicode(float size, const wchar_t* text, bool proportional, int lang, float spacing);
    // 0x8006F17C: width of a character
    float GetFontSizeUnicode(float size, wchar_t code, bool proportional, int lang);

    // Converts Shift-JIS text; the size is the number of characters that fit. Returns the length with the
    // terminator, 0 without text or buffer.
    unsigned int ConvertUnicode(wchar_t* dest, const char* text, unsigned long size);  // 0x8006F2F0
    // 0x8006F5E8, name descriptive: converts to Shift-JIS
    unsigned int ConvertSjis(std::string& dest, const wchar_t* text);
    // Converts to Shift-JIS, returns the length.
    unsigned int ConvertSjis(char* dest, const wchar_t* text, unsigned long size);  // 0x8006F420
    // 0x8006F548, name descriptive: converts Shift-JIS text
    unsigned int ConvertUnicode(std::wstring& dest, const char* text);
    // 0x8006F684, name descriptive: reads the table of the codes
    int ReadCodeTable(const char* data, unsigned int size);

    // 0x803D716C, weak, name in LastWorld_tools.rso, assigned by elimination
    static Font* Order() { return instance_; }

    // Space that is taken off on both sides of a character, always 0. Inlined in 0x8006D7B0, 0x8006EF48 and 0x8006F17C,
    // the name is descriptive.
    static float GetSpace() {
        float space = 0.0f;
        return space;
    }

    void DrawVertices(int num, Texture* texture, unsigned int flags);

    static Font* instance_;  // 0x8087EEC8

    Texture mTextures[LANG_NUM][SIZE_NUM][PAGE_NUM];              // +0x00000
    TableInfo mTables[LANG_NUM][SIZE_NUM][PAGE_NUM];              // +0x00A80
    LH_Binary mFiles[LANG_NUM][SIZE_NUM][PAGE_NUM];               // +0x010A0: .gly files that are loading
    VertexPosColorUV2 mVertices[BUFFER_CHARA_NUM][4];             // +0x01260: characters with the same texture
    unsigned short mSjisToUnicode[0x80][0x100];                   // +0x03260
    unsigned short mUnicodeToSjis[0x100][0x100];                  // +0x13260
    LH_Binary mUnk33260;                                          // +0x33260, never used
    Matrix3x4 mMatrix;                                            // +0x33268: set by DrawHelper::ComDrawFont
    int mIsTown;                                                  // +0x33298: the files of the town are loaded
    int mIsLoading;                                               // +0x3329C
    static_vector<FontParts, 512> mParts;                         // +0x332A0
};

}  // namespace atn

#endif  // ATN_FONT_H
