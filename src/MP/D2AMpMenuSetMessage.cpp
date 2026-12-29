#include "MP/D2AMpMenuSetMessage.h"

#include <stdio.h>
#include <wchar.h>

#include "CampCommon.h"
#include "Config.h"
#include "GameTextList.h"
#include "MP/D2ACommonDialog.h"
#include "MP/D2AMpMenuMessageList.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MP/ProfileData.h"
#include "MP/Text.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "SetConfig.h"
#include "atn/D2ARect.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"

namespace MP {

// Characters of the message categories; the others have a text.
static const int sCategoryCharaIds[] = {
    db::CHARA_ID_ELZA,
    db::CHARA_ID_KANAN,
    db::CHARA_ID_QUARK,
    db::CHARA_ID_SEIREN,
    db::CHARA_ID_YURIS,
    db::CHARA_ID_MANAMIA,
    db::CHARA_ID_JACKAL,
    db::CHARA_ID_TRISTA,
    db::CHARA_ID_TASHA,
    db::CHARA_ID_JILL,
    db::CHARA_ID_ARGANAN,
    db::CHARA_ID_ZESHA,
    db::CHARA_ID_ZEFA,
    db::CHARA_ID_ZANGURG,
    db::CHARA_ID_LOTTA,
    db::CHARA_ID_ZOLA,
    -1, -1, -1, -1, -1, -1,
};

static inline const wchar_t* GetCategoryName(int category) {
    if (category < 0 || category >= sizeof(sCategoryCharaIds) / sizeof(sCategoryCharaIds[0])) {
        return 0;
    }
    int charaId = sCategoryCharaIds[category];
    if (charaId > 0) {
        const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(charaId);
        if (table != 0) {
            return table->mName;
        }
    } else if (Text::instance_ != 0) {
        // From ID_MESSAGE_TYPE_GURG (62) on for the category 16.
        return Text::instance_->GetText(category + 46);
    }
    return 0;
}

static inline const wchar_t* GetCharaName(const PlayMessage* message) {
    if (message == 0 || message->mCharaId == 0) {
        return 0;
    }
    const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(message->mCharaId);
    if (table != 0) {
        return table->mName;
    }
    return L"";
}

static inline const wchar_t* GetCharaName(int category, int index) {
    if (category < 0) {
        return 0;
    }
    return GetCharaName(Manager2::instance_->GetMessages().Get(category, index));
}

static inline const wchar_t* GetSpeakerName(int speaker) {
    if (speaker == 19) {
        return Text::instance_->GetText(ID_MESSAGE_TYPE_HYPHEN);
    }
    return GetCategoryName(speaker);
}

D2AMpMenuSetMessage* D2AMpMenuSetMessage::CreateInstance(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenuSetMessage(parent);
    }
    return instance_;
}

