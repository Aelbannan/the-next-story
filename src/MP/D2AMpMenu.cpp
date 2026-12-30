#include "MP/D2AMpMenu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "CampCommon.h"
#include "Config.h"
#include "GameTextList.h"
#include "MP/D2ACommonDialog.h"
#include "MP/D2AMpMenuFriend.h"
#include "MP/D2AMpMenuFriendRoom.h"
#include "MP/D2AMpMenuLobby.h"
#include "MP/D2AMpMenuMessageList.h"
#include "MP/D2AMpMenuRankMark.h"
#include "MP/D2AMpMenuSetMessage.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MP/ProfileData.h"
#include "MP/SoftKeyboard.h"
#include "MP/Text.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/Csv.h"
#include "atn/D2ARect.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/StringUtil.h"

#include <revolution/SC.h>

namespace MP {

static const char* sRankMarkTable = "/database/online/rank_mark_table.csv";

// Makes the cursor as wide as a text of the layout.
static void FitCursor(atn::D2A_Task* task, const char* text, const char* cursor) {
    float width = atn::Font::instance_->GetFontSizeUnicode(
        21.0f, task->GetVariableString(text)->GetValue(0, 0).c_str(), true, 1, 0.0f);
    task->mData.mVars.SetVariablePos(cursor, (7.0f + width) / 100.0f, 2);
}

static inline void DrawScreen(float depth, unsigned int color) {
    atn::DrawHelper::instance_->DrawD2Rect(0.0f, 0.0f, depth, atn::GraphicsDevice::instance_->GetWidth(),
                                           atn::GraphicsDevice::instance_->GetHeight(), color);
}

D2AMpMenu* D2AMpMenu::CreateInstance(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenu(parent);
    }
    return instance_;
}

