#include <nw4hbm/lyt.h>
#include <nw4hbm/ut.h>

#include <cstring>
#include <cwchar>

/******************************************************************************
 *
 * Utility functions
 *
 ******************************************************************************/
namespace {

using namespace nw4hbm;
using namespace nw4hbm::lyt;

// Character of a string in a resource file (UTF-16). One wchar_t in memory holds
// one of these, also where wchar_t is wider.
typedef be_u16 ResChar;

inline u8 ClampColor(s16 value) {
    return value < 0 ? 0 : (value > 255 ? 255 : value);
}

ut::Color GetColor(const GXColorS10& rColor16) {
    GXColor color8 = {ClampColor(rColor16.r), ClampColor(rColor16.g),
                      ClampColor(rColor16.b), ClampColor(rColor16.a)};

    return ut::Color(color8);
}

// Forward declarations for local template helpers
template <typename T>
int CalcLineRectImpl(ut::Rect* pRect, ut::TextWriterBase<T>* pWriter,
                     const T* pStr, int len, f32 width, bool* pHasNextLine);

template <typename T>
void CalcStringRectImpl(ut::Rect* pRect, ut::TextWriterBase<T>* pWriter,
                        const T* pStr, int len, f32 width);

template <typename T>
int CalcLineRectImpl(ut::Rect* pRect, ut::TextWriterBase<T>* pWriter,
                     const T* pStr, int len, f32 width, bool* pHasNextLine) {
    ut::PrintContext<T> context = { pWriter, pStr };

    const ut::Font* pFont = pWriter->GetFont();

    f32 lineWidth = 0.0f;
    bool charSpace = false;
    const T* pPrevStream = NULL;

    ut::CharStrmReader reader = pFont->GetCharStrmReader();

    pRect->left = 0.0f;
    pRect->right = 0.0f;
    pRect->top = ut::Min(0.0f, pWriter->GetLineHeight());
    pRect->bottom = ut::Max(0.0f, pWriter->GetLineHeight());

    *pHasNextLine = false;
    reader.Set(pStr);
    ut::Rect prevRect = *pRect;
    u16 ch = reader.Next();

    while (static_cast<const T*>(reader.GetCurrentPos()) - pStr <= len) {
        if (ch < ' ') {
            ut::Rect r(lineWidth, 0.0f, 0.0f, 0.0f);

            context.str = static_cast<const T*>(reader.GetCurrentPos());
            context.flags = charSpace ? 0 : ut::PrintContext<T>::FLAGS_CHARSPACE;

            pWriter->SetCursorX(lineWidth);

            typename ut::TagProcessorBase<T>::Operation oper =
                pWriter->GetTagProcessor()->CalcRect(&r, ch, &context);

            reader.Set(context.str);

            pRect->left = ut::Min(pRect->left, r.left);
            pRect->top = ut::Min(pRect->top, r.top);
            pRect->right = ut::Max(pRect->right, r.right);
            pRect->bottom = ut::Max(pRect->bottom, r.bottom);

            lineWidth = pWriter->GetCursorX();

            if (pRect->right - pRect->left > width) {
                *pHasNextLine = true;
                break;
            }

            if (oper == ut::TagProcessorBase<T>::OPERATION_END_DRAW) {
                return len;
            }

            if (oper == ut::TagProcessorBase<T>::OPERATION_NO_CHAR_SPACE) {
                charSpace = false;
            } else if (oper == ut::TagProcessorBase<T>::OPERATION_CHAR_SPACE) {
                charSpace = true;
            } else if (oper == ut::TagProcessorBase<T>::OPERATION_NEXT_LINE) {
                break;
            }
        } else {
            if (charSpace) {
                lineWidth += pWriter->GetCharSpace();
            }

            charSpace = true;

            if (pWriter->IsWidthFixed()) {
                lineWidth += pWriter->GetFixedWidth();
            } else {
                lineWidth += static_cast<f32>(pWriter->GetFont()->GetCharWidth(ch)) *
                             pWriter->GetScaleH();
            }

            pRect->left = ut::Min(pRect->left, lineWidth);
            pRect->right = ut::Max(pRect->right, lineWidth);

            if (pRect->right - pRect->left > width) {
                *pHasNextLine = true;
                break;
            }
        }

        pPrevStream = static_cast<const T*>(reader.GetCurrentPos());
        ch = reader.Next();
        prevRect = *pRect;
    }

    if (*pHasNextLine && pPrevStream != NULL) {
        *pRect = prevRect;
        return static_cast<int>(pPrevStream - pStr);
    }

    return static_cast<int>(static_cast<const T*>(reader.GetCurrentPos()) - pStr);
}

template <typename T>
void CalcStringRectImpl(ut::Rect* pRect, ut::TextWriterBase<T>* pWriter,
                        const T* pStr, int len, f32 width) {
    pRect->left = 0.0f;
    pRect->right = 0.0f;
    pRect->top = 0.0f;
    pRect->bottom = 0.0f;

    pWriter->SetCursor(0.0f, 0.0f);

    do {
        ut::Rect r;
        bool hasNextLine;

        int consumed =
            CalcLineRectImpl(&r, pWriter, pStr, len, width, &hasNextLine);

        if (hasNextLine) {
            CalcLineRectImpl(&r, pWriter, L"\n", 1, width, &hasNextLine);
        }

        pStr += consumed;
        len -= consumed;

        // Expand the output rect to encompass this line's rect
        {
            f32 newLeft = r.left;
            pRect->left = pRect->left > newLeft ? newLeft : pRect->left;
        }
        {
            f32 newTop = r.top;
            pRect->top = pRect->top > newTop ? newTop : pRect->top;
        }
        {
            f32 newRight = r.right;
            pRect->right = pRect->right < newRight ? newRight : pRect->right;
        }
        {
            f32 newBottom = r.bottom;
            pRect->bottom = pRect->bottom < newBottom ? newBottom : pRect->bottom;
        }
    } while (len > 0);
}

template <typename T>
void CalcStringRect(ut::Rect* pRect, const ut::TextWriterBase<T>* pWriter,
                    const T* pStr, int len, f32 width) {
    ut::TextWriterBase<T> writer = *pWriter;
    CalcStringRectImpl(pRect, &writer, pStr, len, width);
}

template <typename T>
int CalcLineStrNum(f32* pWidth, ut::TextWriterBase<T>* pWriter, const T* pStr,
                   int len, f32 width, bool* pHasNextLine) {
    ut::Rect rect;

    ut::TextWriterBase<T> writer = *pWriter;
    writer.SetCursor(0.0f, 0.0f);
    int num = CalcLineRectImpl(&rect, &writer, pStr, len, width, pHasNextLine);
    *pWidth = rect.GetWidth();

    return num;
}

} // namespace

