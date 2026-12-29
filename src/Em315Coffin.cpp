#include "Em315Coffin.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "Config.h"
#include "GimmickCommon.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

Em315Coffin::Em315Coffin(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mFrame(90), mStableStart(0), mAlpha(0.0f) {
    char name[0x100];
    char path[0x100];
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_em315_00_00.csv\0");
    }
    mDbFile.LoadRequest(path);
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mCoffinAITable = *FindAITable(mType, 1);
    mBs023aEfp.LoadRequest("/effect/ef_bs023a.efp");
    mBs023bEff.LoadRequest("/effect/ef_bs023b.eff");
    mBs023dEfp.LoadRequest("/effect/ef_bs023d.efp");
    mCm007Efp.LoadRequest("/effect/ef_cm007.efp");
    mDrainAttack.mSkillId = db::SKILL_ID_MAGIC_COFFIN_DRAIN;
    mDrainAttack.mCoolTime = 180;
    mWideAttack.mSkillId = db::SKILL_ID_MAGIC_COFFIN_RUSH;
    mWideAttack.mCoolTime = 180;
    mRayAttack.mSkillId = db::SKILL_ID_MAGIC_COFFIN_SHADE_BEAM;
    mRayAttack.mCoolTime = 90;
    mUseMotionCallback = 1;
}

Em315Coffin::~Em315Coffin() {}

bool Em315Coffin::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mDbFile.IsLoading()) {
        return false;
    }
    if (mBs023aEfp.IsLoading() || mBs023bEff.IsLoading() || mBs023dEfp.IsLoading()) {
        return false;
    }
    if (mCm007Efp.IsLoading()) {
        return false;
    }
    mCoffinAITable.mBattleMoveRange = 5.0f * mCollisionRadius;
    mModel.SetHipsScale("hips", 0.5f, "em305");
    ReadParameter(mDbFile.GetBuffer(), mDbFile.GetSize());
    mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
    mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
    if (mGimmick != 0) {
        mGimmick->SetTaskPause(0);
        mGimmick->FreezeTask();
    }
    StartIdle();
    return true;
}

void Em315Coffin::ReadParameter(const char* data, unsigned int size) {
    atn::Csv csv(data, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "DrainSkillId") == 0) {
            mDrainAttack.mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "WideSkillId") == 0) {
            mWideAttack.mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "DrainIntervalFrame") == 0) {
            mDrainAttack.mCoolTime = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "WideIntervalFrame") == 0) {
            mWideAttack.mCoolTime = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "ShadeRaySkillId") == 0) {
            mRayAttack.mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "ShadeRayIntervalFrame") == 0) {
            mRayAttack.mCoolTime = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "ShadeRayFrame") == 0) {
            mFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "BattleMoveRange") == 0) {
            mCoffinAITable.mBattleMoveRange = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "CatchNotifyFlag") == 0) {
            ReadEventFlag(mCatchNotifyFlag, csv);
        } else if (strcmp(cell, "StableStart") == 0) {
            mStableStart = atoi(csv.GetNextCell());
            if (mStableStart != 0) {
                mMaterial = mModel.FindMaterial("em315_02");
                if (mMaterial != 0) {
                    atn::Color color = atn::Color(mMaterial->GetMatColor());
                    color.a = 0.0f;
                    mMaterial->SetMatColor(ToGXColor(color));
                }
            }
        }
    } while (csv.NextLine());
}

void Em315Coffin::Execute() {
    mAITable = &mCoffinAITable;
    if (!(mRemote && IsLiving())) {
        UpdateActionMode();
        mDrainAttack.Update();
        mWideAttack.Update();
        mRayAttack.Update();
    }
    UpdateStatus();
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
    if (mActionMode != ACTION_MODE_WIDE_ATTACK) {
        mRotation.x *= 0.8f;
        if ((float)__fabs(mRotation.x) < (float)M_PI / 100) {
            mRotation.x = 0.0f;
        }
    }
    UpdateColliCapsule();
}

void Em315Coffin::UpdateMotionCallback() {}

void Em315Coffin::Draw() {
    DrawRegister();
}

int Em315Coffin::PreDamaged(AttackInfo& info) {
    info.mForce = atn::constant::VEC3_ZERO;
    return true;
}

void Em315Coffin::DamagedSub(AttackInfo& info) {
    if (mActionMode == ACTION_MODE_SHADE_RAY) {
        mAIData.mTarget->ResetControl(0, 0, 0);
        mRayAttack.StartCoolTime();
        StopRayEffect();
    }
    if (IsDead()) {
        SetActionMode(ACTION_MODE_DEAD);
    } else if (mActionMode != ACTION_MODE_WIDE_ATTACK) {
        SetActionMode(ACTION_MODE_IDLE);
    }
}