D2AMpMenu::D2AMpMenu(atn::Task* parent)
    : atn::Task(parent),
      mState(STATE_NONE),
      mMode(MODE_NONE),
      mTab(0),
      mOwnRow(-1),
      mReady(0),
      mHasFriend(0),
      mSkip(0),
      mCanShow(0),
      mCursor(0),
      mNextCursor(-1),
      mNameState(NAME_STATE_KEYBOARD) {
    atn::RenderConfig::instance_->SetClearColor(atn::Color(0.0f, 0.0f, 0.0f, 0.0f));
    mRankings[0] = &mNearList;
    mRankings[1] = &mTopList;
    mRankings[2] = &mFriendList;

    mTitleBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_title_top_base.d2a", 0);
    mLayouts.push_back(mTitleBase);
    mTitleLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_title_logo.d2a", 0);
    mLayouts.push_back(mTitleLogo);
    mMatchBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_match_select_base.d2a", 0);
    mLayouts.push_back(mMatchBase);
    mMatchLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_match_select_logo.d2a", 0);
    mLayouts.push_back(mMatchLogo);
    for (unsigned int i = 0; i < FRIEND_ICON_NUM; i++) {
        mFriendOn[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friend_on.d2a", 0);
        mLayouts.push_back(mFriendOn[i]);
    }
    mProfile = atn::D2A_Task::SetTask(this, "/data/d2anime/online_profile.d2a", 0);
    mLayouts.push_back(mProfile);
    mGameBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_game_select_base.d2a", 0);
    mLayouts.push_back(mGameBase);
    mGameLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_game_select_logo.d2a", 0);
    mLayouts.push_back(mGameLogo);
    mConnect = atn::D2A_Task::SetTask(this, "/data/d2anime/online_connect_base.d2a", 0);
    mLayouts.push_back(mConnect);
    mInfoBack = atn::D2A_Task::SetTask(this, "/data/d2anime/online_info_back.d2a", 0);
    mLayouts.push_back(mInfoBack);
    mInfoCancel = atn::D2A_Task::SetTask(this, "/data/d2anime/online_info_cancel.d2a", 0);
    mLayouts.push_back(mInfoCancel);
    mSideSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/online_side_select.d2a", 0);
    mLayouts.push_back(mSideSelect);
    mLoadRanking = atn::D2A_Task::SetTask(this, "/data/d2anime/online_load_ranking.d2a", 0);
    mLayouts.push_back(mLoadRanking);
    mRankingBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_ranking_base.d2a", 0);
    mLayouts.push_back(mRankingBase);
    mRankingLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_ranking_logo.d2a", 0);
    mLayouts.push_back(mRankingLogo);
    mRankingSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/online_ranking_select.d2a", 0);
    mLayouts.push_back(mRankingSelect);
    mScrollBar = atn::D2A_Task::SetTask(this, "/data/d2anime/scroll_bar.d2a", 0);
    mLayouts.push_back(mScrollBar);
    for (int i = 0; i < RANKING_ROW_NUM; i++) {
        mRankingList[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_ranking_list.d2a", 0);
        mLayouts.push_back(mRankingList[i]);
    }
    mLayouts.SetTaskPause(1);
    for (atn::D2A_Task** it = mLayouts.begin(); it != mLayouts.end(); ++it) {
        if (*it != 0) {
            (*it)->SetTimerStep(0.0f);
        }
    }

    MenuCommonTask::CreateInstance(this);
    D2AMpMenuRankMark::Create(this);
    D2AMpMenuFriendRoom::CreateInstance(this);
    for (int i = 0; i < RANKING_TAB_NUM; i++) {
        mRankings[i]->Clear();
    }
    for (int i = 0; i < 2; i++) {
        mArrowTimes[i] = -1;
    }
    ClearCursors();
    mFade.Clear();
}

D2AMpMenu::~D2AMpMenu() {
    mLayouts.clear();
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool D2AMpMenu::Query() {
    if (IsChildTaskAllQueried()) {
        mLayouts.SetTaskPause(0);
        mReady = 1;
        SetState(STATE_START);
        mInfoBack->GetVars().SetVariablePos("pos0007", -110.0f, 4);
        mInfoBack->GetVars().SetVariablePos("pos0017", -110.0f, 4);
        atn::d2a::VarString* text = mInfoBack->GetVariableString("string0007(1)");
        if (text != 0) {
            // The width is not used.
            atn::Font::instance_->GetFontSizeUnicode(16.0f, text->GetValue(0, 0).c_str(), true, 1, 0.0f);
        }
        MenuCommonTask::instance_->SetHelpDepth(-100.0f);
        D2AMpMenuRankMark::instance_->HideMark(-1);
        return true;
    }
    return false;
}

void D2AMpMenu::StartKeyboard() {
    if (SoftKeyboard::instance_ == 0) {
        MP::SoftKeyboard::SetTask(this);
    }
    const wchar_t* name = gNetManager->GetUserData()->GetName();
    SoftKeyboard::instance_->SetText(name);
    SoftKeyboard::instance_->Open();
}

// Copies the received ranking to the list of the tab and shows it.
inline void D2AMpMenu::ReadRanking() {
    char name[64] = {0};
    atn::D2ARect rect;
    if (mCanShow != 0) {
        RANKING_DATA_LIST* ranking = mRankings[mTab];
        for (int i = 0; i < ranking->getCount(); i++) {
            ranking->getEntry(i)->Clear();
        }
        atn::static_vector<Ranking::Entry, 65>& entries = Ranking::instance_->GetEntries();
        RANKING_DATA_LIST* list = mRankings[mTab];
        for (int i = 0; i < list->getCount(); i++) {
            if (i < entries.size()) {
                const Ranking::Entry& entry = entries[i];
                list->getEntry(i)->mPlace = entry.mPlace;
                list->getEntry(i)->mScore = entry.mScore;
                atn::swprintf(list->getEntry(i)->mName, entry.mName);
                list->getEntry(i)->mValid = 1;
                list->getEntry(i)->mPlayer = entry.mPlayerId;
            } else {
                list->getEntry(i)->mValid = 0;
            }
        }
        list->mNum = entries.size();
        mRankings[mTab]->mTop = 0;
    }
    SetRankingRows(mTab, mRankings[mTab]->mTop, RANKING_ROW_NUM);
    mCanShow = 1;
}

void D2AMpMenu::SetState(int state) {
    if (mReady && mState != state && state >= 0) {
        if (mState >= STATE_NONE && mState < STATE_NUM) {
            mCursors[mState] = mCursor;
        }
        int cursor = mCursor;
        mCursor = 0;
        if (state >= 0 && state < STATE_NUM && mCursors[state] >= 0) {
            mCursor = mCursors[state];
        }
        mPrevState = mState;
        mState = state;
        EndPrevState();
        switch (mState) {
        case STATE_START:
            OnOpen();
            break;
        case STATE_TITLE:
            MenuCommonTask::CreateInstance(this);
            MenuCommonTask::instance_->SetTaskPause(0);
            MenuCommonTask::instance_->Show();
            if (mPrevState == STATE_DISCONNECT) {
                gNetManager->Logout();
                Manager2::instance_->mErrorTextNo = -1;
                Manager2::instance_->SetState(-2);
                D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 0);
                D2ACommonDialog::instance_->ShowLayouts();
                D2ACommonDialog::instance_->SetTextLine(Text::instance_->GetText(ID_CHECK_MESSAGE_01), 0);
            } else {
                FitCursor(mTitleBase, "cmd01", "cursorPos1(1)");
                FitCursor(mTitleBase, "cmd01(1)", "cursorPos1(1)(1)");
                FitCursor(mTitleBase, "string0006(1)(1)", "pos0003(1)(1)");
                FitCursor(mTitleBase, "string0003(1)", "pos0006(1)");
                FitCursor(mTitleBase, "string0004", "cursorPos3");
                atn::D2A_Task::Play(mTitleBase, 1.0f, 0);
                atn::D2A_Task::Play(mTitleLogo, 1.0f, 0);
                if (mPrevState == STATE_QUIT) {
                    mCursor = cursor;
                }
            }
            if (mNextCursor >= 0) {
                mCursor = mNextCursor;
                mNextCursor = -1;
            }
            break;
        case STATE_QUIT:
            D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 1, 0);
            D2ACommonDialog::instance_->SetTextLine(Text::instance_->GetText(ID_CHECK_MESSAGE_02), 0);
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->FreezeTask();
            mCursor = cursor;
            break;
        case STATE_SET_MESSAGE:
            D2AMpMenuSetMessage::CreateInstance(this);
            break;
        case STATE_NAME: {
            mCursor = cursor;
            atn::net::UserData* user = gNetManager->GetUserData();
            if (wcslen(user->GetName()) != 0) {
                if (user->GetSetting()->mExp > 0) {
                    mNameState = NAME_STATE_QUESTION;
                    D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 1, 1);
                    D2ACommonDialog::instance_->SetTextLine(GameTextList::instance_->GetText(ID_ONLINE_RENAME), 0);
                    D2ACommonDialog::instance_->ShowLayouts();
                } else {
                    mNameState = NAME_STATE_KEYBOARD;
                    StartKeyboard();
                }
            } else {
                mNameState = NAME_STATE_NOTICE;
                D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 0);
                D2ACommonDialog::instance_->SetTextLine(GameTextList::instance_->GetText(ID_ONLINE_NAMESET), 0);
                D2ACommonDialog::instance_->ShowLayouts();
            }
            break;
        }
        case STATE_FRIEND:
            D2AMpMenuFriend::CreateInstance(this);
            atn::D2A_Task::Play(mInfoBack, 1.0f, 0);
            break;
        case STATE_CONNECT: {
            bool isAllowed = false;
            if (gNetManager != 0 && !SCCheckPCMessageRestriction()) {
                isAllowed = true;
            }
            mCanShow = isAllowed;
            atn::D2A_Task::Play(mConnect, 1.0f, 1);
            mConnect->GetVars().SetVariableString("cmd01", Text::instance_->GetText(ID_CONNECT_MESSAGE_01));
            mConnect->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(ID_CONNECT_MESSAGE_01));
            Manager2::instance_->SetState(STATE_REGISTER);
            break;
        }
        case STATE_DISCONNECT:
            D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 1, 0);
            D2ACommonDialog::instance_->SetTextLine(Text::instance_->GetText(ID_CHECK_MESSAGE_03), 0);
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->FreezeTask();
            mCursor = cursor;
            break;
        case STATE_MATCH:
            mIsFirstRequest = 1;
            MenuCommonTask::instance_->SetTaskPause(0);
            MenuCommonTask::instance_->Show();
            if (mPrevState == STATE_CONNECT) {
                D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 0);
                D2ACommonDialog::instance_->ShowLayouts();
                D2ACommonDialog::instance_->SetTextLine(Text::instance_->GetText(ID_CHECK_MESSAGE_04), 0);
            } else {
                atn::D2A_Task::Play(mMatchBase, 1.0f, 0);
                atn::D2A_Task::Play(mMatchLogo, 1.0f, 0);
                for (unsigned int i = 0; i < FRIEND_ICON_NUM; i++) {
                    atn::D2A_Task::Play(mFriendOn[i], 1.0f, 1);
                }
                atn::D2A_Task::Play(mProfile, 1.0f, 0);
                D2AMpMenuRankMark::instance_->PlayMark(0, 1.0f, 0);
                D2AMpMenuRankMark::instance_->ShowMark(0);
                // The native multiplayer has rooms without friends.
                mHasFriend = tns::dwc::isActive() || gNetManager->GetUserData()->GetFirstFriend(0) != -1;
                if (mHasFriend) {
                    mMatchBase->SetVColorRGB("col0006", 255.0f, 255.0f, 255.0f);
                } else {
                    mMatchBase->SetVColorRGB("col0006", 100.0f, 100.0f, 100.0f);
                }
                if (mPrevState == STATE_DISCONNECT) {
                    if (cursor == 1 && !mHasFriend) {
                        mCursor = 0;
                    } else {
                        mCursor = cursor;
                    }
                }
            }
            ShowProfile();
            D2AMpMenuRankMark::instance_->SetMarkRank(-1, 0);
            if (D2AMpMenuLobby::instance_ != 0) {
                D2AMpMenuLobby::instance_->DeleteTask();
            }
            if (D2AMpMenuMessageList::instance_ != 0) {
                D2AMpMenuMessageList::instance_->DeleteTask();
            }
            break;
        case STATE_GAME:
            FitCursor(mGameBase, "cmd01", "cursorPos1(1)");
            FitCursor(mGameBase, "string0006(1)", "pos0003(1)");
            FitCursor(mGameBase, "string0004", "cursorPos3");
            atn::D2A_Task::Play(mGameBase, 1.0f, 0);
            atn::D2A_Task::Play(mGameLogo, 1.0f, 0);
            for (unsigned int i = 0; i < FRIEND_ICON_NUM; i++) {
                atn::D2A_Task::Play(mFriendOn[i], 1.0f, 1);
            }
            break;
        case STATE_MATCHING:
            atn::D2A_Task::Play(mConnect, 1.0f, 1);
            mConnect->GetVars().SetVariableString("cmd01", Text::instance_->GetText(ID_CONNECT_MESSAGE_02));
            mConnect->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(ID_CONNECT_MESSAGE_02));
            atn::D2A_Task::Play(mInfoCancel, 1.0f, 0);
            SetModeRule(mMode);
            // Left over from a friend room, it would take this console for the host at once.
            gNetManager->SetGameServer(false);
            Manager2::instance_->StartMatching();
            mCancelTime = 0;
            break;
        case STATE_FRIEND_ROOM:
            D2AMpMenuFriendRoom::instance_->SetState(D2AMpMenuFriendRoom::STATE_START);
            Manager2::instance_->SendStatus(FRIEND_STATUS_STANDBY);
            break;
        case STATE_LOBBY:
            if (Manager2::instance_ != 0) {
                D2AMpMenuLobby::CreateInstance(this, mPrevState != STATE_PLAY, Manager2::instance_->mPlayedMode);
            } else {
                D2AMpMenuLobby::CreateInstance(this, mPrevState != STATE_PLAY, 0);
            }
            D2AMpMenuMessageList::CreateInstance(this);
            break;
        case STATE_RANKING_LOAD:
            mCanShow = 0;
            atn::D2A_Task::Play(mLoadRanking, 1.0f, 1);
            atn::D2A_Task::Play(mRankingBase, 1.0f, 0);
            atn::D2A_Task::Play(mRankingLogo, 1.0f, 0);
            atn::D2A_Task::Play(mScrollBar, 1.0f, 0);
            mRankingSelect->SetTimer(0.0f);
            mRankingSelect->GetVars().SetVariableString("conf_before", GetMenuText(0, 9000059));
            SetRankingRows(-1, 0, RANKING_ROW_NUM);
            if (mPrevState != STATE_RANKING) {
                mSideSelect->SetTimer(0.0f);
                atn::D2A_Task::Play(mSideSelect, 1.0f, 0);
            }
            break;
        case STATE_RANKING:
            atn::D2A_Task::Play(mInfoBack, 1.0f, 0);
            for (int i = 0; i < RANKING_ROW_NUM; i++) {
                atn::D2A_Task::Play(mRankingList[i], 1.0f, 0);
            }
            ReadRanking();
            break;
        case STATE_LOAD:
            atn::D2A_Task::Play(mConnect, 1.0f, 1);
            mConnect->GetVars().SetVariableString("cmd01", Text::instance_->GetText(ID_CONNECT_MESSAGE_03));
            mConnect->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(ID_CONNECT_MESSAGE_03));
            break;
        case STATE_PLAY:
        case STATE_21:
            if (D2AMpMenuLobby::instance_ != 0) {
                D2AMpMenuLobby::instance_->DeleteTask();
            }
            mFade.Clear();
            break;
        case STATE_FADE_OUT:
            OnClose();
            mFade.Start(Fade::BLACK_OUT, 14);
            break;
        case STATE_CLOSE:
            if (D2AMpMenuLobby::instance_ != 0) {
                D2AMpMenuLobby::instance_->DeleteTask();
            }
            if (D2AMpMenuMessageList::instance_ != 0) {
                D2AMpMenuMessageList::instance_->DeleteTask();
            }
            ClearCursors();
            mFade.Clear();
            DrawScreen(-10000.0f, 0xFFFFFF);
            break;
        }
    }
}

