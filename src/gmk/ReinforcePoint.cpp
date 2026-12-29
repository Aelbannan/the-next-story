#include "gmk/ReinforcePoint.h"

#include "CharaTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EventHookList.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/Color.h"
#include "atn/MatrixUtil.h"

namespace gmk {

ReinforcePoint* ReinforcePoint::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) ReinforcePoint(parent, point);
    }
    return 0;
}

bool ReinforcePoint::Query() {
    if (CheckCommonState() == 0) {
        int state = 1;
        if ((mPoint->mIntParams[2] & START_ACTIVE) == START_ACTIVE) {
            state = 2;
        }
        ScriptParam param(state);
        ScriptTrigger(&param);
        return true;
    }
    return false;
}

void ReinforcePoint::Start() {
    mPosition = mPoint->mPosition;
    mRotation.y = mPoint->mRotationY;
    switch (mPoint->mIntParams[0]) {
        case 2:
            mChara = EnemyManager::instance_->FindByScriptId(mPoint->mIntParams[1]);
            break;
        case 3:
            mChara = PlayerManager::instance_->FindByScriptId(mPoint->mIntParams[1]);
            break;
    }
    if (mChara != 0) {
        mChara->SetFlag(CharaTask::CHARA_FLAG_REINFORCE);
    }
    mReinforceRequest = (mPoint->mIntParams[2] & START_REQUEST) != 0;
}

