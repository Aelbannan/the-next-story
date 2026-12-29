#include "Em101LittleZesyaSecond.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "HomingBullet.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "chr/ControlAttack.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em101LittleZesyaSecond::ResetAction() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionState = 0;
    mGuard = 0;
    atn::EffectManager::instance_->GroupClear(this, 0x66, 1);
}

inline void Em101LittleZesyaSecond::EndCamera(GameTask* game) {
    game->GetCamera().SetTargetChara(0);
    game->GetCamera().GetActionParamChange()->End();
    game->GetCamera().StopAttention(0);
    mCameraActive = 0;
}

inline void Em101LittleZesyaSecond::UpdateShockWave() {
    const db::Skill* skill = db::GetSkill(db::SKILL_ID_ZESHA_SHOCK_WAVE);
    float rate = (mModel.GetMotionFrame(0) - 17.0f) / 8.0f;
    atn::Vector3 position = mPosition + GetDirection() * 120.0f * rate;
    BattleTask::instance_->Explode(this, skill, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    if (mActionState == 0) {
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mSk030b2Efp, position, mRotation, 1.0f);
        mActionState = 1;
    }
}

inline void Em101LittleZesyaSecond::StartAttack() {
    ResetAction();
    mActionMode = ACTION_MODE_ATTACK;
    StartAttackFront(db::GetSkill(db::SKILL_ID_MELEE));
    if (!mStatus.IsSlow()) {
        mModel.SetMotionSpeed(0, 1.5f);
    } else {
        mModel.SetMotionSpeed(0, 0.9f);
    }
    mHitCount = 0;
    atn::Vector3 direction = mTarget->GetPosition() - mPosition;
    direction.Normalize();
    mRotation.y = atn::GetRotationFromDirection(direction).y;
}

inline void Em101LittleZesyaSecond::PlayEfp(const atn::EfpFile& efp, int group) {
    atn::eff::nbEffGroup(this, group);
    atn::EffectManager::instance_->PlayEfp(efp, &mModel, 1.0f);
}

inline void Em101LittleZesyaSecond::UpdateDead() {
    mPosition = mDefeatPosition;
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mModel.SetMotionSpeed(0, 0.0f);
        SetTaskPause(1);
        NotifyDefeat();
    }
}

Em101LittleZesyaSecond::Em101LittleZesyaSecond(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mActionTimer(0), mUnk14C0(0), mActionState(0), mNormalAttack(0),
      mAttackCount(0), mAttackCountMax(2), mAttackWaitTime(20), mWarpWaitTime(90), mWarpToTarget(0),
      mWarpPosition(0.0f, 0.0f, 0.0f), mWarpRotationY(0.0f), mWarpCenterPoint(0.0f, 0.0f, 0.0f),
      mActionStartPosition(0.0f, 0.0f, 0.0f), mDefeatPosition(0.0f, 0.0f, 0.0f), mDamagedCount(0), mCameraActive(0),
      mDebugDisp(0) {
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_em101_02_00.csv");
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
    atn::MindowsFolder* folder = mMindows.CreateFolder("LittleZesyaSecond");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    mBs007aEfp.LoadRequest("ef_bs007a.efp");
    mSc019aEfp.LoadRequest("ef_sc019a.efp");
    mSk030b2Efp.LoadRequest("ef_sk030b2.efp");
    mIsHomingTarget = 1;
    mNoSubArmsTurn = 1;
}

bool Em101LittleZesyaSecond::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mBs007aEfp.IsLoading() &&
        !mSc019aEfp.IsLoading() && !mSk030b2Efp.IsLoading() && !mParamFile.IsLoading()) {
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_AI);
        ReadParameter();
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mStatus.LearnSkill(2);
        mStatus.LearnSkill(3);
        return true;
    }
    return false;
}

void Em101LittleZesyaSecond::ReadParameter() {
    atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '\0') {
            if (strcmp(cell, "NormalAttackID") == 0) {
                mNormalAttack = db::GetSkill(::atoi(csv.GetNextCell()));
            } else if (strcmp(cell, "WarpCenterPoint") == 0) {
                if (GameTask::instance_ != 0) {
                    const gs::WarpPoint* point = GameTask::instance_->FindPoint(::atoi(csv.GetNextCell()));
                    if (point != 0) {
                        mWarpCenterPoint = point->mPosition;
                    }
                }
            }
        }
    } while (csv.NextLine());
}

