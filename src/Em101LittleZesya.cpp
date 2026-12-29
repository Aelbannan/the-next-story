#include "Em101LittleZesya.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Em101ElderZesya.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "HomingBullet.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "chr/ControlDive.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em101LittleZesya::GetWarpPosition(const CharaTask* target, atn::Vector3& position, float& angle) {
    if (target == 0) {
        return;
    }
    int no = GameTask::instance_->GetCurrentScene()->FindMovePoint(target->GetPosition(), 0, 0, 0, -1.0f, 1);
    position = GameTask::instance_->GetCurrentScene()->mMovePointList[no - 1].mPosition;
    angle = atn::GetRotationFromDirection(target->GetPosition() - position).y;
    atn::Vector3 difference = position - target->GetPosition();
    difference.y = 0.0f;
    if (difference.GetLength() > 40.0f) {
        position = target->GetPosition() + difference.GetNormalize() * 40.0f;
        atn::ColliResult entry;
        atn::Vector3 end = atn::Vector3(0.0f, -500.0f, 0.0f) + position;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, position, end, atn::ColliList::QUERY_NO_CHARA,
                                                      &mColliCapsule, 0)) {
            position = entry.mPosition;
        }
    }
}

inline void Em101LittleZesya::ResetAction(int mode) {
    mActionTimer = 0;
    mActionState = 0;
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em101LittleZesya::EndAction() {
    ResetAction(ACTION_MODE_NORMAL);
    atn::EffectManager::instance_->GroupClear(this, 500, 1);
    atn::EffectManager::instance_->GroupClear(this, 0x66, 1);
}

inline void Em101LittleZesya::StartAttack() {
    mActionTimer = 0;
    mActionState = 0;
    mActionMode = ACTION_MODE_ATTACK;
    StartAttackFront(db::GetSkill(db::SKILL_ID_MELEE));
    mHitCount = 0;
    atn::Vector3 direction = mTarget->GetPosition() - mPosition;
    direction.Normalize();
    mRotation.y = atn::GetRotationFromDirection(direction).y;
}

inline void Em101LittleZesya::StartSlash() {
    ResetAction(ACTION_MODE_WARP_SLASH);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK02A, 1.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionFrame(0, 0.0f);
    GetWarpPosition(mTarget, mWarpPosition, mWarpRotationY);
    mPosition = mWarpPosition;
    mRotation.y = mWarpRotationY;
    mActionMotionFrame = 0.0f;
}

inline void Em101LittleZesya::StartWarp() {
    ResetAction(ACTION_MODE_WARP);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_GDT00, 0.0f, 1, 0, 0.1f, 1);
    atn::eff::nbEffGroup(this, 0x65);
    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
}

inline void Em101LittleZesya::StartWarpSlash() {
    StartWarp();
    mAfterWarpAction = AFTER_WARP_SLASH;
}

inline void Em101LittleZesya::StartAppear() {
    ResetAction(ACTION_MODE_APPEAR);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_GDT00, 0.0f, 1, 0, 0.1f, 1);
    if (mWaitPoint != 0) {
        mPosition = mWaitPoint->mPosition;
        mRotation.y = mWaitPoint->mRotationY;
    }
    atn::eff::nbEffGroup(this, 0x65);
    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
}

inline void Em101LittleZesya::StartRecover() {
    ResetAction(ACTION_MODE_RECOVER);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_GDT00, 0.0f, 1, 0, 0.1f, 1);
    atn::eff::nbEffGroup(this, 500);
    atn::EffectManager::instance_->PlayEfp(mCm00200Efp, &mModel, 1.0f);
}

inline void Em101LittleZesya::StartShot() {
    ResetAction(ACTION_MODE_LIGHT_SWORD);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, 1.0f);
    if (mShootPoint != 0) {
        mPosition = mShootPoint->mPosition;
    }
    atn::eff::nbEffGroup(this, 0x66);
    atn::EffectManager::instance_->PlayEfp(mSc019aEfp, &mModel, 1.0f);
}