void Em315Coffin::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    if (mStableStart != 0) {
        SetActionMode(ACTION_MODE_STABLE);
    } else {
        SetActionMode(ACTION_MODE_IDLE);
    }
}

void Em315Coffin::SetActionMode(int mode) {
    if (mRemote) {
        return;
    }
    int previousMode = mActionMode;
    mAction.Clear();
    mActionMode = mode;
    mAIData.mActMode = 23;
    switch (mode) {
    case ACTION_MODE_IDLE:
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_APPROACH:
        mAIData.mPointMove.SetTarget(mAIData.mTarget, mPosition, 0);
        mAIData.mPointMove.mGoalDistance = mAITable->mBattleMoveRange;
        mAIData.mPointMove.Start();
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_BATTLE_MOVE:
        mAIData.mActMode = CharaAIData::ACT_BATTLE_MOVE;
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_WIDE_ATTACK:
        PlayMotion(MOTION_ID::CH_SK02A, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        mAction.mHitId = BattleTask::instance_->GetHitId();
        mWideAttack.StartCoolTime();
        mDrainAttack.StartCoolTime();
        mJumpTarget = mAIData.mTarget;
        mJumpEnd = mJumpTarget->GetPosition();
        mJumpRotation.Set(0.0f, 0.0f, 0.0f);
        break;
    case ACTION_MODE_SHADE_RAY:
        PlayMotion(MOTION_ID::CH_SK03A, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        mRayAttack.StartCoolTime();
        break;
    case ACTION_MODE_CONTROL:
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_STABLE:
        PlayMotion(MOTION_ID::CH_APA00A, 0.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_STABLE_END:
        PlayMotion(MOTION_ID::CH_APA00A, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_DEAD:
        if (IsDead() && previousMode != ACTION_MODE_DEAD) {
            SetDead();
        }
        PlayMotion(MOTION_ID::CH_DDA00A, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    }
    if (mActionMode == ACTION_MODE_APPROACH || mActionMode == ACTION_MODE_BATTLE_MOVE) {
        mLookTarget = mAIData.mTarget;
    } else {
        mLookTarget = 0;
    }
}

void Em315Coffin::UpdateActionMode() {
    mAction.mTimer++;
    if (mStableStart != 0) {
        if (mAIData.mBattleMode > 0) {
            mStableStart = 0;
            mAlpha.Start(1.0f, 30.0f, 1.0f);
            SetActionMode(ACTION_MODE_STABLE_END);
        }
        return;
    }
    if (mAlpha.IsActive()) {
        mAlpha.Update();
        if (mMaterial != 0) {
            atn::Color color = atn::Color(mMaterial->GetMatColor());
            color.a = mAlpha.mValue;
            mMaterial->SetMatColor(ToGXColor(color));
        }
    }
    if (IsLiving() && mActionMode != ACTION_MODE_IDLE && mActionMode != ACTION_MODE_DEAD &&
        mActionMode != ACTION_MODE_WIDE_ATTACK && mActionMode != ACTION_MODE_STABLE_END) {
        if (mAIData.mBattleMode == 0 || mAIData.mTarget == 0 || mAIData.mTarget->mAIData.mBattleMode == 0) {
            SetActionMode(ACTION_MODE_IDLE);
        } else if (mAIData.mTarget != mAIData.mPrevTarget) {
            SetActionMode(ACTION_MODE_IDLE);
        }
    }
    switch (mActionMode) {
    case ACTION_MODE_IDLE:
        if (mAIData.mBattleMode != 0 && mAIData.mTarget != 0 && mAIData.mTarget->mAIData.mBattleMode != 0) {
            SetActionMode(ACTION_MODE_APPROACH);
        }
        UpdateAction();
        break;
    case ACTION_MODE_APPROACH:
        if (mAction.mIsEnd) {
            if ((mAIData.mTarget->GetPosition() - mPosition).GetSquareLength() <
                1.2f * (1.2f * (mAITable->mBattleMoveRange * mAITable->mBattleMoveRange))) {
                SetActionMode(ACTION_MODE_BATTLE_MOVE);
            } else {
                SetActionMode(ACTION_MODE_APPROACH);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_BATTLE_MOVE:
        if ((mAIData.mTarget->GetPosition() - mPosition).GetSquareLength() >
            2.0f * (2.0f * (mAITable->mBattleMoveRange * mAITable->mBattleMoveRange))) {
            SetActionMode(ACTION_MODE_APPROACH);
        } else if (mWideAttack.mTimer <= 0 && mSurroundCharas.size() >= 2) {
            SetActionMode(ACTION_MODE_WIDE_ATTACK);
        } else if (mRayAttack.mTimer <= 0 && mAIData.mTarget->mSurrounded &&
                   mAIData.mTarget->GetStatus()->mCondition == 0) {
            if (mAIData.mTarget->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
                mAIData.mTarget->GetCtrlModeSub() != CTRL_SUB_BOUND_SHADE) {
                mAIData.mTarget->StartBoundShade(mFrame, mRayAttack.mSkillId);
                SetEventFlag(mCatchNotifyFlag, mAIData.mTarget->IsPlayer() ? -1 : mAIData.mTarget->GetScriptId());
            }
            mAIData.mTarget->AddAttacker(this);
            SetActionMode(ACTION_MODE_SHADE_RAY);
        } else if (mDrainAttack.mTimer <= 0 &&
                   (mAIData.mTarget->GetSurroundCharas().size() < 2 || mAIData.mTarget->GetStatus()->mCondition != 0)) {
            if (mAIData.mTarget->HasAttacker(this) ? true : mAIData.mTarget->AddAttacker(0) != 0) {
                mAIData.mTarget->AddAttacker(this);
                SetActionMode(ACTION_MODE_WIDE_ATTACK);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_WIDE_ATTACK:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_BATTLE_MOVE);
        }
        UpdateAction();
        break;
    case ACTION_MODE_SHADE_RAY:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_BATTLE_MOVE);
        }
        UpdateAction();
        break;
    case ACTION_MODE_CONTROL:
        UpdateAction();
        break;
    case ACTION_MODE_STABLE:
        UpdateAction();
        break;
    case ACTION_MODE_STABLE_END:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_IDLE);
        }
        UpdateAction();
        break;
    case ACTION_MODE_DEAD:
        UpdateDead();
        if (!mAction.mIsEnd) {
            UpdateAction();
        }
        break;
    default:
        SetActionMode(ACTION_MODE_IDLE);
        break;
    }
}

void Em315Coffin::UpdateAction() {
    float speed = 0.0f;
    float speedRate = 1.0f;
    atn::Vector3 rotation = mRotation;
    bool isLookAtTarget = false;
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
        case ACTION_MODE_IDLE:
            mAction.mIsEnd = 1;
            break;
        case ACTION_MODE_APPROACH: {
            mAIData.mPointMove.Update();
            atn::Vector3 direction = mAIData.mPointMove.GetMoveVector();
            speed = direction.GetLength();
            if (speed > 0.0001f) {
                rotation = atn::GetRotationFromDirection(direction.GetNormalize());
            }
            if (mAIData.mPointMove.IsStopped()) {
                mAction.mIsEnd = 1;
            }
            break;
        }
        case ACTION_MODE_BATTLE_MOVE:
            if (mAIData.mTarget != 0) {
                isLookAtTarget = true;
                atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
                speed = difference.GetLength();
                if (speed < 0.0001f) {
                    speed = 0.0f;
                    rotation = mRotation;
                } else {
                    difference.Normalize();
                    if (speed < 0.8f * mAITable->mBattleMoveRange) {
                        speed = speed < 20.0f ? 1.0f : 0.5f;
                        rotation = atn::GetRotationFromDirection(-difference);
                    } else if (speed > 1.2f * mAITable->mBattleMoveRange) {
                        speed = 1.0f;
                        rotation = atn::GetRotationFromDirection(difference);
                    } else if (Config::Order()->GetSurround().enabled) {
                        atn::Vector3 goal = BattleTask::Order()->CalcBattlePosition(this);
                        atn::Vector3 toGoal = goal - mPosition;
                        speed = toGoal.GetLength();
                        if (speed > 0.0f) {
                            toGoal.Normalize();
                        }
                        if (speed < 3.0f) {
                            if (speed > 0.0f) {
                                rotation = atn::GetRotationFromDirection(toGoal);
                            } else {
                                rotation = mRotation;
                            }
                            speed = 0.0f;
                        } else if (speed > 10.0f) {
                            if (difference.Cross(toGoal).y >= 0.0f) {
                                rotation = atn::GetRotationFromDirection(atn::Vector3(0.0f, 1.0f,
                                                                                      0.0f).Cross(difference));
                            } else {
                                rotation = atn::GetRotationFromDirection(difference.Cross(atn::Vector3(0.0f, 1.0f,
                                                                                                       0.0f)));
                            }
                        } else {
                            rotation = atn::GetRotationFromDirection(toGoal);
                        }
                        speedRate = Config::Order()->GetSurround().moveSpeedRatio;
                    } else {
                        speed = 0.0f;
                        rotation = atn::GetRotationFromDirection(difference);
                    }
                }
            }
            break;
        case ACTION_MODE_WIDE_ATTACK: {
            mModel.SetMotionSpeed(0, GetStatus()->GetMotionSpeedRate());
            float frame = mModel.GetMotionFrame(0);
            if (mAction.mState == 0) {
                atn::Vector3 hips = mModel.GetNodeMatrix("hips")->GetTranslation();
                mJumpEnd = mJumpTarget->GetPosition() - GetDirection() * 10.0f;
                atn::ColliResult entry;
                atn::Vector3 start = mJumpEnd;
                start.y += 1.0f;
                atn::Vector3 end = start;
                end.y -= 20.0f;
                if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                                  0)) {
                    mJumpEnd.y = entry.mContact.y;
                }
                if (mJumpEnd.y - mPosition.y >= 35.0f) {
                    mAction.mIsEnd = 1;
                } else {
                    atn::Vector3 direction = mJumpEnd - hips;
                    mJumpRotation = atn::GetRotationFromDirection(direction);
                    mJumpRotation.x -= (float)M_PI / 2;
                    float step = atn::RenderConfig::Order()->GetFrameStep() * GetStatus()->GetMotionSpeedRate();
                    mPosition.y += step;
                    mRotation.y = mJumpRotation.y;
                    mRotation.x += step * (0.15f * atn::NormalizeAngle(mJumpRotation.x - mRotation.x));
                    if (frame >= 25.0f) {
                        mJumpStart = mPosition;
                        mAction.mState++;
                    }
                }
            } else if (mAction.mState == 1) {
                if (frame >= 36.0f) {
                    mPosition = atn::Lerp(mJumpStart, mJumpEnd, MIN(1.0f, (frame - 35.0f) / 4.0f));
                }
                if (frame >= 39.0f) {
                    BattleTask::Order()->Explode(this, db::GetSkill(mWideAttack.mSkillId), mAction.mHitId,
                                                 mColliCapsule.GetShape().mStart, atn::constant::VEC3_ZERO, 0.0f, 0, 30,
                                                 -1, -1, 1.0f);
                    mAction.mState++;
                }
                if (mModel.GetMotionNo(0) != MOTION_ID::CH_SK02A) {
                    mAction.mIsEnd = 1;
                }
            } else {
                if (frame >= 43.0f) {
                    mModel.SetMotionSpeed(0, 1.0f);
                } else if (frame >= 39.999f) {
                    mModel.SetMotionSpeed(0, 0.1f);
                }
                if (frame >= mModel.GetMotionEndFrame(0) || mModel.GetMotionNo(0) != MOTION_ID::CH_SK02A) {
                    mAction.mIsEnd = 1;
                }
            }
            return;
        }
        case ACTION_MODE_SHADE_RAY:
            if (mAIData.mTarget != 0) {
                atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
                if (!(atn::Abs(difference.GetSquareLength()) < FLT_EPSILON)) {
                    difference.Normalize();
                }
                rotation = atn::GetRotationFromDirection(difference);
                float frame = mModel.GetMotionFrame(0);
                if (mAction.mState == 0) {
                    if (frame >= mModel.GetMotionEndFrame(0)) {
                        mAction.mState++;
                        mAction.mTimer = 0;
                        mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 1, 0.1f, 1);
                        StartRayEffect();
                    }
                } else if (mAction.mState == 1) {
                    int ctrlMode = mAIData.mTarget->GetCtrlMode();
                    int action = mAIData.mTarget->GetCtrlModeSub();
                    if (mAction.mTimer >= mFrame || ctrlMode != CONTROL_MODE_PROGRAM ||
                        action != CTRL_SUB_BOUND_SHADE) {
                        mAction.mState++;
                        mAction.mTimer = 0;
                        mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 1, 0.1f, 1);
                        mRayAttack.StartCoolTime();
                        mDrainAttack.StartCoolTime();
                        StopRayEffect();
                        atn::EffectManager::GetInstance()->GroupClear(this, 0, 1);
                    }
                } else if (frame >= mModel.GetMotionEndFrame(0)) {
                    mAction.mIsEnd = 1;
                    mAIData.mTarget->RemoveAttacker(this);
                }
            }
            break;
        case ACTION_MODE_CONTROL: {
            mAIData.mPointMove.Update();
            atn::Vector3 direction = mAIData.mPointMove.GetMoveVector();
            speed = direction.GetLength();
            if (speed > 0.0001f) {
                rotation = atn::GetRotationFromDirection(direction.GetNormalize());
            }
            if (mAIData.mPointMove.IsStopped()) {
                mAction.mIsEnd = 1;
            }
            break;
        }
        case ACTION_MODE_STABLE:
            return;
        case ACTION_MODE_STABLE_END: {
            float frame = mModel.GetMotionFrame(0);
            if (frame >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            break;
        }
        case ACTION_MODE_DEAD: {
            float frame = mModel.GetMotionFrame(0);
            if (frame >= mModel.GetMotionEndFrame(0)) {
                atn::EffectManager::GetInstance()->SetFadeNear(1);
                atn::EffectManager::GetInstance()->SetGroup(0, 0);
                atn::EffectManager::GetInstance()->PlayEfp(mCm007Efp, 0, mPosition, mRotation, 3.0f);
                atn::EffectManager::GetInstance()->SetFadeNear(0);
                atn::SE::Play("SE_BTCOM_023", mPosition, 1.0f, 0, -1);
                mAction.mIsEnd = 1;
            }
            break;
        }
        }
    } else {
        UpdateAutoMove();
        return;
    }
    if (isLookAtTarget && GetLookTarget() != 0) {
        MoveLockOn(speed, rotation, mMoveSpeed * speedRate);
    } else {
        MoveWithTurn(speed, rotation, mMoveSpeed * speedRate, 0);
    }
}

