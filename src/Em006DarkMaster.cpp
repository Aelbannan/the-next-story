#include "Em006DarkMaster.h"

#include <float.h>
#include <math.h>
#include <stdio.h>

#include "AIManager.h"
#include "BattleTask.h"
#include "Em312DarkServant.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "db/CharaParam.h"
#include "gs/NpcSetPoint.h"

Em006DarkMaster::Em006DarkMaster(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mActiveServantCount(0) {
    mCharaFlags |= CHARA_FLAG_NO_ATTRACT_HATE;
    char name[0x100];
    char path[0x100];
    // Both texts end with two zeros in the pool, here and in the same constructor of the other special enemies.
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_em006_00_00.csv\0");
    }
    mDbFile.LoadRequest(path);
}

Em006DarkMaster::~Em006DarkMaster() {}

bool Em006DarkMaster::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mDbFile.IsLoading()) {
        return false;
    }
    unsigned int size = mDbFile.GetSize();
    ReadTextFile(mDbFile.GetBuffer(), size);
    if (mGimmick != 0) {
        mGimmick->SetTaskPause(0);
        mGimmick->FreezeTask();
    }
    mShowHateLine = 0;
    mServants.clear();
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (enemy->GetSpecialType() == TYPE_EM312) {
            Em312DarkServant* servant = static_cast<Em312DarkServant*>(enemy);
            mServants.push_back(servant);
        }
    }
    StartIdle();
    return true;
}

void Em006DarkMaster::ReadTextFile(const char* str, unsigned int len) {
    atn::Csv csv(str, len);
    do {
        csv.GetNextCell();
    } while (csv.NextLine());
}

void Em006DarkMaster::Execute() {
    if (!mRemote || !IsLiving()) {
        UpdateActionMode();
        CountServants();
    }
    UpdateStatus();
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
}

void Em006DarkMaster::CountServants() {
    if (IsLiving()) {
        mActiveServantCount = 0;
        if (EnemyManager::instance_ != 0) {
            for (unsigned int i = 0; i < mServants.size(); i++) {
                Em312DarkServant* servant = mServants[i];
                if (servant->mMaster == this && servant->IsLiving() && !servant->IsDamageCountMax()) {
                    mActiveServantCount++;
                }
            }
            if (mActionMode != ACTION_MODE_DOWN && mActiveServantCount <= 0) {
                SetActionMode(ACTION_MODE_DOWN);
            }
        }
    }
}

void Em006DarkMaster::Draw() {
    DrawRegister();
}

int Em006DarkMaster::PreDamaged(AttackInfo& info) {
    if (mActionMode == ACTION_MODE_DOWN && info.mAttacker != 0 &&
        db::GetPlayerTypeFromCharaId(info.mAttacker->GetCharaId()) == db::PLAYER_TYPE_ELZA) {
        return true;
    }
    if (info.mSkill != 0) {
        if (info.mSkill->mCondition.Check(CharaStatus::COND_SILENCE) ||
            (info.mAttacker != 0 && info.mAttacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_SILENCE) != 0)) {
            mStatus.ApplyDamage(0, 4, info.mSkill);
        }
    }
    info.mForce = atn::constant::VEC3_ZERO;
    info.mIsGuarded = 0;
    info.mIsPopupShown = 0;
    info.mResult.mAmount = 0;
    info.mIsHateAdded = 0;
    info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
    DamagedSub(info);
    return false;
}

void Em006DarkMaster::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        SetActionMode(ACTION_MODE_DEAD);
    } else if (mActionMode != ACTION_MODE_DOWN ||
               (info.mAttacker != 0 &&
                db::GetPlayerTypeFromCharaId(info.mAttacker->GetCharaId()) == db::PLAYER_TYPE_ELZA)) {
        if (mActionMode == ACTION_MODE_DOWN) {
            for (unsigned int i = 0; i < mServants.size(); i++) {
                Em312DarkServant* servant = mServants[i];
                if (servant->mMaster == this && servant->IsLiving() && servant->IsDamageCountMax()) {
                    servant->RecoverFromDown();
                }
            }
            mStatus.SetConditionChange(CharaStatus::COND_SILENCE, 0, 1, 0, 0, 0, 1);
        }
        if (mStatus.IsSilence()) {
            for (unsigned int i = 0; i < mServants.size(); i++) {
                Em312DarkServant* servant = mServants[i];
                if (servant->mMaster == this && servant->IsLiving()) {
                    servant->StartDownMode();
                }
            }
        }
        SetActionMode(ACTION_MODE_WARP);
    } else if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayWarpEfp(this, &mModel);
    }
}

