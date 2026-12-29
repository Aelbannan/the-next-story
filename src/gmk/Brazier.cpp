#include "gmk/Brazier.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "EventHookList.h"
#include "GameTask.h"
#include "GameUI.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/Sphere.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include "db/Skill.h"

namespace gmk {

namespace {
// 0x807528E0, name descriptive: sounds of the rolling and of the breaking
const char* const sBrazierSe[] = {
    "SE_DGCOM_004",
    "SE_DGCOM_005",
};
}  // namespace

Brazier* Brazier::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Brazier(parent, id, no);
    }
    return 0;
}

Brazier* Brazier::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        Brazier* gimmick = new (MEMORY_TAG_12, "", "", 0) Brazier(parent, point->mGimmickId, point->mNo);
        if (gimmick != 0) {
            gimmick->SetPosition(point->mPosition);
            gimmick->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
            gimmick->SetScale(atn::Vector3(1.0f, 1.0f, 1.0f));
            gimmick->mPoint = point;
        }
        return gimmick;
    }
    return 0;
}

Brazier::Brazier(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(8, 0x20),
      mModelCrush(8, 0x20),
      mRollDirection(0.0f, 0.0f, 0.0f),
      mRollSpeed(0.0f),
      mRadius(3.0f),
      mExplodeSkill(0),
      mResetTime(0),
      mResetTimer(-1),
      mPoint(0),
      mIsEnabled(1) {
    mState = STATE_INIT;
    mColli.SetFlags(atn::ColliBase::FLAG_GIMMICK);
    mColli.SetOwner(this);
    mHelpAction = GameUI::IconInfo::ICON_TALK;
    mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_NONE;
}

Brazier::~Brazier() {}

bool Brazier::Query() {
    return CheckCommonState() == 0;
}

inline bool Brazier::CheckCrush() {
    atn::Vector3 dir;
    dir = mRollDirection;
    dir.y = 0.0f;
    atn::Vector3 start = mPosition + dir * mRadius;
    start.y += mRadius;
    if (atn::ColliList::instance_->FindSphereHitPosition(0, start, atn::constant::VEC3_ZERO, 0.5f * mRadius,
                                                         atn::ColliList::QUERY_NO_CHARA, 0,
                                            0) != 0) {
        return true;
    }
    if (atn::ColliList::instance_->FindSphereHitPosition(0, mPosition, atn::constant::VEC3_ZERO, 2.5f * mRadius,
                                                         atn::ColliList::QUERY_ONLY_CHARA, 0,
                                            0) != 0) {
        return true;
    }
    return false;
}

void Brazier::Execute() {
    if (mPoint != 0) {
        if (mIsEnabled != mPoint->mEnable) {
            if (mIsEnabled != 0) {
                mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                atn::EffectManager::instance_->GroupClear(this, 1, 0);
            } else {
                Start();
            }
            mIsEnabled = mPoint->mEnable;
        }
        if (mPoint->mEnable == 0) {
            return;
        }
    }
    if (mState == STATE_INIT) {
        Start();
    } else if (mState == STATE_ROLL_REQUEST) {
        GimmickDamageParam param;
        memset(&param, 0, sizeof(param));
        param.mDamage = 0;
        param.mDirection = atn::Vector3(0.0f, 0.0f, 1.0f);
        Damaged(&param);
    }
    UpdateRoll();
    Update(mModel, 1);
    Update(mModelCrush, 1);
    switch (mState) {
    case STATE_ROLL_START:
    case STATE_ROLL: {
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mRollSound.GetCore() != 0) {
            mRollSound.SetPosition(mPosition);
        }
        if (mState == STATE_ROLL_START && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mState = STATE_ROLL;
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 1, 0, 0.1f, 1);
        }
        if (CheckCrush()) {
            ScriptParam param(STATE_CRUSHED);
            ScriptTrigger(&param);
        }
        break;
    }
    case STATE_CRUSHED:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (CanReset()) {
            Start();
        }
        break;
    }
    mColli.SetMatrix(mModel.GetMatrix());
}

void Brazier::Draw() {
    if (mPoint != 0 && mPoint->mEnable == 0) {
        return;
    }
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
    if (Config::instance_->mDrawCollision != 0) {
        atn::Vector3 pos(mPosition);
        pos.y += mRadius;
        atn::Vector3 dir;
        dir = mRollDirection;
        dir.y = 0.0f;
        atn::DrawHelper::instance_->DrawLineSphere(pos, mRadius, 0.0f, 0xFFFFFF00);
        atn::DrawHelper::instance_->DrawLineSphere(pos + dir * mRadius, 0.5f * mRadius, 0.0f, 0xFFFFFF00);
    }
}

