#include "MP/D2AMpMenuLobby.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "CampCommon.h"
#include "Config.h"
#include "MP/D2ACommonDialog.h"
#include "MP/D2AMpMenu.h"
#include "MP/D2AMpMenuMessageList.h"
#include "MP/D2AMpMenuSetRule.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MP/ProfileData.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/Color.h"
#include "atn/D2ARect.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"

MP::D2AMpMenuLobby* MP::D2AMpMenuLobby::instance_;

namespace MP {

// Whether there is a player for every connected console.
static inline bool AreAllPlayersKnown() {
    for (int i = 0; i < gNetManager->GetMemberNum(); i++) {
        PlayerInfo* player = Manager2::instance_->FindPlayer(gNetManager->GetMemberId(i));
        if (player == 0) {
            return false;
        }
        if (player->mValid != 1) {
            return false;
        }
    }
    return true;
}

D2AMpMenuLobby* D2AMpMenuLobby::CreateInstance(atn::Task* parent, int clearChara, int mode) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenuLobby(parent, clearChara, mode);
    }
    return instance_;
}

D2AMpMenuLobby::D2AMpMenuLobby(atn::Task* parent, int clearChara, int mode)
    : atn::Task(parent),
      mState(STATE_NONE),
      mPrevState(STATE_NONE),
      mNextState(STATE_NONE),
      mSkipExecute(0),
      mUnkD9C(0),
      mQueryDone(0),
      mMapDecided(0),
      mNoVotes(0),
      mNoticeShown(0),
      mWaitTime(0),
      mMapCursor(0),
      mMapTime(0),
      mHelpTime(0),
      mMapPicture(-1),
      mMapVote(0),
      mMySlot(0),
      mTeamRequest(-1),
      mCharaRequest(-1),
      mLastTime(0x7FFFFFFF),
      mTimer(0),
      mRuleState(0) {
    mMode = mode;
    mRaidBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_raid_base.d2a", 0);
    mLayouts.push_back(mRaidBase);
    mRaidTime = atn::D2A_Task::SetTask(this, "/data/d2anime/online_raid_time.d2a", 0);
    mLayouts.push_back(mRaidTime);
    mRaidLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_raid_logo.d2a", 0);
    mLayouts.push_back(mRaidLogo);
    mVersusLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_versus_logo.d2a", 0);
    mLayouts.push_back(mVersusLogo);
    mInfoStart = atn::D2A_Task::SetTask(this, "/data/d2anime/online_info_start.d2a", 0);
    mLayouts.push_back(mInfoStart);
    mMapLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/online_map_logo.d2a", 0);
    mLayouts.push_back(mMapLogo);
    mMapBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_map_base.d2a", 0);
    mLayouts.push_back(mMapBase);
    mMapList9 = atn::D2A_Task::SetTask(this, "/data/d2anime/online_map_list9_base.d2a", 0);
    mLayouts.push_back(mMapList9);
    mMapList5 = atn::D2A_Task::SetTask(this, "/data/d2anime/online_map_list5_base.d2a", 0);
    mLayouts.push_back(mMapList5);
    mConnect = atn::D2A_Task::SetTask(this, "/data/d2anime/online_connect_base.d2a", 0);
    mLayouts.push_back(mConnect);
    for (int i = 0; i < SLOT_COUNT; i++) {
        mSlots[i].mProfile = atn::D2A_Task::SetTask(this, "/data/d2anime/online_match_profile.d2a", 0);
        mLayouts.push_back(mSlots[i].mProfile);
        mSlots[i].mFace = atn::D2A_Task::SetTask(this, "/data/d2anime/online_face_mark.d2a", 0);
        mLayouts.push_back(mSlots[i].mFace);
        mSlots[i].mWait = atn::D2A_Task::SetTask(this, "/data/d2anime/online_match_wait.d2a", 0);
        mLayouts.push_back(mSlots[i].mWait);
        mSlots[i].mBalloon = atn::D2A_Task::SetTask(this, "/data/d2anime/online_fukidasi.d2a", 0);
        mLayouts.push_back(mSlots[i].mBalloon);
        mSlots[i].mBalloon2 = atn::D2A_Task::SetTask(this, "/data/d2anime/online_fukidasi2.d2a", 0);
        mLayouts.push_back(mSlots[i].mBalloon2);
        mSlots[i].mReady = atn::D2A_Task::SetTask(this, "/data/d2anime/online_player_ok.d2a", 0);
        mLayouts.push_back(mSlots[i].mReady);
    }
    mFaceSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/online_face_select.d2a", 0);
    mLayouts.push_back(mFaceSelect);
    mLayouts.SetTaskPause(1);
    mLayouts.SetTimerStep(0.0f);

    if (clearChara != 0) {
        mChara = 0;
        mFirstChara = 0;
    } else {
        PlayerInfo* player = Manager2::instance_->GetMyPlayerInfo();
        if (player != 0) {
            mChara = player->mSetting.mChara;
            mFirstChara = player->mSetting.mChara;
        } else {
            mChara = 0;
            mFirstChara = 0;
        }
    }
    for (int i = 0; i < ARROW_COUNT; i++) {
        mArrowTimes[i] = -1;
    }
    D2AMpMenuSetRule::CreateInstance(this);
    mFade = atn::FadeColor::SetTask(Manager2::instance_, 15, 0, 0xFF000000);
    mFade->mDepth = -100.0f;
}