void D2AMpMenu::OnOpen() {}

void D2AMpMenu::OnClose() {}

// Removed by the linker. Reconstructed from the registers and the strings of SetState, where it is inlined; the name
// and body are not proven.
void D2AMpMenu::ShowProfile() {
    wchar_t text[64] = {0};
    atn::net::UserData* user = gNetManager->GetUserData();
    int exp = user->GetSetting()->mExp;
    mProfile->GetVars().SetVariableString("string0027(2)(1)", user->GetName());
    atn::swprintf(text, L"%d", exp);
    mProfile->GetVars().SetVariableString("string0008(1)(1)", text);
    mProfile->GetVars().SetVariableString("string0007(1)(1)", Manager2::instance_->GetRankName(exp));
}

void D2AMpMenu::EndPrevState() {
    switch (mPrevState) {
    case STATE_QUIT:
    case STATE_DISCONNECT:
        if (Manager2::instance_->mState != STATE_ERROR && Manager2::instance_->mState != -1) {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
        }
        D2AMpMenuRankMark::instance_->HideMark(-1);
        break;
    case STATE_RANKING_LOAD:
        atn::D2A_Task::Stop(mConnect);
        break;
    case STATE_MATCH:
        if (mState != STATE_DISCONNECT) {
            atn::D2A_Task::Stop(mMatchBase);
            atn::D2A_Task::Stop(mMatchLogo);
            for (unsigned int i = 0; i < FRIEND_ICON_NUM; i++) {
                atn::D2A_Task::Stop(mFriendOn[i]);
            }
            D2AMpMenuRankMark::instance_->HideMark(0);
        }
        mTab = 0;
        break;
    case STATE_MATCHING:
        atn::D2A_Task::Play(mConnect, 1.0f, 1);
        atn::D2A_Task::Play(mInfoCancel, -1.0f, 0);
        break;
    case STATE_SET_MESSAGE:
        if (D2AMpMenuSetMessage::instance_ != 0) {
            D2AMpMenuSetMessage::instance_->DeleteTask();
        }
        break;
    case STATE_NAME:
        if (SoftKeyboard::instance_ != 0) {
            if (SoftKeyboard::instance_->mIsDecided != 0) {
                atn::net::UserData* user = gNetManager->GetUserData();
                if (wcsncmp(user->GetName(), SoftKeyboard::instance_->GetText(), 8) != 0) {
                    user->SetName(SoftKeyboard::instance_->GetText(), 0);
                    user->GetSetting()->mExp = 0;
                    user->UpdateCheckSum();
                    SaveUserList(user, atn::net::UserData::SAVE_SIZE);
                }
            }
            SoftKeyboard::instance_->DeleteTask();
        }
        break;
    case STATE_CONNECT:
        mConnect->SetTaskPause(1);
        mCanShow = 1;
        break;
    case STATE_GAME:
        atn::D2A_Task::Stop(mGameBase);
        atn::D2A_Task::Stop(mGameLogo);
        for (unsigned int i = 0; i < FRIEND_ICON_NUM; i++) {
            atn::D2A_Task::Stop(mFriendOn[i]);
        }
        break;
    case STATE_FRIEND:
        D2AMpMenuFriend::instance_->DeleteTask();
        atn::D2A_Task::Stop(mInfoBack);
        break;
    case STATE_RANKING:
        if (mState != STATE_RANKING_LOAD) {
            atn::D2A_Task::Stop(mRankingBase);
            atn::D2A_Task::Stop(mRankingLogo);
            atn::D2A_Task::Stop(mScrollBar);
            atn::D2A_Task::Stop(mRankingSelect);
            atn::D2A_Task::Stop(mInfoBack);
        }
        for (int i = 0; i < RANKING_ROW_NUM; i++) {
            atn::D2A_Task::Stop(mRankingList[i]);
        }
        mCanShow = 0;
        Manager2::instance_->EndRanking();
        break;
    case STATE_PLAY:
        MenuCommonTask::CreateInstance(this);
        MenuCommonTask::instance_->SetTaskPause(0);
        MenuCommonTask::instance_->Show();
        break;
    }
}