bool Brazier::IsLoadingResource() {
    bool isLoading = false;
    if (mModel.IsLoading() || mModelCrush.IsLoading()) {
        isLoading = true;
    }
    if (mColli.IsLoading()) {
        isLoading = true;
    }
    if (mEfp.IsLoading() || mEfpRoll.IsLoading() || mEfpCrush.IsLoading()) {
        isLoading = true;
    }
    return isLoading;
}

void Brazier::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        char name[256];
        if (strcmp(token, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
        } else if (strcmp(token, "MODEL_CRUSH") == 0) {
            mModelCrush.LoadRequest(csv.GetNextCell(), 0);
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(name, csv.GetNextCell());
            int motionId = db::GetMotionIdFromMotionName(csv.GetNextCell());
            if (motionId != 2) {
                mModel.LoadMotion(motionId, name);
            } else {
                mModelCrush.LoadMotion(motionId, name);
            }
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
            mColli.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP") == 0) {
            mEfp.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP_ROLL") == 0) {
            mEfpRoll.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP_CRUSH") == 0) {
            mEfpCrush.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "PARAM") == 0) {
            mRollSpeed = atn::atof(csv.GetNextCell());
            mRadius = atn::atof(csv.GetNextCell());
            mExplodeSkill = atoi(csv.GetNextCell());
            mResetTime = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void Brazier::Start() {
    ClearCommands();
    ScriptParam param(STATE_SET);
    if (mPoint != 0 && mPoint->mIntParams[0] != 0) {
        param.mState = STATE_SET_SCENE;
    }
    ScriptTrigger(&param);
}

int Brazier::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_SET:
    case STATE_SET_SCENE:
        mPosition = mPoint != 0 ? mPoint->mPosition : atn::constant::VEC3_ZERO;
        mRotation = atn::Vector3(0.0f, mPoint != 0 ? mPoint->mRotationY : 0.0f, 0.0f);
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModelCrush.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 1.0f, 0, 1, 0.1f, 1);
        Update(mModel, 1);
        Update(mModelCrush, 1);
        UpdateMotion(&mModel);
        UpdateMotion(&mModelCrush);
        mModel.SetMotionFrame(0, 0.0f);
        mModelCrush.SetMotionFrame(0, 0.0f);
        mColli.SetMatrix(mModel.GetMatrix());
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        atn::EffectManager::instance_->GroupClear(this, 1, 0);
        atn::eff::nbEffGroup(this, 1);
        atn::EffectManager::instance_->PlayEfp(mEfp, &mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        break;
    case STATE_ROLL_START:
    case STATE_ROLL: {
        mRollDirection = param->mPosition;
        if (!(atn::Abs(mRollDirection.GetSquareLength()) < FLT_EPSILON)) {
            mRollDirection.Normalize();
        } else {
            mRollDirection.Set(0.0f, 0.0f, 1.0f);
        }
        mRotation.y = atn::GetRotationFromDirection(mRollDirection).y;
        if (param->mState == STATE_ROLL_START) {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 0, 0, 0.1f, 1);
        } else {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 1, 0, 0.1f, 1);
        }
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        atn::EffectManager::instance_->GroupClear(this, 1, 1);
        atn::eff::nbEffGroup(this, 1);
        atn::EffectManager::instance_->PlayEfp(mEfpRoll, &mModel, 1.0f);
        mRollSound = atn::SE::Play(sBrazierSe[0], mPosition, 1.0f, 0, -1);
        break;
    }
    case STATE_CRUSHED: {
        mModelCrush.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 0.0f, 0, 0, 0.1f, 1);
        mModelCrush.SetMotionSpeed(0, 1.0f);
        atn::EffectManager::instance_->GroupClear(this, 1, 1);
        atn::eff::nbEffGroup(this, 1);
        atn::EffectManager::instance_->PlayEfp(mEfpCrush, &mModelCrush, 1.0f);
        mRollSound.Stop(0, 0);
        atn::SE::Play(sBrazierSe[1], mPosition, 1.0f, 0, -1);
        CharaTask* attacker = 0;
        if (PlayerManager::instance_ != 0) {
            attacker = PlayerManager::instance_->GetCharaTop();
        }
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->SetDisableSP(1);
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(attacker, db::GetSkill(mExplodeSkill), battle->GetHitId(), mPosition, mRotation, 4.0f, 0,
                            30, -1, -1, 1.0f);
            BattleTask::instance_->SetDisableSP(0);
        }
        mResetTimer = mResetTime;
        break;
    }
    }
    mState = param->mState;
    EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, this, param);
    return mState;
}

