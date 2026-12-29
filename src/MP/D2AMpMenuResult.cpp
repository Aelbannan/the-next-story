#include "MP/D2AMpMenuResult.h"

#include <stdio.h>
#include <wchar.h>

#include "CampCommon.h"
#include "CharaTask.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MP/D2AMpMenu.h"
#include "MP/D2AMpMenuCockpit.h"
#include "MP/D2AMpMenuRankMark.h"
#include "MP/Manager2.h"
#include "MP/ProfileData.h"
#include "MP/Text.h"
#include "MemoryTag.h"
#include "atn/D2ARect.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Item.h"

namespace MP {

D2AMpMenuResult* D2AMpMenuResult::CreateInstance(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenuResult(parent);
    }
    return instance_;
}

D2AMpMenuResult::D2AMpMenuResult(atn::Task* parent)
    : atn::Task(parent),
      mState(STATE_NONE),
      mPrevState(STATE_NONE),
      mUnkEC(0),
      mResult(MatchResult::OUTCOME_WIN),
      mSkip(0),
      mHideHelp(false),
      mPosing(0),
      mTimeUpTime(0) {
    mRaidBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_raid_result_base.d2a", 0);
    mLayouts.push_back(mRaidBase);
    mFriendBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_friend_result_base.d2a", 0);
    mLayouts.push_back(mFriendBase);
    mRankBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_battlerank_base.d2a", 0);
    mLayouts.push_back(mRankBase);
    mItemBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_battlerank2_base.d2a", 0);
    mLayouts.push_back(mItemBase);
    mConnect = atn::D2A_Task::SetTask(this, "/data/d2anime/online_connect_base.d2a", 0);
    mLayouts.push_back(mConnect);
    mTimeUp = atn::D2A_Task::SetTask(this, "/data/d2anime/arena_timeup_xx.d2a", 0);
    mLayouts.push_back(mTimeUp);
    mArena[MatchResult::OUTCOME_WIN] = atn::D2A_Task::SetTask(this, "/data/d2anime/arena_win_xx.d2a", 0);
    mLayouts.push_back(mArena[MatchResult::OUTCOME_WIN]);
    mArena[MatchResult::OUTCOME_LOSE] = atn::D2A_Task::SetTask(this, "/data/d2anime/arena_lose_xx.d2a", 0);
    mLayouts.push_back(mArena[MatchResult::OUTCOME_LOSE]);
    mArena[MatchResult::OUTCOME_DRAW] = atn::D2A_Task::SetTask(this, "/data/d2anime/arena_draw_xx.d2a", 0);
    mLayouts.push_back(mArena[MatchResult::OUTCOME_DRAW]);
    mArena[MatchResult::OUTCOME_CLEAR] = atn::D2A_Task::SetTask(this, "/data/d2anime/arena_clear_xx.d2a", 0);
    mLayouts.push_back(mArena[MatchResult::OUTCOME_CLEAR]);
    mArena[MatchResult::OUTCOME_FAILED] = atn::D2A_Task::SetTask(this, "/data/d2anime/arena_failed_xx.d2a", 0);
    mLayouts.push_back(mArena[MatchResult::OUTCOME_FAILED]);
    mHelp = atn::D2A_Task::SetTask(this, "/data/d2anime/online_info_check.d2a", 0);
    mLayouts.push_back(mHelp);
    mItemMark = atn::D2A_Task::SetTask(this, "/data/d2anime/online_item_mark.d2a", 0);
    mLayouts.push_back(mItemMark);
    mRankUp = atn::D2A_Task::SetTask(this, "/data/d2anime/online_rankup_info.d2a", 0);
    mLayouts.push_back(mRankUp);
    for (unsigned int i = 0; i < PLAYER_NUM; i++) {
        mPlayers[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_result.d2a", 0);
        mLayouts.push_back(mPlayers[i]);
        mPoints[i] = 0;
        mGauges[i] = 1.0f;
    }
    for (int i = 0; i < ROW_NUM; i++) {
        mRankList[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_battlerank_list.d2a", 0);
        mLayouts.push_back(mRankList[i]);
        mItemList[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_battlerank2_list.d2a", 0);
        mLayouts.push_back(mItemList[i]);
    }
    mLayouts.SetTaskPause(1);
    D2AMpMenuRankMark::instance_->HideMark(-1);
}

D2AMpMenuResult::~D2AMpMenuResult() {
    D2AMpMenuRankMark::instance_->HideMark(-1);
    mLayouts.clear();
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool D2AMpMenuResult::Query() {
    if (IsChildTaskAllQueried()) {
        mHelp->GetVars().SetVariableString("desc0", L"");
        mHelp->GetVars().SetVariableString("string0001(1)", L"");
        return true;
    }
    return false;
}

void D2AMpMenuResult::Start() {
    mLayouts.SetTaskPause(0);
    SetState(STATE_TIMEUP);
    SetTaskPause(0);
}

void D2AMpMenuResult::SetState(int state) {
    if (mState != state && state >= 0) {
        Manager2::instance_->GetMyPlayerInfo();
        mUnkEC = 0;
        mPrevState = mState;
        mState = state;
        EndPrevState();
        switch (mState) {
        case STATE_TIMEUP:
            mTimeUpTime = 210;
            if (Manager2::instance_->mIsTimeUp != 0) {
                atn::D2A_Task::Play(mTimeUp, 1.0f, 0);
            } else {
                mTimeUpTime >>= 1;
            }
            break;
        case STATE_ARENA:
            mResult = Manager2::instance_->GetResult()->mOutcome;
            atn::D2A_Task::Play(mArena[mResult], 1.0f, 0);
            if (mResult == MatchResult::OUTCOME_WIN || mResult == MatchResult::OUTCOME_LOSE ||
                mResult == MatchResult::OUTCOME_CLEAR) {
                if (GameTask::instance_ != 0 && Manager2::instance_->GetMyPlayerInfo() != 0 &&
                    Manager2::instance_->GetMyPlayerInfo()->mChara != 0) {
                    CharaTask* chara = Manager2::instance_->GetMyPlayerInfo()->mChara;
                    chara->SetControlLock(1);
                    chara->SetTaskPause(1);
                    GameTask::instance_->StartMpResultCamera(chara);
                    mPosing = 1;
                }
            }
            D2AMpMenuCockpit::instance_->SetState(D2AMpMenuCockpit::STATE_CLOSE);
            break;
        case STATE_RAID:
        case STATE_RANK_TEAM:
        case STATE_RANK_PLAYER:
            OnOpen();
            D2AMpMenuRankMark::instance_->PlayMark(0, 1.0f, 0);
            D2AMpMenuRankMark::instance_->ShowMark(0);
            if (Manager2::instance_->GetMode() != GAME_MODE_RAID) {
                atn::D2A_Task::Play(mRankBase, 1.0f, 0);
                SetRanking();
                mHelp->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(ID_RESULT_MESSAGE_01));
            } else {
                atn::D2A_Task::Play(mRaidBase, 1.0f, 0);
            }
            for (int i = 0; i < PLAYER_NUM; i++) {
                atn::D2A_Task::Play(mPlayers[i], 1.0f, 0);
                mShown[i] = 0;
            }
            atn::D2A_Task::Play(mHelp, 1.0f, 0);
            atn::SE::Play("SE_UI001_010", 1.0f, 0, -1);
            SetOwnResult();
            SetTitleMark();
            break;
        case STATE_ITEM:
            SetItemRanking();
            atn::D2A_Task::Play(mItemBase, 1.0f, 0);
            atn::D2A_Task::Play(mItemMark, 1.0f, 0);
            mHelp->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(ID_RESULT_MESSAGE_02));
            if (Manager2::instance_->GetResult()->mItemId > 0) {
                atn::SE::Play("SE_UI001_011", 1.0f, 0, -1);
                Manager2::instance_->PlayCheerSound();
            } else {
                atn::SE::Play("SE_UI001_010", 1.0f, 0, -1);
            }
            break;
        case STATE_RANKUP:
            atn::D2A_Task::Play(mRankUp, 1.0f, 0);
            D2AMpMenuRankMark::instance_->ShowMark(0);
            atn::SE::Play("SE_UI001_017", 1.0f, 0, -1);
            mRankUpTime = 150;
            break;
        case STATE_CONNECT:
            atn::D2A_Task::Play(mConnect, 1.0f, 1);
            mConnect->GetVars().SetVariableString("cmd01", Text::instance_->GetText(ID_CONNECT_MESSAGE_04));
            mConnect->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(ID_CONNECT_MESSAGE_04));
            PlaySystemSe(10);
            break;
        case STATE_CONNECT_END:
            atn::D2A_Task::Play(mConnect, 0.0f, 0);
            atn::D2A_Task::Play(mHelp, 1.0f, 0);
            mConnect->SetTimer(30.0f);
            mConnect->GetVars().SetVariableString("cmd01", Text::instance_->GetText(ID_CONNECT_MESSAGE_05));
            mConnect->GetVars().SetVariableString("string0003(1)", Text::instance_->GetText(ID_CONNECT_MESSAGE_05));
            PlaySystemSe(12);
            break;
        case STATE_FADE:
            OnClose();
            atn::D2A_Task::Play(mRaidBase, -1.0f, 0);
            if (Manager2::instance_->GetMode() != GAME_MODE_RAID) {
                atn::D2A_Task::Play(mRankBase, -1.0f, 0);
                atn::D2A_Task::Play(mItemBase, -1.0f, 0);
                atn::D2A_Task::Play(mItemMark, -1.0f, 0);
                for (int i = 0; i < ROW_NUM; i++) {
                    atn::D2A_Task::Play(mRankList[i], -1.0f, 0);
                    atn::D2A_Task::Play(mItemList[i], -1.0f, 0);
                }
            }
            for (int i = 0; i < PLAYER_NUM; i++) {
                atn::D2A_Task::Play(mPlayers[i], -1.0f, 0);
            }
            break;
        }
    }
}

void D2AMpMenuResult::OnOpen() {
}

void D2AMpMenuResult::OnClose() {
}

void D2AMpMenuResult::EndPrevState() {
    switch (mPrevState) {
    case STATE_TIMEUP:
        atn::D2A_Task::Stop(mTimeUp);
        break;
    case STATE_RAID:
    case STATE_ITEM:
        for (int i = 0; i < PLAYER_NUM; i++) {
            atn::D2A_Task::Stop(mPlayers[i]);
        }
        D2AMpMenuRankMark::instance_->HideMark(-1);
        break;
    case STATE_RANK_TEAM:
    case STATE_RANK_PLAYER:
        atn::D2A_Task::Stop(mRankBase);
        for (int i = 0; i < ROW_NUM; i++) {
            atn::D2A_Task::Stop(mRankList[i]);
        }
        D2AMpMenuRankMark::instance_->HideMark(-1);
        break;
    case STATE_RANKUP:
        D2AMpMenuRankMark::instance_->HideMark(-1);
        // fall through
    case STATE_CONNECT_END:
        atn::D2A_Task::Play(mHelp, -1.0f, 0);
        break;
    }
}

void D2AMpMenuResult::ClearRaidText(int seconds) {
    mRaidBase->GetVars().SetVariableString("string0002(1)(1)", L"");
}

void D2AMpMenuResult::UpdateRankPlayer() {
    char name[64] = {0};
    atn::D2ARect rect;
    SetTitleMark();
    for (int i = 0; i < ROW_NUM; i++) {
        sprintf(name, "ranking_list%02d", i + 1);
        rect = mRankBase->GetRect(name);
        mRankList[i]->SetVRect("pos0030(1)(1)(1)", rect);
    }
}

// The same lines are used for the teams.
void D2AMpMenuResult::UpdateRankTeam() {
    UpdateRankPlayer();
}

void D2AMpMenuResult::UpdateItem() {
    char name[64] = {0};
    atn::D2ARect rect;
    SetTitleMark();
    for (int i = 0; i < ROW_NUM; i++) {
        sprintf(name, "ranking_list%02d", i + 1);
        rect = mItemBase->GetRect(name);
        mItemList[i]->SetVRect("pos0030(1)(1)(1)", rect);
    }
    rect = mItemBase->GetRect("item_null");
    mItemMark->SetVRect("pos0026(1)", rect);
}

void D2AMpMenuResult::Execute() {
    if (mPosing != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_MP_RESULT) {
        CharaTask* chara = Manager2::instance_->GetMyPlayerInfo()->mChara;
        chara->SetControlLock(0);
        chara->SetTaskPause(0);
        mPosing = 0;
    }
    if (mSkip != 0) {
        mSkip = 0;
        return;
    }
    switch (mState) {
    case STATE_TIMEUP:
        mTimeUpTime--;
        if (mTimeUpTime <= 0) {
            SetState(STATE_ARENA);
        }
        break;
    case STATE_ARENA:
        if (mArena[mResult]->IsFinished() && mPosing == 0) {
            if (Manager2::instance_->GetMode() == GAME_MODE_RAID) {
                SetState(STATE_ITEM);
                atn::D2A_Task::Play(mHelp, 1.0f, 0);
            } else if (Manager2::instance_->GetMode() == GAME_MODE_TEAM) {
                SetState(STATE_RANK_TEAM);
            } else if (Manager2::instance_->GetMode() == GAME_MODE_PLAYER) {
                SetState(STATE_RANK_PLAYER);
            }
        }
        break;
    case STATE_RAID:
        SetTitleMark();
        break;
    case STATE_RANK_TEAM:
        UpdateRankTeam();
        break;
    case STATE_RANK_PLAYER:
        UpdateRankPlayer();
        break;
    case STATE_ITEM:
        UpdateItem();
        break;
    case STATE_RANKUP:
        mRankUpTime--;
        SetTitleMark();
        break;
    case STATE_CONNECT_END:
        SetState(STATE_FADE);
        D2AMpMenu::instance_->StartFadeOut(14);
        break;
    case STATE_FADE:
        if (mHelp->GetTimer() == 0.0f && D2AMpMenu::instance_->IsFadeEnd()) {
            SetState(STATE_END);
        }
        break;
    }
}

void D2AMpMenuResult::Draw() {
    mLayouts.Freeze();
    switch (mState) {
    case STATE_TIMEUP:
        if (Manager2::instance_->mIsTimeUp != 0) {
            mTimeUp->Melt();
        }
        break;
    case STATE_ARENA:
    case STATE_3:
        mArena[mResult]->Melt();
        break;
    case STATE_RAID:
        mPlayers[0]->Melt();
        D2AMpMenuRankMark::instance_->ShowMark(0);
        if (!mHideHelp) {
            mHelp->Melt();
        }
        mRaidBase->Melt();
        break;
    case STATE_RANK_TEAM: {
        mPlayers[0]->Melt();
        D2AMpMenuRankMark::instance_->ShowMark(0);
        if (!mHideHelp) {
            mHelp->Melt();
        }
        mRankBase->Melt();
        for (int i = 0; i < ROW_NUM; i++) {
            mRankList[i]->Melt();
        }
        mRankBase->GetVars().SetVariableString("string0028(1)", L"");
        PlayerInfo* player = Manager2::instance_->GetMyPlayerInfo();
        const wchar_t* resultText;
        if (mResult == MatchResult::OUTCOME_WIN) {
            resultText = Text::instance_->GetText(ID_RESULT_MESSAGE_08);
        } else if (mResult == MatchResult::OUTCOME_LOSE) {
            resultText = Text::instance_->GetText(ID_RESULT_MESSAGE_09);
        } else {
            resultText = Text::instance_->GetText(ID_RESULT_MESSAGE_10);
        }
        int team = ID_RESULT_MESSAGE_04;
        if (player->mTeam == TEAM_BLUE) {
            team = ID_RESULT_MESSAGE_03;
        }
        wchar_t text[256];
        atn::swprintf(text, L"%s %s\0", Text::instance_->GetText(team), resultText);
        float size, y, x;
        x = 319.0f;
        y = 42.0f;
        size = 24.0f;
        float width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 5, 0.0f);
        atn::DrawHelper::instance_->DrawFontU(x + 1.0f - width * 0.5f, y, -10.0f, 24.0f, 24.0f, text, 0xFF000000, true,
                                              5, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 4, 0.0f);
        atn::DrawHelper::instance_->DrawFontU(x - width * 0.5f, y, -10.0f, 24.0f, 24.0f, text, 0xFFFFFFFF, true, 4,
                                              0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        break;
    }
    case STATE_RANK_PLAYER:
        mPlayers[0]->Melt();
        D2AMpMenuRankMark::instance_->ShowMark(0);
        if (!mHideHelp) {
            mHelp->Melt();
        }
        mRankBase->Melt();
        for (int i = 0; i < ROW_NUM; i++) {
            mRankList[i]->Melt();
        }
        break;
    case STATE_ITEM:
        if (!mHideHelp) {
            mHelp->Melt();
        }
        mItemBase->Melt();
        mItemMark->Melt();
        for (int i = 0; i < ROW_NUM; i++) {
            mItemList[i]->Melt();
        }
        break;
    case STATE_RANKUP:
        mRankUp->Melt();
        break;
    case STATE_CONNECT:
        mConnect->Melt();
        break;
    case STATE_CONNECT_END:
        mConnect->Melt();
        mHelp->Melt();
        break;
    case STATE_FADE:
        OnClose();
        mConnect->Melt();
        mHelp->Melt();
        break;
    }
}

void D2AMpMenuResult::SetTitleMark() {
    atn::D2ARect rect;
    if (mState == STATE_RANKUP) {
        rect = mRankUp->GetRect("rank_null");
        rect.mZ = -20.0f;
        D2AMpMenuRankMark::instance_->SetMarkRect(rect, 0);
        D2AMpMenuRankMark::instance_->SetRankColor(Manager2::instance_->GetResult()->mTotalExp, 0);
        return;
    }
    if (Manager2::instance_->GetMode() != GAME_MODE_RAID) {
        rect = mRankBase->GetRect("profile_null(1)(1)");
    } else {
        rect = mRaidBase->GetRect("profile_null01");
    }
    mPlayers[0]->SetVRect("pos0001(1)(1)(1)", rect);
    rect = mPlayers[0]->GetRect("rank_null");
    rect.mZ = -1.0f;
    D2AMpMenuRankMark::instance_->SetMarkRect(rect, 0);
    D2AMpMenuRankMark::instance_->SetRankColor(mPoints[0], 0);
    rect = mPlayers[0]->GetRect("lv_b10(1)");
    if (rect.mHeight != 0.0f) {
        rect.mWidth *= mGauges[0];
        mPlayers[0]->GetVars().SetVariablePos("hp_pos(1)", rect.mWidth, 2);
        mGauges[0] = 1.0f;
    }
}

void D2AMpMenuResult::SetOwnResult() {
    unsigned int count = 0;
    char name[64] = {0};
    wchar_t text[256] = {0};
    atn::D2ARect rect;
    PlayerInfo* own = Manager2::instance_->GetMyPlayerInfo();
    MatchResult* result = Manager2::instance_->GetResult();
    atn::static_vector<PlayerInfo, PLAYER_MAX>& players = result->mPlayers;
    for (int i = 0; i < (int)players.size(); i++) {
        if (own->mId == players[i].mId && own->mTeam == players[i].mTeam && players[i].mValid == 1) {
            int teamHealer = Manager2::instance_->GetHealerChara(GAME_MODE_TEAM);
            int raidHealer = Manager2::instance_->GetHealerChara(GAME_MODE_RAID);
            if (teamHealer != players[i].mSetting.mChara && raidHealer != players[i].mSetting.mChara) {
                const atn::net::Manager::Player& console = Manager2::instance_->mResultConsoles[players[i].mId];
                const db::CharaIdTable* chara =
                    db::GetCharaIdTableFromCharaId(players[i].mSetting.mChara + db::CHARA_ID_MP_ELZA);
                const PlayerInfo* player = &players[i];
                int gain = Manager2::instance_->GetGainedExp(player);
                int exp;
                if (player->mIsOwn) {
                    exp = result->mTotalExp;
                } else {
                    exp = console.mExp + gain;
                }
                int max = Manager2::instance_->mSettingTable.LimitPoint(exp);
                if (exp > max) {
                    int over = exp - max;
                    exp = max;
                    gain -= over;
                }
                if (Manager2::instance_->IsComChara(player->mChara)) {
                    exp = 0;
                    gain = 0;
                }
                mShown[count] = 1;
                mPlayers[count]->GetVars().SetVariableString("string0027(2)",
                                                             !Manager2::instance_->IsComPlayer(player) ? console.mName
                                                             : Text::instance_->GetText(ID_RESULT_MESSAGE_06));
                mPlayers[count]->GetVars().SetVariableString(
                    "string0001(1)(1)",
                    !Manager2::instance_->IsComPlayer(player) ? Manager2::instance_->GetRankName(exp - gain) : L"");
                if (chara != 0) {
                    mPlayers[count]->GetVars().SetVariableString("string0007(1)(1)", chara->mName);
                } else {
                    mPlayers[count]->GetVars().SetVariableString("string0007(1)(1)", L"");
                }
                mPlayers[count]->SetVInt("string0017(1)", players[i].mDefeatNum, 0);
                mPlayers[count]->SetVInt("string0018(1)", players[i].mDeathNum, 0);
                atn::swprintf(text, L"%d\0", exp);
                mPlayers[count]->GetVars().SetVariableString("string0020(1)",
                                                             !Manager2::instance_->IsComPlayer(player) ? text : L"");
                int before = exp - gain;
                D2AMpMenuRankMark::instance_->SetMarkRank(before, count);
                mPoints[count] = before;
                if (Manager2::instance_->GetTitleRange(before) > 0) {
                    int next = Manager2::instance_->mSettingTable.FindRankByPoint(before)->mPoint;
                    int range = Manager2::instance_->GetTitleRange(before);
                    int rest = next - exp;
                    mGauges[count] = MIN(MAX(1.0f - (float)rest / (float)range, 0.0f), 1.0f);
                }
                count++;
                if (count >= PLAYER_NUM) {
                    break;
                }
            }
        }
    }
    mHelp->GetVars().SetVariableString("string0001(1)", L"");
}

void D2AMpMenuResult::SetNewTitle(int exp, int, int) {
    char name[64] = {0};
    wchar_t text[256] = {0};
    D2AMpMenuRankMark::instance_->SetMarkRank(exp, 0);
    atn::swprintf(text, GameTextList::instance_->GetText(ID_MENU_RESULT), Manager2::Instance()->GetRankName(exp));
    mRankUp->GetVars().SetVariableString("check_msg", text);
    mRankUp->GetVars().SetVariableString("string0002(1)", Text::instance_->GetText(ID_RESULT_MESSAGE_05));
}

void D2AMpMenuResult::SetRanking() {
    char name[64] = {0};
    wchar_t text[256];
    atn::D2ARect rect;
    MatchResult* result = Manager2::instance_->GetResult();
    atn::static_vector<PlayerInfo, PLAYER_MAX>& players = result->mPlayers;
    for (int i = 0; i < ROW_NUM; i++) {
        atn::D2A_Task::Stop(mRankList[i]);
    }
    for (int i = 0; i < (int)players.size(); i++) {
        if (players[i].mValid == 1) {
            const PlayerInfo* player = &players[i];
            const atn::net::Manager::Player& console = Manager2::instance_->mResultConsoles[player->mId];
            int gain = Manager2::instance_->GetGainedExp(player);
            int exp;
            if (player->mIsOwn) {
                exp = result->mTotalExp;
            } else {
                exp = console.mExp + gain;
            }
            int max = Manager2::instance_->mSettingTable.LimitPoint(exp);
            if (exp > max) {
                int over = exp - max;
                exp = max;
                gain -= over;
            }
            if (Manager2::instance_->IsComChara(player->mChara)) {
                exp = 0;
                gain = 0;
            }
            if (player != 0) {
                int place = Manager2::instance_->GetPlace(player);
                if (Manager2::instance_->GetMode() == GAME_MODE_RAID || Manager2::instance_->GetLastPlace() == 0) {
                    mRankList[i]->GetVars().SetVariableString("string0006(1)", L"");
                } else {
                    mRankList[i]->SetVInt("string0006(1)", place + 1, 0);
                }
                mRankList[i]->GetVars().SetVariableString("string0028(1)(1)",
                                                          !Manager2::instance_->IsComPlayer(player) ? console.mName
                                                          : Text::instance_->GetText(ID_RESULT_MESSAGE_06));
                mRankList[i]->GetVars().SetVariableString(
                    "string0029(1)",
                    !Manager2::instance_->IsComPlayer(player) ? Manager2::instance_->GetRankName(exp - gain) : L"");
                int score = players[i].mScore.GetScore();
                if (score < 0) {
                    atn::swprintf(text, L"−%d", -score);
                    mRankList[i]->GetVars().SetVariableString("string0027(1)", text);
                } else {
                    mRankList[i]->SetVInt("string0027(1)", score, 0);
                }
                atn::D2A_Task::Play(mRankList[i], 0.0f, 0);
                if (player->mIsOwn == 1) {
                    mRankList[i]->SetTimer(12.0f);
                } else {
                    mRankList[i]->SetTimer(11.0f);
                }
                sprintf(name, "ranking_list%02d", i + 1);
                rect = mRankBase->GetRect(name);
                mRankList[i]->SetVRect("pos0030(1)(1)(1)", rect);
            }
        } else {
            mRankList[i]->GetVars().SetVariableString("string0006(1)", L"");
            // BUG: the name is in "string0028(1)(1)", as in SetItemRanking.
            mRankList[i]->GetVars().SetVariableString("string0028(1)", L"");
            mRankList[i]->GetVars().SetVariableString("string0029(1)", L"");
            mRankList[i]->GetVars().SetVariableString("string0027(1)", L"");
        }
    }
}

bool D2AMpMenuResult::IsFinished() const {
    return mPosing == 0 && mTimeUpTime == 0;
}

void D2AMpMenuResult::SetItemRanking() {
    char name[64] = {0};
    wchar_t text[256] = {0};
    atn::D2ARect rect;
    MatchResult* result = Manager2::instance_->GetResult();
    atn::static_vector<PlayerInfo, PLAYER_MAX>& players = result->mPlayers;
    for (int i = 0; i < ROW_NUM; i++) {
        atn::D2A_Task::Stop(mItemList[i]);
    }
    rect = mItemBase->GetRect("item_null");
    mItemMark->SetVRect("pos0026(1)", rect);
    mItemMark->GetVars().SetVariableString("string0013(1)", Text::instance_->GetText(ID_RESULT_ITEM_NOTHING));
    for (int i = 0; i < (int)players.size(); i++) {
        if (players[i].mValid == 1) {
            const PlayerInfo* player = &players[i];
            const atn::net::Manager::Player& console = Manager2::instance_->mResultConsoles[players[i].mId];
            if (player != 0) {
                int itemId = result->mPlayerItemIds[player->mId];
                if (players[i].mIsOwn == 1) {
                    itemId = result->mItemId;
                }
                int place = Manager2::instance_->GetPlace(player);
                if (Manager2::instance_->GetMode() == GAME_MODE_RAID || Manager2::instance_->GetLastPlace() == 0) {
                    mItemList[i]->GetVars().SetVariableString("string0006(1)", L"");
                } else {
                    mItemList[i]->SetVInt("string0006(1)", place + 1, 0);
                }
                mItemList[i]->GetVars().SetVariableString("string0028(1)(1)",
                                                          !Manager2::instance_->IsComPlayer(player) ? console.mName
                                                          : Text::instance_->GetText(ID_RESULT_MESSAGE_06));
                mItemList[i]->SetVString("string0029(1)", "");
                if (!Manager2::instance_->IsComPlayer(player) && itemId > 0) {
                    const db::Item* item = db::GetItem(itemId);
                    int cell = Inventory::instance_->GetIconCell(item);
                    if (item != 0) {
                        atn::swprintf(text, L"%s", item->mName);
                        mItemList[i]->GetVars().SetVariableString("string0029(1)", text);
                        if (player->mIsOwn == 1) {
                            mItemMark->GetVars().SetVariableString("string0013(1)", text);
                            mItemMark->SetVariableUv("uv0021(1)(1)(1)", Inventory::instance_->GetIconUv(cell));
                            mItemMark->SetVariableUv("uv0001(1)(1)", Inventory::instance_->GetIconUv(cell));
                        }
                    }
                }
                atn::D2A_Task::Play(mItemList[i], 0.0f, 0);
                if (player->mIsOwn == 1) {
                    mItemList[i]->SetTimer(12.0f);
                } else {
                    mItemList[i]->SetTimer(11.0f);
                }
                sprintf(name, "ranking_list%02d", i + 1);
                rect = mItemBase->GetRect(name);
                mItemList[i]->SetVRect("pos0030(1)(1)(1)", rect);
            }
        } else {
            mItemList[i]->GetVars().SetVariableString("string0006(1)", L"");
            mItemList[i]->GetVars().SetVariableString("string0028(1)(1)", L"");
            mItemList[i]->GetVars().SetVariableString("string0029(1)", L"");
        }
    }
}

void D2AMpMenuResult::End() {
    instance_->DeleteTask();
}

}  // namespace MP

MP::D2AMpMenuResult* MP::D2AMpMenuResult::instance_;
