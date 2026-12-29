#include "atn/Font.h"

#include "MemoryTag.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/GraphicsDevice.h"
#include "atn/Loader.h"
#include "atn/MatrixUtil.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include <revolution/GX.h>

#include <tns/endian.hpp>

#define HIBYTE(value) (((value) >> 8) & 0xFF)
#define LOBYTE(value) ((value) & 0xFF)

namespace atn {

static const char* sCodeTableName = "cp932_unicode.tbl";  // 0x8087D730

Font* Font::instance_;  // 0x8087EEC8

// Name of a texture. The Japanese files depend on the language of the game.
static void GetTextureName(char* name, int lang, int size, int page, bool town) {  // 0x8006C6A0, name descriptive
    if (lang == 1) {
        if (GetLangType() == 0) {
            if (size == 0) {
                sprintf(name, "font_%02d_%02d%s_jp.texture", lang + 1, page + 1, town ? "_town" : "");
            } else {
                sprintf(name, "font_%02d_%02d_s_jp.texture", lang + 1, page + 1);
            }
        } else {
            if (size == 0) {
                sprintf(name, "font_%02d_%02d%s_en.texture", lang + 1, page + 1, town ? "_town" : "");
            } else {
                sprintf(name, "font_%02d_%02d_s_en.texture", lang + 1, page + 1);
            }
        }
    } else {
        if (size == 0) {
            sprintf(name, "font_%02d_%02d%s.texture", lang + 1, page + 1, town ? "_town" : "");
        } else {
            sprintf(name, "font_%02d_%02d_s.texture", lang + 1, page + 1);
        }
    }
}

void Font::CreateInstance() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_6, "", "", 0) Font;
    }
}

void Font::DeleteInstance() {
    if (instance_ != 0) {
        delete instance_;
        instance_ = 0;
    }
}

Font::Font() : mIsTown(0), mIsLoading(0) {
    mMatrix.SetIdentity();
    memset(mSjisToUnicode, 0, sizeof(mSjisToUnicode));
    memset(mUnicodeToSjis, 0, sizeof(mUnicodeToSjis));
}

// Inlined in 0x8006C858, the linker removed the copy of its own.
// The weak ~TableInfo behind the constructor shows that it stood here.
Font::~Font() {}

static inline void LoadCodeTable(Font& font, const std::string& path) {
    std::string tableName = path + "/";
    tableName += sCodeTableName;
    LH_Binary file;
    file.LoadRequestWait(tableName.c_str());
    font.ReadCodeTable(file.GetBuffer(), file.GetSize());
}

int Font::LoadFiles(const std::string& path) {
    std::string name;
    char fileName[0x40];
    for (int size = 0; size < SIZE_NUM; size++) {
        for (int lang = 0; lang < LANG_NUM; lang++) {
            for (int page = 0; page < PAGE_NUM; page++) {
                GetTextureName(fileName, lang, size, page, false);
                name = path + "/" + fileName;
                if (Loader::sInstance != 0 && Loader::sInstance->IsAddTypeDirectory() == 0) {
                    name = "data/texture/";
                    name += fileName;
                }
                if (!FileExist(name.c_str())) {
                    break;
                }
                mTextures[lang][size][page].LoadRequestWait(name.c_str());
                if (Loader::sInstance != 0 && Loader::sInstance->IsAddTypeDirectory() == 0) {
                    name = path + "/" + fileName;
                }
                FileChangeExtension(name, "gly");
                LH_Binary file;
                file.LoadRequestWait(name.c_str());
                ReadGlyphs(lang, size, page, file.GetBuffer(), file.GetSize());
            }
        }
    }

    LoadCodeTable(*this, path);
    return 1;
}