// Index of the point of the high jump attack that is nearest to a position.
inline int Em101LittleZesya::GetNearestPoint(const atn::Vector3& position) {
    float minLength = 1e16f;
    int index = -1;
    for (unsigned int i = 0; i < mHighJumpAttackPoint.size(); i++) {
        float length = (position - mHighJumpAttackPoint[i]).GetLengthXZ();
        if (minLength > length) {
            minLength = length;
            index = i;
        }
    }
    return index;
}

inline void Em101LittleZesya::SetJumpPoint() {
    if (mIsReserved != 0) {
        mHighJumpAttackGoal = mHighJumpAttackPoint[GetNearestPoint(mReservation.mPosition)];
    } else {
        atn::Vector3 center;
        center = atn::constant::VEC3_ZERO;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            center += player->GetPosition();
        }
        center *= 1.0f / PlayerManager::instance_->GetCount();
        mHighJumpAttackGoal = mHighJumpAttackPoint[GetNearestPoint(center)];
    }
}

Em101LittleZesya::Em101LittleZesya(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mWaitPoint(0), mActionTimer(0), mBossActPhase(0),
      mPrevBossActPhase(0), mActionState(0), mActionStopped(0), mUnk1514(0), mNormalAttack(0), mHighJumpAttack(0),
      mWarpSlash(0), mUnk152C(0), mElder(0), mWarpWaitTime(120), mAttackWaitTime(50), mActionMotionFrame(0.0f),
      mAfterWarpAction(0), mWarpPosition(0.0f, 0.0f, 0.0f), mWarpRotationY(0.0f), mUnk155C(0.0f), mUnk1560(0.0f),
      mUnk1564(0.0f), mRecoverRate(0.05f), mWaitFrame(90), mAttackChanceFrame(9.0f), mDebugDisp(0) {
    mBoss = 1;
    mIsHomingTarget = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_em101_01_00.csv");
    atn::Csv csv(point->mUserData, strlen(point->mUserData));
    do {
        const char* cell = csv.GetNextCell();
        if (cell == 0 || strcmp(cell, "") == 0) {
            break;
        }
        if (strncmp(cell, "db_name=", 8) == 0) {
            name = cell + 8;
        }
    } while (csv.NextLine());
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mParam->SetParamFlag(CharaParamBase::FLAG_NO_ATTACK_SETUP);
    atn::MindowsFolder* folder = mMindows.CreateFolder("Em101LittleZesya");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddInt("WaitFrame", &mWaitFrame, 0, 1000000, 1, 0, 0);
    folder->AddFloat("AttackChanceFrame", &mAttackChanceFrame, 0.0f, 100000.0f, 1.0f, 0, 0);
    mBs007aEfp.LoadRequest("/effect/ef_bs007a.efp");
    mCm00200Efp.LoadRequest("cm002_00.efp");
    mSc019aEfp.LoadRequest("/effect/ef_sc019a.efp");
    mNoSubArmsTurn = 1;
}

Em101LittleZesya::~Em101LittleZesya() {}

bool Em101LittleZesya::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mBs007aEfp.IsLoading() &&
        !mCm00200Efp.IsLoading() && !mSc019aEfp.IsLoading() && !mParamFile.IsLoading()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
        ReadParameter();
        mInitialMoveSpeed = mMoveSpeed;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em101LittleZesya::ReadParameter() {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '\0') {
            if (strcmp(cell, "WaitFrame") == 0) {
                mWaitFrame = ::atoi(csv.GetNextCell());
            } else if (strcmp(cell, "AttackChanceFrame") == 0) {
                mAttackChanceFrame = atn::atof(csv.GetNextCell());
            } else if (strcmp(cell, "WaitPointID") == 0) {
                mWaitPoint = scene->FindPoint(atn::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "ShootPointID") == 0) {
                mShootPoint = scene->FindPoint(atn::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "HighJumpAttackPointID") == 0) {
                while (true) {
                    int id = ::atoi(csv.GetNextCell());
                    if (id <= 0) {
                        break;
                    }
                    const gs::WarpPoint* point = scene->FindPoint(id);
                    if (point != 0) {
                        mHighJumpAttackPoint.push_back(point->mPosition);
                    }
                }
            } else if (strcmp(cell, "NormalAttackID") == 0) {
                mNormalAttack = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "HighJumpAttackID") == 0) {
                mHighJumpAttack = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "LightSwordID") == 0) {
                mLightSword = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "WarpSlashID") == 0) {
                mWarpSlash = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "RecoverRate") == 0) {
                mRecoverRate = atn::atof(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

void Em101LittleZesya::Execute() {
    mTarget = mAIData.mTarget;
    if (mTarget == 0) {
        mTarget = PlayerManager::instance_->GetCharaTop();
    }
    if (mAIData.mBattleMode != 0 && mTarget != 0) {
        mActionTimer++;
        UpdateAction();
    }
    mPrevBossActPhase = mBossActPhase;
    UpdateStatus();
    Update();
}

void Em101LittleZesya::PauseAction() {
    mActionStopped = 1;
    mStopPosition = mPosition;
    mStopRotation = mRotation;
}

void Em101LittleZesya::RestartAction() {
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    ClearChant();
    EndAction();
    SetControlMode(CONTROL_MODE_ACTION);
    ClearAiAction(0, 1, 1, 1);
    mActionStopped = 0;
}

void Em101LittleZesya::UpdateAction() {
    if (mActionStopped > 0) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_AI) {
        SetControlMode(CONTROL_MODE_ACTION);
    }
    if (mIsReserved != 0 && --mReservation.mFrame <= 0 && mCtrlMode == CONTROL_MODE_ACTION) {
        switch (mReservation.mAction) {
            case Reservation::ACTION_WARP_TO_GOAL:
                StartWarpToGoal();
                break;
            case Reservation::ACTION_HIGH_JUMP:
                StartHighJump();
                break;
            case Reservation::ACTION_WARP_TO_POINT:
                StartWarpToPoint();
                break;
        }
        mIsReserved = 0;
        return;
    }
    switch (mActionMode) {
        case ACTION_MODE_ATTACK:
            UpdateAttack();
            break;
        case ACTION_MODE_WARP:
            UpdateWarp();
            break;
        case ACTION_MODE_WARP_SLASH:
            UpdateWarpSlash();
            break;
        case ACTION_MODE_APPEAR:
            UpdateAppear();
            break;
        case ACTION_MODE_RECOVER:
            UpdateRecover();
            break;
        case ACTION_MODE_WARP_TO_GOAL:
            UpdateWarpToGoal();
            break;
        case ACTION_MODE_HIGH_JUMP_ATTACK:
            UpdateHighJumpAttack();
            break;
        case ACTION_MODE_LIGHT_SWORD:
            UpdateLightSword();
            break;
        default:
            UpdateWait();
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                SelectAction();
            }
            break;
    }
}

