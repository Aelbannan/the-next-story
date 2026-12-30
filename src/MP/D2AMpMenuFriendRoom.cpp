#include "MP/D2AMpMenuFriendRoom.h"

#include <stdio.h>
#include <wchar.h>

#include "CampCommon.h"
#include "MP/D2ACommonDialog.h"
#include "MP/D2AMpMenu.h"
#include "MP/D2AMpMenuLobby.h"
#include "MP/D2AMpMenuMessageList.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MP/Text.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/D2ARect.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include "atn/StringUtil.h"
#include "std/basic_string.h"

namespace MP {

D2AMpMenuFriendRoom* D2AMpMenuFriendRoom::CreateInstance(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenuFriendRoom(parent);
    }
    return instance_;
}

D2AMpMenuFriendRoom::D2AMpMenuFriendRoom(atn::Task* parent)
    : atn::Task(parent),
      mState(STATE_NONE),
      mPrevState(STATE_NONE),
      mTop(0),
      mCanceled(0),
      mUnkA4(0),
      mUnkA8(0),
      mCursor(0),
      mRoomNum(0),
      mUpdateTime(0) {
    mLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_groupselect_logo.d2a", 0);
    mLayouts.push_back(mLogo);
    mBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_groupselect_base.d2a", 0);
    mLayouts.push_back(mBase);
    mConnect = atn::D2A_Task::SetTask(this, "/data/d2anime/online_connect_base.d2a", 0);
    mLayouts.push_back(mConnect);
    mInfoBack = atn::D2A_Task::SetTask(this, "/data/d2anime/online_info_back.d2a", 0);
    mLayouts.push_back(mInfoBack);
    mInfoCancel = atn::D2A_Task::SetTask(this, "/data/d2anime/online_info_cancel.d2a", 0);
    mLayouts.push_back(mInfoCancel);
    for (int i = 0; i < ROW_NUM; i++) {
        mList[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_groupselect_list.d2a", 0);
        mLayouts.push_back(mList[i]);
    }
    mScrollBar = atn::D2A_Task::SetTask(this, "/data/d2anime/scroll_bar.d2a", 0);
    mLayouts.push_back(mScrollBar);
    mLayouts.SetTaskPause(1);
}

D2AMpMenuFriendRoom::~D2AMpMenuFriendRoom() {
    mLayouts.clear();
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool D2AMpMenuFriendRoom::Query() {
    if (IsChildTaskAllQueried()) {
        mCanceled = 0;
        SetState(STATE_WAIT);
        mLayouts.SetTaskPause(0);
        mScrollBar->Freeze();
        mInfoBack->Freeze();
        mInfoBack->GetVars().SetVariablePos("pos0007", -110.0f, 4);
        mInfoBack->GetVars().SetVariablePos("pos0017", -110.0f, 4);
        atn::d2a::VarString* text = mInfoBack->GetVars().GetVariableString("string0007(1)");
        if (text != 0) {
            float width = atn::Font::instance_->GetFontSizeUnicode(16.0f, text->GetValue(0, 0).c_str(), true, 1, 0.0f);
            mInfoBack->GetVars().SetVariablePos("pos0017", 590.0f - width, 0);
        }
        mBase->GetVars().SetVariableString("string0001(1)", L"");
        mBase->GetVars().SetVariableString("string0002(1)", L"");
        return true;
    }
    return false;
}

// Ends the previous state.
inline void D2AMpMenuFriendRoom::LeaveState() {
    if (mPrevState == STATE_CONNECT || mPrevState == STATE_LIST) {
        atn::D2A_Task::Play(mLogo, -1.0f, 0);
        atn::D2A_Task::Play(mBase, -1.0f, 0);
        for (int i = 0; i < ROW_NUM; i++) {
            atn::D2A_Task::Play(mList[i], -1.0f, 0);
        }
        atn::D2A_Task::Play(mScrollBar, -1.0f, 0);
    }
}

void D2AMpMenuFriendRoom::SetState(int state) {
    if (mState != state && state >= 0) {
        mCursor = 0;
        mPrevState = mState;
        mState = state;
        LeaveState();
        switch (mState) {
        case STATE_START:
            OnOpen();
            SetRows(1);
            atn::D2A_Task::Play(mLogo, 1.0f, 0);
            atn::D2A_Task::Play(mBase, 1.0f, 0);
            for (int i = 0; i < ROW_NUM; i++) {
                atn::D2A_Task::Play(mList[i], 1.0f, 0);
            }
            atn::D2A_Task::Play(mInfoBack, 1.0f, 0);
            break;
        case STATE_LIST:
            atn::D2A_Task::Play(mScrollBar, 1.0f, 0);
            break;
        case STATE_CLOSE:
            OnClose();
            atn::D2A_Task::Stop(mInfoBack);
            break;
        case STATE_LOBBY:
            D2AMpMenuLobby::CreateInstance(this, 1, Manager2::instance_->mPlayedMode);
            D2AMpMenuMessageList::CreateInstance(this);
            atn::D2A_Task::Stop(mInfoBack);
            break;
        case STATE_CONNECT:
            StartConnect();
            atn::D2A_Task::Stop(mInfoBack);
            atn::D2A_Task::Play(mInfoCancel, 1.0f, 0);
            break;
        case STATE_CONNECT_END:
            atn::D2A_Task::Stop(mConnect);
            mConnect->SetTaskPause(1);
            atn::D2A_Task::Stop(mInfoBack);
            atn::D2A_Task::Stop(mInfoCancel);
            break;
        }
    }
}

// Inlined in MP::D2AMpMenuFriendRoom::SetState, the name is descriptive.
void D2AMpMenuFriendRoom::StartConnect() {
    int text = ID_CONNECT_MESSAGE_08;
    if (gNetManager->IsGameServer() == true) {
        text = ID_CONNECT_MESSAGE_07;
    }
    atn::D2A_Task::Play(mConnect, 1.0f, 1);
    mConnect->GetVars().SetVariableString("cmd01", Text::instance_->GetText(text));
    mConnect->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(text));
}

void D2AMpMenuFriendRoom::OnOpen() {
}

void D2AMpMenuFriendRoom::OnClose() {
}

// Waits until the list has opened.
void D2AMpMenuFriendRoom::UpdateStart() {
    SetRows(1);
    if (mBase->GetTimer() >= 10.0f) {
        SetState(STATE_LIST);
    }
    atn::D2ARect rect;
    rect = mBase->GetRect("sb_null_0001");
    rect.mHeight = 1.0f;
    mScrollBar->SetVRect("basePos", rect);
    mScrollBar->GetVars().SetVariableFloat("s_hightMax", 197.0f);
}

void D2AMpMenuFriendRoom::Execute() {
    switch (mState) {
    case STATE_START:
        UpdateStart();
        break;
    case STATE_LIST:
        UpdateList();
        break;
    case STATE_CLOSE:
        if (mBase->GetTimer() <= 0.0f) {
            SetState(STATE_END);
        }
        break;
    }
}

// 1 for the A button, 2 for B.
inline int D2AMpMenuFriendRoom::GetInput(int count) {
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

void D2AMpMenuFriendRoom::UpdateList() {
    if (mUpdateTime > 0) {
        mUpdateTime--;
    } else {
        Manager2::instance_->UpdateFriendNames();
        SetRows(1);
        mUpdateTime = tns::dwc::isActive() ? 30 : 150;
    }
    if (!D2ACommonDialog::instance_->IsClosed()) {
        if (D2ACommonDialog::instance_->IsAnswered()) {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
        }
        return;
    }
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
                SetRows(0);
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
                int next = mCursor - (ROW_NUM - (before - mTop));
                mCursor = next > 1 ? next : 1;
            } else {
                mCursor = 1;
            }
            SetRows(0);
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
        mCursor++;
        if (mCursor > ROW_NUM) {
            if (mTop + mCursor <= mRoomNum) {
                mTop++;
                SetRows(0);
            }
            mCursor = mRoomNum > ROW_NUM ? ROW_NUM : mRoomNum;
        } else if (mCursor >= mRoomNum) {
            mCursor = mRoomNum;
        }
    }
    if ((pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
         pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) &&
        mCursor > 0) {
        if (mTop >= mRoomNum - ROW_NUM) {
            mCursor = mRoomNum < ROW_NUM ? mRoomNum : ROW_NUM;
        }
        if (mRoomNum > ROW_NUM) {
            int before = mTop;
            mTop = mTop + ROW_NUM < mRoomNum - ROW_NUM ? mTop + ROW_NUM : mRoomNum - ROW_NUM;
            if (mTop != before) {
                int next = mCursor + ROW_NUM - (mTop - before);
                mCursor = next < ROW_NUM ? next : ROW_NUM;
            } else {
                mCursor = ROW_NUM;
            }
        }
        SetRows(0);
    }
    if (mCursor != cursor || top != mTop) {
        PlaySystemSe(3);
    }
    if (input == 1) {
        bool isStart = false;
        if (mCursor == 0) {
            gNetManager->SetGameServer(true);
            isStart = true;
            if (Manager2::instance_->GetMode() != GAME_MODE_RAID) {
                D2AMpMenu::instance_->mMode = D2AMpMenu::MODE_PLAYER;
            }
        } else if (mTop + mCursor <= (int)mFriends.size()) {
            atn::d2a::VarString* var = mList[mCursor - 1]->GetVariableString("string0027(1)");
            const std::basic_string<wchar_t> text = var->GetValue(0, 0).c_str();
            int num = Manager2::instance_->GetFriendPlayerNum(mFriends[mTop + mCursor - 1]);
            int max = Manager2::instance_->GetFriendPlayerMax(mFriends[mTop + mCursor - 1]);
            if (!text.empty() && num < max) {
                gNetManager->SetGameServer(false);
                isStart = true;
                gNetManager->SetServerIndex(mFriends[mTop + mCursor - 1]);
                if (Manager2::instance_->GetMode() != GAME_MODE_RAID) {
                    D2AMpMenu::instance_->mMode = D2AMpMenu::MODE_PLAYER;
                }
            }
        }
        if (isStart == true) {
            D2AMpMenu::instance_->SetModeRule(D2AMpMenu::instance_->mMode);
            Manager2::instance_->StartMatching();
            SetState(STATE_CONNECT);
        }
    } else if (input == 2) {
        mCanceled = 1;
        SetState(STATE_CLOSE);
        Manager2::instance_->SendStatus(FRIEND_STATUS_NONE);
    }
    atn::D2ARect rect;
    rect = mBase->GetRect("sb_null_0001");
    rect.mHeight = 1.0f;
    mScrollBar->SetVRect("basePos", rect);
    mScrollBar->GetVars().SetVariableFloat("s_hightMax", 197.0f);
}

