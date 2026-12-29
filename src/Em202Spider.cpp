#include "Em202Spider.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Em202SpiderBase.h"
#include "Event/CommonData.h"
#include "FriendManager.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// Sounds of the needle attack, charge and shot, and of the legs in a wall. The names are descriptive.
static const char* const SPIDER_SE[3] = {"SE_EM202_008", "SE_EM202_002", "SE_DG001_014"};
static const char* const LEG_SE_GROUP = "GROUP_DG001";

// Middle of the player and the friends that are alive. Inlined, the registers show it; the name is descriptive.
static inline void GetPartyCenter(atn::Vector3& position) {
    int count = 1;
    position = atn::constant::VEC3_ZERO;
    position = PlayerManager::instance_->GetCharaTop()->GetPosition();
    for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
        if (!chara->IsDead()) {
            count++;
            position += chara->GetPosition();
        }
    }
    float scale = 1.0f / count;
    position *= scale;
}

inline void Em202Spider::ResetAction() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

inline void Em202Spider::StopEffects() {
    mNeedleChargeSound.Stop(15, 0);
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
}

inline void Em202Spider::StartWait() {
    ResetAction();
    mActionMode = ACTION_MODE_NORMAL;
    SetControlMode(CONTROL_MODE_ACTION);
    StopEffects();
}

inline void Em202Spider::StartStun() {
    ResetAction();
    mActionMode = ACTION_MODE_STUN;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 1, 0.1f, 1);
    atn::eff::nbEffGroup(this, 200);
    atn::EffectManager::instance_->PlayEfp(mSc00301bEfp, &mModel, 1.0f);
    BattleTask::Order()->PopupCondition(GetCapsuleCenter(), CharaStatus::COND_PARALYSIS);
}

inline void Em202Spider::StartRun(int pointId) {
    if (m1stNeedlePoint > 0) {
        ResetAction();
        mActionMode = ACTION_MODE_RUN;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mRunPointId = pointId;
        MoveToWarpPoint(pointId, CharaPointMove::FLAG_EXACT_POINT);
        mIsRunning = 1;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 2.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 1, 0.1f, 1);
    }
}

inline void Em202Spider::StartRun(CharaTask* target) {
    if (target != 0) {
        ResetAction();
        mActionMode = ACTION_MODE_RUN;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mRunPointId = 0;
        MoveToChara(target, 0.0f, 2);
        mIsRunning = 1;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 2.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 1, 0.1f, 1);
    }
}

inline PlayerTask* Em202Spider::GetNearestPlayer() const {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    PlayerTask* nearest = 0;
    float minLength = 1.0e16f;
    for (; player != 0; player = player->GetNext()) {
        if (player->IsLiving()) {
            float squareLength = (player->GetPosition() - mPosition).GetSquareLength();
            if (squareLength < minLength) {
                minLength = squareLength;
                nearest = player;
            }
        }
    }
    return nearest;
}

// ACTION_MODE_RUN_TO_NEEDLE_POINT: runs to the first needle point.
inline void Em202Spider::RunToNeedlePoint() {
    const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(mRunPointId);
    atn::Vector3 difference = mPosition - point->mPosition;
    difference.y = 0.0f;
    if (difference.GetSquareLength() < 100.0f) {
        mIsRunning = 0;
        StartNeedle(mTarget);
    } else {
        UpdateMove();
    }
}

// ACTION_MODE_RUN_AWAY: runs to an outer point and from there to two needle points.
inline void Em202Spider::RunAway() {
    const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(mRunPointId);
    atn::Vector3 difference = mPosition - point->mPosition;
    difference.y = 0.0f;
    if (difference.GetSquareLength() < 100.0f) {
        if (mRunPointIndex < 2) {
            mRunPointId = mRunPoints[mRunPointIndex];
            MoveToWarpPoint(mRunPointId, CharaPointMove::FLAG_EXACT_POINT);
            mRunPointIndex++;
        } else {
            mIsRunning = 0;
            StartNeedle(mTarget);
        }
    } else {
        UpdateMove();
    }
}

