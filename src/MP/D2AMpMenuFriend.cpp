#include "MP/D2AMpMenuFriend.h"

#include <extras.h>
#include <stdio.h>

#include "CampCommon.h"
#include "Config.h"
#include "MP/D2ACommonDialog.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MP/SaveLoad.h"
#include "MP/Text.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/D2ARect.h"
#include "atn/Pad.h"
#include "atn/StringUtil.h"
#include "std/basic_string.h"

namespace MP {

D2AMpMenuFriend* D2AMpMenuFriend::CreateInstance(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenuFriend(parent);
    }
    return instance_;
}

D2AMpMenuFriend::D2AMpMenuFriend(atn::Task* parent)
    : atn::Task(parent),
      mSaving(false),
      mState(STATE_NONE),
      mPrevState(STATE_NONE),
      mTop(0),
      mSkip(0),
      mUnk2D8(0),
      mUnk2DC(0),
      mCursor(0),
      mSelected(-1),
      mUpdateTime(0) {
    for (int i = 0; i < ARROW_NUM; i++) {
        mArrowTimes[i] = -1;
    }
    mLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friendlist_logo.d2a", 0);
    mLayouts.push_back(mLogo);
    mBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friendlist_base.d2a", 0);
    mLayouts.push_back(mBase);
    mMyself = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friendlist_list.d2a", 0);
    mLayouts.push_back(mMyself);
    for (int i = 0; i < ROW_NUM; i++) {
        mList[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friendlist_list.d2a", 0);
        mLayouts.push_back(mList[i]);
    }
    mInputBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friendlist_input_base.d2a", 0);
    mLayouts.push_back(mInputBase);
    mInputCursor = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friendlist_input2.d2a", 0);
    mLayouts.push_back(mInputCursor);
    for (int i = 0; i < DIGIT_NUM; i++) {
        mInputDigits[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friendlist_input1.d2a", 0);
        mLayouts.push_back(mInputDigits[i]);
        mDigits[i] = 0;
    }
    mScrollBar = atn::D2A_Task::SetTask(this, "/data/d2anime/scroll_bar.d2a", 0);
    mLayouts.push_back(mScrollBar);
    mLayouts.SetTaskPause(1);
}

D2AMpMenuFriend::~D2AMpMenuFriend() {
    mLayouts.clear();
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool D2AMpMenuFriend::Query() {
    if (IsChildTaskAllQueried()) {
        mLayouts.SetTaskPause(0);
        mScrollBar->Freeze();
        SetState(STATE_START);
        if (gNetManager->IsConnected()) {
            mBase->GetVars().SetVariableString("string0001(1)", L"");
            mBase->GetVars().SetVariableString("string0002(1)", L"");
        }
        return true;
    }
    return false;
}

inline void D2AMpMenuFriend::ReadFriends() {
    mFriends.clear();
    atn::net::UserData* user = gNetManager->GetUserData();
    for (int i = user->GetFirstFriend(0); i != -1; i = user->GetNextFriend(0)) {
        mFriends.push_back(i);
    }
}

// A friend without a name has a text instead.
static inline const wchar_t* GetNameText(const wchar_t* name) {
    if (name[0] == 0) {
        return Text::instance_->GetText(ID_FRIEND_LIST_MESSAGE_08);
    }
    return name;
}

inline const wchar_t* D2AMpMenuFriend::GetFriendName(atn::net::UserData* user, int index) {
    if (user->IsFriendAccepted(mFriends[index])) {
        return GetNameText(user->GetFriendName(mFriends[index]));
    }
    return Text::instance_->GetText(ID_FRIEND_LIST_MESSAGE_06);
}

void D2AMpMenuFriend::SetState(int state) {
    if (mState != state && state >= 0) {
        int cursor = mCursor;
        mPrevState = mState;
        mCursor = 0;
        mState = state;
        EndPrevState();
        switch (mState) {
        case STATE_START:
            OnOpen();
            ReadFriends();
            SetRows();
            if (gNetManager->GetUserData()->GetKey() == 0 && mPrevState != STATE_INPUT) {
                D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
                D2ACommonDialog::instance_->ShowLayouts();
                D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_18));
            }
            if (gNetManager->IsConnected()) {
                mBase->GetVars().SetVariableColor("col0068", 153.0f, 1);
                mBase->GetVars().SetVariableColor("col0068", 153.0f, 2);
                mBase->GetVars().SetVariableColor("col0068", 153.0f, 3);
            }
            atn::D2A_Task::Play(mLogo, 1.0f, 0);
            atn::D2A_Task::Play(mBase, 1.0f, 0);
            atn::D2A_Task::Play(mMyself, 1.0f, 0);
            for (int i = 0; i < ROW_NUM; i++) {
                atn::D2A_Task::Play(mList[i], 1.0f, 0);
            }
            break;
        case STATE_LIST:
            mCursor = cursor;
            atn::D2A_Task::Play(mScrollBar, 1.0f, 0);
            break;
        case STATE_DELETE: {
            mSaving = false;
            D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 1, 0);
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->FreezeTask();
            mCursor = cursor;
            mSelected = cursor;
            wchar_t text[256] = {0};
            atn::net::UserData* user = gNetManager->GetUserData();
            int index = mSelected + mTop - 1;
            const wchar_t* name = GetFriendName(user, index);
            atn::swprintf(text, Text::instance_->GetText(ID_CHECK_MESSAGE_09), name);
            D2ACommonDialog::instance_->SetTextLine(text, 0);
            break;
        }
        case STATE_INPUT:
            mSaving = false;
            mDigit = 0;
            for (int i = 0; i < ARROW_NUM; i++) {
                mArrowTimes[i] = -1;
            }
            mInputCursor->GetVars().SetVariableColor("col0002(1)", 0.0f, 0);
            mInputCursor->GetVars().SetVariableColor("col0001(1)", 0.0f, 0);
            atn::D2A_Task::Play(mLogo, 1.0f, 0);
            atn::D2A_Task::Play(mInputBase, 1.0f, 0);
            atn::D2A_Task::Play(mInputCursor, 1.0f, 0);
            for (int i = 0; i < DIGIT_NUM; i++) {
                atn::D2A_Task::Play(mInputDigits[i], 1.0f, 0);
                mDigits[i] = 0;
            }
            atn::D2A_Task::Stop(mScrollBar);
            SetKeyDigits();
            break;
        case STATE_CLOSE:
            SetOnlineStates();
            mCloseFrame = 10;
            OnClose();
            break;
        }
    }
}