void D2AMpMenuFriendRoom::Draw() {
    for (atn::D2A_Task** it = mLayouts.begin(); it != mLayouts.end(); ++it) {
        if (*it != 0) {
            (*it)->Freeze();
        }
    }
    switch (mState) {
    case STATE_START:
    case STATE_LIST:
        DrawList();
        break;
    case STATE_CLOSE:
    case STATE_END:
        OnClose();
        mLogo->Melt();
        mBase->Melt();
        mScrollBar->Melt();
        mBase->GetVars().SetVariableColor("col0005", 128.0f, 0);
        break;
    case STATE_CONNECT:
        mConnect->Melt();
        if ((gNetManager->GetNetThread()->GetCommand() == atn::net::SessionThread::COMMAND_PROCESS_MATCH ||
             gNetManager->GetNetThread()->GetIdle() == 1) &&
            !Manager2::instance_->IsJoinWaiting()) {
            mInfoCancel->Melt();
        }
        break;
    }
}

void D2AMpMenuFriendRoom::DrawList() {
    if (MenuCommonTask::instance_ != 0) {
        if (D2ACommonDialog::instance_->IsClosed()) {
            char name[64];
            sprintf(name, "cursor_%04d", mCursor + 1);
            atn::D2ARect rect = mBase->GetRect(name);
            MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
        }
        mLogo->Melt();
        mBase->Melt();
        for (int i = 0; i < ROW_NUM; i++) {
            mList[i]->Melt();
        }
        mScrollBar->Melt();
        mInfoBack->Melt();
        mBase->GetVars().SetVariableColor("col0005", 128.0f, 0);
        SetScrollBar(mScrollBar, mTop, mFriends.size(), ROW_NUM);
    }
}