Em202Spider::Em202Spider(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mActionTimer(0), mStopDistance(55.0f), mStartState(START_STATE_1ST),
      mMustJump(0),
      mTarget(0), mRunPointIndex(0), mDamageSum(0), mMustRunAway(0), mRunPointId(0), mCrowSkill(0), mJumpAttackSkill(0),
      mTackleSkill(0), mDashSkill(0), mNeedleSkill(0), mIsRunning(0), mStepTimer(0), mAttackCount(0),
      mActionAfterJump(0), mNeedleCount(0), mNeedleChargeTime(60), mAfterTurnAction(0), mTurnAngle(0.0f),
      mTackleCount(0), mWallEffectTimer(0), mPlayUc019Efp(1), mBodyColor(1.0f, 1.0f, 1.0f, 1.0f) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mCtrlMode = CONTROL_MODE_ACTION;
    mNeedlePoint.clear();
    mOuterPoint.clear();
    mRunPoints[0] = 0;
    mRunPoints[1] = 0;
    mIsRunning = 0;
    m1stNeedlePoint = 0;
    mTacklePoint = 0;
    Event::String path("database/chara/special/");
    Event::String name("db_em202_00_00.csv");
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
    mUc019Efp.LoadRequest("/effect/ef_uc019.efp");
    mSk002bEff.LoadRequest("/effect/ef_sk002b.eff");
    mUc001Efp.LoadRequest("/effect/ef_uc001.efp");
    mSk002dEfp.LoadRequest("/effect/ef_sk002d.efp");
    mUc007Efp.LoadRequest("/effect/ef_uc007.efp");
    mSc00301bEfp.LoadRequest("/effect/ef_sc003_01b.efp");
}

Em202Spider::~Em202Spider() {}