D2AMpMenuLobby::~D2AMpMenuLobby() {
    mLayouts.clear();
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool D2AMpMenuLobby::Query() {
    if (IsChildTaskAllQueried() && AreAllPlayersKnown()) {
        mLayouts.SetTaskPause(0);
        mQueryDone = 1;
        mMapBase->GetVars().SetVariableFloat("zoomFrame", 0.0f);
        SetState(STATE_OPEN);
        return true;
    }
    return false;
}

// The rules shown at the top of the lobby.
void D2AMpMenuLobby::ShowRule() {
    wchar_t text[32] = {0};
    int mode = D2AMpMenu::instance_->GetMode();
    int timeColor = Manager2::instance_->mRule.mTimeLimit != -1 ? 255 : 0;

    mRaidBase->GetVars().SetVariableColor("time_color", timeColor, 0);
    mRaidBase->GetVars().SetVariableColor("healer_color", mode == D2AMpMenu::MODE_RAID ? 255 : 0, 0);
    mRaidBase->SetVInt("string0007(1)", Manager2::instance_->mRule.mComPlayerMax, 0);
    mRaidBase->GetVars().SetVariableString("string0011(1)",
                                           Manager2::instance_->mRule.mUseHealer != 0 ? L"ON" : L"OFF");
    if (Manager2::instance_->mRule.mTimeLimit != -1) {
        atn::swprintf(text, L"%02d", Manager2::instance_->mRule.mTimeLimit / 60);
        mRaidBase->GetVars().SetVariableString("string0014(1)", text);
    }
}

// The button that changes the mode, with the name of the other mode.
void D2AMpMenuLobby::ShowModeButton(int mode) {
    if (mode == D2AMpMenu::MODE_RAID) {
        mInfoStart->GetVars().SetVariableString("string0002(1)", L"");
        mInfoStart->GetVars().SetVariableString("string0001(1)", L"");
    } else {
        mInfoStart->GetVars().SetVariableString("string0002(1)", L"$B+");
        mInfoStart->GetVars().SetVariableString("string0001(1)",
                                                Text::instance_->GetText(mode == D2AMpMenu::MODE_TEAM
                                                                         ? ID_LOBBY_INFO_MESSAGE_07
                                                                         : ID_LOBBY_INFO_MESSAGE_08));
    }
}

// Whether no player wants a map. Name descriptive.
static inline int HasNoVotes() {
    int noVotes = 1;
    for (int i = 0; i < gNetManager->GetMemberNum(); i++) {
        PlayerInfo* member = Manager2::instance_->FindPlayer(gNetManager->GetMemberId(i));
        if (member != 0 && member->mValid == 1) {
            if (member->mMapVote != Manager2::instance_->GetStageNum(Manager2::instance_->GetMode())) {
                noVotes = 0;
                break;
            }
        }
    }
    return noVotes;
}

void D2AMpMenuLobby::SetState(int state) {
    if (mState != state && state >= 0) {
        PlayerInfo* player = Manager2::instance_->GetMyPlayerInfo();
        int cursor = mMapCursor;
        int mode = D2AMpMenu::instance_->GetMode();
        mMapCursor = 0;
        mPrevState = mState;
        mState = state;
        EndPrevState();
        switch (mState) {
        case STATE_OPEN:
            OnOpen();
            UpdateButtonColors();
            ShowRule();
            MenuCommonTask::instance_->SetHelpDepth(-100.0f);
            if (mode == D2AMpMenu::MODE_RAID) {
                atn::D2A_Task::Play(mRaidLogo, 1.0f, 0);
            } else {
                atn::D2A_Task::Play(mVersusLogo, 1.0f, 0);
            }
            atn::D2A_Task::Play(mRaidBase, 1.0f, 0);
            atn::D2A_Task::Play(mRaidTime, 1.0f, 0);
            atn::D2A_Task::Play(mInfoStart, 1.0f, 0);
            ShowModeButton(mode);
            for (int i = 0; i < SLOT_COUNT; i++) {
                if (mSlots[i].mEmpty) {
                    atn::D2A_Task::Play(mSlots[i].mWait, 1.0f, 0);
                    atn::D2A_Task::Stop(mSlots[i].mBalloon);
                    atn::D2A_Task::Stop(mSlots[i].mBalloon2);
                }
            }
            if (player != 0) {
                mMapVote = Manager2::instance_->GetStageNum(Manager2::instance_->GetMode());
                if (player->mMapVote > mMapVote) {
                    player->mMapVote = mMapVote;
                } else {
                    mMapVote = player->mMapVote;
                }
            }
            mTimer = 0;
            break;
        case STATE_QUIT:
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
            D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 1, 0);
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->SetTextLine(Text::instance_->GetText(ID_CHECK_MESSAGE_12), 0);
            break;
        case STATE_CHANGE_MODE: {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
            D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 0, 0);
            D2ACommonDialog::instance_->ShowLayouts();
            wchar_t text[256];
            memset(text, 0, sizeof(text));
            const wchar_t* modeName =
                Text::instance_->GetText(mode == D2AMpMenu::MODE_TEAM ? ID_LOBBY_INFO_MESSAGE_07
                                         : ID_LOBBY_INFO_MESSAGE_08);
            atn::swprintf(text, Text::instance_->GetText(ID_LOBBY_INFO_MESSAGE_06), modeName);
            D2ACommonDialog::instance_->SetTextLine(text, 0);
            break;
        }
        case STATE_SELECT:
            atn::D2A_Task::Play(mFaceSelect, 1.0f, 0);
            atn::D2A_Task::Play(mInfoStart, 1.0f, 0);
            ShowModeButton(mode);
            mCharaRequest = -1;
            UpdateSlots();
            PlaceSlots();
            mSlots[mMySlot].mProfile->GetVars().SetVariableColor("col0003(1)", 0.0f, 0);
            mSlots[mMySlot].mProfile->GetVars().SetVariableColor("col0004(1)", 0.0f, 0);
            mFaceSelect->GetVars().SetVariableColor("col0001(1)", 0.0f, 0);
            mFaceSelect->GetVars().SetVariableColor("col0004(1)", 0.0f, 0);
            mSlots[mMySlot].mProfile->GetVars().SetVariablePos("pos0010_01(1)(1)", -120.0f, 4);
            mSlots[mMySlot].mProfile->GetVars().SetVariablePos("pos0011_01(1)", -120.0f, 4);
            if (player != 0) {
                player->mLobbyState = PlayerInfo::LOBBY_CHOOSES;
                player->mReady = 0;
            }
            mLastTime = 0x7FFFFFFF;
            break;
        case STATE_SET_RULE:
            D2AMpMenuSetRule::instance_->SetState(D2AMpMenuSetRule::STATE_START);
            if (gNetManager->IsHost(gNetManager->GetMyId()) == 1) {
                Manager2::instance_->SendEnterSetting();
            }
            break;
        case STATE_READY:
            mHelpTime = 0;
            mSlots[mMySlot].mProfile->GetVars().SetVariablePos("pos0010_01(1)(1)", 200.0f, 4);
            mSlots[mMySlot].mProfile->GetVars().SetVariablePos("pos0011_01(1)", 200.0f, 4);
            mInfoStart->GetVars().SetVariableString("string0002(1)", L"$Ba");
            mInfoStart->GetVars().SetVariableString("string0001(1)",
                                                    Text::instance_->GetText(ID_LOBBY_INFO_MESSAGE_05));
            UpdateButtonColors();
            if (player != 0) {
                player->mReady = 1;
            }
            mLastTime = 0x7FFFFFFF;
            break;
        case STATE_START_GAME:
            Manager2::instance_->mLobbyLocked = 1;
            gNetManager->RequestSuspendMatch(1);
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
            atn::D2A_Task::Play(mConnect, 1.0f, 1);
            mConnect->GetVars().SetVariableString("cmd01", Text::instance_->GetText(ID_CONNECT_MESSAGE_09));
            mConnect->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(ID_CONNECT_MESSAGE_09));
            mConnectTime = 30;
            break;
        case STATE_CHOOSE_MAP: {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
            mNoVotes = HasNoVotes();
            mMapDecided = 0;
            ChooseVotedMap();
            atn::D2A_Task::Play(mMapLogo, 1.0f, 0);
            if (Manager2::instance_->GetMode() != GAME_MODE_RAID) {
                atn::D2A_Task::Play(mMapList9, 1.0f, 0);
                atn::D2A_Task::Stop(mMapList5);
            } else {
                atn::D2A_Task::Stop(mMapList9);
                atn::D2A_Task::Play(mMapList5, 1.0f, 0);
            }
            atn::D2A_Task::Play(mMapBase, 0.0f, 0);
            atn::D2A_Task::Stop(mInfoStart);
            atn::D2A_Task::Stop(mRaidBase);
            atn::D2A_Task::Stop(mRaidTime);
            if (mode == D2AMpMenu::MODE_RAID) {
                atn::D2A_Task::Stop(mRaidLogo);
            } else {
                atn::D2A_Task::Stop(mVersusLogo);
            }
            for (int i = 0; i < SLOT_COUNT; i++) {
                atn::D2A_Task::Stop(mSlots[i].mProfile);
                atn::D2A_Task::Stop(mSlots[i].mWait);
                atn::D2A_Task::Stop(mSlots[i].mFace);
                atn::D2A_Task::Stop(mSlots[i].mBalloon);
                atn::D2A_Task::Stop(mSlots[i].mBalloon2);
                atn::D2A_Task::Stop(mSlots[i].mReady);
                mSlots[i].mEmpty = 1;
            }
            break;
        }
        case STATE_CLOSE:
            mMapCursor = cursor;
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
            OnClose();
            atn::D2A_Task::Play(mMapBase, 1.0f, 0);
            atn::D2A_Task::Play(mRaidBase, -1.0f, 0);
            if (mNextState != STATE_SET_RULE) {
                if (mode == D2AMpMenu::MODE_RAID) {
                    atn::D2A_Task::Play(mRaidLogo, -1.0f, 0);
                } else {
                    atn::D2A_Task::Play(mVersusLogo, -1.0f, 0);
                }
                atn::D2A_Task::Play(mRaidTime, -1.0f, 0);
            }
            for (int i = 0; i < SLOT_COUNT; i++) {
                atn::D2A_Task::Play(mSlots[i].mProfile, -1.0f, 0);
                atn::D2A_Task::Play(mSlots[i].mWait, -1.0f, 0);
                atn::D2A_Task::Play(mSlots[i].mFace, -1.0f, 0);
                atn::D2A_Task::Play(mSlots[i].mBalloon, -1.0f, 0);
                atn::D2A_Task::Play(mSlots[i].mBalloon2, -1.0f, 0);
                atn::D2A_Task::Play(mSlots[i].mReady, -1.0f, 0);
            }
            if (mMapDecided) {
                Manager2::instance_->StartGame(D2AMpMenu::instance_->GetMode());
                mMapCursor = Manager2::instance_->FindPlayer(gNetManager->GetHostId())->mMapNumber;
            }
            break;
        case STATE_END:
            if (!mMapDecided) {
                Manager2::instance_->LeaveSession(0);
            } else {
                mMapCursor = Manager2::instance_->FindPlayer(gNetManager->GetHostId())->mMapNumber;
            }
            break;
        }
    }
}

void D2AMpMenuLobby::OnOpen() {}

void D2AMpMenuLobby::OnClose() {}

