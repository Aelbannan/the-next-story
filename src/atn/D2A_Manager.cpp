#include "atn/D2A_Manager.h"
#include "MemoryTag.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include <wchar.h>

namespace atn {

D2A_Manager* D2A_Manager::instance_ = 0;

// Icon that stands in a text, by its code. The names of this type and the next are descriptive.
struct InlineIcon {
    wchar_t mName[8];    // +0x00
    int mLen;            // +0x10
    int mLayoutIdx;      // +0x14
    int mUvIdx;          // +0x18
    int mClassicUvIdx;   // +0x1C
    float mWidthScale;   // +0x20
    float mRot;          // +0x24
    float mOffsetY;      // +0x28
    float mScaleX;       // +0x2C
    float mScaleY;       // +0x30
};

struct IconUv {
    Vector4 mUv;         // +0x00
    Vector4 mMaskUv;     // +0x10
};

// 0x8073CE68, name descriptive: files of mLayouts
static const char* const sLayoutFiles[10] = {
    "icon_skull.d2a",
    "icon_upitem.d2a",
    "tips_button.d2a",
    "tips_u.d2a",
    "tips_d.d2a",
    "tips_l.d2a",
    "tips_r.d2a",
    "tips_ud.d2a",
    "tips_h.d2a",
    "tips_hl.d2a",
};

static const InlineIcon sInlineIcons[96] = {
    { L"$@", 2, 0, 0, 0, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$U", 2, 1, 0, 0, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bca", 4, 2, 9, 9, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bcb", 4, 2, 10, 10, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bcx", 4, 2, 11, 11, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bcy", 4, 2, 12, 12, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bcl", 4, 2, 13, 13, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bcr", 4, 2, 14, 14, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bczl", 5, 2, 15, 15, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bczr", 5, 2, 16, 16, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Ba", 3, 2, 1, 9, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bb", 3, 2, 2, 14, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bc", 3, 2, 3, 13, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bz", 3, 2, 4, 15, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$B1", 3, 2, 5, 8, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$B2", 3, 2, 6, 7, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$B+", 3, 2, 7, 12, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$B-", 3, 2, 8, 11, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bmb", 4, 2, 2, 10, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bm+", 4, 2, 7, 7, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bu", 3, 3, 0, 0, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bd", 3, 4, 0, 0, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Bl", 3, 5, 0, 0, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$Br", 3, 6, 0, 0, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$BUD", 4, 7, 0, 0, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$St", 3, 8, 0, 0, 1.5f, 0.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBca", 5, 2, 9, 9, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBcb", 5, 2, 10, 10, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBcx", 5, 2, 11, 11, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBcy", 5, 2, 12, 12, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBcl", 5, 2, 13, 13, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBcr", 5, 2, 14, 14, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBczl", 6, 2, 15, 15, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBczr", 6, 2, 16, 16, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBa", 4, 2, 1, 9, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBb", 4, 2, 2, 14, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBc", 4, 2, 3, 13, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBz", 4, 2, 4, 15, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RB1", 4, 2, 5, 8, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RB2", 4, 2, 6, 7, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RB+", 4, 2, 7, 12, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RB-", 4, 2, 8, 11, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBmb", 5, 2, 2, 10, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBm+", 5, 2, 7, 7, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBu", 4, 3, 0, 0, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBd", 4, 4, 0, 0, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBl", 4, 5, 0, 0, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBr", 4, 6, 0, 0, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RBUD", 5, 7, 0, 0, 1.0f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$RSt", 4, 8, 0, 0, 1.5f, -3.0f, 0.0f, 1.0f, 1.0f },
    { L"$TBca", 5, 2, 9, 9, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBcb", 5, 2, 10, 10, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBcx", 5, 2, 11, 11, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBcy", 5, 2, 12, 12, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBcl", 5, 2, 13, 13, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBcr", 5, 2, 14, 14, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBczl", 6, 2, 15, 15, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBczr", 6, 2, 16, 16, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBa", 4, 2, 1, 9, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBb", 4, 2, 2, 14, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBc", 4, 2, 3, 13, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBz", 4, 2, 4, 15, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TB1", 4, 2, 5, 8, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TB2", 4, 2, 6, 7, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TB+", 4, 2, 7, 12, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TB-", 4, 2, 8, 11, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBmb", 5, 2, 2, 10, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBm+", 5, 2, 7, 7, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBu", 4, 3, 0, 0, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBd", 4, 4, 0, 0, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBl", 4, 5, 0, 0, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBr", 4, 6, 0, 0, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TBUD", 5, 7, 0, 0, 1.0f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$TSt", 4, 8, 0, 0, 1.5f, 0.0f, 0.22992702f, 1.25f, 1.459854f },
    { L"$MBca", 5, 2, 9, 9, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBcb", 5, 2, 10, 10, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBcx", 5, 2, 11, 11, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBcy", 5, 2, 12, 12, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBcl", 5, 2, 13, 13, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBcr", 5, 2, 14, 14, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBczl", 6, 2, 15, 15, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBczr", 6, 2, 16, 16, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBa", 4, 2, 1, 1, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBb", 4, 2, 2, 2, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBc", 4, 2, 3, 3, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBz", 4, 2, 4, 4, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MB1", 4, 2, 5, 5, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MB2", 4, 2, 6, 6, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MB+", 4, 2, 7, 7, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MB-", 4, 2, 8, 8, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBu", 4, 3, 0, 0, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBd", 4, 4, 0, 0, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBl", 4, 5, 0, 0, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBr", 4, 6, 0, 0, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MBUD", 5, 7, 0, 0, 1.0f, 0.0f, 0.2f, 1.2f, 1.4f },
    { L"$MSt", 4, 8, 0, 0, 1.5f, 0.0f, 0.2f, 1.2f, 1.4f },
};

static const IconUv sIconUvs[17] = {
    { Vector4(0.0f, 0.0f, 1.0f, 1.0f), Vector4(0.0f, 0.0f, 1.0f, 1.0f) },
    { Vector4(0.0f, 0.5f, 0.25f, 0.75f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.25f, 0.5f, 0.5f, 0.75f), Vector4(0.25f, 0.0f, 0.5f, 0.25f) },
    { Vector4(0.5f, 0.5f, 0.75f, 0.75f), Vector4(0.5f, 0.0f, 0.75f, 0.25f) },
    { Vector4(0.75f, 0.5f, 1.0f, 0.75f), Vector4(0.75f, 0.0f, 1.0f, 0.25f) },
    { Vector4(0.0f, 0.75f, 0.25f, 1.0f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.25f, 0.75f, 0.5f, 1.0f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.5f, 0.75f, 0.75f, 1.0f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.75f, 0.75f, 1.0f, 1.0f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.0f, 0.0f, 0.25f, 0.25f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.25f, 0.0f, 0.5f, 0.25f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.5f, 0.0f, 0.75f, 0.25f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.75f, 0.0f, 1.0f, 0.25f), Vector4(0.0f, 0.0f, 0.25f, 0.25f) },
    { Vector4(0.0f, 0.25f, 0.25f, 0.5f), Vector4(0.0f, 0.25f, 0.25f, 0.5f) },
    { Vector4(0.25f, 0.25f, 0.5f, 0.5f), Vector4(0.75f, 0.25f, 1.0f, 0.5f) },
    { Vector4(0.5f, 0.25f, 0.75f, 0.5f), Vector4(0.5f, 0.25f, 0.75f, 0.5f) },
    { Vector4(0.75f, 0.25f, 1.0f, 0.5f), Vector4(0.5f, 0.25f, 0.75f, 0.5f) },
};

// The names are descriptive. DrawIcon works out the table index again for each use, which only
// happens when the lookup is an inline function.
static inline const IconUv& GetIconUv(int iconId) {
    return sIconUvs[sInlineIcons[iconId].mUvIdx];
}

static inline const IconUv& GetClassicIconUv(int iconId) {
    return sIconUvs[sInlineIcons[iconId].mClassicUvIdx];
}

D2A_Manager* D2A_Manager::SetTask(Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2A_Manager(parent);
    }
    return instance_;
}

D2A_Manager::D2A_Manager(Task* parent) : Task(parent), mDrawTask(0), mDrawInstance(0) {
    mWindowTextures[0][0].LoadRequest("wd_01_02.texture");
    mWindowTextures[0][0].SetWrap(0, 0);
    mWindowTextures[0][1].LoadRequest("wd_01_01.texture");
    mWindowTextures[0][1].SetWrap(0, 0);
    mTexts.LoadRequest("/data/d2anime/d2a_text_xx.u16", 0);
    for (int i = 0; i < 10; i++) {
        mLayouts[i] = D2A_Task::SetTask(this, sLayoutFiles[i], 0);
        mLayouts[i]->SetVisible(0);
        mLayouts[i]->SetTaskPause(1);
    }
}

D2A_Manager::~D2A_Manager() {
}

bool D2A_Manager::Query() {
    bool result = true;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 2; j++) {
            if (mWindowTextures[i][j].IsLoading()) {
                result = false;
            }
        }
    }
    if (mTexts.IsLoading()) {
        result = false;
    }
    if (!IsChildTaskAllQueried()) {
        result = false;
    }
    if (result) {
        for (int i = 0; i < 10; i++) {
            mLayouts[i]->SetTaskPause(0);
            mLayouts[i]->Freeze();
        }
    }
    return result;
}