bool Em202Spider::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mUc019Efp.IsLoading() &&
        !mSk002bEff.IsLoading() && !mUc001Efp.IsLoading() && !mSk002dEfp.IsLoading() && !mUc007Efp.IsLoading() &&
        !mSc00301bEfp.IsLoading() && !mParamFile.IsLoading()) {
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "start_state") == 0) {
                    const char* state = csv.GetNextCell();
                    if (strcmp(state, "1st") == 0) {
                        mStartState = START_STATE_1ST;
                    } else if (strcmp(state, "2nd") == 0) {
                        mStartState = START_STATE_2ND;
                    }
                } else if (strcmp(cell, "1st_needle_point") == 0) {
                    m1stNeedlePoint = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleChargeTime") == 0) {
                    mNeedleChargeTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "tackle_point") == 0) {
                    mTacklePoint = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "CrowSkillID") == 0) {
                    mCrowSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "JumpAttackSkillID") == 0) {
                    mJumpAttackSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "TackleSkillID") == 0) {
                    mTackleSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "DashSkillID") == 0) {
                    mDashSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "NeedleSkillID") == 0) {
                    mNeedleSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "needle_point") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* needlePoint = GameTask::instance_->FindPoint(id);
                        if (needlePoint != 0) {
                            mNeedlePoint.push_back(needlePoint);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "outer_point") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* outerPoint = GameTask::instance_->FindPoint(id);
                        if (outerPoint != 0) {
                            mOuterPoint.push_back(outerPoint);
                        }
                    } while (id != 0);
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mOrgCollisionRadius = mCollisionRadius;
        mCollisionRadius = 25.0f;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em202Spider::Execute() {
    mAIData.mPrevTarget = mAIData.mTarget;
    if (mActionMode == ACTION_MODE_RUN || mActionMode == ACTION_MODE_TURN) {
        mTargetMode = TARGET_MODE_NONE;
    } else if (mStartState == START_STATE_1ST) {
        mTargetMode = TARGET_MODE_NONE;
        mTarget = GetNearestPlayer();
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTarget = mAIData.mTarget;
    }
    mAIData.mTarget = mTarget;
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else {
        if (mPlayUc019Efp != 0) {
            mPlayUc019Efp = 0;
            atn::eff::nbEffGroup(this, 1000);
            atn::EffectManager::instance_->PlayEfp(mUc019Efp, &mModel, 1.0f);
        }
        if (mCtrlMode == CONTROL_MODE_AI) {
            SetControlMode(CONTROL_MODE_ACTION);
        }
        switch (mActionMode) {
            case ACTION_MODE_CROW:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    StartWait();
                } else if (mModel.GetMotionFrame(0) >= 17.0f && mModel.GetMotionFrame(0) <= 22.0f) {
                    BattleTask::instance_->Attack(this, mCrowSkill, mHitId, 0.0f, 30, -1);
                }
                break;
            case ACTION_MODE_JUMP_ATTACK:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    StartWait();
                } else if (mModel.GetMotionFrame(0) >= 18.0f && mModel.GetMotionFrame(0) <= 20.0f) {
                    BattleTask::instance_->Attack(this, mJumpAttackSkill, mHitId, 0.0f, 30, -1);
                }
                break;
            case ACTION_MODE_TACKLE:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    StartWait();
                } else if (mModel.GetMotionFrame(0) >= 12.0f && mModel.GetMotionFrame(0) <= 17.0f) {
                    BattleTask::instance_->Attack(this, mTackleSkill, mHitId, 0.0f, 30, -1);
                }
                break;
            case ACTION_MODE_JUMP:
                UpdateJump();
                break;
            case ACTION_MODE_NEEDLE:
                UpdateNeedle();
                break;
            case ACTION_MODE_RUN_TO_NEEDLE_POINT:
                RunToNeedlePoint();
                break;
            case ACTION_MODE_RUN_AWAY:
                RunAway();
                break;
            case ACTION_MODE_RUN:
                UpdateRun();
                break;
            case ACTION_MODE_DEATH:
                ControlDead();
                break;
            case ACTION_MODE_TURN:
                UpdateTurn();
                break;
            case ACTION_MODE_GUARDED:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    StartWait();
                }
                break;
            case ACTION_MODE_STUN:
                if (mActionTimer >= 450) {
                    StartWait();
                }
                break;
            default:
                if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                    SelectAction();
                }
                if (mActionMode == ACTION_MODE_NORMAL) {
                    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                        if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
                            if (mTarget != mPointMove.mTarget) {
                                if (StartTurn(mTarget, ACTION_MODE_NORMAL)) {
                                    break;
                                }
                                SetControlMode(CONTROL_MODE_ACTION);
                            }
                        } else {
                            if (StartTurn(mTarget, ACTION_MODE_NORMAL)) {
                                break;
                            }
                            mCtrlMode = CONTROL_MODE_ACTION;
                            MoveToChara(mTarget, -1.0f, 0);
                        }
                    }
                    UpdateMove();
                }
                break;
        }
    }
    mCollisionRadius = mOrgCollisionRadius;
    UpdateStatus();
    Update();
    atn::Vector3 start(mPosition);
    start.y -= 7.0f;
    if (mActionMode == ACTION_MODE_NEEDLE) {
        atn::Vector3 offset = GetDirection() * 20.0f;
        start += offset;
        mColliSphere.mRadius = mCollisionRadius;
        mColliSphere.mCenter = start;
        mColliSphere.mCenter.y += mColliSphere.mRadius;
    }
    atn::Vector3 end;
    end = start;
    end.y = mPosition.y + mCollisionRadius;
    mColliCapsule.Set(start, end, mCollisionRadius);
    mWallEffectTimer++;
    if (mActionMode == ACTION_MODE_RUN) {
        mWallEffectTimer++;
    }
    if (mWallEffectTimer > 10 &&
        ((mActionMode >= ACTION_MODE_RUN && mActionMode <= ACTION_MODE_TURN) || mActionMode == ACTION_MODE_NORMAL)) {
        UpdateWallEffect();
        mWallEffectTimer = 0;
    }
}

void Em202Spider::Draw() {
    atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);
    if (mStatus.IsDefenseDown()) {
        color = gGuardOffColor;
    }
    mBodyColor = Lerp(mBodyColor, color, 0.15f);
    mModel.FindMaterial("em202_body")->SetMatColor(atn::ToGXColor(mBodyColor));
    mModel.FindMaterial("em202_tail")->SetMatColor(atn::ToGXColor(mBodyColor));
    DrawRegister();
}