void Em101LittleZesya::SelectAction() {
    atn::Vector3 target(mTarget->GetPosition());
    float length = (target - mPosition).GetLength();
    if (mNormalAttack == 0) {
        return;
    }
    float range = mNormalAttack->mEffect.mRange + mStatus.mBaseParam.mRange;
    mAttackWaitTime = mStatus.IsSlow() ? 150 : 50;
    mLightSwordWaitTime = mStatus.IsSlow() ? 240 : 80;
    if (mElder->HasLeftFirstChantPoint() == false) {
        if (mActionTimer > mLightSwordWaitTime) {
            StartShot();
        }
    } else if (length <= range) {
        if (mActionTimer > mAttackWaitTime) {
            StartAttack();
        }
    } else if (mActionTimer > mWarpWaitTime) {
        StartWarpSlash();
    }
}

void Em101LittleZesya::UpdateWait() {
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
        case CONTROL_MODE_POINT_MOVE:
            break;
        default:
            mGuard = 1;
            mLookTarget = mTarget;
            break;
    }
    ControlAction();
}

void Em101LittleZesya::UpdateAttack() {
    if (IsAttackEnd()) {
        EndAction();
    } else {
        ControlAction();
        if (BattleTask::instance_ != 0 && IsHitFrame()) {
            if (mControl && mControl->GetHitIndex() > mHitCount) {
                mHitCount = mControl->GetHitIndex();
                mRestHitNum = 1;
                mHitId = BattleTask::instance_->GetHitId();
            }
            CalcBaseMatrix();
            BattleTask::instance_->Attack(0, 0, this, mSkill, mHitId, 0.0f, 30, -1);
        }
    }
}