void Em101LittleZesyaSecond::Execute() {
    mTarget = mAIData.mTarget;
    mActionTimer++;
    if (GameTask::instance_->GetLocalFlag(250) == 1) {
        if (mCameraActive != 0) {
            EndCamera(GameTask::instance_);
        }
        ResetAction();
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
        GameTask::instance_->SetLocalFlag(250, 0);
    }
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        if (mActionMode == ACTION_MODE_DEAD) {
            UpdateDead();
        } else {
            SetControlMode(CONTROL_MODE_ACTION);
            mActionMode = ACTION_MODE_NORMAL;
        }
    } else {
        switch (mActionMode) {
            case ACTION_MODE_ATTACK:
                if (IsAttackEnd()) {
                    ResetAction();
                    mActionMode = ACTION_MODE_NORMAL;
                    SetControlMode(CONTROL_MODE_ACTION);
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
                break;
            case ACTION_MODE_LIGHT_SWORD:
                UpdateLightSword();
                break;
            case ACTION_MODE_EXPLODE: {
                float frame = mModel.GetMotionFrame(0);
                if (fabsf(frame - 24.0f) < FLT_EPSILON) {
                    BattleTask::instance_->Explode(this, db::GetSkill(db::SKILL_ID_ZESHA_GROUND_BREAK), mHitId,
                                                   mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
                } else if (frame >= mModel.GetMotionEndFrame(0)) {
                    ResetAction();
                    mActionMode = ACTION_MODE_NORMAL;
                    SetControlMode(CONTROL_MODE_ACTION);
                }
                break;
            }
            case ACTION_MODE_CHARGE_SLASH:
                UpdateChargeSlash();
                break;
            case ACTION_MODE_SHOCK_WAVE:
                if (mModel.GetMotionFrame(0) >= 17.0f && mModel.GetMotionFrame(0) < 25.0f) {
                    UpdateShockWave();
                } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    ResetAction();
                    mActionMode = ACTION_MODE_NORMAL;
                    SetControlMode(CONTROL_MODE_ACTION);
                }
                break;
            case ACTION_MODE_WARP:
                if (mActionTimer > 10) {
                    if (mWarpToTarget == 1) {
                        ResetAction();
                        mActionMode = ACTION_MODE_WARP_SLASH;
                        SetControlMode(CONTROL_MODE_ACTION);
                        mModel.SetActiveSetNum(1);
                        mModel.SetMotionWeight(0, 1.0f);
                        mModel.SetMotionSpeed(0, 1.0f);
                        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 1.0f, 0, 0, 0.1f, 1);
                        mModel.SetMotionFrame(0, 0.0f);
                        GetAppearPosition(mWarpPosition, mWarpRotationY);
                        mPosition = mWarpPosition;
                        mRotation.y = mWarpRotationY;
                        mActionMotionFrame = 0.0f;
                    } else {
                        ResetAction();
                        mActionMode = ACTION_MODE_APPEAR;
                        SetControlMode(CONTROL_MODE_ACTION);
                        mModel.SetActiveSetNum(1);
                        mModel.SetMotionWeight(0, 1.0f);
                        mModel.SetMotionSpeed(0, 1.0f);
                        mModel.SetMotion(0, MOTION_ID::CH_GDT00, 0.0f, 1, 0, 0.1f, 1);
                        GetAppearPosition(mWarpPosition, mWarpRotationY);
                        mPosition = mWarpPosition;
                        mRotation.y = mWarpRotationY;
                    }
                }
                break;
            case ACTION_MODE_APPEAR:
                if (mActionTimer > 10) {
                    ResetAction();
                    mActionMode = ACTION_MODE_NORMAL;
                    SetControlMode(CONTROL_MODE_ACTION);
                    mActionTimer = mAttackWaitTime;
                    GameTask* game = GameTask::instance_;
                    game->SetLocalFlag(241, game->GetLocalFlag(241) + 1);
                }
                break;
            case ACTION_MODE_WARP_SLASH:
                if (17.0f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 19.0f) {
                    BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_ZESHA_MELEE), mHitId, 0.0f, 30,
                                                  -1);
                } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    ResetAction();
                    mActionMode = ACTION_MODE_NORMAL;
                    SetControlMode(CONTROL_MODE_ACTION);
                    GameTask* game = GameTask::instance_;
                    game->SetLocalFlag(241, game->GetLocalFlag(241) + 1);
                }
                mActionMotionFrame = mModel.GetMotionFrame(0);
                break;
            case ACTION_MODE_DEAD:
                UpdateDead();
                break;
            default:
                UpdateWait();
                if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                    SelectAction();
                }
                break;
        }
        if (mStatus.IsDefenseDown()) {
            SetBaseMotion(BASE_MOTION_GUARD, mBaseMotions[BASE_MOTION_WAIT]);
        } else {
            SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_GDT00);
        }
        if (mActionMode != ACTION_MODE_CHARGE_SLASH) {
            GameTask* game = GameTask::instance_;
            if (mCameraActive != 0) {
                EndCamera(game);
            }
        }
    }
    UpdateStatus();
    Update();
}