D2AMpMenuSetMessage::D2AMpMenuSetMessage(atn::Task* parent)
    : atn::Task(parent),
      mState(STATE_NONE),
      mPrevState(0),
      mSkipExecute(0),
      mCursor(0),
      mCount(0),
      mTop(0),
      mSlot(0),
      mCategory(0),
      mGroup(0),
      mMessageCursor(0),
      mScrollTimer(0.0f),
      mChanged(0) {
    mBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_message_base.d2a", 0);
    mLayouts.push_back(mBase);
    mLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_message_logo.d2a", 0);
    mLayouts.push_back(mLogo);
    mSelectBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_message_select_base.d2a", 0);
    mLayouts.push_back(mSelectBase);
    for (int i = 0; i < LIST_COUNT; i++) {
        mList[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_message_list.d2a", 0);
        mLayouts.push_back(mList[i]);
    }
    for (int i = 0; i < COLUMN_COUNT; i++) {
        mColumns[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_message_select1.d2a", 0);
        mLayouts.push_back(mColumns[i]);
    }
    for (int i = 0; i < 2; i++) {
        mSelected[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_message_select2.d2a", 0);
        mLayouts.push_back(mSelected[i]);
        mSelectedText[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_message_list.d2a", 0);
        mLayouts.push_back(mSelectedText[i]);
    }
    mMessageWindow = atn::D2A_Task::SetTask(this, "/data/d2anime/online_message_select3.d2a", 0);
    mLayouts.push_back(mMessageWindow);
    mScrollBar = atn::D2A_Task::SetTask(this, "/data/d2anime/scroll_bar.d2a", 0);
    mLayouts.push_back(mScrollBar);
    for (int i = 0; i < ROW_COUNT; i++) {
        mRows[i] = -1;
    }
    for (int i = 0; i < GROUP_COUNT; i++) {
        mGroupEnabled[i] = 0;
    }
    SetCategoryTexts();
    mLayouts.SetTaskPause(1);
    if (MenuCommonTask::instance_ == 0) {
        MenuCommonTask::CreateInstance(this);
    }
}

D2AMpMenuSetMessage::~D2AMpMenuSetMessage() {
    atn::net::UserData* data = gNetManager->GetUserData();
    if (mChanged != 0) {
        mChanged = 0;
        data->UpdateCheckSum();
        SaveUserList(data, atn::net::UserData::SAVE_SIZE);
    }
    mLayouts.clear();
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool D2AMpMenuSetMessage::Query() {
    if (IsChildTaskAllQueried()) {
        mLayouts.SetTaskPause(0);
        SetState(STATE_START);
        return true;
    }
    return false;
}

inline void D2AMpMenuSetMessage::PlaySelect() {
    atn::D2A_Task::Play(mSelectBase, 1.0f, 0);
    int i;
    for (i = 0; i < COLUMN_COUNT; i++) {
        atn::D2A_Task::Play(mColumns[i], 1.0f, 0);
    }
    for (i = 0; i < 2; i++) {
        atn::D2A_Task::Play(mSelected[i], 1.0f, 0);
        atn::D2A_Task::Play(mSelectedText[i], 1.0f, 0);
    }
    for (i = 0; i < LIST_COUNT; i++) {
        atn::D2A_Task::Play(mList[i], 1.0f, 0);
    }
}

void D2AMpMenuSetMessage::SetState(int state) {
    if (mState != state && state >= 0) {
        mPrevState = mState;
        mState = state;
        EndPrevState();
        switch (mState) {
        case STATE_START:
            OnOpen();
            atn::D2A_Task::Play(mBase, 1.0f, 0);
            atn::D2A_Task::Play(mLogo, 1.0f, 0);
            mSelectBase->GetVars().SetVariableString("string0037(1)", L"");
            mSelectBase->GetVars().SetVariableString("string0038(1)", L"");
            mSelectBase->GetVars().SetVariableString("string0039(1)", L"");
            mSelectBase->GetVars().SetVariableString("string0035(1)", L"");
            mSelectBase->GetVars().SetVariableString("string0029(1)", L"");
            mCursor = 0;
            break;
        case STATE_SLOT:
            mCursor = mSlot;
            mScrollTimer = 0.0f;
            break;
        case STATE_RESET:
            D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 1, 0);
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->SetTextLine(Text::instance_->GetText(ID_CHECK_MESSAGE_19), 0);
            break;
        case STATE_CATEGORY:
            SetCategoryTexts();
            SetGroupPositions();
            mCursor = mCategory;
            PlaySelect();
            break;
        case STATE_GROUP:
            SetGroupTexts();
            SetGroupPositions();
            mCursor = mGroup;
            PlaySelect();
            break;
        case STATE_MESSAGE:
            mCursor = mMessageCursor;
            mScrollTimer = 0.0f;
            FindMessages();
            SetMessagePositions();
            atn::D2A_Task::Play(mMessageWindow, 1.0f, 0);
            atn::D2A_Task::Play(mScrollBar, 1.0f, 0);
            break;
        case STATE_CLOSE:
            OnClose();
            atn::D2A_Task::Play(mBase, -1.0f, 0);
            atn::D2A_Task::Play(mLogo, -1.0f, 0);
            for (int i = 0; i < 10; i++) {
                atn::D2A_Task::Play(mList[i], -1.0f, 0);
            }
            break;
        }
    }
}

void D2AMpMenuSetMessage::OnOpen() {
}

void D2AMpMenuSetMessage::OnClose() {
}

void D2AMpMenuSetMessage::EndPrevState() {
    switch (mPrevState) {
    case STATE_SLOT:
        if (mState != STATE_CLOSE && mState != STATE_RESET) {
            atn::D2A_Task::Stop(mBase);
        }
        mSlot = mCursor;
        break;
    case STATE_RESET:
        D2ACommonDialog::instance_->Close();
        D2ACommonDialog::instance_->HideLayouts();
        break;
    case STATE_CATEGORY:
        if (mState != STATE_GROUP) {
            atn::D2A_Task::Stop(mSelectBase);
            for (int i = 0; i < COLUMN_COUNT; i++) {
                atn::D2A_Task::Stop(mColumns[i]);
            }
            for (int i = 0; i < LIST_COUNT; i++) {
                atn::D2A_Task::Stop(mList[i]);
            }
            for (int i = 0; i < 2; i++) {
                atn::D2A_Task::Stop(mSelected[i]);
                atn::D2A_Task::Stop(mSelectedText[i]);
            }
        }
        if (mCategory != mCursor && mState == STATE_GROUP) {
            mGroup = 0;
            mMessageCursor = 0;
            mTop = 0;
        }
        mCategory = mCursor;
        break;
    case STATE_GROUP:
        // BUG: never true, STATE_GROUP is the state that ends here.
        if (mState == STATE_GROUP) {
            for (int i = 0; i < COLUMN_COUNT; i++) {
                atn::D2A_Task::Stop(mColumns[i]);
            }
        }
        if (mGroup != mCursor && mState == STATE_MESSAGE) {
            mMessageCursor = 0;
            mTop = 0;
        }
        mGroup = mCursor;
        break;
    case STATE_MESSAGE:
        mMessageCursor = mCursor;
        atn::D2A_Task::Stop(mMessageWindow);
        atn::D2A_Task::Stop(mScrollBar);
        mSelectBase->GetVars().SetVariableString("string0037(1)", L"");
        mSelectBase->GetVars().SetVariableString("string0038(1)", L"");
        mSelectBase->GetVars().SetVariableString("string0039(1)", L"");
        mSelectBase->GetVars().SetVariableString("string0035(1)", L"");
        mSelectBase->GetVars().SetVariableString("string0029(1)", L"");
        break;
    }
}

void D2AMpMenuSetMessage::Execute() {
    if (mSkipExecute != 0) {
        mSkipExecute = 0;
        return;
    }
    switch (mState) {
    case STATE_START:
        if (mLogo->GetTimer() >= 10.0f) {
            SetState(STATE_SLOT);
        }
        break;
    case STATE_SLOT:
        UpdateSlots();
        break;
    case STATE_RESET:
        if (!D2ACommonDialog::instance_->IsClosed()) {
            if (D2ACommonDialog::instance_->IsYesAnswered()) {
                gNetManager->GetUserData()->GetSetting()->ResetMessages();
                SetState(STATE_SLOT);
            } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
                SetState(STATE_SLOT);
            }
        }
        break;
    case STATE_CATEGORY: {
        SetGroupPositions();
        if (mSelectBase->GetTimer() < 10.0f) {
            break;
        }
        int input = MoveCursor(COLUMN_COUNT, ROW_COUNT);
        if (input == 1) {
            if (mCursor <= 21) {
                SetState(STATE_GROUP);
                mSelectedText[0]->GetVars().SetVariableString("string0029(1)", GetCategoryName(mCategory));
            }
        } else if (input == 2) {
            SetState(STATE_START);
        }
        break;
    }
    case STATE_GROUP: {
        SetGroupPositions();
        int input = MoveCursor(COLUMN_COUNT, ROW_COUNT);
        if (input == 1) {
            if (mCursor < GROUP_COUNT && mGroupEnabled[mCursor] != 0) {
                SetState(STATE_MESSAGE);
                mSelectedText[1]->GetVars().SetVariableString("string0029(1)",
                                                              Text::instance_->GetText(mGroup +
                                                                                       ID_MESSAGE_CATEGORY_01));
            }
        } else if (input == 2) {
            SetState(STATE_CATEGORY);
        }
        break;
    }
    case STATE_MESSAGE:
        UpdateMessages();
        break;
    case STATE_CLOSE:
        if (mBase->GetTimer() <= 0.0f) {
            SetState(STATE_END);
        }
        break;
    }
}

int D2AMpMenuSetMessage::MoveCursor(int columns, int rows) {
    atn::Pad* pad = atn::Pad::instance_;
    int result = 0;
    int cursor = mCursor;

    if (rows != 0) {
        if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
            if (mCursor % rows - 1 >= 0) {
                mCursor--;
            } else {
                mCursor += rows - 1;
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
            if (mCursor % rows + 1 < rows) {
                mCursor++;
            } else {
                mCursor = mCursor - rows + 1;
            }
        }
    }
    if (columns > 1) {
        if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
            pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
            mCursor -= rows;
            if (mCursor < 0) {
                mCursor += columns * rows;
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
            mCursor += rows;
            if (mCursor >= columns * rows) {
                mCursor -= columns * rows;
            }
        }
    }
    if (mCursor != cursor) {
        PlaySystemSe(3);
        mScrollTimer = 0.0f;
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mState != STATE_MESSAGE || mCount != 0) {
            PlaySystemSe(1);
            result = 1;
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        result = 2;
    }
    return result;
}

inline void D2AMpMenuSetMessage::PlayMessageVoice(const PlayMessage* message) {
    if (message != 0) {
        unsigned int sound = message->mSound;
        mVoice.Stop(0, 0);
        if (sound != 0) {
            mVoice = atn::SE::Play(sound, 1.0f, 0, -1);
        }
    }
}

void D2AMpMenuSetMessage::UpdateSlots() {
    int input = MoveCursor(1, atn::net::UserSetting::PAGE_SIZE);
    int before = gMessagePage;
    int page = before;
    if (input == 1) {
        SetState(STATE_CATEGORY);
    } else if (input == 2) {
        SetState(STATE_CLOSE);
    } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_ONE)) {
        PlaySystemSe(1);
        SetState(STATE_RESET);
    } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_LEFT) ||
               atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT)) {
        page = before - 1;
        if (page < 0) {
            page += atn::net::UserSetting::PAGE_COUNT;
        }
        gMessagePage = page;
        PlaySystemSe(3);
    } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT) ||
               atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT)) {
        page = before + 1;
        if (page >= atn::net::UserSetting::PAGE_COUNT) {
            page -= atn::net::UserSetting::PAGE_COUNT;
        }
        gMessagePage = page;
        PlaySystemSe(3);
    }
    if (page != before) {
        mScrollTimer = 0.0f;
    }
    if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_MESSAGE_LIST)) {
        const atn::net::MessageSlot& slot = gNetManager->GetUserData()
                                                ->GetSetting()
                                                ->mMessages[mCursor + gMessagePage * atn::net::UserSetting::PAGE_SIZE];
        PlayMessageVoice(Manager2::instance_->GetMessages().Get(slot.mCategory, slot.mIndex));
    }
}