void D2AMpMenuFriend::OnOpen() {
}

void D2AMpMenuFriend::OnClose() {
}

void D2AMpMenuFriend::EndPrevState() {
    switch (mPrevState) {
    case STATE_LIST:
        if (mState != STATE_DELETE) {
            atn::D2A_Task::Play(mLogo, -1.0f, 0);
            atn::D2A_Task::Play(mBase, -1.0f, 0);
            atn::D2A_Task::Play(mMyself, -1.0f, 0);
            for (int i = 0; i < ROW_NUM; i++) {
                atn::D2A_Task::Play(mList[i], -1.0f, 0);
            }
        }
        break;
    case STATE_DELETE:
        D2ACommonDialog::instance_->Close();
        D2ACommonDialog::instance_->HideLayouts();
        break;
    case STATE_INPUT:
        mDigit = 0;
        atn::D2A_Task::Play(mLogo, -1.0f, 0);
        atn::D2A_Task::Play(mInputBase, -1.0f, 0);
        atn::D2A_Task::Play(mInputCursor, -1.0f, 0);
        for (int i = 0; i < DIGIT_NUM; i++) {
            atn::D2A_Task::Play(mInputDigits[i], -1.0f, 0);
            mDigits[i] = 0;
        }
        break;
    }
}

void D2AMpMenuFriend::Execute() {
    if (mSkip != 0) {
        mSkip = 0;
        return;
    }
    switch (mState) {
    case STATE_START:
        SetState(STATE_LIST);
        mMyself->SetTimerStep(0.0f);
        SetOnlineStates();
        mMyself->SetTimer(10.0f);
        break;
    case STATE_LIST:
        UpdateList();
        break;
    case STATE_DELETE:
        UpdateQuestion();
        break;
    case STATE_INPUT:
        UpdateKey();
        break;
    case STATE_CLOSE:
        if (mBase->GetTimer() <= 0.0f) {
            SetState(STATE_END);
        }
        break;
    }
}

// 1 for the A button, 2 for B. The caller passes 0 for count and moves the cursor itself.
inline int D2AMpMenuFriend::GetInput(int count) {
    atn::Pad* pad = atn::Pad::GetInstance();
    int result = 0;
    MoveListCursor(&mCursor, count, count, 1, 3);
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        PlaySystemSe(1);
        result = 1;
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        result = 2;
    }
    return result;
}