void Em101LittleZesyaSecond::Damaged(AttackInfo& info, int unused) {
    switch (mActionMode) {
        case ACTION_MODE_ATTACK:
        case ACTION_MODE_LIGHT_SWORD:
        case ACTION_MODE_EXPLODE:
        case ACTION_MODE_CHARGE_SLASH:
            info.mForce *= 0.0f;
            break;
        case ACTION_MODE_WARP:
            return;
    }
    mStatus.LearnSkill(2);
    mStatus.LearnSkill(3);
    ApplyDamage(info);
    DamagedSub(info);
}

void Em101LittleZesyaSecond::DamagedSub(AttackInfo& info) {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN || mCtrlModeSub == CTRL_SUB_GUARD) {
            if (mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
                StartDamageReaction(mPushVelocity * 0.5f, -1);
            }
            mActionMode = ACTION_MODE_NORMAL;
            ResetAction();
        }
    }
    mDamagedCount++;
    if (IsDead()) {
        StartDefeat();
    }
}

void Em101LittleZesyaSecond::SelectAction() {
    atn::Vector3 target(mTarget->GetPosition());
    float length = (target - mPosition).GetLength();
    float range = mNormalAttack->mEffect.mRange + mStatus.mBaseParam.mRange - 8.0f;
    mAttackWaitTime = mStatus.IsSlow() ? 40 : 20;
    mWarpWaitTime = 90;
    float hpRate = mStatus.GetMaxHP() > 0 ? mStatus.mHP / mStatus.GetMaxHP() : 0.0f;
    if (hpRate < 0.5f) {
        mAttackWaitTime /= 2;
        mWarpWaitTime /= 4;
    }
    if (mDamagedCount > 5) {
        ResetAction();
        mActionMode = ACTION_MODE_WARP;
        SetControlMode(CONTROL_MODE_ACTION);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_GDT00, 0.0f, 1, 0, 0.1f, 1);
        PlayEfp(mBs007aEfp, 0x65);
        mWarpToTarget = 0;
        mAttackCount = mAttackCountMax + 1;
        mDamagedCount = 0;
    } else if (mAttackCount > mAttackCountMax) {
        if (mActionTimer > mAttackWaitTime) {
            if (rand() % 2 == 1) {
                ResetAction();
                mActionMode = ACTION_MODE_CHARGE_SLASH;
                SetControlMode(CONTROL_MODE_ACTION);
                mHitId = BattleTask::instance_->GetHitId();
                mRestHitNum = 1;
                mHitCount = 0;
                mActionStartPosition = mPosition;
                mGuard = 0;
                StartCharge(db::GetSkill(db::SKILL_ID_ZESHA_JUMP_SLASH), 0, 0);
            } else {
                ResetAction();
                mActionMode = ACTION_MODE_LIGHT_SWORD;
                SetControlMode(CONTROL_MODE_ACTION);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
                mModel.SetMotionSpeed(0, 2.0f);
                PlayEfp(mSc019aEfp, 0x66);
            }
            mAttackCount = 0;
        }
    } else if (length <= range) {
        if (mActionTimer > mAttackWaitTime) {
            mAttackCount++;
            StartAttack();
        }
    } else if (mActionTimer > mWarpWaitTime) {
        if (rand() % 2 == 1 && length < 120.0f) {
            ResetAction();
            mActionMode = ACTION_MODE_SHOCK_WAVE;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 0.6f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
        } else {
            ResetAction();
            mActionMode = ACTION_MODE_WARP;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_GDT00, 0.0f, 1, 0, 0.1f, 1);
            PlayEfp(mBs007aEfp, 0x65);
            mWarpToTarget = 1;
        }
    }
}

void Em101LittleZesyaSecond::UpdateWait() {
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
            if (mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
                mHitCount = 0;
                mIsMultiAttack = 0;
                mIsAttackNext = 0;
                mIsGuardCounter = 1;
                mHitId = BattleTask::instance_->GetHitId();
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_GUARD_COUNTER_ENEMY);
                SetSkill(skill);
                static_cast<chr::ControlGuardCounter*>(mControl.get())->SetGuarded(1);
                mActionMode = ACTION_MODE_ATTACK;
                GameTask* game = GameTask::instance_;
                // BUG: reads flag 240, the other two places count flag 241.
                game->SetLocalFlag(241, game->GetLocalFlag(240) + 1);
            }
            break;
        case CONTROL_MODE_POINT_MOVE:
            mLookTarget = 0;
            mGuard = 0;
            break;
        default:
            SetControlMode(CONTROL_MODE_ACTION);
            if (mActionMode == ACTION_MODE_NORMAL) {
                mGuard = 1;
            }
            mLookTarget = mTarget;
            break;
    }
    ControlAction();
}