void Font::LoadNormalFiles(int town) {
    if (mIsTown != 0) {
        mIsTown = 0;
        mIsLoading = 1;
        std::string name;
        char fileName[0x40];
        for (int size = 0; size < SIZE_NUM; size++) {
            for (int page = 1; page < PAGE_NUM; page++) {
                mTextures[1][size][page].Release();
                mTables[1][size][page].Release();
                GetTextureName(fileName, 1, size, page, false);
                name = "data/texture/";
                name += fileName;
                if (!FileExist(name.c_str())) {
                    break;
                }
                mTextures[1][size][page].LoadRequest(name.c_str());
                name = "font/";
                name += fileName;
                FileChangeExtension(name, "gly");
                mFiles[1][size][page].LoadRequest(name.c_str());
            }
        }
    }
}

int Font::IsLoading() {
    if (mIsLoading == 0) {
        return 0;
    }
    for (int size = 0; size < SIZE_NUM; size++) {
        for (int page = 1; page < PAGE_NUM; page++) {
            if (mTextures[1][size][page].IsLoading()) {
                return 1;
            }
            if (mFiles[1][size][page].IsLoading()) {
                return 1;
            }
        }
    }
    for (int size = 0; size < SIZE_NUM; size++) {
        for (int page = 1; page < PAGE_NUM; page++) {
            if (mTables[1][size][page].mGlyphs == 0 && mFiles[1][size][page].GetBuffer() != 0) {
                ReadGlyphs(1, size, page, mFiles[1][size][page].GetBuffer(), mFiles[1][size][page].GetSize());
                mFiles[1][size][page].Release();
            }
        }
    }
    mIsLoading = 0;
    return 0;
}

int Font::ReadGlyphs(int lang, int size, int page, const char* data, unsigned int dataSize) {
    TableInfo& table = mTables[lang][size][page];
    table.mNum = tns::be_load<unsigned short>(data);
    data += 2;
    table.mHeight = tns::be_load<unsigned short>(data);
    data += 2;
    table.mUnk08 = tns::be_load<short>(data) / 32767.0f;
    data += 2;
    table.mVHeight = tns::be_load<short>(data) / 32767.0f;
    data += 2;
    table.mTop = tns::be_load<short>(data) / 32767.0f;
    data += 2;
    table.mGlyphs = new (MEMORY_TAG_6, "", "", 0) Info[table.mNum];
    memcpy(table.mGlyphs, data, sizeof(Info) * table.mNum);
    tns::be_swap_in_place<unsigned short>(table.mGlyphs, sizeof(Info) / sizeof(unsigned short) * table.mNum);
    table.mFirstCode = table.mGlyphs[0].mCode;
    table.mLastCode = table.mGlyphs[table.mNum - 1].mCode;
    return 1;
}

int Font::FindGlyph(float size, wchar_t code, int lang, GlyphIndex* result) {
    int found = 0;
    int sizeIndex = 0;
    if (size <= 15.001f) {
        sizeIndex = 1;
    }
    result->mLang = lang;
    for (; sizeIndex >= 0; sizeIndex--) {
        for (unsigned int page = 0; page < PAGE_NUM; page++) {
            if (page >= 1) {
                result->mLang = 1;
            }
            const TableInfo& table = mTables[result->mLang][sizeIndex][page];
            const Info* glyphs = table.mGlyphs;
            if (glyphs == 0) {
                break;
            }
            if (code <= table.mLastCode && table.mNum != 0) {
                int low = 0;
                int high = table.mNum;
                while (low <= high) {
                    int middle = (low + high) >> 1;
                    unsigned short middleCode = glyphs[middle].mCode;
                    if (code == middleCode) {
                        result->mPage = page;
                        found = 1;
                        result->mIndex = middle;
                        result->mSize = sizeIndex;
                        break;
                    }
                    if (middleCode < code) {
                        low = middle + 1;
                    }
                    if (middleCode >= code) {
                        high = middle - 1;
                    }
                }
                if (found) {
                    break;
                }
            }
        }
        if (found) {
            break;
        }
    }
    return found;
}