void D2A_Manager::Execute() {
    for (int i = 0; i < 10; i++) {
        mLayouts[i]->AdvanceTimer();
    }
}

void D2A_Manager::Draw() {
}

Texture* D2A_Manager::GetWindowTexture(int resource, int part) {
    if (0 > resource || 3 <= resource) {
        return 0;
    }
    if (0 > part || 2 <= part) {
        return 0;
    }
    return &mWindowTextures[resource][part];
}

void D2A_Manager::DrawIcon(int iconId, const D2ARect* rect, float alpha) {
    // BUG: iconId is used before its range is tested.
    int layoutIdx = sInlineIcons[iconId].mLayoutIdx;
    if (layoutIdx == 8 && Pad::GetInstance()->IsClassicController(Pad::PORT_0)) {
        layoutIdx = 9;
    }
    if (0 <= iconId && iconId < 96 && 0 <= layoutIdx && layoutIdx < 10 && mLayouts[layoutIdx] != 0) {
        mLayouts[layoutIdx]->GetVars().SetVariablePos("BasePos", rect->mX, 0);
        mLayouts[layoutIdx]->GetVars().SetVariablePos(
            "BasePos", rect->mY - rect->mHeight * sInlineIcons[iconId].mOffsetY, 1);
        mLayouts[layoutIdx]->GetVars().SetVariablePos("BasePos", rect->mWidth * sInlineIcons[iconId].mScaleX, 2);
        mLayouts[layoutIdx]->GetVars().SetVariablePos("BasePos", rect->mHeight * sInlineIcons[iconId].mScaleY, 3);
        mLayouts[layoutIdx]->GetVars().SetVariablePos("BasePos", rect->mZ, 4);
        mLayouts[layoutIdx]->GetVars().SetVariableColor("BaseCol", alpha, 0);
        mLayouts[layoutIdx]->GetVars().SetVariableFloat("BaseRot", sInlineIcons[iconId].mRot);
        if (!Pad::GetInstance()->IsClassicController(Pad::PORT_0)) {
            mLayouts[layoutIdx]->SetVariableUv("iconUv", GetIconUv(iconId).mUv);
            mLayouts[layoutIdx]->SetVariableUv("iconUvMask", GetIconUv(iconId).mMaskUv);
        } else {
            mLayouts[layoutIdx]->SetVariableUv("iconUv", GetClassicIconUv(iconId).mUv);
            mLayouts[layoutIdx]->SetVariableUv("iconUvMask", GetClassicIconUv(iconId).mMaskUv);
        }
        mLayouts[layoutIdx]->DrawLayout(0);
    }
}