void Em101LittleZesyaSecond::UpdateLightSword() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) > 60.0f) {
            mSpreadReduction = 1.0f;
            atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
            for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                if (player->IsLiving()) {
                    atn::Vector3 target = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
                    atn::Vector3 direction = (target - position).GetNormalize();
                    atn::Vector3 start = position + direction * 15.0f;
                    HomingParam homing;
                    homing.mStraightTime = 3.0f;
                    homing.mTarget = player;
                    homing.mTurnAngleMax = 1.2566371f;
                    BattleTask* battle = BattleTask::instance_;
                    battle->Throw(this, db::GetSkill(db::SKILL_ID_ZESHA_LIGHT_SWORD), start, direction, &homing,
                                  Bullet::FLAG_STAY | Bullet::FLAG_STICK, 0, 0.0f, 1.0f);
                }
            }
            mActionState = 1;
        }
    } else if (mModel.GetMotionFrame(0) >= 100.0f) {
        ResetAction();
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
    }
}

void Em101LittleZesyaSecond::UpdateChargeSlash() {
    GameTask* game = GameTask::instance_;
    GameCamera* camera = &game->GetCamera();
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
            case CTRL_SUB_CHARGE:
                ControlAction();
                break;
            case CTRL_SUB_CHARGE_ATTACK: {
                ControlAction();
                atn::Vector3 position = mPosition;
                position.y += 15.0f;
                if (mCameraActive == 0) {
                    GameCamera::Param param = camera->GetDefaultParam();
                    param.mPitch = -0.43633232f;
                    param.mAngleOfView = (float)M_PI / 4;
                    param.mLength = 15.0f;
                    param.mOffsetY = 8.0f;
                    camera->SetTargetChara(this);
                    camera->StartParamChange(param, 0.05f);
                    atn::Vector3 attention = mPosition;
                    attention.y += 25.0f;
                    camera->StartAttention(attention);
                    mCameraActive = 1;
                } else {
                    camera->SetTargetChara(this);
                    camera->GetAttention().mPosition = position;
                }
                break;
            }
            default:
                if (mCameraActive != 0) {
                    EndCamera(game);
                }
                ResetAction();
                mActionMode = ACTION_MODE_NORMAL;
                SetControlMode(CONTROL_MODE_ACTION);
                break;
        }
    } else {
        ResetAction();
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
    }
}

void Em101LittleZesyaSecond::StartDefeat() {
    if (mActionMode == ACTION_MODE_CHARGE_SLASH) {
        mDefeatPosition = mActionStartPosition;
    } else {
        mDefeatPosition = mPosition;
    }
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    ResetAction();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
}

void Em101LittleZesyaSecond::GetAppearPosition(atn::Vector3& position, float& angle) {
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 direction = mTarget->GetPosition() - mWarpCenterPoint;
    direction.Normalize();
    if (mWarpToTarget == 1) {
        position = mTarget->GetPosition() +
                   -direction * (mNormalAttack->mEffect.mRange + mStatus.mBaseParam.mRange) * 0.75f;
        position.y += 100.0f;
    } else {
        direction = mPosition - mWarpCenterPoint;
        direction.Normalize();
        position = mWarpCenterPoint + -direction * 60.0f;
        position.y += 100.0f;
    }
    atn::ColliResult entry;
    atn::Vector3 end = atn::Vector3(0.0f, -200.0f, 0.0f) + position;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, position, end, atn::ColliList::QUERY_NO_CHARA, &mColliCapsule,
                                                  0)) {
        position = entry.mPosition;
    }
    int no = GameTask::instance_->GetCurrentScene()->FindMovePoint(position, 0, 0, 0, -1.0f, 1);
    position = GameTask::instance_->GetCurrentScene()->mMovePointList[no - 1].mPosition;
    angle = atn::GetRotationFromDirection(mTarget->GetPosition() - position).y;
}

int Em101LittleZesyaSecond::GetMagicGuardType(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                                              const atn::Vector3& direction) const {
    if (mGuard && !mStatus.IsDefenseDown()) {
        if (direction.Dot(-GetDirection()) > -0.5f) {
            return mCtrlMode != CONTROL_MODE_PROGRAM ? 2 : 1;
        }
    }
    return 0;
}

int Em101LittleZesyaSecond::GetOverrideAttackBonus(int kind, const CharaTask* target) const {
    if (kind == 1 && mGuard && !mStatus.IsDefenseDown()) {
        return ATTACK_BONUS_GUARD_COUNTER;
    }
    return -1;
}