void Em202Spider::Damaged(AttackInfo& info, int unused) {
    if (!mStatus.IsDefenseDown() && mActionMode != ACTION_MODE_GUARDED) {
        if (mActionMode >= ACTION_MODE_JUMP && mActionMode <= ACTION_MODE_NEEDLE) {
            info.mForce = atn::constant::VEC3_ZERO;
        }
        if (info.mSkill->mType != db::Skill::TYPE_MAGIC) {
            bool guard = false;
            float dot = (info.mHitPosition - mPosition).Dot(GetDirection());
            // BUG: the angle is in degrees, but cos takes radians.
            if (mActionMode >= ACTION_MODE_JUMP && mActionMode <= ACTION_MODE_NEEDLE) {
                if (dot < -(float)cos(90.0)) {
                    guard = true;
                }
            } else if (dot > (float)cos(90.0)) {
                guard = true;
            }
            if (guard) {
                info.mForce = atn::constant::VEC3_ZERO;
                info.mIsGuarded = 1;
            }
        }
    }
    if (mActionMode == ACTION_MODE_STUN) {
        info.mForce *= 0.0f;
    }
    float squareLength = info.mForce.GetSquareLength();
    if (!(fabsf(squareLength) < FLT_EPSILON) && squareLength >= 25.0f) {
        info.mForce.Normalize();
        info.mForce *= 4.9f;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em202Spider::DamagedSub(AttackInfo& info) {
    mDamageSum += info.mResult.mAmount;
    if (mCtrlMode == CONTROL_MODE_PROGRAM && (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
        mActionMode = ACTION_MODE_NORMAL;
        ResetAction();
        StopEffects();
    }
    if (IsDead()) {
        StartDeath();
        return;
    }
    if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
        StartStun();
    }
    switch (mStartState) {
        case START_STATE_1ST:
            if (info.mSkill->mType == db::Skill::TYPE_MAGIC || mDamageSum >= 60.0f) {
                mMustJump = 1;
            }
            break;
        case START_STATE_2ND:
            if (mActionMode != ACTION_MODE_JUMP && mActionMode != ACTION_MODE_NEEDLE) {
                if (info.mSkill->mType == db::Skill::TYPE_MAGIC) {
                    mMustRunAway = 1;
                }
                mDamageSum = 0;
            }
            if (mDamageSum >= 120) {
                mMustRunAway = 1;
            }
            break;
    }
}

void Em202Spider::UpdateDamageSphere() {
    if (mDamageSpheres.size() != 0) {
        if (mActionMode == ACTION_MODE_NEEDLE) {
            atn::Vector3 offset = GetDirection() * 20.0f;
            mDamageSpheres[0].mRadius = 1.5f * mCollisionRadius;
            mDamageSpheres[0].mPosition = mPosition + mColliOffset + offset;
            mDamageSpheres[0].mPosition.y += 0.5f * mDamageSpheres[0].mRadius;
        } else {
            mDamageSpheres[0].mRadius = 1.5f * mCollisionRadius;
            mDamageSpheres[0].mPosition = mPosition + mColliOffset;
            mDamageSpheres[0].mPosition.y += 0.5f * mDamageSpheres[0].mRadius;
        }
    }
}

void Em202Spider::StartGuarded(int noPush) {
    ResetAction();
    mActionMode = ACTION_MODE_GUARDED;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_DAMAGE;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA12, 0.0f, 0, 0, 0.05f, 1);
}

void Em202Spider::UpdateMove() {
    float distance = 0.0f;
    float rate = 1.0f;
    atn::Vector3 rotation(mRotation);
    bool pointMove = false;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move(mPointMove.GetMoveVector());
        distance = move.GetLength();
        if (distance > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
        move = mTarget->GetPosition() - mPosition;
        move.y = 0.0f;
        float targetDistance = move.GetLength();
        if (mActionMode == ACTION_MODE_RUN_TO_NEEDLE_POINT) {
            mRotation = atn::GetRotationFromDirection(atn::Vector3(0.0f, 0.0f, -1.0f));
        } else {
            move.Normalize();
            atn::DirectionToRotation(move);
            mRotation.y = move.y;
        }
        if ((mActionMode < ACTION_MODE_RUN || mActionMode > ACTION_MODE_RUN_AWAY) && targetDistance < mStopDistance) {
            if (targetDistance < 0.8f * mStopDistance) {
                rotation = -atn::GetRotationFromDirection(move.GetNormalize());
                rate = 1.0f;
            } else {
                rate = 0.0f;
            }
        }
        pointMove = true;
        if (mIsRunning != 0) {
            rate *= 2.0f;
            if (mDashSkill != 0) {
                SpecialEnemyBase::DamageGimmicks(mPosition, GetDirection(), 20, mDashSkill->mEffect.mRadius,
                                                 mDashSkill->mEffect.mAngle);
                BattleTask::instance_->Attack(0, 0, this, mDashSkill, mHitId, rotation.y - mRotation.y, 30, -1);
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    if (pointMove) {
        MoveWithoutTurn(distance, rotation, mMoveSpeed * rate);
    } else {
        MoveWithTurn(distance, rotation, mMoveSpeed * rate, 0);
    }
}

void Em202Spider::SelectAction() {
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 position(mTarget->GetPosition());
    float distance = (position - mPosition).GetLength();
    switch (mStartState) {
        case START_STATE_1ST:
            if (mMustJump == 0) {
                if (mAttackCount < 2) {
                    if (distance < 50.0f) {
                        StartCrow(mTarget);
                        mAttackCount++;
                    }
                } else {
                    StartRunToNeedlePoint();
                    mAttackCount = 0;
                }
            } else {
                StartJump(mTarget, ACTION_MODE_RUN);
                mStartState = START_STATE_2ND;
                mMustJump = 0;
                mDamageSum = 0;
            }
            break;
        case START_STATE_2ND:
            if (mMustRunAway == 0 && mTackleCount < 3) {
                if (mActionTimer > 60) {
                    if (mAttackCount < 2) {
                        if (distance < 50.0f) {
                            StartCrow(mTarget);
                            mAttackCount++;
                        }
                    } else if (distance < 50.0f) {
                        StartTackle(mTarget);
                        mAttackCount = 0;
                        mTackleCount++;
                    }
                }
            } else {
                StartRunAway();
                mAttackCount = 0;
                mTackleCount = 0;
                mMustRunAway = 0;
                mDamageSum = 0;
            }
            break;
    }
}

static const char* LEG_NODES[6] = {"leftbackarm2",  "leftmiddlearm2",  "leftfrontarm2",
                                   "rightbackarm2", "rightmiddlearm2", "rightfrontarm2"};

void Em202Spider::UpdateWallEffect() {
    bool played = false;
    for (int i = 0; i < 6; i++) {
        atn::Vector3 end;
        end = mModel.GetNodeMatrix(LEG_NODES[i])->GetTranslation();
        end -= GetPosition();
        end.x *= 1.3f;
        end.z *= 1.3f;
        end += GetPosition();
        end.y = mPosition.y;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, GetPosition(), end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                      0)) {
            if (!played && atn::SE::IsLoadedBank(LEG_SE_GROUP)) {
                atn::SE::Play(SPIDER_SE[2], entry.mPosition, 1.0f, 0, -1);
                played = true;
            }
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mUc007Efp, entry.mPosition, atn::constant::VEC3_ZERO, 1.0f);
        }
    }
}

void Em202Spider::UpdateJump() {
    if (mStepTimer < 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mStepTimer = 0;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK04C, 0.0f, 1, 0, 0.1f, 1);
        }
    } else if (mStepTimer < 30) {
        mStepTimer++;
    } else {
        switch (mActionAfterJump) {
            case 5:
                StartNeedle(mTarget);
                break;
            case 6:
                StartRun(mTacklePoint);
                break;
            default:
                StartWait();
                break;
        }
        mActionAfterJump = 0;
        mStepTimer = -1;
    }
}

