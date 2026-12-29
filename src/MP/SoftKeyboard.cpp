#include "MP/SoftKeyboard.h"

#include <boost/bind.hpp>

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "CampCommon.h"
#include "GameTextList.h"
#include "MP/D2ACommonDialog.h"
#include "MP/ManagerMP.h"
#include "MP/Text.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/Pad.h"
#include "atn/ptr_string.h"

MP::SoftKeyboard* MP::SoftKeyboard::instance_;

namespace MP {

// Characters of the keys, one table for each layout of a keyboard. The arrow to the left removes a character, the plus
// chooses a random name and the arrow down ends the input.
static const wchar_t sKeyCode[SoftKeyboard::ROW_NUM][SoftKeyboard::COLUMN_NUM] = {
    {L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'0', L'\x2190'},
    {L'Q', L'W', L'E', L'R', L'T', L'Y', L'U', L'I', L'O', L'P', L' '},
    {L'A', L'S', L'D', L'F', L'G', L'H', L'J', L'K', L'L', L'\0', L'+'},
    {L'Z', L'X', L'C', L'V', L'B', L'N', L'M', L'!', L'?', L'\0', L'\x2193'},
};
static const wchar_t sKeyCodeFrench[SoftKeyboard::ROW_NUM][SoftKeyboard::COLUMN_NUM] = {
    {L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'0', L'\x2190'},
    {L'A', L'Z', L'E', L'R', L'T', L'Y', L'U', L'I', L'O', L'P', L' '},
    {L'Q', L'S', L'D', L'F', L'G', L'H', L'J', L'K', L'L', L'\0', L'+'},
    {L'W', L'X', L'C', L'V', L'B', L'N', L'M', L'!', L'?', L'\0', L'\x2193'},
};
static const wchar_t sKeyCodeGerman[SoftKeyboard::ROW_NUM][SoftKeyboard::COLUMN_NUM] = {
    {L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'0', L'\x2190'},
    {L'Q', L'W', L'E', L'R', L'T', L'Z', L'U', L'I', L'O', L'P', L' '},
    {L'A', L'S', L'D', L'F', L'G', L'H', L'J', L'K', L'L', L'\0', L'+'},
    {L'Y', L'X', L'C', L'V', L'B', L'N', L'M', L'!', L'?', L'\0', L'\x2193'},
};
static const wchar_t* sKeyText[SoftKeyboard::KEY_NUM] = {
    L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"0", L"Q", L"W", L"E",
    L"R", L"T", L"Y", L"U", L"I", L"O", L"P", L"A", L"S", L"D", L"F", L"G", L"H",
    L"J", L"K", L"L", L"Z", L"X", L"C", L"V", L"B", L"N", L"M", L"!", L"?",
};
static const wchar_t* sKeyTextFrench[SoftKeyboard::KEY_NUM] = {
    L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"0", L"A", L"Z", L"E",
    L"R", L"T", L"Y", L"U", L"I", L"O", L"P", L"Q", L"S", L"D", L"F", L"G", L"H",
    L"J", L"K", L"L", L"W", L"X", L"C", L"V", L"B", L"N", L"M", L"!", L"?",
};
static const wchar_t* sKeyTextGerman[SoftKeyboard::KEY_NUM] = {
    L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"0", L"Q", L"W", L"E",
    L"R", L"T", L"Z", L"U", L"I", L"O", L"P", L"A", L"S", L"D", L"F", L"G", L"H",
    L"J", L"K", L"L", L"Y", L"X", L"C", L"V", L"B", L"N", L"M", L"!", L"?",
};
// Texts of the function keys in the GameTextList.
static const int sFunctionKeyText[SoftKeyboard::FUNCTION_KEY_NUM] = {
    ID_KEYBOARD_LEFTARROW, ID_KEYBOARD_BLANK, ID_KEYBOARD_RANDOM, ID_KEYBOARD_DECISION
};

// The name is descriptive.
static wchar_t GetKeyCode(int row, int column) {
    int language = atn::GetLangType();
    if (language == 3) {
        return sKeyCodeFrench[row][column];
    } else if (language == 2) {
        return sKeyCodeGerman[row][column];
    } else {
        return sKeyCode[row][column];
    }
}

// Inlined in MP::SoftKeyboard::Draw, the name is descriptive.
static inline const wchar_t* GetKeyText(int index) {
    int language = atn::GetLangType();
    if (language == 3) {
        return sKeyTextFrench[index];
    } else if (language == 2) {
        return sKeyTextGerman[index];
    } else {
        return sKeyText[index];
    }
}

SoftKeyboard* SoftKeyboard::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) SoftKeyboard(parent);
    }
    return instance_;
}