void ReinforcePoint::Execute() {
    if (mChara == 0 || mChara->GetRemote() || !IsActive()) {
        if (mChara != 0 && mChara->CheckFlag(CharaTask::CHARA_FLAG_REINFORCE)) {
            mChara->ClearFlag(CharaTask::CHARA_FLAG_REINFORCE);
        }
        return;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_EVENT) {
        return;
    }
    if (mChara->IsDead() && mIsDeadCounted == 0) {
        mIsDeadCounted = 1;
        mDeadCount++;
    }
    if (mPoint->mIntParams[5] > 0 && mReinforceCount >= mPoint->mIntParams[5]) {
        mReinforceCount = 0;
        ScriptParam param(1);
        ScriptTrigger(&param);
        return;
    }
    if (mChara->GetDeadDone()) {
        mReinforceRequest = 0;
        if (mReinforceTimer > 0 || mPoint->mIntParams[3] <= 0) {
            mReinforceTimer--;
            if (mReinforceTimer <= 0) {
                if (mChara->mFreezeFrame >= 30 || !mChara->IsFreezeTask()) {
                    mReinforceRequest = 1;
                } else {
                    mReinforceTimer = 1;
                }
            }
        } else {
            mReinforceTimer = mPoint->mIntParams[3];
        }
    }
    if (mReinforceRequest != 0) {
        mReinforceRequest = 0;
        mIsDeadCounted = 0;
        bool changed = false;
        mChara->SetDeadDone(0);
        mChara->GetModel()->SetColor(atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
        if (mState == 3) {
            if (!mChara->CheckFlag(CharaTask::CHARA_FLAG_REINFORCE_LEVEL)) {
                mChara->SetFlag(CharaTask::CHARA_FLAG_REINFORCE_LEVEL);
                mChara->GetStatus()->mGrowth.mLv += 8.0f;
                changed = true;
            }
        } else {
            if (mChara->CheckFlag(CharaTask::CHARA_FLAG_REINFORCE_LEVEL)) {
                mChara->ClearFlag(CharaTask::CHARA_FLAG_REINFORCE_LEVEL);
                mChara->GetStatus()->mGrowth.mLv -= 8.0f;
                changed = true;
            }
        }
        if (Config::instance_->mCurrentLevel == Config::LEVEL_VERY_HARD && mChara->IsSummoned()) {
            if (!mChara->CheckFlag(CharaTask::CHARA_FLAG_BOSS_LEVEL)) {
                mChara->SetFlag(CharaTask::CHARA_FLAG_BOSS_LEVEL);
                mChara->GetStatus()->mGrowth.mLv +=
                    Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mLevelAddBoss;
                mChara->GetStatus()->mGrowth.mAtk += 1000.0f;
                mChara->GetStatus()->mGrowth.mMAtk += 1000.0f;
                changed = true;
            }
        } else {
            if (mChara->CheckFlag(CharaTask::CHARA_FLAG_BOSS_LEVEL)) {
                mChara->ClearFlag(CharaTask::CHARA_FLAG_BOSS_LEVEL);
                mChara->GetStatus()->mGrowth.mLv -=
                    Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mLevelAddBoss;
                mChara->GetStatus()->mGrowth.mAtk -= 1000.0f;
                mChara->GetStatus()->mGrowth.mMAtk -= 1000.0f;
                changed = true;
            }
        }
        if (changed) {
            mChara->GetStatus()->CalcNakedParam();
            mChara->GetStatus()->CalcBaseParam();
        }
        mChara->Activate();
        mChara->SetTaskPause(0);
        if (mChara->IsInactive()) {
            mChara->mInactive = 0;
        }
        mChara->GetStatus()->ResetHpMp();
        mChara->GetStatus()->mLife = mChara->GetStatus()->mBaseParam.mMaxLife;
        mChara->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
        mChara->ClearAiAction(0, 1, 1, 1);
        mChara->GetAIData()->ClearScriptData();
        atn::Vector3 offset(0.0f, 0.0f, mPoint->mFloatParams[0]);
        offset.Transform(atn::RotMatrixY(mPoint->mRotationY));
        mChara->SetPosition(mPoint->mPosition - offset);
        mChara->SetRotation(atn::Vector3(0.0f, mPoint->mRotationY, 0.0f));
        if (mPoint->mIntParams[4] == 0) {
            mChara->StartAppear(mPosition - offset, offset);
        } else if (mPoint->mIntParams[4] == 2) {
            PlayerTask* target;
            if (mPoint->mIntParams[6] <= 0) {
                target = PlayerManager::instance_->GetCharaTop();
            } else {
                target = PlayerManager::instance_->FindByScriptId(mPoint->mIntParams[6]);
            }
            if (target != 0) {
                mChara->StartJumpAt(mPosition, target);
            }
        } else if (mPoint->mIntParams[4] == 3) {
            atn::Vector3 start = mPoint->mPosition;
            atn::Vector3 end = mPoint->mPosition;
            const gs::WarpPoint* point = 0;
            if (GameTask::instance_->GetCurrentScene() != 0) {
                point = GameTask::instance_->GetCurrentScene()->FindPoint(mPoint->mIntParams[6]);
            }
            if (point != 0) {
                start = point->mPosition;
            }
            offset = end - start;
            mChara->StartAppear(start, offset);
        } else {
            mChara->StartAppearEnd(MOTION_ID::CH_APA01, 1.0f);
        }
        mChara->Update();
        mReinforceCount++;
        if (GameUI::instance_ != 0 && mState == 3) {
            GameUI::instance_->StartCenterMessage(GameUI::NOTICE_STRONG_ENEMY, 30, 0);
        }
        EventHookList::GetInstance()->Call(EventHookList::EVENT_REINFORCE, this, mChara);
    }
}

int ReinforcePoint::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    int state = param->mState;
    if (state >= 1 && state <= 3) {
        mState = state;
        if (mChara != 0) {
            if (state >= 2) {
                mChara->SetFlag(CharaTask::CHARA_FLAG_REINFORCE);
            } else {
                mChara->ClearFlag(CharaTask::CHARA_FLAG_REINFORCE);
            }
        }
    }
    return mState;
}

bool ReinforcePoint::IsActive() {
    return mState >= 2 && mPoint->mEnable != 0;
}

int ReinforcePoint::GetInfo(int kind) {
    switch (kind) {
        case 0:
            return mDeadCount;
        case 9:
            if (mChara != 0) {
                return mChara->GetScriptId();
            }
            return 0;
        default:
            return 0;
    }
}

ReinforcePoint::~ReinforcePoint() {}

}  // namespace gmk