void D2AMpMenu::Execute() {
    if (mSkip) {
        mSkip = 0;
        return;
    }
    switch (mState) {
    case STATE_TITLE:
        UpdateTitle();
        break;
    case STATE_QUIT:
        if (!D2ACommonDialog::instance_->IsClosed()) {
            if (D2ACommonDialog::instance_->IsYesAnswered()) {
                SetState(STATE_FADE_OUT);
            } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
                SetState(STATE_TITLE);
            }
        }
        break;
    case STATE_SET_MESSAGE:
        if (D2AMpMenuSetMessage::instance_->GetState() == D2AMpMenuSetMessage::STATE_END) {
            SetState(STATE_TITLE);
        } else if (D2AMpMenuSetMessage::instance_->GetState() == D2AMpMenuSetMessage::STATE_START) {
            atn::D2A_Task::Play(mInfoBack, 1.0f, 0);
        } else if (D2AMpMenuSetMessage::instance_->GetState() == D2AMpMenuSetMessage::STATE_CLOSE) {
            atn::D2A_Task::Play(mInfoBack, -1.0f, 0);
        }
        break;
    case STATE_NAME:
        UpdateName();
        break;
    case STATE_FRIEND:
        if (D2AMpMenuFriend::instance_->GetState() == D2AMpMenuFriend::STATE_END) {
            SetState(mPrevState);
        }
        break;
    case STATE_DISCONNECT:
        if (!D2ACommonDialog::instance_->IsClosed()) {
            if (D2ACommonDialog::instance_->IsYesAnswered()) {
                ClearCursors();
                SetState(STATE_TITLE);
            } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
                SetState(STATE_MATCH);
            }
        }
        break;
    case STATE_MATCH:
        UpdateMatch();
        break;
    case STATE_PLAY:
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_MESSAGE_LIST) &&
            Manager2::instance_->IsPlayState() && D2AMpMenuMessageList::instance_ != 0 &&
            D2AMpMenuMessageList::instance_->IsEnd() &&
            (!Manager2::instance_->IsPlaying() || Manager2::instance_->GetPlayStep() == 0)) {
            PlaySystemSe(10);
            D2AMpMenuMessageList::instance_->SetState(D2AMpMenuMessageList::STATE_START);
        }
        break;
    case STATE_RANKING_LOAD:
        UpdateRankingWait();
        break;
    case STATE_RANKING:
        UpdateRanking();
        break;
    case STATE_GAME:
        UpdateGame();
        break;
    case STATE_FRIEND_ROOM:
        if (D2AMpMenuFriendRoom::instance_->GetState() == D2AMpMenuFriendRoom::STATE_END &&
            D2AMpMenuFriendRoom::instance_->IsCanceled()) {
            D2AMpMenuFriendRoom::instance_->SetState(D2AMpMenuFriendRoom::STATE_WAIT);
            SetState(STATE_GAME);
        }
        break;
    case STATE_LOBBY:
        if (D2AMpMenuLobby::instance_->GetState() == D2AMpMenuLobby::STATE_END &&
            !D2AMpMenuLobby::instance_->IsMapDecided()) {
            if (D2AMpMenuLobby::instance_ != 0) {
                D2AMpMenuLobby::instance_->DeleteTask();
            }
            if (Manager2::instance_->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
                SetState(STATE_FRIEND_ROOM);
            } else {
                SetState(STATE_GAME);
            }
        }
        break;
    case STATE_FADE_OUT:
        if (mFade.IsEnd()) {
            SetState(STATE_END);
        }
        break;
    }
    mFade.Update();
}

