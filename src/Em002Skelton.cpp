#include "Em002Skelton.h"

#include <string.h>

#include "ApplySkill.h"
#include "GimmickCommon.h"
#include "atn/EffectManager.h"
#include "db/CharaParam.h"
#include "db/Skill.h"

Em002Skelton::Em002Skelton(atn::Task* parent, int charaId)
    : EnemyTask(parent, charaId), mRestLife(0), mReviveWait(0), mUnk14D0(0) {
    mUc001Efp.LoadRequest("/effect/ef_uc001.efp");
    mCm009Efp.LoadRequest("/effect/ef_cm009.efp");
}

Em002Skelton::~Em002Skelton() {}

bool Em002Skelton::Query() {
    bool result = true;
    if (IsLoading()) {
        result = false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        result = false;
    }
    if (result) {
        mRestLife = mParam->mMaxLife;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        mUseAttackedSpecial = 1;
    }
    return result;
}

void Em002Skelton::DamageReaction(AttackInfo& info) {
    if (info.mAttacker != 0 && strcmp(info.mAttacker->GetCharaIdName(), "ch3004_01") == 0) {
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mCm009Efp, &mModel, 1.0f);
        SetDead();
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mDeadDone = 1;
        mRestLife = mParam->mMaxLife;
        Deactivate();
        return;
    }
    if (mCtrlMode != CONTROL_MODE_AI) {
        ClearAiAction(0, 1, 1, 1);
    }
    if (IsDead()) {
        if (mCtrlMode != CONTROL_MODE_PROGRAM || mCtrlModeSub != CTRL_SUB_FALL_DEAD) {
            StartKnockdown(info.mDirection * 5.0f, MOTION_ID::CH_DDA00A, 0);
        }
        Die();
    }
    if (IsLiving() && !mStatus.CheckCondition(CharaStatus::COND_STONE) &&
        mAIData.mPick.mState >= PickData::STATE_WATCH) {
        if (info.mAttacker != 0 && info.mAttacker->GetAttractHate()) {
            mAIData.mPick.SetState(this, PickData::STATE_FOUND);
        } else if (mAIData.mPick.mWarpPointId >= 0 && mAIData.mPick.mState >= PickData::STATE_WATCH) {
            if (info.mKind == AttackInfo::KIND_BULLET) {
                mAIData.mPick.SetState(this, PickData::STATE_APPROACH);
            } else {
                mAIData.mPick.SetState(this, PickData::STATE_FOUND);
            }
        }
    }
}

void Em002Skelton::ControlDeadNpc() {
    if (!IsControlEnd()) {
        ControlAction();
        if (mCtrlModeSub == CTRL_SUB_FALL_DEAD) {
            mRestLife = 0;
        }
        return;
    }
    if (mRestLife > 0) {
        mModel.SetMotionSpeed(0, 0.0f);
        mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
        if (mReviveWait < 0) {
            Battle::ApplyResult result;
            Battle::ApplySkillChara(&result, db::GetSkill(db::SKILL_ID_REVIVAL_SKELETON), this, this, 0,
                                    Battle::gNullFactor, 0, 0);
            mRestLife--;
        }
        mReviveWait--;
    } else {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mInactive = 1;
            UpdateDeadTime();
        } else {
            mDeadDone = 1;
            mRestLife = mParam->mMaxLife;
            Deactivate();
            NotifyDefeat();
        }
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }
}

void Em002Skelton::SetDead() {
    CharaTask::SetDead();
    if (mType == TYPE_ENEMY) {
        mDeadTime = 30;
    }
    mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
}
