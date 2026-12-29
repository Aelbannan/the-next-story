#include "MP/D2AMpMenuCockpit.h"

#include "CharaTask.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "MP/D2AMpMenu.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MP/Text.h"
#include "MemoryTag.h"
#include "atn/GraphicsDevice.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"

namespace MP {

static const int sNoticeTexts[7] = {ID_INFO_BOSS_APPEAR,         ID_INFO_BOSS_DISAPPEAR, ID_INFO_BOSS_TRANSFORM,
                                    ID_INFO_BOSS_ELEMENT_CHANGE, ID_INFO_BOSS_WEAK,      ID_INFO_BOSS_WARNING,
                                    ID_INFO_PVP_POINTUP};

D2AMpMenuCockpit* D2AMpMenuCockpit::CreateInstance(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenuCockpit(parent);
    }
    return instance_;
}

D2AMpMenuCockpit::D2AMpMenuCockpit(atn::Task* parent)
    : atn::Task(parent), mState(STATE_NONE), mPrevState(STATE_NONE), mUnkA4(0), mVoiceNo(0) {
    mReadyGo = atn::D2A_Task::SetTask(this, "/data/d2anime/arena_ready_go_xx.d2a", 0);
    mLayouts.push_back(mReadyGo);
    mPoint = atn::D2A_Task::SetTask(this, "/data/d2anime/online_point.d2a", 0);
    mLayouts.push_back(mPoint);
    for (int i = 0; i < PLAYER_NUM; i++) {
        mCrown[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/icon_crown.d2a", 0);
        mLayouts.push_back(mCrown[i]);
        mName[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_player_name.d2a", 0);
        mLayouts.push_back(mName[i]);
    }
    mHealer = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_healer_att.d2a", 0);
    mLayouts.push_back(mHealer);
    mMagician = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_magician_att.d2a", 0);
    mLayouts.push_back(mMagician);
    mPopup = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_mp_info_popup.d2a", 0);
    mLayouts.push_back(mPopup);
    mLayouts.SetTaskPause(1);
}

D2AMpMenuCockpit::~D2AMpMenuCockpit() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool D2AMpMenuCockpit::Query() {
    if (IsChildTaskAllQueried()) {
        mLayouts.SetTaskPause(0);
        mHealer->SetLoop(0);
        mHealer->SetTimerEnd();
        mMagician->SetLoop(0);
        mMagician->SetTimerEnd();
        mPopup->SetLoop(0);
        mPopup->SetTimerEnd();
        mPopup->SetTimerStep(0.75f);
        return true;
    }
    return false;
}

void D2AMpMenuCockpit::SetState(int state) {
    if (mState != state && state >= 0) {
        mUnkA4 = 0;
        mPrevState = mState;
        mState = state;
        switch (mState) {
        case STATE_START:
            mReadyGo->SetTimer(0.0f);
            mPoint->SetTimer(0.0f);
            atn::D2A_Task::Play(mReadyGo, 1.0f, 0);
            atn::D2A_Task::Play(mPoint, 1.0f, 0);
            SetTeamScore(0, 0);
            SetTeamScore(0, 1);
            for (int i = 0; i < PLAYER_NUM; i++) {
                atn::D2A_Task::Play(mCrown[i], 1.0f, 1);
                atn::D2A_Task::Play(mName[i], 1.0f, 0);
            }
            mVoiceNo = 0;
            break;
        case STATE_CLOSE:
            OnClose();
            atn::D2A_Task::Play(mReadyGo, -1.0f, 0);
            atn::D2A_Task::Play(mPoint, -1.0f, 0);
            break;
        }
    }
}

void D2AMpMenuCockpit::OnClose() {
}

void D2AMpMenuCockpit::Execute() {
    switch (mState) {
    case STATE_START:
        UpdateStart();
        break;
    case STATE_CLOSE:
        if (mPoint->GetTimer() <= 0.0f) {
            SetState(STATE_END);
        }
        break;
    }
}

void D2AMpMenuCockpit::UpdateStart() {
    bool isEnd = false;
    if (mVoiceNo == 0 && mReadyGo->GetTimer() < 45.0f) {
        mVoiceNo++;
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->Play("VO_ARCOM_001", 1.0f, 0, 1);
        }
    } else if (mVoiceNo == 1 && mReadyGo->GetTimer() >= 45.0f) {
        mVoiceNo++;
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->Play("VO_ARCOM_002", 1.0f, 0, 1);
        }
    }
    if (mReadyGo->IsFinished()) {
        isEnd = true;
    }
    if (isEnd) {
        SetState(STATE_PLAY);
    }
}