// Draws the characters in the buffer. Inlined four times in Font::DrawText; the name is descriptive.
inline void Font::DrawVertices(int num, Texture* texture, unsigned int flags) {
    if ((flags & DRAW_3D) == DRAW_3D) {
        GraphicsDevice::instance_->SetTexture(0, texture);
        GXBegin(GX_QUADS, GX_VTXFMT0, num * 4);
        for (int i = 0; i < num; i++) {
            for (int j = 0; j < 4; j++) {
                GXPosition3f32(mVertices[i][j].mPosition.x, mVertices[i][j].mPosition.y, mVertices[i][j].mPosition.z);
                GXColor1u32(mVertices[i][j].mColor << 8 | mVertices[i][j].mColor >> 24);
                GXTexCoord2f32(mVertices[i][j].mUv.x, mVertices[i][j].mUv.y);
            }
        }
        GXEnd();
    } else {
        GraphicsDevice::instance_->SetTexture(0, texture);
        GXBegin(GX_QUADS, GX_VTXFMT0, num * 4);
        for (int i = 0; i < num; i++) {
            for (int j = 0; j < 4; j++) {
                GXPosition2f32(mVertices[i][j].mPosition.x, mVertices[i][j].mPosition.y);
                GXColor1u32(mVertices[i][j].mColor << 8 | mVertices[i][j].mColor >> 24);
                GXTexCoord2f32(mVertices[i][j].mUv.x, mVertices[i][j].mUv.y);
            }
        }
        GXEnd();
    }
}