// Moves the cursor: 1 for the A button, 2 for B.
int D2AMpMenu::GetInput(int count) {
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

void D2AMpMenu::UpdateTitle() {
    if (mFade.IsActive()) {
        if (mFade.IsEnd()) {
            mFade.Clear();
        }
        return;
    }
    if (!D2ACommonDialog::instance_->IsClosed()) {
        if (D2ACommonDialog::instance_->IsAnswered()) {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
            atn::D2A_Task::Play(mTitleBase, 1.0f, 0);
            atn::D2A_Task::Play(mTitleLogo, 1.0f, 0);
        } else {
            return;
        }
    }
    if (gNetManager->GetNetThread()->GetIdle() == 1) {
        int input = GetInput(5);
        if (input == 1) {
            if (mCursor == 0) {
                SetState(STATE_CONNECT);
            } else if (mCursor == 1) {
                SetState(STATE_SET_MESSAGE);
            } else if (mCursor == 2) {
                SetState(STATE_NAME);
            } else if (mCursor == 3) {
                SetState(STATE_FRIEND);
            } else if (mCursor == 4) {
                SetState(STATE_QUIT);
            }
        } else if (input == 2) {
            SetState(STATE_QUIT);
        }
    }
}

void D2AMpMenu::UpdateMatch() {
    if (!D2ACommonDialog::instance_->IsClosed()) {
        if (D2ACommonDialog::instance_->IsAnswered()) {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
            FitCursor(mMatchBase, "cmd01", "cursorPos1(1)");
            FitCursor(mMatchBase, "string0006(1)", "pos0003(1)");
            FitCursor(mMatchBase, "string0001(1)", "pos0007(1)");
            FitCursor(mMatchBase, "string0010(1)", "pos0008(1)");
            FitCursor(mMatchBase, "string0004", "cursorPos3");
            atn::D2A_Task::Play(mMatchBase, 1.0f, 0);
            atn::D2A_Task::Play(mMatchLogo, 1.0f, 0);
            for (unsigned int i = 0; i < FRIEND_ICON_NUM; i++) {
                atn::D2A_Task::Play(mFriendOn[i], 1.0f, 1);
            }
            atn::d2a::VarString* title = mProfile->GetVariableString("string0001(1)(1)");
            float width =
                atn::Font::instance_->GetFontSizeUnicode(16.0f, title->GetValue(0, 0).c_str(), true, 1, 0.0f);
            atn::d2a::VarPos* pos = mProfile->GetVariablePos("pos0001");
            width += pos->GetValue(0, 0);
            mProfile->GetVars().SetVariablePos("pos0008(2)", width, 0);
            atn::D2A_Task::Play(mProfile, 1.0f, 0);
            D2AMpMenuRankMark::instance_->PlayMark(0, 1.0f, 0);
            D2AMpMenuRankMark::instance_->ShowMark(0);
            // The native multiplayer has rooms without friends.
            mHasFriend = tns::dwc::isActive() || gNetManager->GetUserData()->GetFirstFriend(0) != -1;
            if (mHasFriend) {
                mMatchBase->SetVColorRGB("col0006", 255.0f, 255.0f, 255.0f);
            } else {
                mMatchBase->SetVColorRGB("col0006", 100.0f, 100.0f, 100.0f);
            }
        } else {
            return;
        }
    }
    if (mCursor == 1 && !mHasFriend) {
        mCursor = 0;
    }
    atn::Pad* pad = atn::Pad::GetInstance();
    do {
        MoveListCursor(&mCursor, 5, 5, 1, 3);
    } while (mCursor == 1 && !mHasFriend);
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        PlaySystemSe(1);
        if (mCursor == 0) {
            Manager2::instance_->SetConnectType(atn::net::Manager::CONNECT_TYPE_ANYBODY);
            SetState(STATE_GAME);
        } else if (mCursor == 1) {
            Manager2::instance_->SetConnectType(atn::net::Manager::CONNECT_TYPE_FRIEND);
            SetState(STATE_GAME);
        } else if (mCursor == 2) {
            SetState(STATE_RANKING_LOAD);
        } else if (mCursor == 3) {
            SetState(STATE_FRIEND);
        } else if (mCursor == 4) {
            SetState(STATE_DISCONNECT);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        SetState(STATE_DISCONNECT);
    }
}

void D2AMpMenu::UpdateRankingWait() {
    // The arrows of the ranking flash after they were used.
    for (int i = 0; i < 2; i++) {
        if (mArrowTimes[i] != -1) {
            int level;
            if (mArrowTimes[i] <= 5) {
                level = mArrowTimes[i] * 30;
            } else {
                level = 150 - (mArrowTimes[i] - 5) * 30;
            }
            unsigned int color = 0xFF000000 | (level & 0xFF) << 16 | (level & 0xFF) << 8 | (level & 0xFF);
            if (i == 0) {
                mSideSelect->SetVColor("col0101(1)", color);
            } else if (i == 1) {
                mSideSelect->SetVColor("col0102(1)", color);
            }
            mArrowTimes[i]++;
            if (mArrowTimes[i] > 10) {
                mArrowTimes[i] = -1;
            }
        } else {
            if (i == 0) {
                mSideSelect->SetVColor("col0101(1)", 0xFF000000);
            } else if (i == 1) {
                mSideSelect->SetVColor("col0102(1)", 0xFF000000);
            }
        }
    }
    if (mCanShow == 0) {
        mCanShow = Manager2::instance_->RequestRanking(mTab, mIsFirstRequest != 0);
        mIsFirstRequest = 0;
        if (mCanShow == 0) {
            SetState(STATE_RANKING);
            Manager2::instance_->SetState(STATE_RANK_SHOW);
        }
        atn::D2ARect rect = mRankingBase->GetRect("sb_null_0003(1)");
        rect.mHeight = 1.0f;
        mScrollBar->SetVRect("basePos", rect);
        mScrollBar->GetVars().SetVariableFloat("s_hightMax", 170.0f);
    }
}

void D2AMpMenu::UpdateRanking() {
    char name[64] = {0};
    atn::D2ARect rect;
    atn::Pad* pad = atn::Pad::GetInstance();
    for (int i = 0; i < RANKING_ROW_NUM; i++) {
        sprintf(name, "ranking_list%02d", i + 1);
        rect = mRankingBase->GetRect(name);
        mRankingList[i]->SetVRect("pos0030(1)(1)(1)", rect);
    }
    int input = GetInput(1);
    if (input == 1) {
        SetState(STATE_MATCH);
    } else if (input == 2) {
        SetState(STATE_MATCH);
    }
    // The arrows of the ranking flash after they were used.
    for (int i = 0; i < 2; i++) {
        if (mArrowTimes[i] != -1) {
            int level;
            if (mArrowTimes[i] <= 5) {
                level = mArrowTimes[i] * 30;
            } else {
                level = 150 - (mArrowTimes[i] - 5) * 30;
            }
            unsigned int color = 0xFF000000 | (level & 0xFF) << 16 | (level & 0xFF) << 8 | (level & 0xFF);
            if (i == 0) {
                mSideSelect->SetVColor("col0101(1)", color);
            } else if (i == 1) {
                mSideSelect->SetVColor("col0102(1)", color);
            }
            mArrowTimes[i]++;
            if (mArrowTimes[i] > 10) {
                mArrowTimes[i] = -1;
            }
        } else {
            if (i == 0) {
                mSideSelect->SetVColor("col0101(1)", 0xFF000000);
            } else if (i == 1) {
                mSideSelect->SetVColor("col0102(1)", 0xFF000000);
            }
        }
    }

    int tab = mTab;
    bool changed = false;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) || pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
        mArrowTimes[0] = 0;
        if (--mTab < 0) {
            mTab = RANKING_TAB_NUM - 1;
        }
        changed = true;
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
               pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
        mTab++;
        mArrowTimes[1] = 0;
        if (mTab > RANKING_TAB_NUM - 1) {
            mTab = 0;
        }
        changed = true;
    }
    if (changed) {
        PlaySystemSe(3);
        if (Ranking::instance_->CanRequest(mTab)) {
            SetState(STATE_RANKING_LOAD);
        } else {
            mCanShow = 0;
            SetRankingRows(-1, 0, RANKING_ROW_NUM);
            ReadRanking();
        }
        PlayRankingName(tab, mTab, 1);
    } else {
        int top = mRankings[mTab]->mTop;
        if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
            if (--mRankings[mTab]->mTop < 0) {
                mRankings[mTab]->mTop = 0;
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
            if (mRankings[mTab]->IsValid(mRankings[mTab]->mTop + RANKING_ROW_NUM) == true) {
                mRankings[mTab]->mTop++;
            }
        }
        if (top != mRankings[mTab]->mTop) {
            SetRankingRows(mTab, mRankings[mTab]->mTop, RANKING_ROW_NUM);
            PlaySystemSe(3);
        }
    }

    for (int i = 0; i < RANKING_ROW_NUM; i++) {
        if (i != mOwnRow && mRankingList[i]->GetTimer() >= 11.0f) {
            mRankingList[i]->SetTimerStep(0.0f);
            mRankingList[i]->SetTimer(11.0f);
        }
    }
    rect = mRankingBase->GetRect("sb_null_0003(1)");
    rect.mHeight = 1.0f;
    mScrollBar->SetVRect("basePos", rect);
    mScrollBar->GetVars().SetVariableFloat("s_hightMax", 170.0f);
}