void D2AMpMenuFriend::UpdateList() {
    if (mUpdateTime > 0) {
        mUpdateTime--;
    } else {
        Manager2::instance_->UpdateFriendNames();
        SetRows();
        mUpdateTime = 150;
    }
    if (!D2ACommonDialog::instance_->IsClosed()) {
        if (D2ACommonDialog::instance_->IsAnswered()) {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
        }
        return;
    }
    SetOnlineStates();
    int cursor = mCursor;
    int top = mTop;
    int input = GetInput(0);
    atn::Pad* pad = atn::Pad::GetInstance();
    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
        mCursor--;
        if (mTop != 0) {
            if (mCursor < 1) {
                mCursor = 1;
                mTop--;
                SetRows();
            }
        } else if (mCursor < 0) {
            mCursor = 0;
        }
    }
    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
        if (mCursor > 0) {
            int before = mTop;
            mTop = mTop - ROW_NUM > 0 ? mTop - ROW_NUM : 0;
            if (mTop != before) {
                // BUG: always below 1. D2AMpMenuFriendRoom has the brackets: mCursor - (ROW_NUM - (before - mTop)).
                int next = mCursor - ROW_NUM - (before - mTop);
                mCursor = next > 1 ? next : 1;
            } else {
                mCursor = 1;
            }
            SetRows();
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
        mCursor++;
        if (mCursor > ROW_NUM) {
            if (mTop + mCursor < mFriends.size() + 1) {
                mTop++;
                SetRows();
            }
            mCursor = ROW_NUM;
        } else if (mCursor >= mFriends.size()) {
            mCursor = mFriends.size();
        }
    }
    if ((pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
         pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) &&
        mCursor > 0) {
        if (mTop >= (int)(mFriends.size() - ROW_NUM)) {
            mCursor = mFriends.size() < ROW_NUM ? mFriends.size() : ROW_NUM;
        }
        if (mFriends.size() > ROW_NUM) {
            int before = mTop;
            mTop = mTop + ROW_NUM < mFriends.size() - ROW_NUM ? mTop + ROW_NUM : mFriends.size() - ROW_NUM;
            if (mTop != before) {
                int next = mCursor + ROW_NUM - (mTop - before);
                mCursor = next < ROW_NUM ? next : ROW_NUM;
            } else {
                mCursor = ROW_NUM;
            }
        }
        SetRows();
    }
    if (mCursor != cursor || top != mTop) {
        PlaySystemSe(3);
    }
    if (input == 1) {
        if (mCursor == 0) {
            if (gNetManager->IsConnected()) {
                D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
                D2ACommonDialog::instance_->ShowLayouts();
                D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_17));
            } else if (gNetManager->GetUserData()->IsFriendListFull()) {
                D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
                D2ACommonDialog::instance_->ShowLayouts();
                D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_05));
            } else {
                SetState(STATE_INPUT);
            }
        }
    } else if (input == 2) {
        SetState(STATE_CLOSE);
    }
    if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_MESSAGE_LIST) && mCursor != 0 &&
        !gNetManager->IsConnected()) {
        PlaySystemSe(1);
        SetState(STATE_DELETE);
    }
    atn::D2ARect rect;
    rect = mBase->GetRect("sb_null_0001");
    rect.mHeight = 1.0f;
    mScrollBar->SetVRect("basePos", rect);
    mScrollBar->GetVars().SetVariableFloat("s_hightMax", 197.0f);
}

void D2AMpMenuFriend::UpdateQuestion() {
    if (!mSaving) {
        if (!D2ACommonDialog::instance_->IsClosed()) {
            if (D2ACommonDialog::instance_->IsYesAnswered()) {
                if (DeleteFriend(mMessage) == true) {
                    mSaving = true;
                } else {
                    SetState(STATE_LIST);
                }
                ReadFriends();
                if (mTop > 0 && mTop + ROW_NUM >= mFriends.size()) {
                    mTop = mFriends.size() - ROW_NUM > 0 ? mFriends.size() - ROW_NUM : 0;
                }
                SetRows();
                SetScrollBar(mScrollBar, mTop, mFriends.size(), ROW_NUM);
                if (mFriends.empty()) {
                    mCursor = 0;
                } else if (mCursor > mFriends.size()) {
                    mCursor = mFriends.size();
                }
            } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
                SetState(STATE_LIST);
                mCursor = mSelected;
                mSelected = -1;
            }
        }
    } else if (mMessage[0] == 0 || Manager2::instance_->mSaveLoad == 0 ||
               !Manager2::instance_->mSaveLoad->IsProcessing()) {
        PlaySystemSe(12);
        SetState(STATE_LIST);
        if (mMessage[0] != 0) {
            D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->SetText(mMessage);
        }
        mSaving = false;
    }
}