void Em202Spider::UpdateNeedle() {
    switch (mNeedleState) {
        case NEEDLE_START:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mNeedleState = NEEDLE_CHARGE;
                atn::eff::nbEffGroup(this, 100);
                atn::EffectManager::instance_->PlayEfp(mSk002dEfp, &mModel, 1.0f);
                mNeedleChargeSound = atn::SE::Play(SPIDER_SE[0], mPosition, 1.0f, 0, -1);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 1, 0, 0.1f, 1);
            }
            break;
        case NEEDLE_CHARGE:
            mStepTimer++;
            if (mStepTimer >= mNeedleChargeTime) {
                mNeedleState = NEEDLE_SHOOT;
                mStepTimer = 0;
                atn::EffectManager::instance_->GroupClear(this, 100, 1);
                mNeedleChargeSound.Stop(0, 0);
                atn::SE::Play(SPIDER_SE[1], mPosition, 1.0f, 0, -1);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02C, 0.0f, 0, 0, 0.1f, 1);
            }
            break;
        case NEEDLE_SHOOT:
            if (mModel.GetMotionFrame(0) >= 7.0f && mModel.GetMotionFrame(0) <= 9.0f) {
                atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
                atn::Vector3 direction = GetDirection();
                BattleTask::instance_->Throw(this, mNeedleSkill, position, direction, 0, 0, 0, 0.0f, 1.0f);
            } else if (12.5f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) < 13.5f) {
                mStepTimer++;
                if (mStepTimer < 15) {
                    mModel.SetMotionFrame(0, 12.0f);
                }
            } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mNeedleCount++;
                if (mStartState == START_STATE_1ST && mNeedleCount >= 2) {
                    StartJump(mTarget, ACTION_MODE_RUN);
                    mStartState = START_STATE_2ND;
                } else if (mStartState == START_STATE_2ND) {
                    StartRun(mTarget);
                } else {
                    StartWait();
                }
            }
            break;
    }
}

