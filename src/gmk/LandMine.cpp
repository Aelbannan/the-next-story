#include "gmk/LandMine.h"
#include "BattleTask.h"
#include "Config.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/SE.h"
#include "atn/SoundHandle.h"
#include "atn/StringUtil.h"
#include "db/Database.h"

#include <string.h>


namespace gmk {

LandMine* LandMine::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) LandMine(parent, point);
    }
    return 0;
}

LandMine::~LandMine() {}

bool LandMine::IsLoadingResource() {
    if (mModel.IsLoading()) {
        return true;
    }
    if (mEfp.IsLoading() || mWaitEfp.IsLoading()) {
        return true;
    }
    return false;
}

void LandMine::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "EFP") == 0) {
                mEfp.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "EFP_WAIT") == 0) {
                mWaitEfp.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
                ReadModelAttributes(&mModel, &csv);
                mHasModel = 1;
            } else if (strcmp(token, "COLLI_RADIUS") == 0) {
                mColliRadius = atn::atof(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

bool LandMine::Query() {
    if (CheckCommonState() == 0) {
        mState = STATE_OFF;
        return true;
    }
    return false;
}

void LandMine::Start() {
    mPosition = mPoint->mPosition;
    mRotation.Set(0.0f, mPoint->mRotationY, 0.0f);
    mTriggerRadius = mPoint->mFloatParams[0];
    mSkillId = mPoint->mIntParams[1];
    atn::Sphere shape;
    shape.mCenter = mPosition;
    shape.mRadius = mColliRadius;
    mColli.SetShape(shape);
    mColli.SetFlags(atn::ColliBase::FLAG_GIMMICK);
    mColli.SetOwner(this);
}

void LandMine::Execute() {
    if (mState == STATE_OFF) {
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        return;
    }
    switch (mState) {
    case STATE_READY:
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                player->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHARGE_ATTACK) {
                continue;
            }
            atn::Vector3 diff = player->GetPosition() - mPosition;
            if (diff.GetSquareLength() < mTriggerRadius * mTriggerRadius) {
                GimmickDamageParam param;
                memset(&param, 0, sizeof(param));
                param.mDamage = 3;
                Damaged(&param);
                break;
            }
        }
        break;
    case STATE_EXPLODED:
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mTimer++;
        if (mTimer > mPoint->mIntParams[0]) {
            mTimer = 0;
            mState = STATE_READY;
        }
        break;
    }
    if (mHasModel != 0) {
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
    }
}

void LandMine::Draw() {
    if (mState == STATE_READY && Config::instance_->mDrawMap != 0 && mHasModel != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

int LandMine::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    switch (mState) {
    case STATE_OFF:
    case STATE_EXPLODED:
        if (mHasModel != 0 && mWaitEfp.mCore != 0 && atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
        }
        break;
    case STATE_READY:
        if (mHasModel != 0 && mWaitEfp.mCore != 0 && atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mWaitEfp, &mModel, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        break;
    }
    return mState;
}

int LandMine::Damaged(GimmickDamageParam* param) {
    if (param == 0) {
        return 0;
    }
    if (mState == STATE_READY) {
        const db::Skill* skill = db::GetSkill(mSkillId);
        if (skill != 0) {
            BattleTask::instance_->Explode(0, skill, BattleTask::instance_->GetHitId(), mPosition, mRotation, 6.0f, 0,
                                           30, -1, 2, 1.0f);
            atn::SE::Play("SE_DG011_004_2", mPosition, 1.0f, 0, -1);
            mTimer = 0;
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->GroupClear(this, 0, 1);
            }
            mState = STATE_EXPLODED;
        }
    }
    return 0;
}

bool LandMine::IsActive() {
    bool result = false;
    if (mState == STATE_READY && mPoint->mEnable != 0) {
        result = true;
    }
    return result;
}

atn::Vector3 LandMine::GetCenterPosition() const {
    return mColli.GetCenter();
}

atn::Model* LandMine::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