void D2AMpMenuFriend::UpdateKey() {
    if (!D2ACommonDialog::instance_->IsClosed()) {
        if (D2ACommonDialog::instance_->IsAnswered()) {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
            if (gNetManager->GetUserData()->GetError() == 0) {
                SetState(STATE_START);
            }
        }
        return;
    }
    if (!mSaving) {
        atn::Pad* pad = atn::Pad::GetInstance();
        int digit = mDigit;
        if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
            mDigits[mDigit]++;
            if (mDigits[mDigit] > 9) {
                mDigits[mDigit] = 0;
            }
            mArrowTimes[0] = 0;
            PlaySystemSe(3);
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
            mDigits[mDigit]--;
            if (mDigits[mDigit] < 0) {
                mDigits[mDigit] = 9;
            }
            mArrowTimes[1] = 0;
            PlaySystemSe(3);
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
            if (--digit < 0) {
                digit = DIGIT_NUM - 1;
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
            if (++digit >= DIGIT_NUM) {
                digit = 0;
            }
        }
        if (digit != mDigit) {
            PlaySystemSe(3);
            mDigit = digit;
        }
        if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            u64 key = 0;
            for (int i = 0; i < DIGIT_NUM; i++) {
                key = key * 10 + mDigits[i];
            }
            gNetManager->GetUserData()->AddFriend(key, 0);
            atn::net::UserData* user = gNetManager->GetUserData();
            int error = user->GetError();
            if (error == 0) {
                user->UpdateCheckSum();
                SaveUserList(gNetManager->GetUserData(), atn::net::UserData::SAVE_SIZE);
                mSaving = true;
                SetOnlineStates();
                PlaySystemSe(1);
            } else {
                D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
                D2ACommonDialog::instance_->ShowLayouts();
                if (error == 3) {
                    D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_07));
                    PlaySystemSe(11);
                } else if (error == 1) {
                    D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_08));
                    PlaySystemSe(11);
                } else if (error == 2) {
                    D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_16));
                    PlaySystemSe(11);
                }
            }
        } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
            for (int i = 0; i < DIGIT_NUM; i++) {
                mDigits[i] = 0;
            }
            PlaySystemSe(2);
            SetState(STATE_START);
        }
        SetKeyDigits();
    } else if (Manager2::instance_->mSaveLoad == 0 || !Manager2::instance_->mSaveLoad->IsProcessing()) {
        D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
        D2ACommonDialog::instance_->ShowLayouts();
        D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_06));
        PlaySystemSe(12);
        mSaving = false;
    }
    // The arrows of the digit flash after they were used.
    for (int i = 0; i < ARROW_NUM; i++) {
        if (mArrowTimes[i] != -1) {
            int level;
            if (mArrowTimes[i] <= 5) {
                level = mArrowTimes[i] * 51;
            } else {
                level = 255 - (mArrowTimes[i] - 5) * 51;
            }
            float color = level;
            if (i == 0) {
                mInputCursor->GetVars().SetVariableColor("col0002(1)", color, 0);
            } else if (i == 1) {
                mInputCursor->GetVars().SetVariableColor("col0001(1)", color, 0);
            }
            mArrowTimes[i]++;
            if (mArrowTimes[i] > 10) {
                mArrowTimes[i] = -1;
            }
        }
    }
}

void D2AMpMenuFriend::Draw() {
    mLayouts.Freeze();
    switch (mState) {
    case STATE_START:
    case STATE_LIST:
        DrawList();
        break;
    case STATE_DELETE:
        DrawList();
        D2ACommonDialog::instance_->MeltTask();
        break;
    case STATE_INPUT:
        mLogo->Melt();
        mInputBase->Melt();
        for (int i = 0; i < DIGIT_NUM; i++) {
            mInputDigits[i]->Melt();
        }
        if (D2ACommonDialog::instance_->IsClosed()) {
            mInputCursor->Melt();
        }
        break;
    case STATE_CLOSE:
    case STATE_END:
        OnClose();
        DrawListClosing();
        break;
    }
}