void Em006DarkMaster::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_IDLE);
}

void Em006DarkMaster::SetActionMode(int mode) {
    if (mRemote) {
        return;
    }
    int prevMode = mActionMode;
    mAction.Clear();
    mActionMode = mode;
    switch (mode) {
    case ACTION_MODE_IDLE:
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_BATTLE:
        PlayMotion(MOTION_ID::CH_SKM00A, 1.0f, 0.0f, 1, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_WARP: {
        PlayMotion(MOTION_ID::CH_AVA02, 1.0f, 0.0f, 0, 1);
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->PlayWarpEfp(this, &mModel);
        }
        const GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
        int no = AIManager::Instance()->FindMovePointInDirection(mPosition, (float)M_PI + mRotation.y, mAIData.mAreaID,
                                                                 240.0f, 100.0f, 200.0f, 0, -1, 0, GetColliMask(), 1);
        if (no <= 0) {
            no = AIManager::Instance()->FindMovePointInDirection(mPosition, (float)M_PI + mRotation.y, mAIData.mAreaID,
                                                                 240.0f, 30.0f, 200.0f, 0, -1, 0, GetColliMask(), 1);
        }
        if (no <= 0) {
            no = AIManager::Instance()->FindMovePointInDirection(mPosition, (float)M_PI + mRotation.y, mAIData.mAreaID,
                                                                 360.0f, 30.0f, 100.0f, 0, -1, 0, GetColliMask(), 1);
        }
        if (no > 0) {
            mWarpPosition = scene->GetRandomMovePosition(no);
        } else {
            mWarpPosition = mPosition;
        }
        mAction.mEnableControlMotion = 0;
        break;
    }
    case ACTION_MODE_DOWN:
        PlayMotion(MOTION_ID::CH_DMA09A, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_DEAD:
        if (IsDead() && prevMode != ACTION_MODE_DEAD) {
            SetDead();
        }
        mAction.mEnableControlMotion = 0;
        break;
    }
}

void Em006DarkMaster::UpdateActionMode() {
    mAction.mTimer++;
    if (IsLiving() && mActionMode != ACTION_MODE_IDLE && !CanFight()) {
        SetActionMode(ACTION_MODE_IDLE);
    }
    switch (mActionMode) {
    case ACTION_MODE_IDLE:
        if (mCtrlMode == CONTROL_MODE_AI && CanFight()) {
            SetActionMode(ACTION_MODE_BATTLE);
        }
        UpdateAction();
        break;
    case ACTION_MODE_BATTLE:
        UpdateAction();
        break;
    case ACTION_MODE_WARP:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_IDLE);
        }
        UpdateAction();
        break;
    case ACTION_MODE_DOWN:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_IDLE);
        }
        UpdateAction();
        break;
    case ACTION_MODE_DEAD:
        UpdateDead();
        break;
    default:
        SetActionMode(ACTION_MODE_IDLE);
        break;
    }
}

void Em006DarkMaster::UpdateAction() {
    float distance = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
        case ACTION_MODE_IDLE:
            mAction.mIsEnd = 1;
            break;
        case ACTION_MODE_BATTLE:
            mAction.mIsEnd = 1;
            break;
        case ACTION_MODE_WARP: {
            float frame = mModel.GetMotionFrame(0);
            if (mAction.mState == 0) {
                if (frame > mModel.GetMotionEndFrame(0)) {
                    atn::SE::Play("SE_SP014_001", mPosition, 1.0f, 0, -1);
                    mPosition = mWarpPosition;
                    if (mAIData.mTarget != 0) {
                        atn::Vector3 toTarget = mAIData.mTarget->GetPosition() - mPosition;
                        if (!(fabsf(toTarget.GetSquareLength()) < FLT_EPSILON)) {
                            toTarget.Normalize();
                        }
                        mRotation = atn::GetRotationFromDirection(toTarget);
                    }
                    mModel.SetMotion(0, MOTION_ID::CH_AVA02, 0.0f, 0, 0, 0.1f, 1);
                    if (BattleTask::instance_ != 0) {
                        BattleTask::instance_->PlayWarpEfp(this, &mModel);
                    }
                    mAction.mState++;
                    return;
                }
            } else if (frame > mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            break;
        }
        case ACTION_MODE_DOWN: {
            float frame = mModel.GetMotionFrame(0);
            if (mAction.mState == 0 && frame >= mModel.GetMotionEndFrame(0)) {
                mAction.mState++;
                mModel.SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
            }
            break;
        }
        }
    } else {
        UpdateAutoMove();
        return;
    }
    MoveWithTurn(distance, rotation, mMoveSpeed * speed, 0);
}