void Em101LittleZesya::StartWarpToPoint() {
    StartWarp();
    mAfterWarpAction = AFTER_WARP_APPEAR;
}

void Em101LittleZesya::UpdateWarp() {
    if (mActionTimer > 10) {
        if (mAfterWarpAction == AFTER_WARP_SLASH) {
            StartSlash();
        } else if (mAfterWarpAction == AFTER_WARP_SHOT) {
            StartShot();
        } else {
            StartAppear();
        }
    }
}

void Em101LittleZesya::UpdateWarpSlash() {
    if (17.0f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 19.0f) {
        BattleTask::instance_->Attack(0, 0, this, mWarpSlash, mHitId, 0.0f, 30, -1);
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
    mActionMotionFrame = mModel.GetMotionFrame(0);
}

void Em101LittleZesya::UpdateAppear() {
    if (mActionTimer > 10) {
        StartRecover();
    }
}

void Em101LittleZesya::UpdateRecover() {
    mStatus.mBaseParam.mHPRecovery += mRecoverRate;
    if ((float)mStatus.mHP / mStatus.GetMaxHP() >= 0.99f) {
        EndAction();
    }
}

void Em101LittleZesya::UpdateLightSword() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) > 60.0f) {
            mSpreadReduction = 1.0f;
            atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
            ShootLightSwords();
            mActionState = 1;
        }
    } else if (mModel.GetMotionFrame(0) >= 100.0f) {
        EndAction();
    }
}

void Em101LittleZesya::ShootLightSwords() {
    if (mLightSword == 0) {
        return;
    }
    // Never used. The game still holds two traces of it: the 0.5f stands in .sdata2 in front of the constants of this
    // function, and the compiler counts one more int to float conversion here than the code has. The name is a guess.
    float half = 0.5f * PlayerManager::instance_->GetCount();
    int no = 0;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        atn::Vector3 position(GetModel()->GetNodeMatrix("spine")->GetTranslation());
        atn::Vector3 offset(0.0f, 0.0f, 30.0f);
        offset.Transform(atn::GetRotationMatrix(*GetModel()->GetNodeMatrix("spine")));
        position += offset;
        float step = 360.0f / PlayerManager::instance_->GetCount();
        atn::Vector3 direction(6.0f, 0.0f, 3.0f);
        direction.Transform(atn::RotMatrix('z', (float)M_PI / 180.0f * (step * no)));
        direction.Transform(atn::EulerMatrix(mRotation));
        HomingParam param;
        if (PlayerManager::instance_->GetCharaTop()->GetAttractHate()) {
            if (player != PlayerManager::instance_->GetCharaTop()) {
                continue;
            }
            param.mTarget = PlayerManager::instance_->GetCharaTop();
        } else {
            param.mTarget = player->IsLiving() ? player : PlayerManager::instance_->GetCharaTop();
        }
        param.mStraightTime = 10.0f;
        param.mAcceleration = 0.3f;
        param.mSpeedAddMax = 2.5f;
        param.mHomingTime = mLightSword->mEffect.mDuration;
        param.mTurnAngleMax = (float)M_PI / 6.0f;
        BattleTask::instance_->Throw(this, mLightSword, position, direction, &param,
                                     Bullet::FLAG_STAY | Bullet::FLAG_STICK, 30, 0.0f, 1.0f);
        no++;
    }
}