void Em202Spider::UpdateRun() {
    mStepTimer++;
    if (mRunPointId <= 0) {
        if ((mTarget->GetPosition() - mPosition).GetSquareLength() < 2500.0f) {
            StartTackle(mTarget);
            mIsRunning = 0;
            return;
        }
    } else {
        const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(mRunPointId);
        atn::Vector3 difference = mPosition - point->mPosition;
        difference.y = 0.0f;
        float squareLength = difference.GetSquareLength();
        if (squareLength < 100.0f) {
            StartWait();
            mIsRunning = 0;
            return;
        }
    }
    UpdateMove();
}

void Em202Spider::UpdateTurn() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        switch (mAfterTurnAction) {
            case ACTION_MODE_NORMAL:
                StartWait();
                break;
            case ACTION_MODE_CROW:
                StartCrow(mTurnTarget);
                break;
            case ACTION_MODE_JUMP_ATTACK:
                StartTackle(mTurnTarget);
                break;
            case ACTION_MODE_TACKLE:
                StartTackle(mTurnTarget);
                break;
            case ACTION_MODE_NEEDLE:
                StartNeedle(mTurnTarget);
                break;
        }
    } else if (5.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 16.0f) {
        mRotation.y += mTurnAngle * mModel.GetMotionSpeed(0) / 12.0f;
    }
}

void Em202Spider::ControlDead() {
    if (mModel.GetMotionNo(0) != MOTION_ID::CH_DDA00A) {
        StartDeath();
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 29) {
                atn::EffectManager::instance_->GroupClear(this, 1000, 1);
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mUc001Efp, &mModel, 1.0f);
                StopModelEfp(1);
            }
        } else {
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else {
        mDeadTime = 30;
    }
}

void Em202Spider::StartCrow(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_CROW)) {
        ResetAction();
        mActionMode = ACTION_MODE_CROW;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        atn::Vector3 position(target->GetPosition());
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202Spider::StartTackle(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_TACKLE)) {
        ResetAction();
        mActionMode = ACTION_MODE_TACKLE;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        atn::Vector3 position(target->GetPosition());
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202Spider::StartJump(CharaTask* target, int next) {
    ResetAction();
    mActionMode = ACTION_MODE_JUMP;
    SetControlMode(CONTROL_MODE_ACTION);
    mActionAfterJump = next;
    mStepTimer = -1;
    atn::Vector3 position(target->GetPosition());
    mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 0, 0, 0.1f, 1);
}