// Only a match of two teams has points, else they are outside of the screen.
void D2AMpMenuCockpit::PlacePoints() {
    if (D2AMpMenu::instance_->mMode != D2AMpMenu::MODE_TEAM) {
        mPoint->GetVars().SetVariablePos("pos0005", 800.0f, 0);
        mPoint->GetVars().SetVariablePos("pos0036", 800.0f, 0);
        mPoint->GetVars().SetVariablePos("pos0037", 800.0f, 0);
        mPoint->GetVars().SetVariablePos("pos0038", 800.0f, 0);
        mPoint->GetVars().SetVariablePos("pos0039", 800.0f, 0);
    } else {
        mPoint->GetVars().SetVariablePos("pos0005", 320.0f, 0);
        mPoint->GetVars().SetVariablePos("pos0036", 261.5f, 0);
        mPoint->GetVars().SetVariablePos("pos0037", 378.5f, 0);
        mPoint->GetVars().SetVariablePos("pos0038", 210.0f, 0);
        mPoint->GetVars().SetVariablePos("pos0039", 430.0f, 0);
    }
}

void D2AMpMenuCockpit::Draw() {
    mReadyGo->Freeze();
    mPoint->Freeze();
    for (int i = 0; i < PLAYER_NUM; i++) {
        mCrown[i]->Freeze();
        mName[i]->Freeze();
    }
    switch (mState) {
    case STATE_START:
        mReadyGo->Melt();
        mPoint->Melt();
        PlacePoints();
        UpdateNames();
        break;
    case STATE_PLAY:
        mPoint->Melt();
        PlacePoints();
        UpdateNames();
        break;
    case STATE_CLOSE:
        OnClose();
        PlacePoints();
        UpdateNames();
        break;
    }
}

void D2AMpMenuCockpit::UpdateNames() {
    if (Manager2::instance_->GetMyPlayerInfo() == 0) {
        return;
    }
    int team = Manager2::instance_->GetMyPlayerInfo()->mTeam;
    if (Manager2::instance_->GetMode() == GAME_MODE_PLAYER && Manager2::instance_->GetPlayStep() < 5) {
        // Crowns of the first two places; the result is sorted by the points.
        atn::static_vector<PlayerInfo, PLAYER_MAX>& players = Manager2::instance_->GetResult()->mPlayers;
        PlayerInfo* prev = 0;
        int place = 1;
        for (unsigned int i = 0; i < players.size(); i++) {
            PlayerInfo* player = &players[i];
            if (player->mChara == 0) {
                continue;
            }
            // The original tests it twice.
            if (place == 1 && player->mScore.GetScore() == 0) {
                break;
            }
            if (place == 1 && player->mScore.GetScore() == 0) {
                break;
            }
            if (prev != 0 && prev->mScore.GetScore() > player->mScore.GetScore()) {
                place++;
            }
            if (place > 2) {
                break;
            }
            const atn::Matrix3x4* matrix = player->mChara->GetModel()->GetNodeMatrix("neck");
            atn::Vector3 position = matrix != 0 ? matrix->GetTranslation() + atn::Vector3(0.0f, 3.0f, 0.0f)
                : player->mChara->GetChantCountPos();
            atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
            if (0.0f <= screen.z && screen.z <= 1.0f && -50.0f <= screen.x &&
                screen.x < 50.0f + atn::GraphicsDevice::instance_->GetWidth() && -50.0f <= screen.y &&
                screen.y < 50.0f + atn::GraphicsDevice::instance_->GetHeight()) {
                mCrown[i]->SetVColor("col0002(1)", place == 1 ? 0xFFE59E36 : 0xFF969696);
                mCrown[i]->SetVColor("col0003(1)", place == 1 ? 0xFFE59E36 : 0xFFCCCCCC);
                mCrown[i]->Melt();
                mCrown[i]->GetVars().SetVariablePos("BasePos", screen.x - 12.0f, 0);
                mCrown[i]->GetVars().SetVariablePos("BasePos", screen.y - 24.0f, 1);
            }
            prev = player;
        }
    }
    if (Manager2::instance_->GetMode() == GAME_MODE_TEAM) {
        // Names of the own team.
        for (int i = 0; i < Manager2::instance_->GetPlayerNum(); i++) {
            PlayerInfo* player = Manager2::instance_->GetPlayer(i);
            const atn::net::Manager::Player* member = &gNetManager->GetPlayerData(i);
            if (member != 0 && player != 0 && team == player->mTeam) {
                const atn::Matrix3x4* matrix = player->mChara->GetModel()->GetNodeMatrix("neck");
                atn::Vector3 position = matrix != 0 ? matrix->GetTranslation() + atn::Vector3(0.0f, 3.0f, 0.0f)
                    : player->mChara->GetChantCountPos();
                atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
                if (0.0f <= screen.z && screen.z <= 1.0f && -50.0f <= screen.x &&
                    screen.x < 50.0f + atn::GraphicsDevice::instance_->GetWidth() && -50.0f <= screen.y &&
                    screen.y < 50.0f + atn::GraphicsDevice::instance_->GetHeight()) {
                    mName[i]->Melt();
                    mName[i]->GetVars().SetVariablePos("basePoint", screen.x, 0);
                    mName[i]->GetVars().SetVariablePos("basePoint", screen.y, 1);
                    mName[i]->GetVars().SetVariableString("name",
                                                          Manager2::instance_->IsComPlayer(player)
                                                          ? Text::instance_->GetText(ID_RESULT_MESSAGE_06)
                                                          : member->mName);
                    mName[i]->GetVars().SetVariableString("nameSub",
                                                          Manager2::instance_->IsComPlayer(player)
                                                          ? Text::instance_->GetText(ID_RESULT_MESSAGE_06)
                                                          : member->mName);
                    if (team == TEAM_RED) {
                        mName[i]->SetVColorRGB("nameColor", 255.0f, 120.0f, 120.0f);
                    } else {
                        mName[i]->SetVColorRGB("nameColor", 120.0f, 140.0f, 255.0f);
                    }
                }
            }
        }
    }
}