// Leaves the previous state.
void D2AMpMenuLobby::EndPrevState() {
    int mode = D2AMpMenu::instance_->GetMode();
    switch (mPrevState) {
    case STATE_QUIT:
        D2ACommonDialog::instance_->Close();
        D2ACommonDialog::instance_->HideLayouts();
        break;
    case STATE_CHANGE_MODE:
        D2ACommonDialog::instance_->Close();
        D2ACommonDialog::instance_->HideLayouts();
        break;
    case STATE_SELECT:
        atn::D2A_Task::Stop(mFaceSelect);
        break;
    case STATE_SET_RULE:
        OnOpen();
        UpdateButtonColors();
        atn::D2A_Task::Play(mRaidBase, 1.0f, 0);
        atn::D2A_Task::Play(mRaidTime, 1.0f, 0);
        if (mode == D2AMpMenu::MODE_RAID) {
            atn::D2A_Task::Play(mRaidLogo, 1.0f, 0);
        } else {
            atn::D2A_Task::Play(mVersusLogo, 1.0f, 0);
        }
        atn::D2A_Task::Play(mInfoStart, 1.0f, 0);
        for (int i = 0; i < SLOT_COUNT; i++) {
            if (mSlots[i].mEmpty) {
                atn::D2A_Task::Play(mSlots[i].mWait, 1.0f, 0);
                atn::D2A_Task::Stop(mSlots[i].mBalloon);
                atn::D2A_Task::Stop(mSlots[i].mBalloon2);
            }
        }
        for (int i = 0; i < SLOT_COUNT; i++) {
            if (mSlots[i].mTextTime > 0) {
                if (mSlots[i].mTextType == 0) {
                    atn::D2A_Task::Play(mSlots[i].mBalloon, 1.0f, 0);
                } else {
                    atn::D2A_Task::Play(mSlots[i].mBalloon2, 1.0f, 0);
                }
            }
        }
        break;
    case STATE_START_GAME:
        mConnect->Freeze();
        atn::D2A_Task::Stop(mConnect);
        atn::D2A_Task::Stop(mFaceSelect);
        break;
    case STATE_CHOOSE_MAP:
        if (D2AMpMenuMessageList::instance_ != 0 &&
            D2AMpMenuMessageList::instance_->GetState() >= D2AMpMenuMessageList::STATE_NONE &&
            D2AMpMenuMessageList::instance_->GetState() <= D2AMpMenuMessageList::STATE_SELECT) {
            D2AMpMenuMessageList::instance_->SetState(D2AMpMenuMessageList::STATE_CLOSE);
        }
        mMapTime = 30;
        break;
    }
}

void D2AMpMenuLobby::Execute() {
    mTimer++;
    if (mSkipExecute != 0) {
        UpdateSlots();
        PlaceSlots();
        UpdateArrows();
        mSkipExecute = 0;
        return;
    }
    switch (mState) {
    case STATE_OPEN:
        UpdateSlots();
        PlaceSlots();
        if (mRaidBase->GetTimer() >= 10.0f) {
            SetState(STATE_SELECT);
        }
        break;
    case STATE_QUIT:
        if (!D2ACommonDialog::instance_->IsClosed()) {
            if (D2ACommonDialog::instance_->IsYesAnswered()) {
                // Twice in the original.
                mNextState = STATE_END;
                SetState(STATE_CLOSE);
                mNextState = STATE_END;
                SetState(STATE_CLOSE);
                Manager2::instance_->SendStatus(FRIEND_STATUS_NONE);
            } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
                SetState(mPrevState);
            } else if (Manager2::instance_->GetLobbyTimer() < 90 && gNetManager->GetMemberNum() != 1) {
                D2ACommonDialog::instance_->Cancel();
            }
        }
        UpdateSlots();
        PlaceSlots();
        UpdateArrows();
        break;
    case STATE_CHANGE_MODE:
        UpdateModeQuestion();
        UpdateSlots();
        PlaceSlots();
        UpdateArrows();
        break;
    case STATE_SELECT:
        UpdateSelect();
        break;
    case STATE_SET_RULE:
        if (Manager2::instance_->IsHost() && D2AMpMenuSetRule::instance_ != 0 &&
            D2AMpMenuSetRule::instance_->GetState() == D2AMpMenuSetRule::STATE_END) {
            mRuleState = 0;
            ShowRule();
            SetState(mNextState);
        }
        break;
    case STATE_READY:
        UpdateReady();
        break;
    case STATE_START_GAME: {
        int isSuspended = tns::dwc::GetSuspendMatch();
        if (--mConnectTime < 0 && (isSuspended == 1 || gNetManager->IsOffline())) {
            Manager2::instance_->PrepareTeams();
            SetState(STATE_CHOOSE_MAP);
        }
        break;
    }
    case STATE_CHOOSE_MAP:
        static unsigned int sFrame;  // 0x8087F5C8, inferred: only this function uses it
        sFrame++;
        if (sFrame % 5 == 0 && D2AMpMenuMessageList::instance_ != 0 &&
            D2AMpMenuMessageList::instance_->GetState() != D2AMpMenuMessageList::STATE_END) {
            // BUG: 8 is STATE_END of D2AMpMenuSetMessage; that of this list is 4.
            D2AMpMenuMessageList::instance_->SetState(8);
        }
        break;
    case STATE_CLOSE:
        UpdateClose();
        if (mMapDecided) {
            const PlayerInfo* host = Manager2::instance_->FindMember(gNetManager->GetHostId());
            if (host != 0) {
                mMapCursor = host->mMapNumber;
            }
        }
        break;
    case STATE_END:
        if (mMapDecided) {
            const PlayerInfo* host = Manager2::instance_->FindMember(gNetManager->GetHostId());
            if (host != 0) {
                mMapCursor = host->mMapNumber;
            }
        }
        break;
    }
}

// Common input: 1 to decide, 2 to go back, 0 for neither.
int D2AMpMenuLobby::GetInput(int count) {
    atn::Pad* pad = atn::Pad::instance_;
    int result = 0;
    if (mState == STATE_CHOOSE_MAP) {
        MoveListCursor(&mMapCursor, count, count, 1, 3);
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        PlaySystemSe(1);
        result = 1;
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        result = 2;
    }
    if (result == 0 && D2AMpMenuMessageList::instance_ != 0 &&
        (Manager2::instance_->GetLobbyTimer() == -1 || Manager2::instance_->GetLobbyTimer() > 90) &&
        (D2ACommonDialog::instance_->IsClosed() || D2ACommonDialog::instance_->IsAnswered()) &&
        Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_MESSAGE_LIST) &&
        (mState == STATE_SELECT || mState == STATE_READY)) {
        PlaySystemSe(10);
        D2AMpMenuMessageList::instance_->SetState(D2AMpMenuMessageList::STATE_START);
        D2AMpMenuMessageList::instance_->ShowButtonHelp(0);
    }
    return result;
}

// The question whether to change the mode.
void D2AMpMenuLobby::UpdateModeQuestion() {
    if (!D2ACommonDialog::instance_->IsClosed()) {
        if (D2ACommonDialog::instance_->IsYesAnswered()) {
            if (Manager2::instance_->GetMode() == GAME_MODE_PLAYER) {
                Manager2::instance_->mGameMode = GAME_MODE_TEAM;
                D2AMpMenu::instance_->mMode = D2AMpMenu::MODE_TEAM;
                if (gNetManager->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
                    Manager2::instance_->ShuffleTeams();
                }
            } else if (Manager2::instance_->GetMode() == GAME_MODE_TEAM) {
                Manager2::instance_->mGameMode = GAME_MODE_PLAYER;
                D2AMpMenu::instance_->mMode = D2AMpMenu::MODE_PLAYER;
                mInfoStart->GetVars().SetVariableColor("col0005", 0.0f, 0);
            }
            SetState(mPrevState);
        } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
            SetState(mPrevState);
        } else if (Manager2::instance_->GetLobbyTimer() < 90 && gNetManager->GetMemberNum() != 1) {
            D2ACommonDialog::instance_->Cancel();
        }
    }
}

// Tells the player that all are in the same team, so the match cannot start.
inline void D2AMpMenuLobby::ShowTeamNotice() {
    if (D2ACommonDialog::instance_->IsClosed() || D2ACommonDialog::instance_->IsAnswered()) {
        D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
        D2ACommonDialog::instance_->ShowLayouts();
        D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_13));
        atn::D2A_Task::Play(mInfoStart, -1.0f, 0);
        mNoticeShown = 1;
    }
}