inline void D2AMpMenuFriendRoom::ReadFriends() {
    mFriends.clear();
    if (tns::dwc::isActive()) {
        // The rooms that were found, for GetFriendStatus as well.
        tns::dwc::updateRooms();
        for (int i = 0; i < tns::dwc::MAX_ROOMS; i++) {
            if (Manager2::instance_->GetFriendStatus(i) != -1) {
                mFriends.push_back(i);
            }
        }
        return;
    }
    atn::net::UserData* user = gNetManager->GetUserData();
    for (int i = user->GetFirstFriend(0); i != -1; i = user->GetNextFriend(0)) {
        if (user->IsFriendAccepted(i) && Manager2::instance_->GetFriendStatus(i) != -1) {
            mFriends.push_back(i);
        }
    }
}

void D2AMpMenuFriendRoom::SetRows(int isUpdate) {
    if (isUpdate != 0) {
        ReadFriends();
        mRoomNum = 0;
        for (int i = 0; i < mFriends.size(); i++) {
            if (Manager2::instance_->GetFriendStatus(mFriends[i]) >= 0) {
                mRoomNum++;
            }
        }
        if (mRoomNum > ROW_NUM) {
            if (mTop + ROW_NUM > mRoomNum) {
                mTop = mRoomNum - ROW_NUM > 0 ? mRoomNum - ROW_NUM : 0;
            }
        } else {
            mTop = 0;
        }
        if (mCursor > 0 && mTop + mCursor - 1 >= mRoomNum) {
            mCursor = mRoomNum - mTop > 0 ? mRoomNum - mTop : 0;
        }
    }

    char name[64] = {0};
    atn::D2ARect rect;
    int points[ROW_NUM] = {12, 20, 25, 30, 35, 40, 45, 50, 55, 61};
    wchar_t text[16];
    atn::net::UserData* user = gNetManager->GetUserData();

    for (int i = 0; i < ROW_NUM; i++) {
        int index = i + mTop;
        sprintf(name, "null_00%02d(1)", points[i]);
        rect = mBase->GetRect(name);
        mList[i]->SetVRect("pos0030(1)(1)", rect);
        if (index < mFriends.size()) {
            int status = Manager2::instance_->GetFriendStatus(mFriends[index]);
            float frame = 10.0f;
            if (status >= 0) {
                tns::dwc::Room room;
                if (tns::dwc::isActive()) {
                    tns::dwc::getRoom(mFriends[index], room);
                    mList[i]->GetVars().SetVariableString("string0028(1)", room.name);
                } else {
                    user->GetFriendKey(mFriends[index]);
                    mList[i]->GetVars().SetVariableString("string0028(1)", user->GetFriendName(mFriends[index]));
                }
                int textNo;
                if (status == FRIEND_STATUS_RECRUITING) {
                    int num = Manager2::instance_->GetFriendPlayerNum(mFriends[index]);
                    int max = Manager2::instance_->GetFriendPlayerMax(mFriends[index]);
                    if (num >= max) {
                        textNo = ID_FRIEND_LIST_MESSAGE_09;
                    } else {
                        frame = 12.0f;
                        textNo = ID_FRIEND_LIST_MESSAGE_02;
                    }
                } else if (status == FRIEND_STATUS_CLOSED) {
                    textNo = ID_FRIEND_LIST_MESSAGE_09;
                } else {
                    textNo = status + ID_FRIEND_LIST_MESSAGE_01;
                }
                mList[i]->GetVars().SetVariableString("string0006(1)", Text::instance_->GetText(textNo));
            } else {
                mList[i]->GetVars().SetVariableString("string0028(1)", L"");
                mList[i]->GetVars().SetVariableString("string0006(1)", L"");
            }
            mList[i]->SetTimerStep(0.0f);
            mList[i]->SetTimer(frame);
            if (status == FRIEND_STATUS_RECRUITING) {
                atn::swprintf(text, L"%d", Manager2::instance_->GetFriendPlayerNum(mFriends[index]));
                mList[i]->GetVars().SetVariableString("string0027(1)", text);
                atn::swprintf(text, L"/");
                mList[i]->GetVars().SetVariableString("string0010(1)", text);
                atn::swprintf(text, L"%d", Manager2::instance_->GetFriendPlayerMax(mFriends[index]));
                mList[i]->GetVars().SetVariableString("string0011(1)", text);
            } else {
                mList[i]->GetVars().SetVariableString("string0027(1)", L"");
                mList[i]->GetVars().SetVariableString("string0010(1)", L"");
                mList[i]->GetVars().SetVariableString("string0011(1)", L"");
            }
        } else {
            mList[i]->GetVars().SetVariableString("string0028(1)", L"");
            mList[i]->SetVString("string0006(1)", "");
            mList[i]->GetVars().SetVariableString("string0027(1)", L"");
            mList[i]->GetVars().SetVariableString("string0010(1)", L"");
            mList[i]->GetVars().SetVariableString("string0011(1)", L"");
            mList[i]->SetTimerStep(0.0f);
            mList[i]->SetTimer(0.0f);
        }
    }
}

void D2AMpMenuFriendRoom::End() {
    mLayouts.Freeze();
    mState = STATE_QUIT;
}

}  // namespace MP

MP::D2AMpMenuFriendRoom* MP::D2AMpMenuFriendRoom::instance_;