void D2AMpMenuCockpit::SetTime(int time) {
    if (time < 0) {
        if (Manager2::instance_->GetMode() == GAME_MODE_RAID) {
            mPoint->GetVars().SetVariableColor("col0040", 0.0f, 0);
            mPoint->GetVars().SetVariableColor("col0041", 0.0f, 0);
            mPoint->GetVars().SetVariableColor("col0042", 0.0f, 0);
            mPoint->GetVars().SetVariableColor("col0007", 0.0f, 0);
            atn::D2A_Task::Stop(mPoint);
        }
        return;
    }
    mPoint->GetVars().SetVariableColor("col0007", 255.0f, 0);
    atn::D2A_Task::Play(mPoint, 1.0f, 0);
    wchar_t text[256] = {0};
    atn::swprintf(text, L"%02d", time % 60);
    mPoint->SetVInt("string0040(1)", time / 60, 0);
    mPoint->GetVars().SetVariableString("string0041(1)", text);
    if (Manager2::instance_->IsLastMinute()) {
        mPoint->SetVColor("col0040", 0xFFFF0000);
        mPoint->SetVColor("col0041", 0xFFFF0000);
        mPoint->SetVColor("col0042", 0xFFFF0000);
        mPoint->SetVColor("col0002", 0xFFFF0000);
        mPoint->SetVColor("col0006", 0xFFFF0000);
        mPoint->SetVColor("col0003", 0xFFFF0000);
        mPoint->GetVars().SetVariablePos("pos0040", 18.0f, 2);
        mPoint->GetVars().SetVariablePos("pos0041", 18.0f, 2);
        mPoint->GetVars().SetVariablePos("pos0042", 18.0f, 2);
        mPoint->GetVars().SetVariablePos("pos0040", 18.0f, 3);
        mPoint->GetVars().SetVariablePos("pos0041", 18.0f, 3);
        mPoint->GetVars().SetVariablePos("pos0042", 18.0f, 3);
        mPoint->GetVars().SetVariablePos("col0007", 95.0f, 1);
    } else {
        mPoint->SetVColor("col0040", 0xFFFFFFFF);
        mPoint->SetVColor("col0041", 0xFFFFFFFF);
        mPoint->SetVColor("col0042", 0xFFFFFFFF);
        mPoint->SetVColor("col0002", 0xFFFFFFFF);
        mPoint->SetVColor("col0006", 0xFFFFFFFF);
        mPoint->SetVColor("col0003", 0xFFFFFFFF);
        mPoint->GetVars().SetVariablePos("pos0040", 16.0f, 2);
        mPoint->GetVars().SetVariablePos("pos0041", 16.0f, 2);
        mPoint->GetVars().SetVariablePos("pos0042", 16.0f, 2);
        mPoint->GetVars().SetVariablePos("pos0040", 16.0f, 3);
        mPoint->GetVars().SetVariablePos("pos0041", 16.0f, 3);
        mPoint->GetVars().SetVariablePos("pos0042", 16.0f, 3);
        mPoint->GetVars().SetVariablePos("col0007", 92.0f, 1);
    }
}

void D2AMpMenuCockpit::SetTeamScore(int score, int side) {
    wchar_t text[8] = {0};
    atn::swprintf(text, L"%d", score);
    if (side == 0) {
        mPoint->GetVars().SetVariableString("string0036(1)", text);
    } else if (side == 1) {
        mPoint->GetVars().SetVariableString("string0037(1)", text);
    }
}

void D2AMpMenuCockpit::ShowNotice(int no) {
    // A notice of the normal display comes first.
    if (GameUI::instance_ != 0 && GameUI::instance_->mBattleNoticeType >= 0) {
        return;
    }
    mPopup->Melt();
    mPopup->SetTimer(0.0f);
    if (0 <= no && no < 7) {
        mPopup->GetVars().SetVariableString("message", Text::instance_->GetText(sNoticeTexts[no]));
    }
    if (no == 6) {
        atn::SE::Play("SE_UI001_023", 1.0f, 0, -1);
    } else {
        atn::SE::Play("SE_UI001_022", 1.0f, 0, -1);
    }
}

void D2AMpMenuCockpit::SkipNotices() {
    mHealer->SetTimerEnd();
    mMagician->SetTimerEnd();
    mPopup->SetTimerEnd();
}

void D2AMpMenuCockpit::End() {
    mLayouts.Freeze();
    mState = STATE_END;
}

void D2AMpMenuCockpit::OnOpen() {
}

}  // namespace MP

MP::D2AMpMenuCockpit* MP::D2AMpMenuCockpit::instance_;