void Font::DrawText(RenderManager* manager, float x, float y, float width, float height, const wchar_t* text,
                    unsigned int color, unsigned int flags, int lang, float spacing, unsigned int offsetColor,
                    float offsetX, float offsetY) {
    unsigned int length = wcslen(text);
    int num = 0;
    Texture* texture = 0;
    bool hasOffset = (flags & DRAW_SHADOW) == DRAW_SHADOW || (flags & DRAW_OUTLINE4) == DRAW_OUTLINE4 ||
                     (flags & DRAW_OUTLINE8) == DRAW_OUTLINE8;
    int passNum = hasOffset ? 2 : 1;
    for (int pass = 0; pass < passNum; pass++) {
        float pos = 0.0f;
        for (unsigned int i = 0; i < length; i++) {
            wchar_t code = text[i];
            GlyphIndex index;
            if (FindGlyph(width, code, lang, &index)) {
                if ((texture != &mTextures[index.mLang][index.mSize][index.mPage] && num > 0) ||
                    num >= BUFFER_CHARA_NUM) {
                    DrawVertices(num, texture, flags);
                    num = 0;
                }
                const TableInfo& table = mTables[index.mLang][index.mSize][index.mPage];
                const Info& glyph = table.mGlyphs[index.mIndex];
                texture = &mTextures[index.mLang][index.mSize][index.mPage];
                float left = 2.0f * glyph.GetLeft();
                float charaWidth = 2.0f * glyph.GetWidth();
                float right = 2.0f * glyph.GetRight();
                // Not used. The game converts the width a second time here (stack slots at 0x8006DC48 and 0x8006DC70);
                // only the width fits. It is the width without the dashes that are added below.
                float glyphWidth = 2.0f * glyph.GetWidth();
                float u0 = glyph.GetU();
                float v0 = glyph.GetV();
                float u1 = u0 + glyph.GetUWidth();
                float v1 = v0 + table.mVHeight;
                float top = floor(table.mTop * height + 0.1f);
                float offset;
                if ((flags & DRAW_PROPORTIONAL) == DRAW_PROPORTIONAL) {
                    pos += left * width;
                    offset = 0.0f;
                } else if (code < 0xFF) {
                    offset = 0.5f * (0.5f * ((1.0f - charaWidth) * width));
                } else {
                    offset = 0.5f * ((1.0f - charaWidth) * width);
                }
                // A row of dashes becomes one long dash.
                int skip = 0;
                if (code == 0x2015) {
                    for (unsigned int j = i + 1; j < length; j++) {
                        if (code != text[j]) {
                            break;
                        }
                        // BUG: this doubles the width each time, which is too much from the third dash on.
                        charaWidth += charaWidth;
                        skip++;
                    }
                }
                pos -= width * GetSpace();
                float start = offset + pos;
                float x0 = start + x;
                float y0 = y + top;
                float x1 = charaWidth * width + x0;
                float y1 = y0 + height;
                Vector3 positions[4];
                if ((flags & DRAW_SHADOW) == DRAW_SHADOW && pass == 0) {
                    positions[0] = Vector3(x0 + offsetX, y0 + offsetY, 0.0f).GetTransformed(mMatrix);
                    positions[1] = Vector3(x1 + offsetX, y0 + offsetY, 0.0f).GetTransformed(mMatrix);
                    positions[2] = Vector3(x1 + offsetX, y1 + offsetY, 0.0f).GetTransformed(mMatrix);
                    positions[3] = Vector3(x0 + offsetX, y1 + offsetY, 0.0f).GetTransformed(mMatrix);
                    mVertices[num][0].Set(positions[0], offsetColor, Vector4(u0, v0, 0.0f, 0.0f));
                    mVertices[num][1].Set(positions[1], offsetColor, Vector4(u1, v0, 1.0f, 0.0f));
                    mVertices[num][2].Set(positions[2], offsetColor, Vector4(u1, v1, 1.0f, 1.0f));
                    mVertices[num][3].Set(positions[3], offsetColor, Vector4(u0, v1, 0.0f, 1.0f));
                    num++;
                } else if ((flags & DRAW_OUTLINE4) == DRAW_OUTLINE4 && pass == 0) {
                    for (int j = 0; j < 4; j++) {
                        if (num >= BUFFER_CHARA_NUM) {
                            DrawVertices(num, texture, flags);
                            num = 0;
                        }
                        float dx = j == 0 ? -offsetX : j == 1 ? offsetX : 0.0f;
                        float dy = j == 2 ? -offsetY : j == 3 ? offsetY : 0.0f;
                        positions[0] = Vector3(x0 + dx, y0 + dy, 0.0f).GetTransformed(mMatrix);
                        positions[1] = Vector3(x1 + dx, y0 + dy, 0.0f).GetTransformed(mMatrix);
                        positions[2] = Vector3(x1 + dx, y1 + dy, 0.0f).GetTransformed(mMatrix);
                        positions[3] = Vector3(x0 + dx, y1 + dy, 0.0f).GetTransformed(mMatrix);
                        mVertices[num][0].Set(positions[0], offsetColor, Vector4(u0, v0, 0.0f, 0.0f));
                        mVertices[num][1].Set(positions[1], offsetColor, Vector4(u1, v0, 1.0f, 0.0f));
                        mVertices[num][2].Set(positions[2], offsetColor, Vector4(u1, v1, 1.0f, 1.0f));
                        mVertices[num][3].Set(positions[3], offsetColor, Vector4(u0, v1, 0.0f, 1.0f));
                        num++;
                    }
                } else if ((flags & DRAW_OUTLINE8) == DRAW_OUTLINE8 && pass == 0) {
                    // 0 3 5
                    // 1   6
                    // 2 4 7
                    for (int j = 0; j < 8; j++) {
                        if (num >= BUFFER_CHARA_NUM) {
                            DrawVertices(num, texture, flags);
                            num = 0;
                        }
                        float dx = j < 3 ? -offsetX : j >= 5 ? offsetX : 0.0f;
                        float dy = (j == 0 || j == 3 || j == 5)   ? -offsetY
                                   : (j == 2 || j == 4 || j == 7) ? offsetY
                                                                  : 0.0f;
                        positions[0] = Vector3(x0 + dx, y0 + dy, 0.0f).GetTransformed(mMatrix);
                        positions[1] = Vector3(x1 + dx, y0 + dy, 0.0f).GetTransformed(mMatrix);
                        positions[2] = Vector3(x1 + dx, y1 + dy, 0.0f).GetTransformed(mMatrix);
                        positions[3] = Vector3(x0 + dx, y1 + dy, 0.0f).GetTransformed(mMatrix);
                        mVertices[num][0].Set(positions[0], offsetColor, Vector4(u0, v0, 0.0f, 0.0f));
                        mVertices[num][1].Set(positions[1], offsetColor, Vector4(u1, v0, 1.0f, 0.0f));
                        mVertices[num][2].Set(positions[2], offsetColor, Vector4(u1, v1, 1.0f, 1.0f));
                        mVertices[num][3].Set(positions[3], offsetColor, Vector4(u0, v1, 0.0f, 1.0f));
                        num++;
                    }
                } else {
                    positions[0] = Vector3(x0, y0, 0.0f).GetTransformed(mMatrix);
                    positions[1] = Vector3(x1, y0, 0.0f).GetTransformed(mMatrix);
                    positions[2] = Vector3(x1, y1, 0.0f).GetTransformed(mMatrix);
                    positions[3] = Vector3(x0, y1, 0.0f).GetTransformed(mMatrix);
                    mVertices[num][0].Set(positions[0], color, Vector4(u0, v0, 0.0f, 0.0f));
                    mVertices[num][1].Set(positions[1], color, Vector4(u1, v0, 1.0f, 0.0f));
                    mVertices[num][2].Set(positions[2], color, Vector4(u1, v1, 1.0f, 1.0f));
                    mVertices[num][3].Set(positions[3], color, Vector4(u0, v1, 0.0f, 1.0f));
                    num++;
                }
                if ((flags & DRAW_PROPORTIONAL) == DRAW_PROPORTIONAL) {
                    pos += charaWidth * width;
                    pos += right * width;
                } else if (code < 0xFF) {
                    pos += 0.5f * width;
                } else {
                    pos += width;
                }
                pos -= width * GetSpace();
                i += skip;
            } else {
                pos += width;
            }
            pos += spacing;
        }
    }
    if (texture != 0 && num > 0) {
        DrawVertices(num, texture, flags);
    }
}