// The host starts the match: goes with it, or leaves with an error if this player has only just come in.
inline void D2AMpMenuLobby::FollowStart() {
    if (Manager2::instance_->GetMyPlayerInfo() == 0 ||
        (!Manager2::instance_->GetMyPlayerInfo()->mReady && mTimer < 30)) {
        Manager2::instance_->LeaveSession(0);
        Manager2::instance_->SetError(ID_ERROR_MESSAGE_10001, 9);
    } else {
        PlaySystemSe(6);
        SetState(STATE_START_GAME);
        if (D2AMpMenuMessageList::instance_ != 0) {
            D2AMpMenuMessageList::instance_->SetState(D2AMpMenuMessageList::STATE_CLOSE);
        }
    }
}

inline bool D2AMpMenuLobby::StartGame() {
    if (!Manager2::instance_->AnnounceStart(D2AMpMenu::instance_->GetMode())) {
        return false;
    }
    Manager2::instance_->mIsGameStarting = 1;
    gNetManager->CloseSession(1);
    return true;
}

// Choice of the character and the map.
void D2AMpMenuLobby::UpdateSelect() {
    atn::Pad* pad = atn::Pad::instance_;
    PlayerInfo* player = Manager2::instance_->GetMyPlayerInfo();

    if (!Manager2::instance_->IsHost()) {
        if (Manager2::instance_->GetLobbyTimer() > mLastTime && Manager2::instance_->GetLobbyTimer() <= 900 &&
            !Manager2::instance_->AreTeamsFilled()) {
            ShowTeamNotice();
        }
        mLastTime = Manager2::instance_->GetLobbyTimer();
    }
    if (!Manager2::instance_->IsHost()) {
        FollowHostMode();
    } else if (Manager2::instance_->GetLobbyTimer() == -1 || Manager2::instance_->GetLobbyTimer() > 900 ||
               gNetManager->GetMemberNum() == 1) {
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_CHANGE_MODE)) {
            if (Manager2::instance_->GetMode() != GAME_MODE_RAID) {
                SetState(STATE_CHANGE_MODE);
                PlaySystemSe(10);
            }
            return;
        }
    }
    if (mFaceSelect->GetTimer() >= 10.0f) {
        atn::D2A_Task::Play(mFaceSelect, 1.0f, 0);
        mFaceSelect->SetTimer(5.0f);
    }
    UpdateSlots();
    PlaceSlots();
    UpdateButtonColors();
    UpdateArrows();
    if (mCharaRequest != -1 && mCharaRequest == player->mSetting.mChara) {
        mCharaRequest = -1;
    }
    if (!D2ACommonDialog::instance_->IsClosed() && D2ACommonDialog::instance_->IsAnswered()) {
        D2ACommonDialog::instance_->Close();
        D2ACommonDialog::instance_->HideLayouts();
        atn::D2A_Task::Play(mInfoStart, 1.0f, 0);
    }
    int input = GetInput(0);
    if (!D2ACommonDialog::instance_->IsClosed() && !D2ACommonDialog::instance_->IsAnswered()) {
        input = 0;
    }
    if (input == 1) {
        SetState(STATE_READY);
    } else if (input == 2) {
        if (Manager2::instance_->GetLobbyTimer() == -1 || Manager2::instance_->GetLobbyTimer() > 90 ||
            gNetManager->GetMemberNum() == 1) {
            SetState(STATE_QUIT);
            return;
        }
    }
    if (IsMatchStarting()) {
        FollowStart();
        return;
    }
    if (Manager2::instance_->GetMode() == GAME_MODE_TEAM) {
        UpdateTeamSelect();
    }
    if (player == 0) {
        return;
    }

    int& chara = mChara;  // inferred: only the registers show it
    int lastChara = chara;
    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
        Manager2::instance_->GetPrevChara(0, &chara);
        mArrowTimes[0] = 0;
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
        Manager2::instance_->GetNextChara(0, &chara);
        mArrowTimes[1] = 0;
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
        if (Manager2::instance_->GetLobbyTimer() < 0 || Manager2::instance_->GetLobbyTimer() > 90) {
            mMapVote++;
            if (mMapVote > Manager2::instance_->GetStageNum(Manager2::instance_->GetMode())) {
                mMapVote = 0;
            }
            Manager2::instance_->GetMyPlayerInfo()->mMapVote = mMapVote;
            mArrowTimes[3] = 0;
            PlaySystemSe(3);
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
        if (Manager2::instance_->GetLobbyTimer() < 0 || Manager2::instance_->GetLobbyTimer() > 90) {
            mMapVote--;
            if (mMapVote < 0) {
                mMapVote = Manager2::instance_->GetStageNum(Manager2::instance_->GetMode());
            }
            Manager2::instance_->GetMyPlayerInfo()->mMapVote = mMapVote;
            mArrowTimes[2] = 0;
            PlaySystemSe(3);
        }
    }
    if (lastChara != chara) {
        if (Manager2::instance_->IsHost() == 1) {
            player->mSetting.mChara = chara;
        } else {
            mCharaRequest = chara;
            Manager2::instance_->SendChara(chara, 1);
        }
        PlaySystemSe(3);
    }
}

// Player on a connected console for reading, 0 if none.
static inline const PlayerInfo* GetMember(int i) {
    return Manager2::instance_->FindMember(gNetManager->GetMemberId(i));
}

// The same test as IsMatchStarting with the lookup that only reads.
// Inferred: only the registers of MP::D2AMpMenuLobby::UpdateReady ask for it.
static inline bool HasMemberStarted() {
    if (Manager2::instance_->IsHost()) {
        return false;
    }
    for (int i = 0; i < gNetManager->GetMemberNum(); i++) {
        const PlayerInfo* player = GetMember(i);
        if (player != 0 && player->mValid == 1 && player->mLobbyState == PlayerInfo::LOBBY_STARTS) {
            return true;
        }
    }
    return false;
}

// The player is ready and waits for the others.
void D2AMpMenuLobby::UpdateReady() {
    atn::Pad* pad = atn::Pad::instance_;

    if (!Manager2::instance_->IsHost()) {
        FollowHostMode();
    }
    UpdateSlots();
    PlaceSlots();
    UpdateButtonColors();
    UpdateArrows();
    Manager2::instance_->AreAllReady(0);
    if (!D2ACommonDialog::instance_->IsClosed() && D2ACommonDialog::instance_->IsAnswered()) {
        D2ACommonDialog::instance_->Close();
        D2ACommonDialog::instance_->HideLayouts();
        atn::D2A_Task::Play(mInfoStart, 1.0f, 0);
        if (mNoticeShown) {
            mNoticeShown = 0;
            SetState(STATE_SELECT);
            return;
        }
    }
    int input = GetInput(0);
    if (!D2ACommonDialog::instance_->IsClosed() && !D2ACommonDialog::instance_->IsAnswered()) {
        input = 0;
    }
    if (Manager2::instance_->GetLobbyTimer() == 0) {
        input = 1;
    }
    if (Manager2::instance_->IsStartLocked() && input == 1) {
        input = 0;
    }
    if (!Manager2::instance_->IsHost()) {
        if (Manager2::instance_->GetLobbyTimer() > mLastTime && Manager2::instance_->GetLobbyTimer() <= 900 &&
            !Manager2::instance_->AreTeamsFilled()) {
            ShowTeamNotice();
        }
        mLastTime = Manager2::instance_->GetLobbyTimer();
    }
    if (input == 1) {
        if (Manager2::instance_->IsHost()) {
            bool start = false;
            if (gNetManager->GetMemberNum() > 1 || gNetManager->GetIsLan()) {
                if (Manager2::instance_->GetLobbyTimer() == 0) {
                    if (!Manager2::instance_->AreTeamsFilled()) {
                        Manager2::instance_->mLobbyTimer = 900;
                        ShowTeamNotice();
                    } else if (StartGame() == true) {
                        start = true;
                    } else {
                        Manager2::instance_->mLobbyTimer = 900;
                    }
                } else if (Manager2::instance_->AreTeamsFilled() == 1 && Manager2::instance_->AreAllReady(0) == 1 &&
                           gNetManager->GetMemberNum() == Manager2::instance_->GetValidPlayerNum() &&
                           StartGame() == true) {
                    start = true;
                }
            }
            if (start == true) {
                SetState(STATE_START_GAME);
            }
        }
    } else if (input == 2) {
        SetState(STATE_SELECT);
    }
    if (D2AMpMenu::instance_->GetMode() != D2AMpMenu::MODE_RAID) {
        if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
            Manager2::instance_->SayMenuText(ID_LOBBY_REQUEST_RULE_MESSAGE_01);
        }
        if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
            Manager2::instance_->SayMenuText(ID_LOBBY_REQUEST_RULE_MESSAGE_02);
        }
    }
    if (HasMemberStarted()) {
        FollowStart();
    } else if (D2AMpMenu::instance_->GetMode() == D2AMpMenu::MODE_TEAM && Manager2::instance_->AreAllReady(0) &&
               !Manager2::instance_->AreTeamsFilled()) {
        ShowTeamNotice();
    }
}

