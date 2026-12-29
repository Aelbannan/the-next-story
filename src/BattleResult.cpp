#include "BattleResult.h"

#include <stdio.h>
#include <string.h>

#include "GameTask.h"
#include "GameUI.h"
#include "Inventory.h"
#include "LogMessageTask.h"
#include "MemoryTag.h"
#include "PlayerTask.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "db/CharaParam.h"

BattleResult* BattleResult::instance_;

BattleResult* BattleResult::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) BattleResult(parent);
    }
    return instance_;
}

BattleResult::BattleResult(atn::Task* parent)
    : atn::Task(parent), mState(STATE_OPEN), mMemberNum(0), mTime(0), mCountFrame(0.0f) {
    mName = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_result_name_op.d2a", 0);
    mName->SetTaskPause(1);
    for (unsigned int i = 0; i < MEMBER_MAX; i++) {
        mExp[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_result_exp_op.d2a");
        mExp[i]->SetTaskPause(1);
        mExpLoop[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_result_exp_loop.d2a");
        mExpLoop[i]->SetTaskPause(1);
        mLevelUp[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_result_LvUP_op_xx.d2a");
        mLevelUp[i]->SetTaskPause(1);
        mLevelUpLoop[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_result_LvUP_loop_xx.d2a");
        mLevelUpLoop[i]->SetTaskPause(1);
    }
    mItem = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_result_item_op.d2a");
    mItem->SetTaskPause(1);
    mItemLoop = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_result_item_loop.d2a");
    mItemLoop->SetTaskPause(1);
    memset(mIsLevelUp, 0, sizeof(mIsLevelUp));
    mExpCounts.clear();
    mItemId = -1;
    mItemNum = 0;
    mItemSuccess = 1;
}

BattleResult::~BattleResult() {
    instance_ = 0;
}

bool BattleResult::Query() {
    if (IsChildTaskAllQueried()) {
        FreezeTask();
        mName->SetTaskPause(0);
        mName->SetLoop(0);
        mName->FreezeTask();
        for (unsigned int i = 0; i < MEMBER_MAX; i++) {
            mExp[i]->SetVariableFloat("line", i);
            mExp[i]->SetTaskPause(0);
            mExp[i]->SetLoop(0);
            mExp[i]->FreezeTask();
            mExpLoop[i]->SetVariableFloat("line", i);
            mExpLoop[i]->SetTaskPause(0);
            mExpLoop[i]->SetLoop(1);
            mExpLoop[i]->FreezeTask();
            mLevelUp[i]->SetVariableFloat("line", i);
            mLevelUp[i]->SetTaskPause(0);
            mLevelUp[i]->SetLoop(0);
            mLevelUp[i]->FreezeTask();
            mLevelUpLoop[i]->SetVariableFloat("line", i);
            mLevelUpLoop[i]->SetTaskPause(0);
            mLevelUpLoop[i]->FreezeTask();
        }
        mItem->SetTaskPause(0);
        mItem->SetLoop(0);
        mItem->FreezeTask();
        mItemLoop->SetTaskPause(0);
        mItemLoop->SetLoop(1);
        mItemLoop->FreezeTask();
        mTreasures.clear();
        return true;
    }
    return false;
}

// Plays a layout and shows its loop when it is at the end. Inlined everywhere, the name is descriptive.
static inline void PlayWithLoop(atn::D2A_TaskInstance* task, atn::D2A_TaskInstance* loop, float step) {
    task->SetStep(step);
    if (task->IsFinished() && loop != 0) {
        loop->MeltTask();
    } else {
        task->MeltTask();
    }
}

void BattleResult::Execute() {
    mName->FreezeTask();
    mItem->FreezeTask();
    mItemLoop->FreezeTask();
    for (int i = 0; i < MEMBER_MAX; i++) {
        mExp[i]->FreezeTask();
        mExpLoop[i]->FreezeTask();
        mLevelUp[i]->FreezeTask();
        mLevelUpLoop[i]->FreezeTask();
    }

    if (GameTask::instance_ != 0 &&
        (GameTask::instance_->GetState() == GameTask::STATE_EVENT ||
         GameTask::instance_->GetState() == GameTask::STATE_CAMP_MENU ||
         GameTask::instance_->GetState() == GameTask::STATE_TUTORIAL ||
         GameTask::instance_->GetState() == GameTask::STATE_REPLAY ||
         GameTask::instance_->GetState() == GameTask::STATE_BATTLE_VIEW)) {
        return;
    }

    switch (mState) {
        case STATE_OPEN:
            mName->SetTimerStep(1.0f);
            mName->MeltTask();
            if (mName->IsFinished()) {
                mState = STATE_SHOW;
                mTime = 300;
                mCountFrame = 0.0f;
            }
            for (unsigned int i = 0; i < mExpCounts.size(); i++) {
                PlayWithLoop(mExp[i], mIsLevelUp[i] ? mExpLoop[i] : 0, 1.0f);
            }
            if (mHasItem) {
                PlayWithLoop(mItem, mItemLoop, 1.0f);
            }
            break;
        case STATE_SHOW:
            mName->SetTimerStep(1.0f);
            mName->MeltTask();
            for (unsigned int i = 0; i < mExpCounts.size(); i++) {
                PlayWithLoop(mExp[i], mIsLevelUp[i] ? mExpLoop[i] : 0, 1.0f);
                if (mIsLevelUp[i]) {
                    PlayWithLoop(mLevelUp[i], mLevelUpLoop[i], 1.0f);
                }
            }
            if (mHasItem) {
                PlayWithLoop(mItem, mItemLoop, 1.0f);
                if (mItemId >= 0 && mTime < 270) {
                    GameUI::instance_->StartItemGet(mItemId, mItemNum, mItemSuccess);
                    mItemId = -1;
                    mItemNum = 0;
                    mItemSuccess = 1;
                }
            }
            mCountFrame = 15.0f < mCountFrame + 1.0f ? 15.0f : mCountFrame + 1.0f;
            if (--mTime < 0 && GameTask::instance_->GetState() != GameTask::STATE_LEARN_RESULT &&
                GameTask::instance_->GetState() != GameTask::STATE_MP_RESULT) {
                if (mType != 1) {
                    mState = STATE_CLOSE;
                    mName->SetTimer(mName->GetLastFrame());
                    mName->SetTimerStep(-1.0f);
                    for (unsigned int i = 0; i < mMemberNum; i++) {
                        mExp[i]->SetTimer(mExp[i]->GetLastFrame() - 1.0f);
                        mExp[i]->SetStep(-1.0f);
                    }
                }
                mItem->SetTimer(mItem->GetLastFrame() - 1.0f);
                mItem->SetStep(-1.0f);
            }
            break;
        case STATE_CLOSE:
            mName->SetTimerStep(-1.0f);
            mName->MeltTask();
            for (unsigned int i = 0; i < mExpCounts.size(); i++) {
                PlayWithLoop(mExp[i], mIsLevelUp[i] ? mExpLoop[i] : 0, -1.0f);
                if (mIsLevelUp[i]) {
                    PlayWithLoop(mLevelUp[i], mLevelUpLoop[i], -1.0f);
                }
            }
            if (mHasItem) {
                PlayWithLoop(mItem, mItemLoop, -1.0f);
            }
            if (mName->GetTimer() <= 0.0f) {
                Hide();
            }
            break;
    }
}

void BattleResult::Draw() {
    float rate = mCountFrame / 15.0f;
    for (unsigned int i = 0; i < mExpCounts.size(); i++) {
        const ExpCount& count = mExpCounts[i];
        int exp = atn::Lerp<float>(count.mStart, count.mEnd, rate);
        float expRate = atn::Lerp(count.mStartRate, count.mEndRate, rate);
        if (mExp[i] != 0) {
            mExp[i]->SetVariableNumber("nowExp", exp, 0);
            mExp[i]->SetVariableFloat("expRate", expRate);
        }
        if (mExpLoop[i] != 0) {
            mExpLoop[i]->SetVariableNumber("nowExp", exp, 0);
            mExpLoop[i]->SetVariableFloat("expRate", expRate);
        }
    }
}

void BattleResult::Open(int type) {
    LogMessageTask::instance_->mMessages.clear();
    mExpCounts.clear();
    atn::SE::Play("SE_UI001_010", 1.0f, 0, -1);
    if (IsFreezeTask()) {
        MeltTask();
    }
    mState = STATE_OPEN;
    mName->MeltTask();
    mName->SetTimer(0.0f);
    mName->SetTimerStep(1.0f);
    memset(mIsLevelUp, 0, sizeof(mIsLevelUp));
    mType = type;

    float nameX = 0.0f;
    float memberX = -2.0f;
    if (type == 1) {
        nameX = -20.0f;
        memberX = -20.0f;
    }
    mName->GetVars().SetVariablePos("base_point", nameX, 4);
    for (unsigned int i = 0; i < MEMBER_MAX; i++) {
        mExp[i]->SetVariablePos("base_point", memberX, 4);
        mExpLoop[i]->SetVariablePos("base_point", memberX, 4);
        mLevelUp[i]->SetVariablePos("base_point", memberX, 4);
    }

    const atn::static_vector<Inventory::CharaExpData, 8>& members = Inventory::Order()->GetMemberExps();
    mMemberNum = members.size();
    for (unsigned int i = 0; i < members.size(); i++) {
        mExp[i]->SetTimer(0.0f);
        mExpLoop[i]->SetTimer(0.0f);
        if (members[i].mLevelUpNum > 0) {
            mLevelUp[i]->SetTimer(0.0f);
            mLevelUpLoop[i]->SetTimer(0.0f);
            mIsLevelUp[i] = 1;
        }

        int exp = members[i].mBaseExp + members[i].mBonusExp;
        PlayerTask* player = members[i].mPlayer;
        CharaStatus* status = player->GetStatus();
        ExpCount count;
        if (members[i].mLevelUpNum > 0) {
            int nextExp = status->GetNextLevelExp(status->mNakedParam.mLv - 1);
            if (members[i].mLevelUpNum == 1) {
                int startExp = status->mGrowth.mExp - exp;
                count.mStartRate = (float)(nextExp + startExp) / (float)nextExp;
                count.mEndRate = 1.0f;
                count.mStart = startExp;
                count.mEnd = 0;
            } else {
                count.mStart = nextExp;
                count.mEnd = 0;
                count.mStartRate = 0.0f;
                count.mEndRate = 1.0f;
            }
        } else if (status->mNakedParam.mLv >= 99) {
            count.mStart = 0;
            count.mEnd = 0;
            count.mStartRate = 0.0f;
            count.mEndRate = 0.0f;
        } else {
            int nextExp = status->GetNextLevelExp(status->mNakedParam.mLv);
            int restExp = nextExp - status->mGrowth.mExp;
            count.mStartRate = (float)(status->mGrowth.mExp - exp) / (float)nextExp;
            count.mEndRate = (float)status->mGrowth.mExp / (float)nextExp;
            count.mStart = exp + restExp;
            count.mEnd = restExp;
        }
        mExpCounts.push_back(count);

        mExp[i]->SetVariableString("name", player->GetCharaIdTable()->mShortName);
        mExpLoop[i]->SetVariableString("name", player->GetCharaIdTable()->mShortName);
        mExpLoop[i]->SetVariableString("name_sdw", player->GetCharaIdTable()->mShortName);
    }

    float line = members.size();
    mHasItem = 0;
    mItem->SetTimer(0.0f);
    mItem->SetVariableFloat("line", line);
    mItem->SetVariableString("item00", L"");
    mItem->SetVariableString("item01", L"");
    mItemLoop->SetTimer(0.0f);
    mItemLoop->SetVariableFloat("line", line);
    mItemLoop->SetVariableString("item00", L"");
    mItemLoop->SetVariableString("item01", L"");
    mItemId = -1;
    mItemNum = 0;
    mItemSuccess = 1;

    int itemCount = 0;
    for (unsigned int i = 0; i < mTreasures.size(); i++) {
        if (Inventory::instance_ != 0) {
            int id;
            int num;
            int success = 1;
            if (Inventory::instance_->AddTreasureBoxItem(mTreasures[i], 1, -1, 0, 0, &id, &num, &success)) {
                char name[16];
                sprintf(name, "item%02d", i);
                wchar_t text[64];
                memset(text, 0, sizeof(text));
                Inventory::GetItemMessage(text, id, num, success);
                mItem->SetVariableString(name, text);
                mItemLoop->SetVariableString(name, text);
                if (itemCount >= 1) {
                    mItemId = id;
                    mItemNum = num;
                    mItemSuccess = success;
                } else {
                    GameUI::instance_->StartItemGet(id, num, success);
                }
                mHasItem = 1;
                itemCount++;
            }
        }
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0 &&
        mTreasures.size() == 1) {
        Inventory::instance_->AddItem(ITEM_OUTSIDER_PARTICLE, 5, 1, 0, 0, 1, 1);
        wchar_t text[64];
        memset(text, 0, sizeof(text));
        Inventory::GetItemMessage(text, ITEM_OUTSIDER_PARTICLE, 5, 1);
        mItem->SetVariableString("item01", text);
        mItemLoop->SetVariableString("item01", text);
        itemCount++;
    }
    mItem->SetVariableFloat("multiItem", itemCount >= 2 ? 1.0f : 0.0f);
    mItemLoop->SetVariableFloat("multiItem", itemCount >= 2 ? 1.0f : 0.0f);
    mTreasures.clear();
}

void BattleResult::Hide() {
    mState = STATE_END;
    mCountFrame = 0.0f;
    mHasItem = 0;
    if (!IsFreezeTask()) {
        FreezeTask();
    }
}

void BattleResult::ClearTreasures() {
    mTreasures.clear();
}