void D2AMpMenuSetMessage::UpdateMessages() {
    atn::Pad* pad = atn::Pad::instance_;
    int cursor = mCursor;
    int top = mTop;

    SetMessagePositions();
    int input = MoveCursor(0, 0);
    if (input == 1) {
        atn::net::MessageSlot& slot = gNetManager->GetUserData()
                                          ->GetSetting()
                                          ->mMessages[mSlot + gMessagePage * atn::net::UserSetting::PAGE_SIZE];
        slot.mCategory = mCategory;
        slot.mIndex = mRows[mCursor];
        SetState(STATE_START);
        mChanged = 1;
        return;
    }
    if (input == 2) {
        SetState(STATE_GROUP);
        return;
    }
    if (mCount != 0) {
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_MESSAGE_LIST)) {
            PlayMessageVoice(Manager2::instance_->GetMessages().Get(mCategory, mRows[mCursor]));
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
            if (--mCursor < 0) {
                mCursor = 0;
                if (mTop != 0) {
                    mTop--;
                } else if (mCount > ROW_COUNT) {
                    mCursor = ROW_COUNT - 1;
                    mTop = mCount - ROW_COUNT;
                }
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
            if (++mCursor > ROW_COUNT - 1) {
                if (mTop + mCursor < mCount) {
                    mTop++;
                    mCursor = ROW_COUNT - 1;
                } else {
                    mCursor = 0;
                    mTop = 0;
                }
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
            if (mTop == 0 && mCursor == 0 && mCount > ROW_COUNT) {
                mCursor = ROW_COUNT - 1;
                mTop = mCount - ROW_COUNT;
            } else {
                mTop -= ROW_COUNT;
                if (mTop < 0) {
                    mCursor = 0;
                    mTop = 0;
                }
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
            if (mCount <= ROW_COUNT) {
                mCursor = mCount - 1;
                mTop = 0;
            } else if (mTop == mCount - ROW_COUNT && mCursor == ROW_COUNT - 1) {
                mCursor = 0;
                mTop = 0;
            } else {
                mTop += ROW_COUNT;
                if (mTop > mCount - ROW_COUNT) {
                    mCursor = ROW_COUNT - 1;
                    mTop = mCount - ROW_COUNT;
                }
            }
        }
        if (mTop + mCursor >= mCount) {
            mCursor = cursor;
            mTop = top;
        }
    }
    if (cursor != mCursor || top != mTop) {
        mScrollTimer = 0.0f;
        PlaySystemSe(3);
        mSelectBase->SetVInt("string0038(1)", mTop + mCursor + 1, 0);
        if (top != mTop) {
            ScrollMessages(mTop - top);
        }
    }
    const PlayMessage* message = Manager2::instance_->GetMessages().Get(mCategory, mRows[mCursor]);
    if (message != 0 && message->mInfo.mSpeaker < PlayMessageTable::CATEGORY_COUNT) {
        mSelectBase->GetVars().SetVariableColor("col0035", 255.0f, 1);
        mSelectBase->GetVars().SetVariableColor("col0035", 255.0f, 2);
        mSelectBase->GetVars().SetVariableColor("col0035", 255.0f, 3);
        mSelectBase->GetVars().SetVariableColor("col0029", 255.0f, 1);
        mSelectBase->GetVars().SetVariableColor("col0029", 255.0f, 2);
        mSelectBase->GetVars().SetVariableColor("col0029", 255.0f, 3);
    } else {
        mSelectBase->GetVars().SetVariableColor("col0035", 127.0f, 1);
        mSelectBase->GetVars().SetVariableColor("col0035", 127.0f, 2);
        mSelectBase->GetVars().SetVariableColor("col0035", 127.0f, 3);
        mSelectBase->GetVars().SetVariableColor("col0029", 127.0f, 1);
        mSelectBase->GetVars().SetVariableColor("col0029", 127.0f, 2);
        mSelectBase->GetVars().SetVariableColor("col0029", 127.0f, 3);
    }
}

void D2AMpMenuSetMessage::SetGroupPositions() {
    char name[64];
    atn::D2ARect rect;
    for (int i = 0; i < COLUMN_COUNT; i++) {
        sprintf(name, "online_message_select1_%02d", i + 1);
        rect = mSelectBase->GetRect(name);
        mColumns[i]->SetVRect("pos0114(1)", rect);
    }
    for (int i = 0; i < LIST_COUNT; i++) {
        int column = i / 8.0f;
        sprintf(name, "message_list%02d", i % ROW_COUNT + 1);
        rect = mColumns[column]->GetRect(name);
        mList[i]->SetVRect("pos0030(1)(1)(1)", rect);
    }
    for (int i = 0; i < 2; i++) {
        sprintf(name, "online_message_select2_%02d", i + 1);
        rect = mSelectBase->GetRect(name);
        mSelected[i]->SetVRect("pos0114(1)", rect);
        rect = mSelected[i]->GetRect("message_list01");
        mSelectedText[i]->SetVRect("pos0030(1)(1)(1)", rect);
    }
}

void D2AMpMenuSetMessage::SetMessagePositions() {
    char name[64];
    atn::D2ARect rect;
    for (int i = 0; i < 2; i++) {
        sprintf(name, "online_message_select2_%02d", i + 1);
        rect = mSelectBase->GetRect(name);
        mSelected[i]->SetVRect("pos0114(1)", rect);
        rect = mSelected[i]->GetRect("message_list01");
        mSelectedText[i]->SetVRect("pos0030(1)(1)(1)", rect);
    }
    rect = mSelectBase->GetRect("online_message_select1_01");
    mMessageWindow->SetVRect("pos0114(1)", rect);
    rect = mMessageWindow->GetRect("sb_null_0003(1)");
    rect.mHeight = 1.0f;
    mScrollBar->SetVRect("basePos", rect);
    mScrollBar->GetVars().SetVariableFloat("s_hightMax", 192.0f);
}

void D2AMpMenuSetMessage::Draw() {
    mLayouts.Freeze();
    switch (mState) {
    case STATE_START:
    case STATE_SLOT:
    case STATE_RESET:
        mBase->Melt();
        mLogo->Melt();
        if (mLogo->GetTimer() < 2.0f) {
            break;
        }
        DrawCursor();
        DrawSlots();
        break;
    case STATE_CATEGORY:
        DrawCategories();
        break;
    case STATE_GROUP:
        DrawGroups();
        break;
    case STATE_MESSAGE:
        DrawMessages();
        break;
    case STATE_CLOSE:
        OnClose();
        mBase->Melt();
        mLogo->Melt();
        break;
    }
}

void D2AMpMenuSetMessage::DrawCursor() {
    if (MenuCommonTask::instance_ != 0 && D2ACommonDialog::instance_->IsClosed() &&
        (mState != STATE_MESSAGE || mCount != 0)) {
        char name[64];
        atn::D2ARect rect;
        if (mState == STATE_SLOT) {
            sprintf(name, "message_list%02d", mCursor + 1);
            rect = mBase->GetRect(name);
            rect.mWidth = 2.56f;
            rect.mHeight = 0.24f;
            rect.mZ = -10.0f;
        } else if (mState == STATE_CATEGORY || mState == STATE_GROUP) {
            int column = mCursor / 8.0f;
            sprintf(name, "message_list%02d", mCursor % ROW_COUNT + 1);
            rect = mColumns[column]->GetRect(name);
            rect.mWidth = 1.28f;
            rect.mHeight = 0.24f;
            rect.mZ = -10.0f;
        } else if (mState == STATE_MESSAGE) {
            sprintf(name, "message_list%02d", mCursor + ROW_COUNT + 1);
            rect = mMessageWindow->GetRect(name);
            rect.mWidth = 3.18f;
            rect.mHeight = 0.24f;
            rect.mZ = -10.0f;
        }
        MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
    }
}

void D2AMpMenuSetMessage::DrawSlots() {
    char name[64] = {0};
    atn::D2ARect rect;
    float scroll = 0.0f;
    float fade = 0.05f;
    float speed = 1.5f;
    float width = 220.0f;
    atn::net::UserSetting& setting = gNetManager->GetUserData()->mSetting;

    if (D2ACommonDialog::instance_->IsClosed()) {
        mScrollTimer += 1.0f;
        scroll = mScrollTimer < 50.0f ? 0.0f : (mScrollTimer - 50.0f) * speed;
    }
    mBase->SetVInt("page", gMessagePage + 1, 0);
    if (SetConfig::instance_->GetController().mInTacviewType == SetConfig::IN_TACVIEW_TYPE_UP) {
        mBase->GetVars().SetVariableString("controllerType", L"$Bu");
    } else {
        mBase->GetVars().SetVariableString("controllerType", L"$Bd");
    }
    for (int i = 0; i < atn::net::UserSetting::PAGE_SIZE; i++) {
        const atn::net::MessageSlot& slot = setting.mMessages[i + gMessagePage * atn::net::UserSetting::PAGE_SIZE];
        const PlayMessage* message = Manager2::instance_->GetMessages().Get(slot.mCategory, slot.mIndex);
        const wchar_t* text = message == 0 ? 0 : message->GetText();
        sprintf(name, "message_list%02d", i + 1);
        rect = mBase->GetRect(name);
        rect.mX += 4.0f;
        rect.mY += 4.0f;
        if (text != 0) {
            float offset = i == mCursor ? scroll : 0.0f;
            atn::DrawHelper::instance_->DrawFontSideFade(
                rect.mX - offset, rect.mY, -5.0f, 17.0f, 17.0f, text, 0xFFFFFFFF, true, 1, 0.0f, false, 1, 0.0f, 0.0f,
                0xFF000000, rect.mX - width * fade, width, fade);
            if (i == mCursor && scroll > atn::Font::instance_->GetFontSizeUnicode(17.0f, text, true, 1, 0.0f)) {
                mScrollTimer = 0.0f;
            }
        }
    }
}

void D2AMpMenuSetMessage::DrawCategories() {
    char name[64] = {0};
    wchar_t text[256] = {0};
    atn::D2ARect rect;

    mLogo->Melt();
    mSelectBase->Melt();
    for (int i = 0; i < COLUMN_COUNT; i++) {
        mColumns[i]->Melt();
    }
    for (int i = 0; i < 2; i++) {
        mSelected[i]->Melt();
        mSelectedText[i]->Melt();
    }
    for (int i = 0; i < LIST_COUNT; i++) {
        mList[i]->Melt();
    }
    if (mSelectBase->GetTimer() < 10.0f) {
        return;
    }
    DrawCursor();
    if (mCursor < 19) {
        const wchar_t* name = GetCategoryName(mCursor);
        atn::swprintf(text, Text::instance_->GetText(ID_SET_MESS_CHARA_MESSAGE_01), name);
        MenuCommonTask::instance_->SetHelp(text, 0);
    } else if (mCursor < 22) {
        // From ID_SET_MESS_CHARA_MESSAGE_02 (260) on for the category 19.
        MenuCommonTask::instance_->SetHelp(Text::instance_->GetText(mCursor + 241), 0);
    }
}

void D2AMpMenuSetMessage::DrawGroups() {
    mLogo->Melt();
    mSelectBase->Melt();
    for (int i = 0; i < COLUMN_COUNT; i++) {
        mColumns[i]->Melt();
    }
    for (int i = 0; i < 2; i++) {
        mSelected[i]->Melt();
        mSelectedText[i]->Melt();
    }
    for (int i = 0; i < LIST_COUNT; i++) {
        mList[i]->Melt();
    }
    if (mSelectBase->GetTimer() < 10.0f) {
        return;
    }
    DrawCursor();
    if (mCursor < GROUP_COUNT) {
        const wchar_t* text = Text::instance_->GetText(mCursor + ID_SET_MESS_CATEGORY_MESSAGE_01);
        if (wcscmp(text, L"") != 0) {
            MenuCommonTask::instance_->SetHelp(text, 0);
        }
    }
}

void D2AMpMenuSetMessage::DrawMessages() {
    // Never read, but the original clears it.
    atn::D2ARect rect;

    mLogo->Melt();
    mSelectBase->Melt();
    mMessageWindow->Melt();
    mScrollBar->Melt();
    for (int i = 0; i < 2; i++) {
        mSelected[i]->Melt();
        mSelectedText[i]->Melt();
    }
    if (mMessageWindow->GetTimer() < 2.0f) {
        return;
    }
    SetScrollBar(mScrollBar, mTop, mCount, ROW_COUNT);
    DrawCursor();
    DrawMessageTexts();
}

void D2AMpMenuSetMessage::DrawMessageTexts() {
    char name[64] = {0};
    atn::D2ARect rect;
    float scroll = 0.0f;
    float fade = 0.05f;
    float speed = 1.5f;
    float textWidth = 310.0f;
    float nameWidth = 120.0f;

    if (D2ACommonDialog::instance_->IsClosed()) {
        mScrollTimer += 1.0f;
        scroll = mScrollTimer < 50.0f ? 0.0f : (mScrollTimer - 50.0f) * speed;
    }
    for (unsigned int i = 0; i < ROW_COUNT; i++) {
        int index = mRows[i];
        const PlayMessage* message = Manager2::instance_->GetMessages().Get(mCategory, index);
        if (message != 0) {
            sprintf(name, "message_list%02d", i + ROW_COUNT + 1);
            rect = mMessageWindow->GetRect(name);
            rect.mX += 15.0f;
            rect.mY += 4.0f;
            const wchar_t* text = message->GetText();
            if (text != 0) {
                float offset = i == mCursor ? scroll : 0.0f;
                atn::DrawHelper::instance_->DrawFontSideFade(
                    rect.mX - offset, rect.mY, -10.0f, 17.0f, 17.0f, text, 0xFFFFFFFF, true, 1, 0.0f, false, 1, 0.0f,
                    0.0f, 0xFF000000, rect.mX - textWidth * fade, textWidth, fade);
                if (i == mCursor && scroll > atn::Font::instance_->GetFontSizeUnicode(17.0f, text, true, 1, 0.0f)) {
                    mScrollTimer = 0.0f;
                }
            }

            sprintf(name, "message_list%02d", i + 1);
            rect = mMessageWindow->GetRect(name);
            rect.mX += 8.0f;
            rect.mY += 4.0f;
            const wchar_t* speaker = GetCharaName(mCategory, index) == 0 ? GetSpeakerName(message->mInfo.mSpeaker)
                                                                         : GetCharaName(mCategory, index);
            if (speaker != 0) {
                int size = atn::Font::instance_->GetFontSizeUnicode(17.0f, speaker, true, 1, 0.0f);
                if (size < 119) {
                    atn::DrawHelper::instance_->DrawFontU(rect.mX, rect.mY, -10.0f, 17.0f, 17.0f, speaker,
                                                          0xFFFFFFFF, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                } else {
                    float offset = 0.0f;
                    if (i == mCursor && scroll < size) {
                        offset = scroll;
                    }
                    atn::DrawHelper::instance_->DrawFontSideFade(
                        rect.mX - offset, rect.mY, -10.0f, 17.0f, 17.0f, speaker, 0xFFFFFFFF, true, 1,
                        0.0f, false, 1, 0.0f, 0.0f, 0xFF000000, rect.mX - nameWidth * fade, nameWidth, fade);
                }
            }
        }
    }
}

void D2AMpMenuSetMessage::SetCategoryTexts() {
    // Never read, but the original clears it.
    atn::D2ARect rect;

    for (int i = 0; i < LIST_COUNT; i++) {
        mList[i]->SetVString("string0029(1)", "");
        mList[i]->GetVars().SetVariableColor("col0030", 255.0f, 0);
        if (i <= 21) {
            const wchar_t* name = GetCategoryName(i);
            if (name != 0) {
                mList[i]->GetVars().SetVariableString("string0029(1)", name);
            }
        }
    }
    for (int i = 0; i < 2; i++) {
        mSelectedText[i]->GetVars().SetVariableString("string0029(1)", L"");
    }
}

// Whether the category has a message of that group.
bool D2AMpMenuSetMessage::HasMessage(int category, int group) {
    bool found = false;
    int count = Manager2::instance_->GetMessages().GetCount(category);
    for (int i = 0; i < count; i++) {
        const PlayMessage* message = Manager2::instance_->GetMessages().Get(category, i);
        if (message != 0 && (message->mInfo.mGroups & (1 << group))) {
            found = true;
            break;
        }
    }
    return found;
}

void D2AMpMenuSetMessage::SetGroupTexts() {
    // Never read, but the original clears it.
    atn::D2ARect rect;

    for (int i = 0; i < LIST_COUNT; i++) {
        mList[i]->SetVString("string0029(1)", "");
        if (i < GROUP_COUNT) {
            const wchar_t* name = Text::instance_->GetText(i + ID_MESSAGE_CATEGORY_01);
            if (name != 0) {
                mList[i]->GetVars().SetVariableString("string0029(1)", name);
            }
            if (HasMessage(mCategory, i)) {
                mGroupEnabled[i] = 1;
                mList[i]->GetVars().SetVariableColor("col0030", 255.0f, 0);
            } else {
                mGroupEnabled[i] = 0;
                mList[i]->GetVars().SetVariableColor("col0030", 100.0f, 0);
            }
        }
    }
    mSelectedText[1]->GetVars().SetVariableString("string0029(1)", L"");
}

void D2AMpMenuSetMessage::FindMessages() {
    // The original clears the buffer and looks the name up, but uses neither.
    unsigned int i;
    unsigned int index;
    unsigned int skipped;
    int row = 0;
    char name[64] = {0};
    GetCategoryName(mCategory);

    unsigned int count = Manager2::instance_->GetMessages().GetCount(mCategory);
    mCount = 0;
    for (i = 0; i < count; i++) {
        const PlayMessage* message = Manager2::instance_->GetMessages().Get(mCategory, i);
        if (message != 0 && (message->mInfo.mGroups & (1 << mGroup))) {
            mCount++;
        }
    }

    // Skip the messages above the window.
    index = 0;
    skipped = 0;
    for (unsigned int i = 0; i < count; i++) {
        if (skipped >= mTop) {
            break;
        }
        const PlayMessage* message = Manager2::instance_->GetMessages().Get(mCategory, index);
        index++;
        if (message != 0 && (message->mInfo.mGroups & (1 << mGroup))) {
            skipped++;
        }
    }

    for (; index < count; index++) {
        const PlayMessage* message = Manager2::instance_->GetMessages().Get(mCategory, index);
        if (message != 0 && (message->mInfo.mGroups & (1 << mGroup)) && row < ROW_COUNT) {
            mRows[row] = index;
            mList[row]->GetVars().SetVariableString("string0029(1)", L"");
            row++;
        }
    }
    for (; row < sizeof(mRows) / sizeof(mRows[0]); row++) {
        mRows[row] = -1;
        mList[row]->GetVars().SetVariableString("string0029(1)", L"");
    }

    mSelectBase->SetVInt("string0037(1)", mCount, 0);
    mSelectBase->SetVInt("string0038(1)", mCount == 0 ? 0 : mTop + mCursor + 1, 0);
    mSelectBase->GetVars().SetVariableString("string0039(1)", L"/");
    mSelectBase->GetVars().SetVariableString("string0035(1)", L"$B-");
    mSelectBase->GetVars().SetVariableString("string0029(1)", GameTextList::instance_->GetText(ID_VOICE_START));
}

void D2AMpMenuSetMessage::ScrollMessages(int delta) {
    if (delta == 0) {
        return;
    }
    int index = delta > 0 ? mRows[ROW_COUNT - 1] : mRows[0];
    int count = Manager2::instance_->GetMessages().GetCount(mCategory);
    // The original clears the buffer and looks the names up, but uses neither.
    wchar_t text[256] = {0};

    if (delta > 0) {
        for (int i = 0; i < delta; i++) {
            int next = index + 1;
            for (int j = 0; j < ROW_COUNT - 1; j++) {
                mRows[j] = mRows[j + 1];
            }
            mRows[ROW_COUNT - 1] = -1;
            for (; next < count; next++) {
                const PlayMessage* message = Manager2::instance_->GetMessages().Get(mCategory, next);
                if (message != 0 && (message->mInfo.mGroups & (1 << mGroup))) {
                    const wchar_t* name =
                        GetCharaName(message) == 0 ? GetSpeakerName(message->mInfo.mSpeaker) : GetCharaName(message);
                    mRows[ROW_COUNT - 1] = next;
                    index = next;
                    break;
                }
            }
        }
    } else {
        for (int i = -delta; i > 0; i--) {
            int next = index - 1;
            for (int j = ROW_COUNT - 1; j > 0; j--) {
                mRows[j] = mRows[j - 1];
            }
            mRows[0] = -1;
            for (; next >= 0; next--) {
                const PlayMessage* message = Manager2::instance_->GetMessages().Get(mCategory, next);
                if (message != 0 && (message->mInfo.mGroups & (1 << mGroup))) {
                    const wchar_t* name =
                        GetCharaName(message) == 0 ? GetSpeakerName(message->mInfo.mSpeaker) : GetCharaName(message);
                    mRows[0] = next;
                    index = next;
                    break;
                }
            }
        }
    }
}

}  // namespace MP

MP::D2AMpMenuSetMessage* MP::D2AMpMenuSetMessage::instance_;