void Em315Coffin::UpdateColliCapsule() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start(mPosition.x, mPosition.y + mColliSphere.mRadius, mPosition.z);
    const atn::Matrix3x4* hips = mModel.GetNodeMatrix("hips");
    if (hips != 0) {
        start = hips->GetTranslation();
    }
    atn::Vector3 end;
    end = start;
    atn::Vector3 offset(0.0f, mCollisionHeight - 2.0f * mColliSphere.mRadius, 0.0f);
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    offset.Transform(matrix);
    end += offset;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
    mColliCapsule.SetAttributeFlags(atn::ColliAttribute::FLAG_PASS_ENEMY);
}

void Em315Coffin::StartRayEffect() {
    StopRayEffect();
    atn::Vector3 start = mColliCapsule.GetEnd();
    atn::Vector3 end = mAIData.mTarget->GetColliCapsule()->GetEnd();
    atn::Vector3 direction = end - start;
    float length = direction.GetLength();
    if (!(atn::Abs(length) < FLT_EPSILON)) {
        direction.Normalize();
    }
    atn::eff::nbEffGroup(this, 0);
    atn::EffectManager::instance_->PlayEfp(mBs023aEfp, &mModel, 1.0f);
    atn::EffectManager::instance_->PlayEfp(mBs023dEfp, mAIData.mTarget->GetModel(), 1.0f);
    mEffectMatrix = atn::TransMatrix(start);
    mEffectMatrix.Rotate(atn::GetRotationFromDirection(direction));
    mEffectMatrix.Scale(1.0f, 1.0f, length / 20.0f);
    atn::EffectManager::instance_->PlayEx(&mBs023bEff, -1, 5, &mEffectMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
}

void Em315Coffin::StopRayEffect() {
    if (atn::EffectManager::instance_->GroupCheck(this, 0)) {
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
    }
}

void Em315Coffin::SetMindows(atn::MindowsFolder* folder) {
    char name[0x100];
    sprintf(name, "Em315 Coffin[%d]\0", mScriptID);
    folder = mMindows.CreateFolder(folder, name);
    AddTransformMindows(folder);
    atn::MindowsFolder* drainFolder = folder->AddFolder("DrainAttack");
    drainFolder->AddInt("SkillId", &mDrainAttack.mSkillId, 0, 99999, 1, 0, 0);
    drainFolder->AddInt("CoolTime", &mDrainAttack.mCoolTime, 0, 99999, 1, 0, 0);
    atn::MindowsFolder* wideFolder = folder->AddFolder("WideAttack");
    wideFolder->AddInt("SkillId", &mWideAttack.mSkillId, 0, 99999, 1, 0, 0);
    wideFolder->AddInt("CoolTime", &mWideAttack.mCoolTime, 0, 99999, 1, 0, 0);
    atn::MindowsFolder* rayFolder = folder->AddFolder("RayAttack");
    rayFolder->AddInt("SkillId", &mRayAttack.mSkillId, 0, 99999, 1, 0, 0);
    rayFolder->AddInt("CoolTime", &mRayAttack.mCoolTime, 0, 99999, 1, 0, 0);
    rayFolder->AddInt("Frame", &mFrame, 0, 99999, 1, 0, 0);
}