// Colors of the buttons in the start layout.
void D2AMpMenuLobby::UpdateButtonColors() {
    if (Manager2::instance_->IsHost()) {
        if (mState == STATE_READY) {
            if (Manager2::instance_->IsStartLocked()) {
                mInfoStart->GetVars().SetVariableColor("col0003", 0.0f, 0);
                mWaitTime = 5;
            } else {
                int count;
                if (Manager2::instance_->AreAllReady(&count) && mWaitTime <= 0 && count > 1 &&
                    (gNetManager->GetMemberNum() > 1 || gNetManager->GetIsLan())) {
                    mInfoStart->GetVars().SetVariableColor("col0003", 255.0f, 0);
                } else {
                    mInfoStart->GetVars().SetVariableColor("col0003", 0.0f, 0);
                }
                if (mWaitTime > 0) {
                    mWaitTime--;
                }
            }
        } else {
            unsigned char found = true;
            if (!Manager2::instance_->AreAllAnswered(0, &found) && !found && gNetManager->GetMemberNum() > 1 &&
                Manager2::instance_->GetMode() != GAME_MODE_RAID) {
                mInfoStart->GetVars().SetVariableColor("col0003", 255.0f, 0);
            } else if (Manager2::instance_->GetMode() != GAME_MODE_RAID &&
                       (Manager2::instance_->GetLobbyTimer() == -1 || Manager2::instance_->GetLobbyTimer() > 900 ||
                        gNetManager->GetMemberNum() == 1)) {
                mInfoStart->GetVars().SetVariableColor("col0003", 255.0f, 0);
            } else {
                mInfoStart->GetVars().SetVariableColor("col0003", 0.0f, 0);
            }
        }
    } else {
        mInfoStart->GetVars().SetVariableColor("col0003", 0.0f, 0);
    }
    mInfoStart->GetVars().SetVariableColor("col0004", 255.0f, 0);
    mInfoStart->GetVars().SetVariableFloat("index", mMySlot);
    if (mState == STATE_SELECT && D2AMpMenu::instance_->GetMode() == D2AMpMenu::MODE_TEAM &&
        gNetManager->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
        mInfoStart->GetVars().SetVariableColor("col0005", 255.0f, 0);
    } else {
        mInfoStart->GetVars().SetVariableColor("col0005", 0.0f, 0);
    }
}

// Lets the arrows flash.
void D2AMpMenuLobby::UpdateArrows() {
    for (int i = 0; i < ARROW_COUNT; i++) {
        if (mArrowTimes[i] != -1) {
            float color = mArrowTimes[i] <= 5 ? mArrowTimes[i] * 51 : 255 - (mArrowTimes[i] - 5) * 51;
            if (i == 0) {
                mFaceSelect->GetVars().SetVariableColor("col0004(1)", color, 0);
            } else if (i == 1) {
                mFaceSelect->GetVars().SetVariableColor("col0001(1)", color, 0);
            } else if (i == 2) {
                mSlots[mMySlot].mProfile->GetVars().SetVariableColor("col0003(1)", color, 0);
            } else if (i == 3) {
                mSlots[mMySlot].mProfile->GetVars().SetVariableColor("col0004(1)", color, 0);
            }
            mArrowTimes[i]++;
            if (mArrowTimes[i] > 10) {
                mArrowTimes[i] = -1;
            }
        }
    }
}

// Moves the slots to their places: first the players, then the empty ones.
void D2AMpMenuLobby::PlaceSlots() {
    char name[64] = {0};
    atn::D2ARect rect;
    int count = 0;

    for (int i = 0; i < SLOT_COUNT; i++) {
        if (!mSlots[i].mEmpty) {
            sprintf(name, "profile_null0%d", count + 1);
            count++;
            rect = mRaidBase->GetRect(name);
            mSlots[i].SetPosition(rect);
            if (mState == STATE_SELECT && i == mMySlot) {
                rect = mSlots[i].mProfile->GetRect("rank_null");
                mFaceSelect->SetVRect("pos0003(1)", rect);
            }
            if (mSlots[i].mTextTime > 0) {
                mSlots[i].mTextTime--;
                if (mSlots[i].mTextTime <= 0) {
                    mSlots[i].mTextTime = 0;
                    mSlots[i].mScrollTime = 0;
                    atn::D2A_Task::Play(mSlots[i].mBalloon, -1.0f, 0);
                    atn::D2A_Task::Play(mSlots[i].mBalloon2, -1.0f, 0);
                }
            }
        }
    }
    for (int i = count; i < SLOT_COUNT; i++) {
        if (mSlots[i].mEmpty) {
            sprintf(name, "profile_null0%d", count + 1);
            count++;
            rect = mRaidBase->GetRect(name);
            mSlots[i].SetPosition(rect);
        }
    }
}

// Follows a change of the mode by the host.
void D2AMpMenuLobby::FollowHostMode() {
    if (Manager2::instance_->IsHost() == 1) {
        return;
    }
    if (mMode != Manager2::instance_->GetMode()) {
        if (Manager2::instance_->GetMode() == GAME_MODE_PLAYER) {
            D2AMpMenu::instance_->mMode = D2AMpMenu::MODE_PLAYER;
            if (!D2ACommonDialog::instance_->IsClosed() && !D2ACommonDialog::instance_->IsAnswered()) {
                D2ACommonDialog::instance_->Cancel();
            }
            D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->SetText(Text::instance_->GetText(ID_CHECK_MESSAGE_20));
            SetState(STATE_SELECT);
            atn::D2A_Task::Play(mInfoStart, -1.0f, 0);
        } else if (Manager2::instance_->GetMode() == GAME_MODE_TEAM) {
            D2AMpMenu::instance_->mMode = D2AMpMenu::MODE_TEAM;
            if (!D2ACommonDialog::instance_->IsClosed() && !D2ACommonDialog::instance_->IsAnswered()) {
                D2ACommonDialog::instance_->Cancel();
            }
            D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 1);
            D2ACommonDialog::instance_->ShowLayouts();
            int number = gNetManager->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND ? ID_CHECK_MESSAGE_14
                                                                                                 : ID_CHECK_MESSAGE_15;
            D2ACommonDialog::instance_->SetText(Text::instance_->GetText(number));
            SetState(STATE_SELECT);
            atn::D2A_Task::Play(mInfoStart, -1.0f, 0);
        }
        mMode = Manager2::instance_->GetMode();
    }
    ShowRule();
}

// Zooms into the chosen map, or waits until the lobby has closed.
void D2AMpMenuLobby::UpdateClose() {
    if (!mMapDecided) {
        if (mRaidBase->GetTimer() <= 0.0f) {
            int state = mNextState;
            mNextState = mPrevState;
            SetState(state);
        }
    } else if (mMapTime < 30) {
        mMapBase->GetVars().SetVariableFloat("zoomFrame", 30 - mMapTime);
        if (mMapTime < 29) {
            if (mMapTime == 15) {
                mFade->SetHold(5);
                mFade->mActive = 1;
            }
        } else {
            PlaySystemSe(8);
        }
    }
}

// Asks the host for another team and waits for the answer.
void D2AMpMenuLobby::UpdateTeamSelect() {
    atn::Pad* pad = atn::Pad::instance_;
    PlayerInfo* player = Manager2::instance_->GetMyPlayerInfo();
    int team = player->mTeam;

    if (mTeamRequest == -1) {
        if (gNetManager->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND &&
            pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_C)) {
            team--;
            if (team < 0) {
                team += 3;
            }
            player = Manager2::instance_->GetMyPlayerInfo();
            if (Manager2::instance_->IsHost() == 1) {
                Manager2::instance_->SetPlayerTeam(player, team);
            } else {
                int request;
                if (Manager2::instance_->SendTeam(team, player, &request, 1) == true) {
                    mTeamRequest = request;
                }
            }
        }
    } else {
        int state = Manager2::instance_->GetPendingState(mTeamRequest);
        if (state == -2) {
            mTeamRequest = -1;
        } else if (state == -1) {
            Manager2::instance_->ReleasePending(mTeamRequest);
            mTeamRequest = -1;
        } else if (state == 1) {
            int* answer = Manager2::instance_->GetPendingData(mTeamRequest);
            if (answer != 0 && *answer >= 0 && *answer <= TEAM_BLUE) {
                player->mTeam = *answer;
            }
            Manager2::instance_->ReleasePending(mTeamRequest);
            mTeamRequest = -1;
        }
    }
}