void D2AMpMenu::SetMode(int mode, int gameMode) {
    mMode = mode;
    Manager2::instance_->mGameMode = gameMode;
    if (gNetManager != 0) {
        unsigned char* session = gNetManager->GetSessionMode();
        if (session != 0) {
            session[0] = Manager2::instance_->GetConnectType();
            session[1] = Manager2::instance_->GetMode();
            gNetManager->SetSessionMode(session);
        }
    }
}

void D2AMpMenu::UpdateGame() {
    int input = GetInput(3);
    if (input == 1) {
        int state = STATE_MATCHING;
        if (Manager2::instance_->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
            state = STATE_FRIEND_ROOM;
        }
        if (mCursor == 0) {
            SetMode(3, GAME_MODE_PLAYER);
            SetState(state);
        } else if (mCursor == 1) {
            SetMode(2, GAME_MODE_RAID);
            SetState(state);
        } else if (mCursor == 2) {
            SetState(STATE_MATCH);
        }
    } else if (input == 2) {
        SetState(STATE_MATCH);
    }
}

void D2AMpMenu::UpdateName() {
    switch (mNameState) {
    case NAME_STATE_NOTICE:
        if (!D2ACommonDialog::instance_->IsClosed() && D2ACommonDialog::instance_->IsAnswered()) {
            ClearCursors();
            StartKeyboard();
            mCanShow = 0;
            mNameState = NAME_STATE_KEYBOARD;
        }
        break;
    case NAME_STATE_QUESTION:
        if (!D2ACommonDialog::instance_->IsClosed()) {
            if (D2ACommonDialog::instance_->IsYesAnswered()) {
                D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 1, 0);
                D2ACommonDialog::instance_->SetTextLine(GameTextList::instance_->GetText(ID_ONLINE_RENAME_CHECK), 0);
                D2ACommonDialog::instance_->ShowLayouts();
                mNameState = NAME_STATE_WARNING;
            } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
                SetState(STATE_TITLE);
            }
        }
        break;
    case NAME_STATE_WARNING:
        if (!D2ACommonDialog::instance_->IsClosed()) {
            if (D2ACommonDialog::instance_->IsYesAnswered()) {
                ClearCursors();
                StartKeyboard();
                mCanShow = 0;
                mNameState = NAME_STATE_KEYBOARD;
            } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
                SetState(STATE_TITLE);
            }
        }
        break;
    case NAME_STATE_KEYBOARD:
        if (SoftKeyboard::instance_->mState == MP::SoftKeyboard::STATE_CLOSED) {
            mNameState = NAME_STATE_QUESTION;
            SetState(STATE_TITLE);
        }
        break;
    }
}

// Shows the cursor of the menu and its help text.
void D2AMpMenu::DrawCursor(atn::D2A_Task* task) {
    if (MenuCommonTask::instance_ != 0 && D2ACommonDialog::instance_->IsClosed()) {
        char name[64];
        sprintf(name, "top_cursor%d", mCursor + 1);
        atn::D2ARect rect = task->GetRect(name);
        MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
        const wchar_t* text = GetHelpText(mState, mCursor);
        if (wcscmp(text, L"") != 0) {
            MenuCommonTask::instance_->SetHelp(text, 0);
        }
    }
}

inline void D2AMpMenu::Fade::Draw() {
    if (mType != 0) {
        int alpha = 255;
        if (mLength != 0) {
            alpha = 255 / mLength * mTime;
        }
        bool isFadeIn = mType == BLACK_IN || mType == WHITE_IN;
        if (isFadeIn) {
            alpha = 255 - alpha;
        }
        bool isBlack = mType == BLACK_IN || mType == BLACK_OUT;
        unsigned int color = isBlack ? 0 : 0xFFFFFF;
        DrawScreen(-10000.0f, color + (alpha << 24));
    }
}

void D2AMpMenu::Draw() {
    for (atn::D2A_Task** it = mLayouts.begin(); it != mLayouts.end(); ++it) {
        if (*it != 0) {
            (*it)->Freeze();
        }
    }
    switch (mState) {
    case STATE_TITLE:
        mTitleBase->Melt();
        mTitleLogo->Melt();
        if (D2ACommonDialog::instance_->IsClosed()) {
            DrawCursor(mTitleBase);
        }
        break;
    case STATE_QUIT:
        D2ACommonDialog::instance_->MeltTask();
        mTitleBase->Melt();
        mTitleLogo->Melt();
        if (D2ACommonDialog::instance_->IsClosed()) {
            DrawCursor(mTitleBase);
        }
        break;
    case STATE_SET_MESSAGE:
        if (D2AMpMenuSetMessage::instance_ != 0) {
            mInfoBack->Melt();
            if (D2AMpMenuSetMessage::instance_->GetState() < D2AMpMenuSetMessage::STATE_START ||
                D2AMpMenuSetMessage::instance_->GetState() == D2AMpMenuSetMessage::STATE_END) {
                DrawScreen(100.0f, 0x80000000);
            }
        }
        break;
    case STATE_NAME:
        D2ACommonDialog::instance_->MeltTask();
        if (mNameState == NAME_STATE_KEYBOARD) {
            if (SoftKeyboard::instance_->mState == MP::SoftKeyboard::STATE_OPEN) {
                DrawScreen(100.0f, 0x80000000);
            }
        } else {
            mTitleBase->Melt();
            mTitleLogo->Melt();
            if (D2ACommonDialog::instance_->IsClosed()) {
                DrawCursor(mTitleBase);
            }
        }
        break;
    case STATE_FRIEND:
        if (D2AMpMenuFriend::instance_ != 0 && D2AMpMenuFriend::instance_->GetState() < D2AMpMenuFriend::STATE_START) {
            DrawScreen(100.0f, 0x80000000);
        }
        if (D2ACommonDialog::instance_->IsClosed()) {
            mInfoBack->Melt();
        }
        break;
    case STATE_DISCONNECT:
        D2ACommonDialog::instance_->MeltTask();
        DrawMatch();
        break;
    case STATE_MATCH:
        DrawMatch();
        break;
    case STATE_RANKING:
        DrawRanking();
        break;
    case STATE_RANKING_LOAD:
        mSideSelect->Melt();
        mLoadRanking->Melt();
        mRankingBase->Melt();
        mRankingLogo->Melt();
        mRankingSelect->Melt();
        SetScrollBar(mScrollBar, 0, 0, RANKING_ROW_NUM);
        mRankingBase->GetVars().SetVariableColor("col0005", 125.0f, 0);
        break;
    case STATE_MATCHING:
        mConnect->Melt();
        if (gNetManager->GetNetThread()->GetCommand() == atn::net::SessionThread::COMMAND_PROCESS_MATCH ||
            gNetManager->GetNetThread()->GetIdle() == 1) {
            if (!Manager2::instance_->IsJoinWaiting()) {
                if (gNetManager->GetIsProcessingByte() == 1) {
                    mCancelTime++;
                } else {
                    mCancelTime = 0;
                }
                if (mCancelTime < 30) {
                    mInfoCancel->Melt();
                }
            }
        }
        break;
    case STATE_GAME:
        DrawGame();
        break;
    case STATE_LOBBY:
        if (D2AMpMenuLobby::instance_ != 0 && D2AMpMenuLobby::instance_->GetState() < D2AMpMenuLobby::STATE_OPEN) {
            DrawScreen(100.0f, 0x80000000);
        }
        break;
    case STATE_LOAD:
        mConnect->Melt();
        break;
    case STATE_CONNECT:
        if (mCanShow != 0) {
            mConnect->Melt();
        } else {
            DrawScreen(100.0f, 0x80000000);
        }
        break;
    case STATE_FADE_OUT:
        mTitleBase->Melt();
        mTitleLogo->Melt();
        OnClose();
        break;
    case STATE_END:
        mTitleBase->Melt();
        mTitleLogo->Melt();
        break;
    case STATE_CLOSE:
        DrawScreen(100.0f, 0x80000000);
        break;
    }
    mFade.Draw();
}

