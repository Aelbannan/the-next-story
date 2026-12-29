#include "atn/D2A_Message.h"

#include "atn/D2A_Data.h"
#include "atn/D2A_Manager.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/WordWrap.h"
#include "std/vector.h"

#include <stdio.h>

namespace atn {

static std::vector<std::wstring> sLines;  // 0x807C7F74, name descriptive: lines of the wrapped text

D2A_Message::D2A_Message(D2A_Data* data, int index)
    : D2A_Common(data, index), mLang(1), mAlign(0), mLineSpace(2.0f) {
    char name[32];
    mType = PART_MESSAGE;

    sprintf(name, "string%04d\0", index);
    mText.mCrc = crc32(name);
    mText.SetKeyValue(0, L"MESSAGE", 0, 1);
    mText.Update(0);
}

D2A_Message::~D2A_Message() {
    if (mData != 0) {
        mData->mVars.RemoveVariable(&mText);
    }
}

void D2A_Message::AddVariables() {
    AddCommonVariables();
    if (mData == 0) {
        return;
    }
    mData->mVars.AddVariable(&mText);
}

void D2A_Message::Update() {
}

void D2A_Message::Draw() {
    D2ARect rect;
    D2AOutTransform transform;
    Color color;
    D2AParam param;

    CalcPlacement(&rect, &color, &param, &transform);
    if (rect.mY >= 460.0f) {
        return;
    }
    if (!CheckRange()) {
        return;
    }

    Color shadowColor = transform.mColor;
    if (mData->mTextCallback != 0) {
        if (mShadowKind == DrawHelper::SHADOW_NONE) {
            mData->mTextCallback(this, &color, 0);
        } else {
            mData->mTextCallback(this, &color, &shadowColor);
        }
    }
    if (color.a <= 0.0f) {
        return;
    }
    shadowColor.a = shadowColor.a * color.a;

    static bool sIsReserved = false;  // 0x8087F140, name descriptive: has sLines its memory
    if (!sIsReserved) {
        sLines.reserve(30);
        sIsReserved = true;
    } else {
        sLines.clear();
    }

    WrapTextLines(sLines, mText.mValues[0].c_str(), 100000.0f, rect.mWidth, true, mLang, 0.0f,
                  D2A_Manager::GetInlineIconWidth);

    for (unsigned int i = 0; i < sLines.size(); i++) {
        std::wstring::size_type pos = sLines[i].rfind(L'\r');
        if (pos != std::wstring::npos) {
            sLines[i] = sLines[i].substr(0, pos);
        }
    }

    for (unsigned int i = 0; i < sLines.size(); i++) {
        float x = 0.0f;
        float width = D2A_Manager::GetTextWidth(sLines[i].c_str(), rect.mWidth, true, mLang, 0.0f);
        if (mAlign == ALIGN_CENTER) {
            x = 0.5f * -width;
        }
        if (mAlign == ALIGN_RIGHT) {
            x = -width;
        }
        x = rect.mX + x;

        std::vector<D2A_Manager::TextPart> parts;
        parts.clear();
        D2A_Manager::SplitText(parts, sLines[i]);

        for (unsigned int j = 0; j < parts.size(); j++) {
            const D2A_Manager::TextPart& part = parts[j];
            if (part.mIconId < 0) {
                const wchar_t* text = part.mText.c_str();
                unsigned int shadowArgb = shadowColor.ToArgb();
                bool add = mFlags & 4 ? true : false;
                unsigned int argb = color.ToArgb();
                DrawHelper::instance_->DrawFontU(x, rect.mY, rect.mZ, rect.mWidth, rect.mHeight, text,
                                                 argb, true, mLang, 0.0f, add, mShadowKind,
                                                 transform.mShadowOffsetX, transform.mShadowOffsetY, shadowArgb);
                x += Font::instance_->GetFontSizeUnicode(rect.mWidth, text, true, mLang, 0.0f);
            } else {
                D2ARect iconRect = rect;
                iconRect.mX = x;
                D2A_Manager::instance_->DrawIcon(part.mIconId, &iconRect, 255.0f * color.a);
                x += D2A_Manager::GetIconWidth(part.mIconId, rect.mWidth);
            }
        }
        rect.mY += rect.mHeight + mLineSpace;
    }
}

} // namespace atn