int Brazier::Damaged(GimmickDamageParam* param) {
    if (param == 0) {
        return 0;
    }
    if (mPoint != 0 && mPoint->mEnable == 0) {
        return 0;
    }
    if (mState == STATE_SET_SCENE) {
        return 0;
    }
    atn::Vector3 dir(param->mDirection);
    dir.y = 0.0f;
    if (!(atn::Abs(dir.GetSquareLength()) < FLT_EPSILON) && mState < STATE_CRUSHED) {
        ScriptParam scriptParam(STATE_ROLL_START);
        scriptParam.mPosition = dir;
        ScriptTrigger(&scriptParam);
        return 1;
    }
    return 0;
}

void Brazier::UpdateRoll() {
    if (mState != STATE_ROLL_START && mState != STATE_ROLL) {
        return;
    }
    mPosition += mRollDirection * mRollSpeed;
    atn::ColliResult entry;
    atn::Sphere sphere;
    sphere.mCenter = mPosition;
    sphere.mCenter.y += mRadius;
    sphere.mRadius = mRadius;
    if (atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, mRollDirection, sphere.mRadius, 0, 0,
                                                 0) != 0) {
        mRollDirection.y = 0.0f;
    } else {
        mRollDirection.y += Config::instance_->GetGravity();
    }
    mPosition = entry.mPosition;
    mPosition.y -= mRadius;
    if (mPoint == 0) {
        mPosition.y = 0.0f;
    }
}

bool Brazier::CanReset() {
    if (GameTask::Order() == 0) {
        return false;
    }
    if (mResetTime <= 0) {
        return false;
    }
    if (mResetTimer > 0) {
        mResetTimer--;
        return false;
    }
    atn::Sphere sphere;
    atn::Vector3 pos(mPosition);
    // BUG: mPoint is 0 here for a brazier of the SetTask with an id.
    atn::Vector3 pointPos(mPoint->mPosition);
    float dist = 10.0f;
    const atn::Frustum& frustum = GameTask::Order()->GetCamera().mCamera.GetFrustum();
    sphere.mCenter = pos;
    sphere.mRadius = dist;
    if (frustum.IsInside(sphere) != 0) {
        return false;
    }
    sphere.mCenter = pointPos;
    sphere.mRadius = dist;
    if (frustum.IsInside(sphere) != 0) {
        return false;
    }
    if (PlayerManager::instance_ != 0) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->IsFreezeTask()) {
                continue;
            }
            if ((pos - player->GetPosition()).GetSquareLength() < dist * dist) {
                return false;
            }
            if ((pointPos - player->GetPosition()).GetSquareLength() < dist * dist) {
                return false;
            }
        }
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (!enemy->IsLiving()) {
                continue;
            }
            if ((pos - enemy->GetPosition()).GetSquareLength() < dist * dist) {
                return false;
            }
            if ((pointPos - enemy->GetPosition()).GetSquareLength() < dist * dist) {
                return false;
            }
        }
    }
    if (MP::Manager2::instance_ != 0) {
        for (int i = 0; i < MP::Manager2::instance_->GetPlayerNum(); i++) {
            MP::PlayerInfo* player = MP::Manager2::instance_->GetPlayer(i);
            if (player == 0) {
                continue;
            }
            CharaTask* chara = player->mChara;
            if (chara == 0 || player->mValid == 0) {
                continue;
            }
            if ((pos - chara->GetPosition()).GetSquareLength() < dist * dist) {
                return false;
            }
            if ((pointPos - chara->GetPosition()).GetSquareLength() < dist * dist) {
                return false;
            }
        }
    }
    return true;
}

bool Brazier::IsActive() {
    return (mPoint == 0 || mPoint->mEnable != 0) && mState == STATE_SET;
}

atn::Model* Brazier::GetCurrentModel() {
    if (mState != STATE_CRUSHED) {
        return &mModel;
    }
    return &mModelCrush;
}

}  // namespace gmk