void D2AMpMenuLobby::Draw() {
    for (atn::D2A_Task** it = mLayouts.begin(); it != mLayouts.end(); ++it) {
        if (*it != 0) {
            (*it)->Freeze();
        }
    }
    switch (mState) {
    case STATE_QUIT:
        ShowLayouts();
        DrawBalloons();
        break;
    case STATE_CHANGE_MODE:
        ShowLayouts();
        DrawBalloons();
        break;
    case STATE_OPEN:
        ShowLayouts();
        mRaidBase->GetVars().SetVariableColor("col0005", 128.0f, 0);
        mInfoStart->Melt();
        break;
    case STATE_SELECT:
        DrawSelect();
        break;
    case STATE_SET_RULE:
        if (D2AMpMenu::instance_->GetMode() == D2AMpMenu::MODE_TEAM ||
            D2AMpMenu::instance_->GetMode() == D2AMpMenu::MODE_PLAYER) {
            mVersusLogo->Melt();
        } else if (D2AMpMenu::instance_->GetMode() == D2AMpMenu::MODE_RAID) {
            mRaidLogo->Melt();
        }
        mRaidBase->Melt();
        if (gNetManager->GetMemberNum() >= 2) {
            mRaidTime->Melt();
        }
        break;
    case STATE_READY:
        DrawReady();
        break;
    case STATE_START_GAME:
        mConnect->Melt();
        break;
    case STATE_CHOOSE_MAP:
        DrawMapSelect();
        break;
    case STATE_CLOSE:
    case STATE_END:
        if (mMapDecided) {
            DrawMapSelect();
        } else {
            ShowLayouts();
        }
        OnClose();
        break;
    }

    if (Manager2::instance_->mRule.mCharaRule & MatchRule::CHARA_RULE_WARRIORS) {
        float size = 16.0f;
        atn::DrawHelper::GetInstance()->DrawFontU(181.0f, 81.0f, 0.0f, size, size, L"全員戦士", 0xFF000000, true, 1, 0.0f,
                                              false, 0, 0.0f, 0.0f, 0xFF000000);
        atn::DrawHelper::GetInstance()->DrawFontU(180.0f, 80.0f, 0.0f, size, size, L"全員戦士", 0xFFFFFF00, true, 1, 0.0f,
                                              false, 0, 0.0f, 0.0f, 0xFF000000);
    } else if (Manager2::instance_->mRule.mCharaRule & MatchRule::CHARA_RULE_WIZARDS) {
        float size = 16.0f;
        atn::DrawHelper::GetInstance()->DrawFontU(181.0f, 81.0f, 0.0f, size, size, L"全員魔法使い", 0xFF000000, true, 1,
                                              0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        atn::DrawHelper::GetInstance()->DrawFontU(180.0f, 80.0f, 0.0f, size, size, L"全員魔法使い", 0xFFFFFF00, true, 1,
                                              0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
    }
}

// Shows the layouts of the lobby and its players.
void D2AMpMenuLobby::ShowLayouts() {
    int mode = D2AMpMenu::instance_->GetMode();

    mRaidBase->Melt();
    if (gNetManager->GetMemberNum() >= 2) {
        mRaidTime->Melt();
    }
    if (mode == D2AMpMenu::MODE_TEAM || mode == D2AMpMenu::MODE_PLAYER) {
        mVersusLogo->Melt();
    } else if (mode == D2AMpMenu::MODE_RAID) {
        mRaidLogo->Melt();
        mRaidBase->GetVars().SetVariableString("string0010(1)", L"");
        mRaidBase->GetVars().SetVariableString("string0011(1)", L"");
    }
    mRaidBase->GetVars().SetVariableString("string0006(1)", L"");
    mRaidBase->GetVars().SetVariableString("string0007(1)", L"");
    if (mState == STATE_SET_RULE) {
        return;
    }
    for (int i = 0; i < SLOT_COUNT; i++) {
        if (mSlots[i].mEmpty) {
            mSlots[i].mWait->Melt();
        } else {
            mSlots[i].mProfile->Melt();
            if (mState != STATE_END && mState != STATE_CLOSE) {
                mSlots[i].mFace->Melt();
            }
            if (mState != STATE_CLOSE && mState != STATE_END) {
                mSlots[i].mBalloon->Melt();
                mSlots[i].mBalloon2->Melt();
            }
            const PlayerInfo* player = Manager2::instance_->FindMember(gNetManager->GetMemberId(i));
            if (player != 0 && player->mValid == 1 && player->mReady == 1) {
                mSlots[i].mReady->Melt();
                atn::Color color = mSlots[i].mFace->GetColor("face1");
                mSlots[i].mReady->SetVColor("col0001", color.ToArgb());
            }
        }
    }
}

void D2AMpMenuLobby::DrawSelect() {
    ShowLayouts();
    DrawBalloons();
    mInfoStart->Melt();
    mFaceSelect->Melt();
    // The texts leave out two characters.
    int chara = mChara;
    if (chara > 21) {
        chara -= 2;
    } else if (chara > 11) {
        chara -= 1;
    }
    if (D2ACommonDialog::instance_->IsClosed()) {
        if (chara >= 0) {
            MenuCommonTask::instance_->SetHelp(Text::instance_->GetText(chara + ID_CHARA_INFO_MESSAGE_01), 0);
        } else {
            MenuCommonTask::instance_->SetHelp(Text::instance_->GetText(ID_CHARA_INFO_MESSAGE_23), 0);
        }
    }
}

// The help text while the player waits.
void D2AMpMenuLobby::DrawReady() {
    bool isHost = Manager2::instance_->IsHost() != 0;

    if (D2ACommonDialog::instance_->IsClosed()) {
        bool allReady = false;
        if (gNetManager->GetIsLan()) {
            if (Manager2::instance_->AreAllReady(0) == 1) {
                allReady = true;
            }
        } else {
            int count = 0;
            if (Manager2::instance_->AreAllReady(&count) && gNetManager->GetMemberNum() > 1 &&
                count == gNetManager->GetMemberNum()) {
                allReady = true;
            }
        }
        if (mHelpTime < 120 || D2AMpMenu::instance_->GetMode() == D2AMpMenu::MODE_RAID) {
            if (allReady == true) {
                if (isHost) {
                    if (mWaitTime > 0) {
                        MenuCommonTask::instance_->SetHelpLines(0, Text::instance_->GetText(ID_LOBBY_INFO_MESSAGE_09),
                                                                L"", L"");
                    } else {
                        MenuCommonTask::instance_->SetHelpLines(0, Text::instance_->GetText(ID_LOBBY_INFO_MESSAGE_02),
                                                                L"", L"");
                        mInfoStart->Melt();
                    }
                } else if (Manager2::instance_->IsStartLocked()) {
                    MenuCommonTask::instance_->SetHelpLines(0, Text::instance_->GetText(ID_LOBBY_INFO_MESSAGE_09), L"",
                                                            L"");
                } else {
                    wchar_t text[256] = {0};
                    const atn::net::Manager::Player* host = gNetManager->GetPlayer(gNetManager->GetHostId());
                    if (host != 0) {
                        atn::swprintf(text, Text::instance_->GetText(ID_LOBBY_INFO_MESSAGE_03), host->mName);
                        MenuCommonTask::instance_->SetHelpLines(0, text, L"", L"");
                    }
                }
            } else {
                MenuCommonTask::instance_->SetHelpLines(0, Text::instance_->GetText(ID_LOBBY_INFO_MESSAGE_01), L"",
                                                        L"");
            }
        } else {
            MenuCommonTask::instance_->SetHelp(Text::instance_->GetText(ID_LOBBY_REQUEST_RULE_MESSAGE_03), 0);
        }
        if (!isHost) {
            mHelpTime++;
            if (mHelpTime > 240) {
                mHelpTime = 0;
            }
        }
    } else {
        mHelpTime = 0;
    }
    ShowLayouts();
    DrawBalloons();
    mInfoStart->Melt();
}

// The choice of the map.
void D2AMpMenuLobby::DrawMapSelect() {
    atn::D2ARect rect;
    char name[64] = {0};
    int count = 0;

    mMapLogo->Melt();
    mMapBase->Melt();
    atn::D2A_Task* list = Manager2::instance_->GetMode() != GAME_MODE_RAID ? mMapList9 : mMapList5;
    list->Melt();
    mMapBase->GetVars().SetVariableColor("col0005", 128.0f, 0);
    if (MenuCommonTask::instance_ == 0) {
        return;
    }
    if (list->GetTimer() < 2.0f) {
        return;
    }
    sprintf(name, "message_list%02d", mMapCursor + 1);
    rect = list->GetRect(name);
    rect.mWidth = 2.56f;
    rect.mHeight = 0.24f;
    rect.mZ = -10.0f;
    MenuCommonTask::instance_->SetCursor(0, 0, &rect, mState == STATE_CHOOSE_MAP);
    for (int i = 0; i < MAP_COUNT; i++) {
        if (mMaps[i] != -1) {
            sprintf(name, "message_list%02d", i + 1);
            rect = list->GetRect(name);
            rect.mX += 15.0f;
            rect.mY += 6.0f;
            unsigned int color = mMapVoted[i] ? 0xFFFFFFFF : 0xFF888888;
            atn::DrawHelper::GetInstance()->DrawFontU(rect.mX, rect.mY, -10.0f, 17.0f, 17.0f,
                                                      Manager2::instance_->GetStageText(Manager2::instance_->GetMode(),
                                                                                        mMaps[i]), color, true, 1, 0.0f,
                                                      false, 0, 0.0f, 0.0f, 0xFF000000);
            count++;
        }
    }
    UpdateMapRoulette(count);
}

// The messages in the balloons.
void D2AMpMenuLobby::DrawBalloons() {
    atn::D2ARect rect;
    float fade = 0.05f;
    float speed = 1.5f;
    float width = 220.0f;

    for (int i = 0; i < SLOT_COUNT; i++) {
        if (mSlots[i].mTextTime) {
            mSlots[i].mScrollTime++;
            float offset = mSlots[i].mScrollTime < 30.0f ? 0.0f : (mSlots[i].mScrollTime - 30.0f) * speed;
            if (mSlots[i].mTextType == 0) {
                rect = mSlots[i].mBalloon->GetRect("message_0007");
            } else {
                rect = mSlots[i].mBalloon2->GetRect("message_0007");
            }
            rect.mX += 2.0f;
            atn::DrawHelper::GetInstance()->DrawFontSideFade(rect.mX - offset, rect.mY, -10.0f, 14.0f,
                                                             12.0f,
                                                    mSlots[i].mText, 0xFFFFFFFF, true, 1, 0.0f, false, 1, 1.0f, 1.0f,
                                                    0xFF000000, rect.mX - width * fade, width, fade);
            if (offset > atn::Font::instance_->GetFontSizeUnicode(17.0f, mSlots[i].mText, true, 1, 0.0f)) {
                mSlots[i].mScrollTime = 0;
            }
        }
    }
}

// Fills the slots from the players.
void D2AMpMenuLobby::UpdateSlots() {
    const atn::net::Manager::Player* host = gNetManager->GetPlayer(gNetManager->GetHostId());
    wchar_t text[64] = {0};
    int mode = D2AMpMenu::instance_->GetMode();

    for (int i = 0; i < SLOT_COUNT; i++) {
        if (i >= gNetManager->GetMemberNum()) {
            mSlots[i].mEmpty = 1;
            mSlots[i].mTeam = 0;
            mSlots[i].mTextTime = 0;
            mSlots[i].mScrollTime = 0;
            atn::D2A_Task::Play(mSlots[i].mWait, 1.0f, 0);
            atn::D2A_Task::Stop(mSlots[i].mProfile);
            atn::D2A_Task::Stop(mSlots[i].mFace);
            atn::D2A_Task::Stop(mSlots[i].mBalloon);
            atn::D2A_Task::Stop(mSlots[i].mBalloon2);
            atn::D2A_Task::Stop(mSlots[i].mReady);
            continue;
        }
        unsigned char id = gNetManager->GetMemberId(i);
        const atn::net::Manager::Player* member = gNetManager->GetPlayer(id);
        PlayerInfo* player = Manager2::instance_->FindPlayer(id);
        // The original does not use the result.
        Manager2::instance_->mSettingTable.FindRankByPoint(member != 0 ? member->mExp : 0);
        if (player == 0) {
            mSlots[i].mEmpty = 1;
            mSlots[i].mTeam = 0;
            atn::D2A_Task::Play(mSlots[i].mWait, 1.0f, 0);
            atn::D2A_Task::Stop(mSlots[i].mProfile);
            atn::D2A_Task::Stop(mSlots[i].mFace);
            atn::D2A_Task::Stop(mSlots[i].mBalloon);
            atn::D2A_Task::Stop(mSlots[i].mBalloon2);
            atn::D2A_Task::Stop(mSlots[i].mReady);
            continue;
        }
        if (mode == D2AMpMenu::MODE_RAID || mode == D2AMpMenu::MODE_PLAYER) {
            mSlots[i].mTeam = TEAM_BLUE;
        } else {
            mSlots[i].mTeam = player->mTeam;
        }
        mSlots[i].mEmpty = 0;
        int chara = player->mSetting.mChara;
        int map = player->mMapVote;
        if (map >= Manager2::instance_->GetStageNum(Manager2::instance_->GetMode())) {
            map = Manager2::instance_->GetStageNum(Manager2::instance_->GetMode());
        }
        if (player->mIsOwn == 1) {
            mMySlot = i;
            chara = mChara;
            map = mMapVote;
            if (mState == STATE_SELECT) {
                mSlots[mMySlot].mProfile->GetVars().SetVariablePos("pos0010_01(1)(1)", 0.0f, 4);
                mSlots[mMySlot].mProfile->GetVars().SetVariablePos("pos0011_01(1)", 0.0f, 4);
            }
        } else {
            mSlots[i].mProfile->GetVars().SetVariablePos("pos0010_01(1)(1)", 200.0f, 4);
            mSlots[i].mProfile->GetVars().SetVariablePos("pos0011_01(1)", 200.0f, 4);
            mSlots[i].mProfile->GetVars().SetVariableColor("col0003(1)", 0.0f, 0);
            mSlots[i].mProfile->GetVars().SetVariableColor("col0004(1)", 0.0f, 0);
        }

        if (wcscmp(member->mName, L"") == 0) {
            mSlots[i].mProfile->GetVars().SetVariableString("string0027(2)",
                                                            Text::instance_->GetText(ID_LOBBY_INFO_MESSAGE_04));
            mSlots[i].mProfile->GetVars().SetVariableString("string0007(1)(1)", L"");
            mSlots[i].mProfile->GetVars().SetVariableString("string0001(1)(1)", L"");
            mSlots[i].mProfile->GetVars().SetVariableString("string0001(1)", L"");
            mSlots[i].mFace->GetVars().SetVariableFloat("patternIndex", 0.0f);
        } else {
            mSlots[i].mProfile->GetVars().SetVariableString("string0027(2)", member->mName);
            const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(chara + db::CHARA_ID_MP_ELZA);
            if (chara == -1) {
                atn::swprintf(text, Text::instance_->GetText(ID_STAGE_RANDOM));
            } else if (0 <= chara && chara < 26) {
                atn::swprintf(text, table->mName);
            } else {
                atn::swprintf(text, table != 0 ? table->mName : L"");
            }
            mSlots[i].mProfile->GetVars().SetVariableString("string0007(1)(1)", text);
            mSlots[i].mProfile->GetVars().SetVariableString("string0001(1)(1)",
                                                            Manager2::instance_->GetRankName(member->mExp));
            mSlots[i].mProfile->GetVars().SetVariableString(
                "string0001(1)", Manager2::instance_->GetStageText(Manager2::instance_->GetMode(), map));
            int pattern = table != 0 ? table->mFaceNo : 0;
            mSlots[i].mFace->GetVars().SetVariableFloat("patternIndex", pattern);
            mSlots[i].mFace->GetVars().SetVariableColor("col0006", pattern == 0 ? 255 : 0, 0);
        }
        if (member == host) {
            mSlots[i].mProfile->GetVars().SetVariableColor("col0001", 180.0f, 3);
            mSlots[i].mProfile->GetVars().SetVariableColor("col0027", 180.0f, 3);
        } else {
            mSlots[i].mProfile->GetVars().SetVariableColor("col0001", 255.0f, 3);
            mSlots[i].mProfile->GetVars().SetVariableColor("col0027", 255.0f, 3);
        }
        mSlots[i].mFace->GetVars().SetVariableFloat("drawFlg1", mode == D2AMpMenu::MODE_TEAM ? 1 : 0);
        if (mode == D2AMpMenu::MODE_TEAM) {
            unsigned int color = 0xFFFFFFFF;
            if (mSlots[i].mTeam == TEAM_BLUE) {
                color = 0xFF0096FF;
            } else if (mSlots[i].mTeam == TEAM_RED) {
                color = 0xFFFF0000;
            }
            mSlots[i].mFace->SetVColor("col0002(1)", color);
        }
        atn::D2A_Task::Play(mSlots[i].mProfile, 1.0f, 0);
        atn::D2A_Task::Play(mSlots[i].mFace, 1.0f, 0);
        atn::D2A_Task::Play(mSlots[i].mReady, 1.0f, 0);
        mSlots[i].mProfile->SetTimer(mSlots[i].mProfile->GetLastFrame());
        atn::D2A_Task::Stop(mSlots[i].mWait, mSlots[i].mWait->GetLastFrame());
    }
}

void D2AMpMenuLobby::SetMapTime(int time) {
    mMapTime = time;
}

// Shows the seconds until the start; the last 30 are red.
void D2AMpMenuLobby::SetRaidTime(int seconds) {
    mRaidTime->SetVInt("string0100(1)", seconds, 0);
    mRaidTime->GetVars().SetVariableColor("col0100", 255.0f, 1);
    mRaidTime->GetVars().SetVariableColor("col0100", seconds <= 30 ? 0 : 255, 2);
    mRaidTime->GetVars().SetVariableColor("col0100", seconds <= 30 ? 0 : 255, 3);
    if (mState != STATE_NONE) {
        atn::D2A_Task::Play(mRaidTime, seconds == 0 ? -1 : 1, 0);
    }
}

// Collects the maps the players voted for; the host draws one of them.
void D2AMpMenuLobby::ChooseVotedMap() {
    int count = 0;
    for (int i = 0; i < sizeof(mMaps) / sizeof(mMaps[0]); i++) {
        if (i < Manager2::instance_->GetStageNum(Manager2::instance_->GetMode())) {
            mMaps[i] = i;
        } else {
            mMaps[i] = -1;
        }
        mMapVoted[i] = 0;
    }
    for (int i = 0; i < gNetManager->GetMemberNum(); i++) {
        PlayerInfo* player = Manager2::instance_->FindPlayer(gNetManager->GetMemberId(i));
        if (player != 0 && player->mValid == 1) {
            if (player->mMapVote < Manager2::instance_->GetStageNum(Manager2::instance_->GetMode()) &&
                mMapVoted[player->mMapVote] == 0) {
                mMapVoted[player->mMapVote] = 1;
                count++;
            }
        }
    }
    if (count <= 0) {
        for (int i = 0; i < sizeof(mMapVoted) / sizeof(mMapVoted[0]); i++) {
            mMapVoted[i] = 1;
        }
        count = Manager2::instance_->GetStageNum(Manager2::instance_->GetMode());
    }

    if (count == 1) {
        mMapTimeEnd = 1;
        for (int i = 0; i < MAP_COUNT; i++) {
            if (mMapVoted[i]) {
                Manager2* manager = Manager2::instance_;
                manager->SetStage(mMaps[i], manager->IsHost());
                Manager2::instance_->GetMyPlayerInfo()->mMapNumber = mMaps[i];
                ShowMapPicture(mMaps[i]);
                break;
            }
        }
    } else {
        mMapTimeEnd = 60;
        int number = 0;
        if (Manager2::instance_->IsHost()) {
            int skip = rand() % count;
            for (int i = 0; i < MAP_COUNT; i++) {
                if (mMapVoted[i]) {
                    if (skip <= 0) {
                        number = i;
                        break;
                    }
                    skip--;
                }
            }
            Manager2::instance_->GetMyPlayerInfo()->mMapNumber = number;
        } else {
            PlayerInfo* host = Manager2::instance_->FindPlayer(gNetManager->GetHostId());
            if (host != 0 && host->mMapNumber < Manager2::instance_->GetStageNum(Manager2::instance_->GetMode())) {
                number = host->mMapNumber;
            }
        }
        Manager2* manager = Manager2::instance_;
        manager->SetStage(mMaps[number], manager->IsHost());
        ShowMapPicture(mMaps[number]);
    }
}

// Runs the cursor over the voted maps until the time is up.
void D2AMpMenuLobby::UpdateMapRoulette(int count) {
    if (mState == STATE_CHOOSE_MAP) {
        int start = mMapCursor;
        do {
            mMapCursor = (mMapCursor + 1) % count;
        } while (!mMapVoted[mMapCursor] && start != mMapCursor);
        if (mMapTimeEnd <= mMapTime) {
            mMapCursor = Manager2::instance_->mRule.mStage;
            ShowMapPicture(mMaps[mMapCursor]);
            mMapDecided = 1;
            mNextState = STATE_END;
            PlaySystemSe(1);
            SetState(STATE_CLOSE);
        } else {
            mMapTime++;
            PlaySystemSe(3);
        }
    }
}

// Shows the picture of a map.
void D2AMpMenuLobby::ShowMapPicture(int map) {
    const int pictures[9] = {0, 0, 1, 0, 0, 0, 2, 0, 0};
    const int raidPictures[5] = {0, 0, 0, 0, 2};
    // The number comes from the host.
    if (map < 0 || map >= (D2AMpMenu::instance_->GetMode() == D2AMpMenu::MODE_RAID ? 5 : 9)) {
        map = 0;
    }
    mMapPicture = D2AMpMenu::instance_->GetMode() == D2AMpMenu::MODE_RAID ? raidPictures[map] : pictures[map];

    const char* names[3] = {"draw1", "draw2", "draw3"};
    for (int i = 0; i < 3; i++) {
        if (i == mMapPicture) {
            mMapBase->GetVars().SetVariableFloat(names[i], 1.0f);
        } else {
            mMapBase->GetVars().SetVariableFloat(names[i], 0.0f);
        }
    }
    if (Manager2::instance_->mSaveLoad != 0) {
        int chapterNo = Manager2::instance_->GetSavedChapterNo();
        mMapBase->GetVars().SetVariableColor("col0002(1)", chapterNo >= 407000 ? 0 : 255, 0);
        mMapBase->GetVars().SetVariableColor("col0009(1)", chapterNo >= 407000 ? 0 : 255, 0);
        mMapBase->GetVars().SetVariableFloat("ruriXposCorrection", chapterNo >= 407000 ? -100 : 0);
    }
}

// Whether the host has announced the start (its mLobbyState is 0); always 0 on the host itself.
int D2AMpMenuLobby::IsMatchStarting() {
    if (Manager2::instance_->IsHost()) {
        return 0;
    }
    for (int i = 0; i < gNetManager->GetMemberNum(); i++) {
        PlayerInfo* player = Manager2::instance_->FindPlayer(gNetManager->GetMemberId(i));
        if (player != 0 && player->mValid == 1 && player->mLobbyState == PlayerInfo::LOBBY_STARTS) {
            return 1;
        }
    }
    return 0;
}

// Opens the balloon of a player.
void D2AMpMenuLobby::OpenBalloon(const PlayerInfo* player, const wchar_t* text, int time, int type) {
    int index = gNetManager->GetMemberIndex(player->mId);
    if (index < 0 || SLOT_COUNT <= index) {
        return;
    }
    if (type == 0) {
        mSlots[index].mBalloon->GetVars().SetVariableString("string0007(1)", L"");
        mSlots[index].mBalloon->SetTimer(0.0f);
    } else {
        mSlots[index].mBalloon2->GetVars().SetVariableString("string0007(1)", L"");
        mSlots[index].mBalloon2->SetTimer(0.0f);
    }
    mSlots[index].mTextTime = time > 0 ? time + 30 : 90;
    mSlots[index].mScrollTime = 0;
    mSlots[index].mTextType = type;
    atn::swprintf(mSlots[index].mText, text);
    if (type == 0) {
        atn::D2A_Task::Play(mSlots[index].mBalloon, 1.0f, 0);
        atn::D2A_Task::Stop(mSlots[index].mBalloon2);
    } else {
        atn::D2A_Task::Play(mSlots[index].mBalloon2, 1.0f, 0);
        atn::D2A_Task::Stop(mSlots[index].mBalloon);
    }
}

void D2AMpMenuLobby::End() {
    DeleteTask();
}

// 1 once the start of the game is decided.
int D2AMpMenuLobby::IsStartDecided() {
    return mState == STATE_CHOOSE_MAP || mState == STATE_CLOSE || mState == STATE_START_GAME;
}

}  // namespace MP