float Font::GetFontSizeUnicode(float size, const wchar_t* text, bool proportional, int lang, float spacing) {
    float width = 0.0f;
    unsigned int length = wcslen(text);
    if (proportional) {
        for (unsigned int i = 0; i < length; i++) {
            wchar_t code = text[i];
            GlyphIndex index;
            if (FindGlyph(size, code, lang, &index)) {
                const Info& glyph = mTables[index.mLang][index.mSize][index.mPage].mGlyphs[index.mIndex];
                width += size * (2.0f * glyph.GetLeft());
                width += size * (2.0f * glyph.GetWidth());
                width += size * (2.0f * glyph.GetRight());
            } else if (code <= 0xFF) {
                width += 0.5f * size;
            } else {
                width += size;
            }
            width -= 2.0f * (size * GetSpace());
            width += spacing;
        }
    } else {
        for (unsigned int i = 0; i < length; i++) {
            if (text[i] <= 0xFF) {
                width += 0.5f * size;
            } else {
                width += size;
            }
            width += spacing;
        }
    }
    return width;
}

float Font::GetFontSizeUnicode(float size, wchar_t code, bool proportional, int lang) {
    float width = 0.0f;
    if (proportional) {
        GlyphIndex index;
        if (FindGlyph(size, code, lang, &index)) {
            const Info& glyph = mTables[index.mLang][index.mSize][index.mPage].mGlyphs[index.mIndex];
            width += size * (2.0f * glyph.GetLeft());
            width += size * (2.0f * glyph.GetWidth());
            width += size * (2.0f * glyph.GetRight());
            width -= 2.0f * (size * GetSpace());
        } else if (code <= 0xFF) {
            width += 0.5f * size;
        } else {
            width += size;
        }
    } else {
        if (code <= 0xFF) {
            width = 0.5f * size;
        } else {
            width = size;
        }
    }
    return width;
}