float D2A_Manager::GetInlineIconWidth(wchar_t c, const wchar_t** text, float size) {
    if (c == L'$') {
        const wchar_t* s = *text;
        int len = wcslen(s);
        for (int i = 0; i < 96; i++) {
            if (sInlineIcons[i].mLen - 1 <= len &&
                wcsncmp(s, &sInlineIcons[i].mName[1], sInlineIcons[i].mLen - 1) == 0) {
                *text += sInlineIcons[i].mLen - 1;
                return size * sInlineIcons[i].mWidthScale * sInlineIcons[i].mScaleX;
            }
        }
    }
    return -1.0f;
}

float D2A_Manager::GetTextWidth(const wchar_t* text, float size, bool proportional, int lang, float spacing) {
    float width = 0.0f;
    const wchar_t* p = text;
    do {
        wchar_t c = *p++;
        if (c == 0) {
            break;
        }
        float w = GetInlineIconWidth(c, &p, size);
        if (w < 0.0f) {
            w = Font::instance_->GetFontSizeUnicode(size, c, proportional, lang);
        }
        width += w;
        width += spacing;
    } while (p != 0);
    return width;
}

void D2A_Manager::SplitText(std::vector<TextPart>& out, const std::wstring& text) {
    TextPart part;
    unsigned long len = text.size();
    unsigned long start = 0;
    unsigned long pos = 0;
    while (pos < len) {
        if (text[pos] == L'$') {
            pos++;
            int rem = wcslen(&text[pos]);
            for (int i = 0; i < 96; i++) {
                if (sInlineIcons[i].mLen - 1 <= rem &&
                    wcsncmp(text.c_str() + pos, &sInlineIcons[i].mName[1], sInlineIcons[i].mLen - 1) == 0) {
                    if (pos - 1 - start != 0) {
                        part.mText = text.substr(start, pos - 1 - start);
                        part.mIconId = -1;
                        out.push_back(part);
                    }
                    part.mText.clear();
                    part.mIconId = i;
                    out.push_back(part);
                    pos += sInlineIcons[i].mLen - 1;
                    start = pos;
                    break;
                }
            }
        } else {
            pos++;
        }
    }
    if (start < len) {
        part.mText = text.substr(start, std::wstring::npos);
        part.mIconId = -1;
        out.push_back(part);
        start += part.mText.size();
    }
}

float D2A_Manager::GetIconWidth(int iconId, float size) {
    return size * (sInlineIcons[iconId].mWidthScale * sInlineIcons[iconId].mScaleX);
}

}  // namespace atn