void D2AMpMenuFriend::DrawList() {
    if (MenuCommonTask::instance_ != 0) {
        if (D2ACommonDialog::instance_->IsClosed()) {
            char name[64];
            sprintf(name, "cursor_%04d", mCursor + 1);
            atn::D2ARect rect = mBase->GetRect(name);
            MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
        }
        mLogo->Melt();
        mBase->Melt();
        mMyself->Melt();
        for (int i = 0; i < ROW_NUM; i++) {
            mList[i]->Melt();
        }
        mScrollBar->Melt();
        mBase->GetVars().SetVariableColor("col0005", 128.0f, 0);
        SetScrollBar(mScrollBar, mTop, mFriends.size(), ROW_NUM);
    }
}

void D2AMpMenuFriend::DrawListClosing() {
    mLogo->Melt();
    mBase->Melt();
    mMyself->Melt();
    for (int i = 0; i < ROW_NUM; i++) {
        mList[i]->Melt();
    }
    mBase->GetVars().SetVariableColor("col0005", 128.0f, 0);
    mCloseFrame--;
    for (int i = 0; i < ROW_NUM; i++) {
        int frame = mList[i]->GetTimer();
        if (frame == 12) {
            frame = 10;
        }
        if (frame > mCloseFrame && frame > 0) {
            mList[i]->SetTimer(frame - 1);
        }
    }
}

void D2AMpMenuFriend::SetRows() {
    atn::net::UserData* user = gNetManager->GetUserData();
    char name[64] = {0};
    atn::D2ARect rect;
    int points[ROW_NUM] = {12, 20, 25, 30, 35, 40, 45, 50, 55, 61};

    rect = mBase->GetRect("basePoint");
    mMyself->SetVRect("pos0030(1)", rect);
    mMyself->GetVars().SetVariableString("string0028(1)", user->GetName());
    u64 myKey = user->GetKey();
    if (myKey != 0) {
        mMyself->SetVInt("code_first", myKey % 10000, -4);
        mMyself->SetVInt("code_second", myKey / 10000 % 10000, -4);
        mMyself->SetVInt("code_third", myKey / 10000 / 10000 % 10000, -4);
        mMyself->GetVars().SetVariableFloat("showError", 0.0f);
    } else {
        mMyself->GetVars().SetVariableFloat("showError", 1.0f);
    }
    const wchar_t* status = Manager2::instance_->mState == STATE_OFFLINE
        ? Text::instance_->GetText(ID_FRIEND_LIST_MESSAGE_01)
                                                               : Text::instance_->GetText(ID_FRIEND_LIST_MESSAGE_05);
    mMyself->GetVars().SetVariableString("string0027(1)", status);

    for (int i = 0; i < ROW_NUM; i++) {
        int index = i + mTop;
        sprintf(name, "null_00%02d(1)", points[i]);
        rect = mBase->GetRect(name);
        mList[i]->SetVRect("pos0030(1)", rect);
        if (index < mFriends.size()) {
            u64 key = user->GetFriendKey(mFriends[index]);
            if (!user->IsFriendAccepted(mFriends[index])) {
                mList[i]->GetVars().SetVariableString("string0028(1)",
                                                      Text::instance_->GetText(ID_FRIEND_LIST_MESSAGE_06));
            } else {
                mList[i]->GetVars().SetVariableString("string0028(1)",
                                                      GetNameText(user->GetFriendName(mFriends[index])));
            }
            mList[i]->GetVars().SetVariableFloat("showList", 1.0f);
            mList[i]->SetVInt("code_first", key % 10000, -4);
            mList[i]->SetVInt("code_second", key / 10000 % 10000, -4);
            mList[i]->SetVInt("code_third", key / 10000 / 10000 % 10000, -4);
            mList[i]->GetVars().SetVariableFloat("showError", 0.0f);
            if (gNetManager->IsConnected()) {
                mList[i]->GetVars().SetVariableString("string0027(1)",
                                                      Text::instance_->GetText(GetFriendStateText(mFriends[index])));
            } else {
                mList[i]->GetVars().SetVariableString("string0027(1)", L"");
            }
        } else {
            mList[i]->GetVars().SetVariableFloat("showList", 0.0f);
            mList[i]->GetVars().SetVariableString("code_first", L"");
            mList[i]->GetVars().SetVariableString("code_second", L"");
            mList[i]->GetVars().SetVariableString("code_third", L"");
            mList[i]->GetVars().SetVariableString("string0028(1)", L"");
            mList[i]->GetVars().SetVariableString("string0027(1)", L"");
            mList[i]->SetTimerStep(0.0f);
            mList[i]->SetTimer(0.0f);
        }
    }
}