unsigned int Font::ConvertUnicode(wchar_t* dest, const char* text, unsigned long size) {
    if (dest == 0 || text == 0) {
        return 0;
    }
    unsigned int num = 0;
    unsigned int length = strlen(text);
    for (unsigned int i = 0; i < length; i++) {
        unsigned short code;
        const char* p = &text[i];
        if ((unsigned char)text[i] >= 0x80) {
            code = (unsigned char)p[1];
            code |= (unsigned char)p[0] << 8;
            i++;
            unsigned short high = HIBYTE(code) - 0x80;
            dest[num++] = mSjisToUnicode[high][LOBYTE(code)];
        } else {
            dest[num++] = *p;
        }
        if (num >= size - 1) {
            if (i < length - 1) {
                char message[0x100];
                sprintf(message, "[ConvertUnicode] dest wstring over %s\n", text);
                ErrorMessage::instance_->AddError(message);
            }
            break;
        }
    }
    dest[num] = 0;
    return num + 1;
}

unsigned int Font::ConvertSjis(char* dest, const wchar_t* text, unsigned long size) {
    if (text == 0 || dest == 0) {
        return 0;
    }
    unsigned int num = 0;
    unsigned int length = wcslen(text);
    for (unsigned int i = 0; i < length; i++) {
        wchar_t code = text[i];
        if (code <= 0x7F) {
            dest[num++] = code;
        } else {
            if (num >= size - 2) {
                break;
            }
            dest[num++] = HIBYTE(mUnicodeToSjis[HIBYTE(code)][LOBYTE(code)]);
            dest[num++] = LOBYTE(mUnicodeToSjis[HIBYTE(code)][LOBYTE(code)]);
        }
        if (num >= size - 1) {
            if (i < length - 1) {
                char message[0x100];
                dest[num] = 0;
                sprintf(message, "[ConvertSjis] dest string over %s\n", dest);
                ErrorMessage::instance_->AddError(message);
            }
            break;
        }
    }
    dest[num] = 0;
    return num + 1;
}

unsigned int Font::ConvertUnicode(std::wstring& dest, const char* text) {
    wchar_t buffer[0x100];
    unsigned int length = ConvertUnicode(buffer, text, 0x100);
    dest = buffer;
    return length;
}

unsigned int Font::ConvertSjis(std::string& dest, const wchar_t* text) {
    char buffer[0x100];
    unsigned int length = ConvertSjis(buffer, text, 0x100);
    dest = buffer;
    return length;
}

// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
int Font::ReadCodeTable(const char* data, unsigned int size) {
    if (data == 0) {
        return 0;
    }
    unsigned int unicode;
    int sjisHigh;
    for (unsigned int i = 0; i < size; i += 4) {
        unsigned short sjis = tns::be_load<unsigned short>(&data[i]);
        if (sjis == 0xFFFF) {
            break;
        }
        unicode = tns::be_load<unsigned short>(&data[i + 2]);
        sjisHigh = HIBYTE(sjis);
        unsigned short high = HIBYTE(unicode);
        unsigned short low = LOBYTE(unicode);
        // The game has a pass for every table: remains of the unrolled loop are left at 0x8006F6E8.
        for (int j = 0; j < 2; j++) {
            if (j == 0) {
                mUnicodeToSjis[high][low] = sjis;
            } else if (sjisHigh >= 0x80) {
                unsigned short row = sjisHigh - 0x80;
                mSjisToUnicode[row][LOBYTE(sjis)] = unicode;
            }
        }
    }
    return 1;
}

}  // namespace atn