void D2AMpMenu::DrawMatch() {
    if (!D2ACommonDialog::instance_->IsClosed() && mState != STATE_DISCONNECT) {
        DrawScreen(100.0f, 0x80000000);
        return;
    }
    atn::net::UserData* user = gNetManager->GetUserData();
    mMatchBase->Melt();
    DrawCursor(mMatchBase);
    mMatchLogo->Melt();
    mProfile->Melt();
    D2AMpMenuRankMark::instance_->ShowMark(0);
    if (gNetManager->IsConnected()) {
        for (int i = gNetManager->GetUserData()->GetFirstFriend(0); i != -1;
             i = gNetManager->GetUserData()->GetNextFriend(0)) {
            if (Manager2::instance_->IsFriendInMode(i, 1) || Manager2::instance_->IsFriendInMode(i, 0) ||
                Manager2::instance_->IsFriendInMode(i, 2)) {
                mFriendOn[0]->Melt();
                atn::D2ARect rect = mMatchBase->GetRect("friend_online");
                mFriendOn[0]->SetVRect("pos0009(1)", rect);
                break;
            }
        }
    }
    atn::D2ARect rect = mProfile->GetRect("rank_null");
    D2AMpMenuRankMark::instance_->SetMarkRect(rect, 0);
    D2AMpMenuRankMark::instance_->SetRankColor(user->GetSetting()->mExp, 0);
    if (!D2ACommonDialog::instance_->IsClosed()) {
        return;
    }
}

void D2AMpMenu::DrawRanking() {
    if (mCanShow != 0) {
        mSideSelect->Melt();
        mRankingBase->Melt();
        mRankingLogo->Melt();
        mRankingSelect->Melt();
        mScrollBar->Melt();
        mInfoBack->Melt();
        mRankingBase->GetVars().SetVariableColor("col0005", 125.0f, 0);
        for (int i = 0; i < RANKING_ROW_NUM; i++) {
            mRankingList[i]->Melt();
        }
        MenuCommonTask::instance_->SetHelp(Text::instance_->GetText(mTab + ID_RANK_INFO_MESSAGE_01), 0);
        SetScrollBar(mScrollBar, mRankings[mTab]->mTop, mRankings[mTab]->mNum, RANKING_ROW_NUM);
    }
}

void D2AMpMenu::DrawGame() {
    mGameBase->Melt();
    mGameLogo->Melt();
    DrawCursor(mGameBase);
    if (Manager2::instance_->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
        if (gNetManager->IsConnected()) {
            for (int i = gNetManager->GetUserData()->GetFirstFriend(0); i != -1;
                 i = gNetManager->GetUserData()->GetNextFriend(0)) {
                // The layout has friend_online1 beside the battle and friend_online2 beside the raid, so 2 and 0 look
                // swapped. Nothing shows it, IsFriendInMode is always 0.
                if (Manager2::instance_->IsFriendInMode(i, 2)) {
                    mFriendOn[0]->Melt();
                    atn::D2ARect rect = mGameBase->GetRect("friend_online1");
                    mFriendOn[0]->SetVRect("pos0009(1)", rect);
                }
                if (Manager2::instance_->IsFriendInMode(i, 0)) {
                    mFriendOn[1]->Melt();
                    atn::D2ARect rect = mGameBase->GetRect("friend_online2");
                    mFriendOn[1]->SetVRect("pos0009(1)", rect);
                }
            }
        }
        mGameLogo->GetVars().SetVariableString("title", GetMenuText(0, 358));
    } else {
        mGameLogo->GetVars().SetVariableString("title", GetMenuText(0, 356));
    }
}

void D2AMpMenu::PlayRankingName(int before, int after, int direction) {
    wchar_t beforeText[256] = {0};
    wchar_t afterText[256] = {0};

    if (before == 0) {
        atn::swprintf(beforeText, GetMenuText(0, 9000059));
    } else if (before == 2) {
        atn::swprintf(beforeText, GetMenuText(0, 9000060));
    } else if (before == 1) {
        atn::swprintf(beforeText, GetMenuText(0, 9000151));
    }
    if (after == 0) {
        atn::swprintf(afterText, GetMenuText(0, 9000059));
    } else if (after == 2) {
        atn::swprintf(afterText, GetMenuText(0, 9000060));
    } else if (after == 1) {
        atn::swprintf(afterText, GetMenuText(0, 9000151));
    }
    if (direction == 0) {
        mRankingSelect->GetVars().SetVariableString("conf_before", beforeText);
        mRankingSelect->GetVars().SetVariableString("conf_after(1)", afterText);
        mRankingSelect->SetTimer(0.0f);
        atn::D2A_Task::Play(mRankingSelect, 1.0f, 0);
    } else {
        mRankingSelect->GetVars().SetVariableString("conf_before", afterText);
        mRankingSelect->GetVars().SetVariableString("conf_after(1)", beforeText);
        mRankingSelect->SetTimer(10.0f);
        atn::D2A_Task::Play(mRankingSelect, -1.0f, 0);
    }
}

void D2AMpMenu::SetRankingRows(int tab, int top, int num) {
    mOwnRow = -1;
    int row = 0;
    for (int i = top; i < top + num; i++, row++) {
        if (tab >= 0 && mRankings[tab]->getEntry(i)->mValid) {
            RANKING_ENTRY* entry = mRankings[tab]->getEntry(i);
            mRankingList[row]->SetVInt("string0006(1)", entry->mPlace, 0);
            mRankingList[row]->GetVars().SetVariableString("string0028(1)", entry->mName);
            mRankingList[row]->GetVars().SetVariableString("string0029(1)",
                                                           Manager2::instance_->GetRankNameByPoint(entry->mScore));
            mRankingList[row]->SetVInt("string0027(1)", entry->mScore, 0);
            atn::D2A_Task::Play(mRankingList[row], 1.0f, 0);
            if (entry->mPlayer == gNetManager->GetProfile()) {
                mOwnRow = row;
            }
        } else {
            mRankingList[row]->SetVInt("string0006(1)", i + 1, 0);
            mRankingList[row]->GetVars().SetVariableString("string0028(1)", L"");
            mRankingList[row]->GetVars().SetVariableString("string0029(1)", L"");
            mRankingList[row]->GetVars().SetVariableString("string0027(1)", L"");
            atn::D2A_Task::Stop(mRankingList[row]);
        }
    }
}