SoftKeyboard::SoftKeyboard(atn::Task* parent)
    : atn::Task(parent), mState(STATE_CLOSED), mCursor(0), mLength(0), mIsDecided(1) {
    for (int row = 0; row < ROW_NUM; row++) {
        for (int column = 0; column < COLUMN_NUM; column++) {
            Key key;
            key.mCode = GetKeyCode(row, column);
            key.mMin.Set(100.0f + column * 40.0f + row * 40.0f / 3.0f, 200.0f + row * 40.0f);
            key.mMax.Set(100.0f + (column + 1) * 40.0f + row * 40.0f / 3.0f, 200.0f + (row + 1) * 40.0f);
            mKeyboard.SetKey(row, column, key);
        }
    }
    mKeyboard.SetMaxLength(16);
    mKeyboard.SetOnMove(boost::bind(&SoftKeyboard::OnMove, this, _1, _2, _3, _4, _5, _6));
    mKeyboard.SetOnPress(boost::bind(&SoftKeyboard::OnPress, this, _1, _2, _3));
    mKeyboard.SetOnRelease(boost::bind(&SoftKeyboard::OnRelease, this, _1, _2, _3));
    mKeyboard.SetOnFinish(boost::bind(&SoftKeyboard::OnFinish, this));
    mKeyboard.SetOnDelete(boost::bind(&SoftKeyboard::OnDelete, this));
    mKeyboard.SetOnCancel(boost::bind(&SoftKeyboard::OnCancel, this));
    mKeyboard.SetOnDraw(boost::bind(&SoftKeyboard::OnDraw, this, _1, _2, _3, _4));

    mLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_name_logo.d2a", 0);
    mLogo->SetTaskPause(1);
    mBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_name_base.d2a", 0);
    mBase->SetTaskPause(1);
    for (int i = 0; i < KEY_NUM; i++) {
        mKey[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_name_key1.d2a", 0);
        mKey[i]->SetTaskPause(1);
    }
    for (int i = 0; i < FUNCTION_KEY_NUM; i++) {
        if (i == 0 || i == 3) {
            mFunctionKey[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_name_key2.d2a", 0);
        } else {
            mFunctionKey[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_name_key3.d2a", 0);
        }
        mFunctionKey[i]->SetTaskPause(1);
    }
}

SoftKeyboard::~SoftKeyboard() {
    instance_ = 0;
}

bool SoftKeyboard::Query() {
    if (IsChildTaskAllQueried() && !IsProcessingUserList()) {
        atn::D2A_Task::Play(mLogo, 0.0f, 0);
        atn::D2A_Task::Play(mBase, 0.0f, 0);
        for (int i = 0; i < KEY_NUM; i++) {
            mKey[i]->SetTaskPause(0);
            mKey[i]->SetTimerStep(0.0f);
            mKey[i]->SetLoop(0);
        }
        for (int i = 0; i < FUNCTION_KEY_NUM; i++) {
            mFunctionKey[i]->SetTaskPause(0);
            mFunctionKey[i]->SetTimerStep(0.0f);
            mFunctionKey[i]->SetLoop(0);
        }
        ShowText();
        return true;
    }
    return false;
}

void SoftKeyboard::ShowText() {
    char name[64] = {0};
    atn::static_string<0x400, wchar_t> string = mKeyboard.GetString();
    for (int i = 0; i < NAME_LENGTH; i++) {
        sprintf(name, "string00%d", i + 1);
        if (i < wcslen(string.c_str())) {
            wchar_t text[8] = {0};
            text[0] = string[i];
            text[1] = 0;
            mBase->GetVars().SetVariableString(name, text);
            mLength++;
        } else {
            mBase->GetVars().SetVariableString(name, L"_");
        }
    }
}

void SoftKeyboard::Execute() {
    switch (mState) {
    case STATE_CLOSED:
        mLogo->Freeze();
        mBase->Freeze();
        for (int i = 0; i < KEY_NUM; i++) {
            mKey[i]->Freeze();
        }
        for (int i = 0; i < FUNCTION_KEY_NUM; i++) {
            mFunctionKey[i]->Freeze();
        }
        break;
    case STATE_OPEN:
        mState = STATE_INPUT;
        mIsDecided = 1;
        mKeyboard.Start();
        atn::D2A_Task::Play(mLogo, 1.0f, 0);
        atn::D2A_Task::Play(mBase, 1.0f, 0);
        mLogo->Melt();
        mBase->Melt();
        for (int i = 0; i < KEY_NUM; i++) {
            atn::D2A_Task::Play(mKey[i], 1.0f, 0);
            mKey[i]->Melt();
        }
        for (int i = 0; i < FUNCTION_KEY_NUM; i++) {
            atn::D2A_Task::Play(mFunctionKey[i], 1.0f, 0);
            mFunctionKey[i]->Melt();
        }
        break;
    case STATE_INPUT:
        mKeyboard.Execute();
        break;
    case STATE_CLOSE:
        if (mBase->GetTimer() == 0.0f) {
            mState = STATE_CLOSED;
        }
        break;
    case STATE_DIALOG:
        if (!D2ACommonDialog::instance_->IsClosed() && D2ACommonDialog::instance_->IsAnswered()) {
            mState = STATE_INPUT;
        }
        break;
    }
}

void SoftKeyboard::Draw() {
    char name[64];
    if (mState == STATE_CLOSED) {
        return;
    }
    for (int i = 0; i < KEY_NUM; i++) {
        sprintf(name, "null_%04d", i + 1);
        atn::D2ARect rect = mBase->GetRect(name);
        mKey[i]->SetVRect("pos0003(1)", rect);
        mKey[i]->GetVars().SetVariableString("num", GetKeyText(i));
    }
    for (int i = 0; i < FUNCTION_KEY_NUM; i++) {
        sprintf(name, "null_020%d", i + 1);
        atn::D2ARect rect = mBase->GetRect(name);
        mFunctionKey[i]->SetVRect("pos0068(1)", rect);
        const wchar_t* text = GameTextList::instance_->GetText(sFunctionKeyText[i]);
        mFunctionKey[i]->GetVars().SetVariableString("string0066(1)", text);
    }
    if (atn::Pad::instance_->IsClassicController(atn::Pad::Port(0))) {
        mFunctionKey[0]->GetVars().SetVariableString("string0001(1)", L"$B+");
        mFunctionKey[3]->GetVars().SetVariableString("string0001(1)", L"$B-");
    } else {
        mFunctionKey[0]->GetVars().SetVariableString("string0001(1)", L"$B-");
        mFunctionKey[3]->GetVars().SetVariableString("string0001(1)", L"$B+");
    }
    sprintf(name, "cursor_%04d", mCursor + 1);
    atn::D2ARect rect = mBase->GetRect(name);
    MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
    if (wcslen(gNetManager->GetUserData()->GetName()) == 0) {
        mBase->GetVars().SetVariablePos("pos0017", 1000.0f, 0);
        mBase->GetVars().SetVariablePos("pos0007", 1000.0f, 0);
    } else {
        mBase->GetVars().SetVariablePos("pos0017", 475.0f, 0);
        mBase->GetVars().SetVariablePos("pos0007", 496.0f, 0);
    }
}

void SoftKeyboard::Open() {
    if (mState == STATE_CLOSED || mState == STATE_CLOSE) {
        mState = STATE_OPEN;
    }
}

void SoftKeyboard::Close() {
    if (mState != STATE_INPUT && mState != STATE_OPEN) {
        return;
    }
    mState = STATE_CLOSE;
    mKeyboard.End();
    mLogo->SetTimerStep(-1.0f);
    mBase->SetTimerStep(-1.0f);
    for (int i = 0; i < KEY_NUM; i++) {
        mKey[i]->SetTimerStep(-1.0f);
    }
    for (int i = 0; i < FUNCTION_KEY_NUM; i++) {
        mFunctionKey[i]->SetTimerStep(-1.0f);
    }
}

void SoftKeyboard::OnPress(int row, int column, const Key& key) {
    char name[64] = {0};
    wchar_t text[8] = {0};
    if (key.mCode == L'\x2193') {
        OnFinish();
    } else if (key.mCode == L'\x2190') {
        OnDelete();
    } else if (key.mCode == L'+') {
        const atn::ptr_string_base<wchar_t, 0> string(Text::instance_->GetText(rand() % 50 + ID_RANDOM_NAME_01));
        if (wcslen(string.c_str()) != 0) {
            mKeyboard.SetText(string.c_str());
            mLength = wcslen(string.c_str());
            unsigned int i = 0;
            for (; i < wcslen(string.c_str()); i++) {
                sprintf(name, "string00%d", i + 1);
                text[0] = string[i];
                text[1] = 0;
                mBase->GetVars().SetVariableString(name, text);
            }
            for (; i < NAME_LENGTH; i++) {
                sprintf(name, "string00%d", i + 1);
                text[0] = L'_';
                text[1] = 0;
                mBase->GetVars().SetVariableString(name, text);
            }
        }
        PlaySystemSe(1);
    } else {
        if (mLength < NAME_LENGTH) {
            mKeyboard.AddChar(key.mCode);
            sprintf(name, "string00%d", mLength + 1);
            text[0] = key.mCode;
            text[1] = 0;
            mBase->GetVars().SetVariableString(name, text);
            mLength++;
            if (mLength >= NAME_LENGTH) {
                mKeyboard.SetCursor(3, 10);
            }
        }
        PlaySystemSe(1);
    }
}

void SoftKeyboard::OnRelease(int row, int column, const Key& key) {}

void SoftKeyboard::OnMove(int oldRow, int oldColumn, const Key& oldKey, int row, int column, const Key& key) {
    switch (row) {
    case 0:
    case 1:
        if (column == 10) {
            mCursor = row + 200;
        } else {
            mCursor = row * 10 + column;
        }
        break;
    default:
        if (column >= 9) {
            mCursor = row + 200;
        } else {
            mCursor = row * 9 + column + 2;
        }
        break;
    }
    PlaySystemSe(3);
}

// Inlined in MP::SoftKeyboard::OnFinish, the name is descriptive.
static inline bool IsBlank(const wchar_t* text) {
    if (wcslen(text) == 0) {
        return true;
    }
    unsigned int num = 0;
    for (unsigned int i = 0; i < wcslen(text); i++) {
        if (text[i] == L' ') {
            num++;
        }
    }
    return num >= wcslen(text);
}

void SoftKeyboard::OnFinish() {
    atn::static_string<0x400, wchar_t> string = mKeyboard.GetString();
    if (!IsBlank(string.c_str())) {
        PlaySystemSe(1);
        Close();
    } else {
        D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 0);
        D2ACommonDialog::instance_->SetTextLine(GameTextList::instance_->GetText(ID_ONLINE_NAMESET), 0);
        D2ACommonDialog::instance_->ShowLayouts();
        mState = STATE_DIALOG;
    }
}

void SoftKeyboard::OnDelete() {
    mKeyboard.DeleteChar();
    char name[64] = {0};
    wchar_t text[8] = {0};
    if (mLength > 0) {
        PlaySystemSe(8);
        sprintf(name, "string00%d", mLength);
        mBase->GetVars().SetVariableString(name, L"_");
        mLength--;
    }
}

void SoftKeyboard::OnCancel() {
    if (wcslen(gNetManager->GetUserData()->GetName()) != 0) {
        mIsDecided = 0;
        PlaySystemSe(2);
        Close();
    }
}

void SoftKeyboard::OnDraw(int row, int column, const Key& key, int isCursor) {
    if (!isCursor && mKeyboard.GetCursorKey() != 0 && key.mCode == mKeyboard.GetCursorKey()->mCode) {
        isCursor = 1;
    }
    float scale = 1.0f;
    if (isCursor) {
        scale = 1.2f;
    }
    float z = -100.0f;
    if (isCursor) {
        z = -101.0f;
    }
    float offset = 40.0f * (scale - 1.0f);
    float x = key.mMin.x - offset / 2.0f;
    float y = key.mMin.y - offset / 2.0f;
    float width = scale * (key.mMax.x - key.mMin.x);
    float height = scale * (key.mMax.y - key.mMin.y);
    unsigned int color = isCursor ? 0xFFCCCCFF : 0xFFFFFFFF;
    wchar_t text[2];
    text[0] = key.mCode;
    text[1] = 0;
    atn::DrawHelper::instance_->DrawD2Rect(x, y, z, width, height, color);
    atn::DrawHelper::instance_->DrawD2LineRect(x, y, z, width, height, 0xFF000000);
    float size = 40.0f * scale;
    atn::DrawHelper::instance_->DrawFontU(x + size / 4.0f, y + size / 4.0f, z, size / 2.0f, size / 2.0f, text,
                                          0xFF000000, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
}

}  // namespace MP