void Em202Spider::StartNeedle(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_NEEDLE)) {
        ResetAction();
        mActionMode = ACTION_MODE_NEEDLE;
        SetControlMode(CONTROL_MODE_ACTION);
        if (mStartState == START_STATE_1ST) {
            mRotation = atn::GetRotationFromDirection(atn::Vector3(0.0f, 0.0f, -1.0f));
        } else {
            // Middle of the player and the friends that are alive.
            atn::Vector3 position;
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            if (player->GetAttractHate()) {
                position = player->GetPosition();
            } else {
                GetPartyCenter(position);
            }
            mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        }
        mStepTimer = 0;
        mNeedleState = NEEDLE_START;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202Spider::StartRunToNeedlePoint() {
    if (m1stNeedlePoint > 0) {
        ResetAction();
        mActionMode = ACTION_MODE_RUN_TO_NEEDLE_POINT;
        mRunPointId = m1stNeedlePoint;
        MoveToWarpPoint(mRunPointId, CharaPointMove::FLAG_EXACT_POINT);
        mStepTimer = 0;
        mIsRunning = 1;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 2.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202Spider::StartRunAway() {
    int outer = 0;
    // Looks for a wall beside and in front of the spider.
    atn::ColliResult sideEntry;
    atn::ColliResult frontEntry;
    atn::Vector3 end;
    end = atn::Vector3(1000.0f * -GetDirection().x, 0.0f, 0.0f);
    end += GetPosition();
    int side =
        atn::ColliList::instance_->FindSegmentHit(&sideEntry, GetPosition(), end, atn::ColliList::QUERY_NO_CHARA, 0, 0);
    if (side != 0 && (sideEntry.mOwner->GetFlags() & atn::ColliBase::FLAG_TREE) != atn::ColliBase::FLAG_TREE) {
        side = 0;
    }
    end = atn::Vector3(0.0f, 0.0f, 1000.0f * -GetDirection().z);
    end += GetPosition();
    int front =
        atn::ColliList::instance_->FindSegmentHit(&frontEntry, GetPosition(), end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                  0);
    if (front != 0 && (frontEntry.mOwner->GetFlags() & atn::ColliBase::FLAG_TREE) != atn::ColliBase::FLAG_TREE) {
        front = 0;
    }
    atn::Vector3 wall;
    if (side != 0 && front != 0) {
        wall = sideEntry.mPosition;
        if ((GetPosition() - frontEntry.mPosition).GetSquareLength() <
            (GetPosition() - sideEntry.mPosition).GetSquareLength()) {
            wall = frontEntry.mPosition;
        }
    } else if (side != 0) {
        wall = sideEntry.mPosition;
    } else if (front != 0) {
        wall = frontEntry.mPosition;
    } else {
        return;
    }
    // Outer point that is the nearest to the wall.
    float minLength = 1.0e16f;
    for (unsigned int i = 0; i < mOuterPoint.size(); i++) {
        float squareLength = (wall - mOuterPoint[i]->mPosition).GetSquareLength();
        if (minLength > squareLength) {
            minLength = squareLength;
            outer = i;
        }
    }
    // The needle points are half as many. Takes the ones that are far from the players.
    atn::Vector3 center;
    GetPartyCenter(center);
    int count = mNeedlePoint.size();
    int needle;
    if (outer % 2 == 1) {
        int prev = outer / 2 - 1;
        if (prev < 0) {
            prev = count - 1;
        }
        if (prev >= count) {
            prev = 0;
        }
        int next = outer / 2 + 1;
        if (next < 0) {
            next = count - 1;
        }
        if (next >= count) {
            next = 0;
        }
        float prevSquareLength = (center - mNeedlePoint[prev]->mPosition).GetSquareLength();
        float nextSquareLength = (center - mNeedlePoint[next]->mPosition).GetSquareLength();
        if (prevSquareLength > nextSquareLength) {
            needle = prev;
        } else {
            needle = next;
        }
    } else {
        needle = outer / 2;
    }
    mRunPoints[0] = mNeedlePoint[needle]->mId;
    int prev = needle - 1;
    if (prev < 0) {
        prev = count - 1;
    }
    if (prev >= count) {
        prev = 0;
    }
    int next = needle + 1;
    if (next < 0) {
        next = count - 1;
    }
    if (next >= count) {
        next = 0;
    }
    float prevSquareLength = (center - mNeedlePoint[prev]->mPosition).GetSquareLength();
    float nextSquareLength = (center - mNeedlePoint[next]->mPosition).GetSquareLength();
    if (prevSquareLength > nextSquareLength) {
        mRunPoints[1] = mNeedlePoint[prev]->mId;
    } else {
        mRunPoints[1] = mNeedlePoint[next]->mId;
    }
    mRunPointIndex = 0;
    mRunPointId = mOuterPoint[outer]->mId;
    MoveToWarpPoint(mRunPointId, CharaPointMove::FLAG_EXACT_POINT);
    ResetAction();
    mActionMode = ACTION_MODE_RUN_AWAY;
    mStepTimer = 0;
    mIsRunning = 1;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 0, 0, 0.1f, 1);
}

int Em202Spider::StartTurn(CharaTask* target, int next) {
    if (mActionMode == ACTION_MODE_TURN) {
        return 0;
    }
    float angle = mRotation.y;
    float targetAngle = atn::GetRotationFromDirection(target->GetPosition() - mPosition).y;
    mTurnAngle = atn::NormalizeAngle(targetAngle - angle);
    if (-PI / 8.0f < mTurnAngle && mTurnAngle < PI / 8.0f) {
        return 0;
    }
    mAfterTurnAction = next;
    mTurnTarget = target;
    ResetAction();
    mActionMode = ACTION_MODE_TURN;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 1, 0.1f, 1);
    return 1;
}

void Em202Spider::StartDeath() {
    if (mActionMode == ACTION_MODE_NEEDLE && mNeedleState == NEEDLE_CHARGE) {
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
    }
    StopEffects();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEATH;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    AddDefeatExp();
}