void D2AMpMenu::SetModeRule(int mode) {
    Manager2::instance_->SetScoreLimit(-1, 1);
    if (mode == 3) {
        Manager2::instance_->mGameMode = GAME_MODE_PLAYER;
        Manager2::instance_->SetStage(9, 1);
        Manager2::instance_->SetPlayerMax(8);
        Manager2::instance_->SetPlayerNumber(8, 1);
        Manager2::instance_->SetLifeRule(0, 1);
        Manager2::instance_->SetTimeLimit(300, 1);
    } else if (mode == 2) {
        Manager2::instance_->mGameMode = GAME_MODE_RAID;
        Manager2::instance_->SetStage(5, 1);
        Manager2::instance_->SetPlayerMax(8);
        Manager2::instance_->SetPlayerNumber(8, 1);
        Manager2::instance_->SetLifeRule(1, 1);
        Manager2::instance_->SetTimeLimit(-1, 1);
    }
}

const wchar_t* D2AMpMenu::GetHelpText(int state, int cursor) {
    int first = 0;
    if (state == STATE_TITLE && cursor == 4) {
        return L"";
    }
    if (state == STATE_MATCH && cursor == 4) {
        return L"";
    }
    if (state == STATE_GAME && cursor == 2) {
        return L"";
    }
    if (state == STATE_TITLE) {
        first = 0;
    } else if (state == STATE_MATCH) {
        first = 4;
    } else if (state == STATE_GAME) {
        first = 8;
    }
    return Text::instance_->GetText(first + cursor + ID_MENU_INFO_MESSAGE_01);
}

D2AMpMenuRankMark* D2AMpMenuRankMark::Create(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenuRankMark(parent);
    }
    return instance_;
}

D2AMpMenuRankMark::D2AMpMenuRankMark(atn::Task* parent) : atn::Task(parent) {
    for (int i = 0; i < MARK_NUM; i++) {
        mMarks[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_rank_mark.d2a", 0);
        mMarks[i]->SetTaskPause(1);
    }
    mTable.LoadRequest(sRankMarkTable);
}

D2AMpMenuRankMark::~D2AMpMenuRankMark() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool D2AMpMenuRankMark::Query() {
    if (IsChildTaskAllQueried() && !mTable.IsLoading()) {
        ReadRankMarkTable();
        return true;
    }
    return false;
}

void D2AMpMenuRankMark::ReadRankMarkTable() {
    int i;
    int num = 0;
    atn::Csv csv(mTable.GetBuffer(), mTable.GetSize());
    const char* cell = csv.GetNextCell();
    do {
        int red = atoi(cell);
        int green = atoi(csv.GetNextCell());
        int blue = atoi(csv.GetNextCell());
        const char* part = csv.GetNextCell();
        if (strcmp(part, "base") == 0) {
            mColors[num].mBase = (red & 0xFF) << 16 | (green & 0xFF) << 8 | (blue & 0xFF);
        } else if (strcmp(part, "pattern") == 0) {
            mColors[num].mPattern = (red & 0xFF) << 16 | (green & 0xFF) << 8 | (blue & 0xFF);
        } else if (strcmp(part, "sword") == 0) {
            mColors[num].mSword = (red & 0xFF) << 16 | (green & 0xFF) << 8 | (blue & 0xFF);
            num++;
        }
        csv.NextLine();
    } while (num < COLOR_NUM && strcmp(cell = csv.GetNextCell(), "rank_num") != 0);

    i = 0;
    int count = atoi(csv.GetNextCell());
    mRanks.Create(count, MEMORY_TAG_0);
    while (csv.NextLine()) {
        Rank& rank = mRanks[i];
        rank.mColor = atoi(csv.GetNextCell());
        rank.mPattern = atoi(csv.GetNextCell());
        rank.mSword = atoi(csv.GetNextCell());
        rank.mDrawNum = atoi(csv.GetNextCell());
        i++;
        if (i >= count) {
            break;
        }
    }
}

void D2AMpMenuRankMark::PlayMark(int index, float step, int loop) {
    for (int i = 0; i < MARK_NUM; i++) {
        if (index == -1 || i == index) {
            atn::D2A_Task::Play(mMarks[i], step, loop);
        }
    }
}

void D2AMpMenuRankMark::ShowMark(int index) {
    for (int i = 0; i < MARK_NUM; i++) {
        if (index == -1 || i == index) {
            mMarks[i]->Melt();
        }
    }
}

void D2AMpMenuRankMark::HideMark(int index) {
    for (int i = 0; i < MARK_NUM; i++) {
        if (index == -1 || i == index) {
            mMarks[i]->Freeze();
        }
    }
}

void D2AMpMenuRankMark::SetMarkRank(int exp, int index) {
    if (exp < 0) {
        exp = gNetManager->GetUserData()->GetSetting()->mExp;
    }
    unsigned int rank = Manager2::instance_->mSettingTable.FindRankByPoint(exp)->mNo;
    char name[64] = {0};
    // BUG: the last mark is MARK_NUM - 1.
    if (index > MARK_NUM) {
        index = MARK_NUM;
    }
    if (rank >= mRanks.size()) {
        rank = mRanks.size() - 1;
    }
    mMarks[index]->GetVars().SetVariableFloat("patternIndex", mRanks[rank].mPattern);
    mMarks[index]->GetVars().SetVariableFloat("swordIndex", mRanks[rank].mSword + 3);
    for (int i = 0; i < 4; i++) {
        sprintf(name, "drawFlg%d", i + 1);
        if (i < mRanks[rank].mDrawNum) {
            mMarks[index]->GetVars().SetVariableFloat(name, 1.0f);
        } else {
            mMarks[index]->GetVars().SetVariableFloat(name, 0.0f);
        }
    }
}

void D2AMpMenuRankMark::SetMarkRect(atn::D2ARect rect, int index) {
    mMarks[index]->SetVRect("pos0026(1)", rect);
}

void D2AMpMenuRankMark::SetRankColor(int exp, int index) {
    unsigned int rank = Manager2::instance_->mSettingTable.FindRankByPoint(exp)->mNo;
    if (rank >= mRanks.size()) {
        rank = mRanks.size() - 1;
    }
    int color = mRanks[rank].mColor;
    mMarks[index]->SetVColor("col0009(1)(1)", mColors[color].mBase);
    mMarks[index]->SetVColor("col0021(1)(1)", mColors[color].mPattern);
    mMarks[index]->SetVColor("col1", mColors[color].mSword);
    mMarks[index]->SetVColor("col2", mColors[color].mSword);
    mMarks[index]->SetVColor("col3", mColors[color].mSword);
    mMarks[index]->SetVColor("col4", mColors[color].mSword);
}

}  // namespace MP

MP::D2AMpMenu* MP::D2AMpMenu::instance_;
MP::D2AMpMenuRankMark* MP::D2AMpMenuRankMark::instance_;
atn::net::Ranking* atn::net::Ranking::instance_;