void Em101LittleZesya::StartWarpToGoal() {
    mActionMode = ACTION_MODE_WARP_TO_GOAL;
    mActionTimer = 0;
    mActionState = 0;
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_ZESYA_LIT_JUMP);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
    atn::Vector3 rotation(0.0f, atn::GetRotationFromDirection(mPosition - mHighJumpAttackGoal).y, 0.0f);
    SetProgramControl(new (MEMORY_TAG_1, "", "", 0) chr::ControlWarp(this, mHighJumpAttackGoal, rotation));
}

void Em101LittleZesya::UpdateWarpToGoal() {
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
            if (mCtrlModeSub != CTRL_SUB_DIVE) {
                EndAction();
                mActionTimer = mWaitFrame / 2;
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            break;
        default:
            EndAction();
            mActionTimer = mWaitFrame / 2;
            break;
    }
    ControlAction();
}

void Em101LittleZesya::StartHighJump() {
    mActionMode = ACTION_MODE_HIGH_JUMP_ATTACK;
    mActionTimer = 0;
    mActionState = 0;
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_ZESYA_LIT_JSLASH);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
    SetJumpPoint();
    StartCharge(mHighJumpAttack, 0, &mHighJumpAttackGoal);
}

void Em101LittleZesya::UpdateHighJumpAttack() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        EndAction();
    }
    ControlAction();
}

void Em101LittleZesya::Damaged(AttackInfo& info, int unused) {
    switch (mActionMode) {
        case ACTION_MODE_HIGH_JUMP_ATTACK:
            info.mForce *= 0.0f;
            info.mResult.mKind = Battle::ApplyResult::KIND_BLOCKED;
            info.mIsPopupShown = 0;
            info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
            info.mHitEffectType = info.mSkill->mHitEffectType;
            info.mResult.mAmount = 0;
            return;
        case ACTION_MODE_WARP:
        case ACTION_MODE_APPEAR:
        case ACTION_MODE_RECOVER:
            info.mForce *= 0.0f;
            break;
    }
    ApplyDamage(info);
    DamagedSub(info);
    mActionTimer += 30;
}

void Em101LittleZesya::DamagedSub(AttackInfo& info) {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN || mCtrlModeSub == CTRL_SUB_GUARD) {
            if (mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
                StartDamageReaction(mPushVelocity, -1);
            }
            mActionMode = ACTION_MODE_NORMAL;
            mActionTimer = 0;
            mActionState = 0;
        }
    }
    float hpRate = mStatus.mHP / mStatus.GetMaxHP();
    if (hpRate < 0.5f) {
        if (info.mAttacker != 0 && info.mAttacker->IsPlayer() &&
            GameTask::instance_->GetLocalFlag(107) == 0) {
            GameTask::instance_->SetLocalFlag(107, 1);
        }
        if (mIsReserved == 0) {
            Reservation reservation;
            reservation.mAction = Reservation::ACTION_WARP_TO_POINT;
            float angle;
            GetWarpPosition(mElder, reservation.mPosition, angle);
            reservation.mFrame = 20;
            ReserveAction(reservation);
        }
    }
    if (hpRate < 0.2f) {
        mStatus.mHP = 0.2f * mStatus.GetMaxHP();
    }
    if (IsDead()) {
        mStatus.ClearCondition(CharaStatus::COND_DEAD);
        StartDamageReaction(info.mDirection * 2.0f, -1);
    }
}

void Em101LittleZesya::ReserveAction(const Reservation& reservation) {
    mIsReserved = 1;
    mReservation = reservation;
}