namespace nw4hbm {
namespace lyt {

NW4R_UT_RTTI_DEF_DERIVED(TextBox, Pane);

/******************************************************************************
 *
 * TextBox
 *
 ******************************************************************************/
inline u16 TextBox::GetStringBufferLength() const {
    if (mTextBufBytes == 0) {
        return 0;
    }

    return mTextBufBytes / sizeof(wchar_t) - 1;
}

TextBox::TextBox(const res::TextBox* pRes, const ResBlockSet& rBlockSet)
    : Pane(pRes) {

    u16 len = pRes->textBufBytes / sizeof(ResChar);
    if (len > 0) {
        len--;
    }

    Init(len);

    if (pRes->textStrBytes >= sizeof(ResChar) && mTextBuf != NULL) {
        const ResChar* const pResStr =
            detail::ConvertOffsToPtr<ResChar>(pRes, pRes->textStrOffset);

        u16 resLen = pRes->textStrBytes / sizeof(ResChar) - 1;

        // SetString, with the conversion of each character
        mTextLen = ut::Min<u16>(resLen, GetStringBufferLength());
        for (u16 i = 0; i < mTextLen; i++) {
            mTextBuf[i] = pResStr[i];
        }
        mTextBuf[mTextLen] = L'\0';
    }

    for (int i = 0; i < TEXTCOLOR_MAX; i++) {
        mTextColors[i] = pRes->textCols[i];
    }

    mFontSize = pRes->fontSize;
    mTextPosition = pRes->textPosition;
    mCharSpace = pRes->charSpace;
    mLineSpace = pRes->lineSpace;

    const res::Font* const pResFonts = detail::ConvertOffsToPtr<res::Font>(
        rBlockSet.pFontList, sizeof(res::FontList));

    const char* const pFontName = detail::ConvertOffsToPtr<char>(
        pResFonts, pResFonts[pRes->fontIdx].nameStrOffset);

    ut::Font* pFont = rBlockSet.pResAccessor->GetFont(pFontName);

    if (pFont != NULL) {
        mpFont = pFont;
    } else {
        void* pFontBinary = rBlockSet.pResAccessor->GetResource(
            ArcResourceAccessor::RES_TYPE_FONT, pFontName, NULL);

        if (pFontBinary != NULL) {
            void* pFontBuf = Layout::AllocMemory(sizeof(ut::ResFont));

            if (pFontBuf != NULL) {
                ut::ResFont* pResFont = new (pFontBuf) ut::ResFont();
                pResFont->SetResource(pFontBinary);

                mpFont = pResFont;
                mBits.bAllocFont = true;
            }
        }
    }

    void* pMaterialBuf = Layout::AllocMemory(sizeof(Material));

    if (pMaterialBuf != NULL) {
        const be_u32* const pMatOffsetTbl = detail::ConvertOffsToPtr<be_u32>(
            rBlockSet.pMaterialList, sizeof(res::MaterialList));

        const res::Material* const pResMaterial =
            detail::ConvertOffsToPtr<res::Material>(
                rBlockSet.pMaterialList, pMatOffsetTbl[pRes->materialIdx]);

        Material* pMaterial =
            new (pMaterialBuf) Material(pResMaterial, rBlockSet);

        mpMaterial = pMaterial;
    }
}

// NOTE: Init/GetTextDrawRect/GetFont/SetFont/GetTextMagH/GetTextMagV/
// MakeDrawFlag/GetStringBufferLength are NOT standalone retail symbols in the
// nw4hbm (HBM) TextBox unit - the retail build only emits the 16 functions
// listed in the split. They are kept here as inline definitions so MWCC folds
// them into their single call sites (ctor, dtor, SetString, DrawSelf) and emits
// no out-of-line copies, keeping the unit's .text within the retail budget.
inline void TextBox::Init(u16 len) {
    mTextBuf = NULL;
    mTextBufBytes = 0;
    mTextLen = 0;

    mpFont = NULL;
    mFontSize = Size(0.0f, 0.0f);

    SetTextPositionH(HORIZONTALPOSITION_CENTER);
    SetTextPositionV(VERTICALPOSITION_CENTER);

    mLineSpace = 0.0f;
    mCharSpace = 0.0f;

    mpTagProcessor = NULL;

    std::memset(&mBits, 0, sizeof(mBits));

    if (len > 0) {
        AllocStringBuffer(len);
    }
}

TextBox::~TextBox() {
    SetFont(NULL);

    if (mpMaterial != NULL && !mpMaterial->IsUserAllocated()) {
        mpMaterial->~Material();
        Layout::FreeMemory(mpMaterial);
        mpMaterial = NULL;
    }

    FreeStringBuffer();
}

ut::Color TextBox::GetVtxColor(u32 idx) const {
    return mTextColors[idx >> 1];
}

void TextBox::SetVtxColor(u32 idx, ut::Color color) {
    mTextColors[(idx & 0x7ffffffe) >> 1] = color;
}

u8 TextBox::GetVtxColorElement(u32 idx) const {
    return reinterpret_cast<const u8*>(
        &mTextColors[idx / (4 * TEXTCOLOR_MAX)])[idx % 4];
}

void TextBox::SetVtxColorElement(u32 idx, u8 value) {
    reinterpret_cast<u8*>(&mTextColors[idx / (4 * TEXTCOLOR_MAX)])[idx % 4] =
        value;
}

inline ut::Rect TextBox::GetTextDrawRect(const DrawInfo& rInfo) const {
    ut::WideTextWriter writer;
    ut::Rect rect = GetTextDrawRect(&writer);

    if (rInfo.IsYAxisUp()) {
        rect.top = -rect.top;
        rect.bottom = -rect.bottom;
    }

    return rect;
}

void TextBox::DrawSelf(const DrawInfo& rInfo) {
    if (mTextBuf == NULL || mpFont == NULL || mpMaterial == NULL) {
        return;
    }

    LoadMtx(rInfo);

    ut::WideTextWriter writer;
    writer.SetFont(*mpFont);
    writer.SetFontSize(mFontSize.width, mFontSize.height);
    writer.SetLineSpace(mLineSpace);
    writer.SetCharSpace(mCharSpace);

    ut::Color top =
        detail::MultipleAlpha(mTextColors[TEXTCOLOR_TOP], mGlbAlpha);
    ut::Color bottom =
        detail::MultipleAlpha(mTextColors[TEXTCOLOR_BOTTOM], mGlbAlpha);

    writer.SetGradationMode(top != bottom ? ut::CharWriter::GRADMODE_V
                                          : ut::CharWriter::GRADMODE_NONE);
    writer.SetTextColor(top, bottom);

    ut::Color min = GetColor(mpMaterial->GetTevColor(TEVCOLOR_REG0));
    ut::Color max = GetColor(mpMaterial->GetTevColor(TEVCOLOR_REG1));
    writer.SetColorMapping(min, max);

    if (mpTagProcessor != NULL) {
        writer.SetTagProcessor(mpTagProcessor);
    }

    writer.SetupGX();

    ut::Rect rect = GetTextDrawRect(&writer);
    f32 lineMagH = GetTextMagH();
    f32 totalWidth = rect.GetWidth();

    const wchar_t* pStr = mTextBuf;
    writer.SetCursor(rect.left, rect.top);

    int remaining = mTextLen;

    while (remaining > 0) {
        f32 lineWidth;
        bool hasNextLine;
        int consumed = CalcLineStrNum(&lineWidth, &writer, pStr, remaining,
                                      mSize.width, &hasNextLine);

        f32 x = rect.left + (totalWidth - lineWidth) * lineMagH;
        writer.SetCursorX(x);

        writer.Print(pStr, consumed);

        if (hasNextLine) {
            writer.Print(L"\n");
        }

        pStr += consumed;
        remaining -= consumed;
    }
}

void TextBox::AllocStringBuffer(u16 len) {
    if (len == 0) {
        return;
    }

    u32 chars = len + 1;
    u32 bytes = chars * sizeof(wchar_t);

    if (bytes > mTextBufBytes) {
        FreeStringBuffer();
        // One more than the terminator: CalcLineRectImpl counts the terminator
        // into the last line, and then the text writer reads one character
        // ahead of that (it does not use it).
        mTextBuf = static_cast<wchar_t*>(
            Layout::AllocMemory(bytes + sizeof(wchar_t)));

        if (mTextBuf != NULL) {
            mTextBufBytes = bytes;
            mTextBuf[chars] = L'\0';
        }
    }
}

void TextBox::FreeStringBuffer() {
    if (mTextBuf == NULL) {
        return;
    }

    Layout::FreeMemory(mTextBuf);
    mTextBuf = NULL;
    mTextBufBytes = 0;
}

u16 TextBox::SetString(const wchar_t* pStr, u16 pos) {
    return SetString(pStr, pos, std::wcslen(pStr));
}

u16 TextBox::SetString(const wchar_t* pStr, u16 pos, u16 len) {
    if (mTextBuf == NULL) {
        return 0;
    }

    const u16 maxlen = GetStringBufferLength();
    if (pos >= maxlen) {
        return 0;
    }

    const u16 chars = ut::Min<u16>(len, maxlen - pos);
    memcpy(&mTextBuf[pos], pStr, chars * sizeof(wchar_t));

    mTextLen = pos + chars;
    mTextBuf[mTextLen] = L'\0';

    return chars;
}

inline const ut::Font* TextBox::GetFont() const {
    return mpFont;
}

inline void TextBox::SetFont(const ut::Font* pFont) {
    if (mBits.bAllocFont) {
        mpFont->~Font();
        Layout::FreeMemory(const_cast<ut::Font*>(mpFont));
        mBits.bAllocFont = false;
    }

    mpFont = pFont;

    if (mpFont != NULL) {
        SetFontSize(Size(static_cast<f32>(mpFont->GetWidth()),
                         static_cast<f32>(mpFont->GetHeight())));
    } else {
        SetFontSize(Size(0.0f, 0.0f));
    }
}

inline ut::Rect TextBox::GetTextDrawRect(ut::WideTextWriter* pWriter) const {
    ut::Rect rect;
    pWriter->SetCursor(0.0f, 0.0f);
    CalcStringRect(&rect, pWriter, mTextBuf, mTextLen, mSize.width);

    math::VEC2 base = GetVtxPos();
    rect.MoveTo(base.x + (mSize.width - rect.GetWidth()) * GetTextMagH(),
                base.y + (mSize.height - rect.GetHeight()) * GetTextMagV());


    return rect;
}

inline f32 TextBox::GetTextMagH() const {
    f32 mag = 0.0f;

    switch (GetTextPositionH()) {
    default:
    case HORIZONTALPOSITION_LEFT: {
        mag = 0.0f;
        break;
    }

    case HORIZONTALPOSITION_CENTER: {
        mag = 0.5f;
        break;
    }

    case HORIZONTALPOSITION_RIGHT: {
        mag = 1.0f;
        break;
    }
    }

    return mag;
}

inline f32 TextBox::GetTextMagV() const {
    f32 mag = 0.0f;

    switch (GetTextPositionV()) {
    default:
    case VERTICALPOSITION_TOP: {
        mag = 0.0f;
        break;
    }

    case VERTICALPOSITION_CENTER: {
        mag = 0.5f;
        break;
    }

    case VERTICALPOSITION_BOTTOM: {
        mag = 1.0f;
        break;
    }
    }

    return mag;
}

const ut::detail::RuntimeTypeInfo* TextBox::GetRuntimeTypeInfo() const {
    return &typeInfo;
}

inline u32 TextBox::MakeDrawFlag() const {
    u32 flag = 0;

    switch (GetTextPositionH()) {
    case HORIZONTALPOSITION_CENTER: {
        flag |= ut::WideTextWriter::DRAWFLAG_ALIGN_TEXT_CENTER;
        break;
    }

    case HORIZONTALPOSITION_RIGHT: {
        flag |= ut::WideTextWriter::DRAWFLAG_ALIGN_TEXT_RIGHT;
        break;
    }

    default: {
        break;
    }
    }

    return flag;
}

} // namespace lyt
} // namespace nw4hbm