void D2AMpMenuFriend::SetOnlineStates() {
    // Never read, but the original clears it.
    char name[64] = {0};
    atn::net::UserData* user = gNetManager->GetUserData();

    for (int i = 0; i < ROW_NUM; i++) {
        int index = i + mTop;
        if (index >= mFriends.size()) {
            break;
        }
        user->GetFriendState(mFriends[index]);
        int textNo = GetFriendStateText(mFriends[index]);
        atn::D2A_Task::Play(mList[i], 0.0f, 1);
        if (gNetManager->IsConnected()) {
            mList[i]->GetVars().SetVariableString("string0027(1)", Text::instance_->GetText(textNo));
        } else {
            mList[i]->GetVars().SetVariableString("string0027(1)", L"");
        }
        if (textNo == ID_FRIEND_LIST_MESSAGE_01) {
            mList[i]->SetTimer(3.0f);
        } else if (textNo == ID_FRIEND_LIST_MESSAGE_02) {
            mList[i]->SetTimer(12.0f);
        } else {
            mList[i]->SetTimer(10.0f);
        }
    }
}

int D2AMpMenuFriend::GetFriendStateText(int friendNo) {
    atn::net::UserData* user = gNetManager->GetUserData();
    int state = user->GetFriendState(friendNo);
    int textNo;
    if (state == atn::net::UserData::FRIEND_STATE_OFFLINE) {
        textNo = ID_FRIEND_LIST_MESSAGE_01;
    } else if (user->IsRemovedByFriend(friendNo)) {
        textNo = ID_FRIEND_LIST_MESSAGE_01;
    // BUG: GetFriendState gives 3 at most, for a friend who has a room open. IsFriendInMode is always 0 too, so this
    // text is never chosen.
    } else if (state == 4 || Manager2::instance_->IsFriendInMode(friendNo, 1) ||
               Manager2::instance_->IsFriendInMode(friendNo, 0) || Manager2::instance_->IsFriendInMode(friendNo, 2)) {
        textNo = ID_FRIEND_LIST_MESSAGE_02;
    } else {
        textNo = ID_FRIEND_LIST_MESSAGE_07;
    }
    return textNo;
}

void D2AMpMenuFriend::SetKeyDigits() {
    char name[64] = {0};
    wchar_t text[64] = {0};
    atn::D2ARect rect;
    int points[DIGIT_NUM] = {3, 13, 18, 23, 28, 33, 38, 43, 48, 53, 58, 65};

    for (int i = 0; i < DIGIT_NUM; i++) {
        sprintf(name, "null_00%02d(1)", points[i]);
        rect = mInputBase->GetRect(name);
        mInputDigits[i]->SetVRect("pos0003(1)", rect);
        itow(mDigits[i], text, 10);
        mInputDigits[i]->GetVars().SetVariableString("num", text);
        if (i == mDigit) {
            mInputCursor->SetVRect("pos0003(1)", rect);
            mInputCursor->GetVars().SetVariableString("num", text);
        }
    }
}

bool D2AMpMenuFriend::DeleteFriend(wchar_t* message) {
    message[0] = 0;
    if (mFriends.empty()) {
        return false;
    }
    if (mSelected == -1) {
        return false;
    }
    int index = mSelected + mTop - 1;
    // BUG: index counts from 0, so size() is too large as well.
    if (mFriends.size() < index) {
        return false;
    }
    atn::net::UserData* user = gNetManager->GetUserData();
    u64 key = user->GetFriendKey(mFriends[index]);
    const wchar_t* name = GetFriendName(user, index);
    int isDeleted = user->DeleteFriend(mFriends[index], 0);
    user->UpdateCheckSum();
    SaveUserList(user, atn::net::UserData::SAVE_SIZE);
    {
        std::wstring code = atn::net::UserData::MakeFriendKeyText(key);
        const wchar_t* keyText = code.c_str();
        if (isDeleted) {
            atn::swprintf(message, Text::instance_->GetText(ID_CHECK_MESSAGE_10), keyText, name);
        } else {
            atn::swprintf(message, Text::instance_->GetText(ID_CHECK_MESSAGE_11), keyText, name);
        }
    }
    mSelected = -1;
    return true;
}

void D2AMpMenuFriend::End() {
    DeleteTask();
}

}  // namespace MP

MP::D2AMpMenuFriend* MP::D2AMpMenuFriend::instance_;
