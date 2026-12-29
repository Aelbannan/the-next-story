#include "Em203GreaterDaemon.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <boost/function.h>

#include "BattleTask.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "HomingBullet.h"
#include "PlayerManager.h"
#include "Random.h"
#include "SkillEffectManager.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em203GreaterDaemon::TargetLine::Clear() {
    mTargetMatrix = atn::Matrix3x4::GetZero();
    mLineMatrix = atn::Matrix3x4::GetZero();
    mChara = 0;
    mDirection = atn::constant::VEC3_ZERO;
    mIsAttackLine = 0;
}

inline void Em203GreaterDaemon::ResetAction() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::Order()->GetHitId();
    mRouteRate = 0.0f;
    mChargeTimer = 0;
}

inline void Em203GreaterDaemon::StartGroundWait() {
    mActionMode = ACTION_MODE_GROUND_WAIT;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    SetCtrlModeSub(CTRL_SUB_ATTACK);
    mHitId = BattleTask::Order()->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN01, 0.0f, 1, 0, 0.1f, 1);
}

inline void Em203GreaterDaemon::StartTakeOff() {
    ResetAction();
    mActionMode = ACTION_MODE_TAKE_OFF;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN02, 0.0f, 0, 0, 0.1f, 1);
    SetControlMode(CONTROL_MODE_PROGRAM);
    SetCtrlModeSub(CTRL_SUB_ATTACK);
    GameScene* scene = GameTask::Order()->GetCurrentScene();
    int no = scene->FindMovePoint(mPosition, GetColliMask(), 0, 1, -1.0f, 1);
    const gs::MovePoint* point = &scene->mMovePointList[no - 1];
    mMoveDistance = point->mPosition - mPosition;
    mTurnAngle = atn::NormalizeAngle(atn::GetRotationFromDirection(mCenterPosition - point->mPosition).y - mRotation.y);
    mGroundTimer = 0;
}

// Can a skill with tension start ACTION_MODE_AIR_DAMAGE? Only while it is silenced, and not during some actions.
inline bool Em203GreaterDaemon::CanStartAirDamage(int mode) const {
    if (mNextAirAction != AIR_ACTION_NONE) {
        return false;
    }
    if (mode == 13) {
        return false;
    }
    if (mode == 19) {
        return false;
    }
    if (mode == 11) {
        if (mActionState == 0 && mModel.GetMotionFrame(0) <= 50.0f) {
            return false;
        }
    }
    return true;
}

inline bool Em203GreaterDaemon::IsWaitEnd() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 2.0f) {
        mRotation.y = atn::GetRotationFromDirection((mCenterPosition - mPosition).GetNormalize()).y;
        return true;
    }
    return false;
}

Em203GreaterDaemon::Em203GreaterDaemon(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mActionState(0), mActionTimer(0), mStepNo(0),
      mNextAirAction(AIR_ACTION_FLY),
      mFirstFlightDone(0), mLowHp(0), mSpecialBreathID(0), mCenterPoint(0), mRouteRate(0.0f), mFlownDistance(0.0f),
      mFlyingDist(1695.0f), mUnk1544(0), mBreathTimer(0), mBreathActive(0), mTargetDistance(0.0f), mChargeTimer(0),
      mUnk15E4(0.0f), mStepSkillIndex(0), mAbsorbCount(0), mTargetLineType(TARGET_LINE_HATE), mUnk1974(0),
      mDebugDisp(0),
      mFlySpeed(0.1f), mBulletSpeed(3.0f), mAngryAttachWaitTime(3), mAbsorbTime(1), mAbsorbNum(3), mAbsorbValue(10),
      mBreathExplodeDelay(20), mGrandTime(5), mGrandAttackTime(35), mGrandBreathTime(35) {
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_em203_00_00.csv");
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
    mRoutePoint = 0x34;
    mPrevRoutePoint = 0x33;
    mFlightStartPoint = 0;
    mFlightEndPoint = 0;
    mMoveDistance.Set(0.0f, 0.0f, 0.0f);
    mReadyLineEffect.mLineEff.LoadRequest("/effect/hateline/hate_line_06a.eff");
    mReadyLineEffect.mTargetEff.LoadRequest("/effect/hateline/ef_ui003_01.eff");
    mIdleLineEffect.mLineEff.LoadRequest("/effect/hateline/hate_line_06a.eff");
    mIdleLineEffect.mTargetEff.LoadRequest("/effect/hateline/hate_line_06b.eff");
    mAttackLineEffect.mLineEff.LoadRequest("/effect/hateline/hate_line_03a.eff");
    mAttackLineEffect.mTargetEff.LoadRequest("/effect/hateline/hate_line_03b.eff");
    mBs014aEfp.LoadRequest("/effect/hateline/ef_bs014a.efp");
    mBs012aEfp.LoadRequest("/effect/hateline/ef_bs012a.efp");
    mBs012b01Eff.LoadRequest("/effect/hateline/ef_bs012b_01.eff");
    mEv093Efp.LoadRequest("ef_ev093.efp");
    mMb005cEfp.LoadRequest("/effect/ef_mb005c.efp");
    mBs034cEfp.LoadRequest("/effect/ef_bs034c.efp");
}

Em203GreaterDaemon::~Em203GreaterDaemon() {}

bool Em203GreaterDaemon::Query() {
    if (!IsLoading() && !mParamFile.IsLoading() && !mBs014aEfp.IsLoading() && !mBs012aEfp.IsLoading() &&
        !mBs012b01Eff.IsLoading() && !mEv093Efp.IsLoading() && !mReadyLineEffect.IsLoading() &&
        !mIdleLineEffect.IsLoading() && !mAttackLineEffect.IsLoading() && !mMb005cEfp.IsLoading() &&
        !mBs034cEfp.IsLoading()) {
        mPointMove.SetMovePointType(2);
        SetTurnRate(1.0f);
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        GameScene* scene = GameTask::Order()->GetCurrentScene();
        if (mParamFile.GetBuffer() != 0 && scene != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            int skill;
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "FlyingDist") == 0) {
                    mFlyingDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "FlySpeed") == 0) {
                    mFlySpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "HoverSpeed") == 0) {
                    mHoverSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "BulletSpeed") == 0) {
                    mBulletSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "LimitAngle") == 0) {
                    mLimitAngle = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "AngryAttachWaitTime") == 0) {
                    mAngryAttachWaitTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AbsorbTime") == 0) {
                    mAbsorbTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AbsorbNum") == 0) {
                    mAbsorbNum = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AbsorbValue") == 0) {
                    mAbsorbValue = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "StunTime") == 0) {
                    mStunTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "StunAttackNum") == 0) {
                    mStunAttackNum = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "BreathExplodeDelay") == 0) {
                    mBreathExplodeDelay = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "GrandTime") == 0) {
                    mGrandTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "GrandAttackTime") == 0) {
                    mGrandAttackTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "GrandBreathTime") == 0) {
                    mGrandBreathTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "Arganan") == 0) {
                    int id = atn::atoi(csv.GetNextCell());
                    mArganan = PlayerManager::Order()->FindByScriptId(id);
                } else if (strcmp(cell, "FlyPoint") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                        if (point != 0) {
                            mFlyPoint.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "HoverPoint") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                        if (point != 0) {
                            mHoverPoint.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "CenterPoint") == 0) {
                    int id = atn::atoi(csv.GetNextCell());
                    mCenterPoint = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                } else if (strcmp(cell, "1stStepSkill") == 0) {
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mStepSkill[0].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "2ndStepSkill") == 0) {
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mStepSkill[1].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "3rdStepSkill") == 0) {
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mStepSkill[2].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "4thStepSkill") == 0) {
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mStepSkill[3].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "5thStepSkill") == 0) {
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mStepSkill[4].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "LaserID") == 0) {
                    mLaserID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "BreathID") == 0) {
                    mBreathID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "FlareID") == 0) {
                    mFlareID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "AbsorbSkill") == 0) {
                    mAbsorbSkill = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "TackleID") == 0) {
                    mTackleID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "ClawID") == 0) {
                    mClawID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "SpecialBreathID") == 0) {
                    mSpecialBreathID = db::GetSkill(::atoi(csv.GetNextCell()));
                }
            } while (csv.NextLine());
        }
        ClearTargetLines();
        const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(1001);
        if (point != 0) {
            mCenterPosition = point->mPosition;
        } else {
            mCenterPosition.Set(0.0f, 200.0f, 0.0f);
        }
        mRotation.y = atn::GetRotationFromDirection((mCenterPosition - mPosition).GetNormalize()).y;
        return true;
    }
    return false;
}

inline void Em203GreaterDaemon::UpdateGroundWait() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 distance(target - mPosition);
    distance.GetLengthXZ();  // the result is not used
    if (!mStatus.IsSilence()) {
        if (mStatus.mHP / mStatus.GetMaxHP() < 0.4f) {
            mNextAirAction = AIR_ACTION_SPECIAL_BREATH;
        } else {
            mNextAirAction = AIR_ACTION_FLY;
        }
        StartTakeOff();
    } else {
        SelectGroundAction(1);
    }
    mGroundTimer++;
}

void Em203GreaterDaemon::Execute() {
    UpdateTarget();
    if (mAIData.mBattleMode == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else {
        if (mArganan != 0) {
            mArganan->SetTaskPause(1);
            mArganan->Update();
            mArganan->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        mActionTimer++;
        if (mTarget != 0) {
            switch (mActionMode) {
            case ACTION_MODE_FLY:
                UpdateFly();
                break;
            case ACTION_MODE_FLARE:
                UpdateFlare();
                break;
            case ACTION_MODE_BREATH:
                UpdateBreath();
                break;
            case ACTION_MODE_SPECIAL_BREATH:
                UpdateSpecialBreath();
                break;
            case ACTION_MODE_LASER:
                UpdateLaser();
                break;
            case ACTION_MODE_ABSORB:
                UpdateAbsorb();
                break;
            case ACTION_MODE_TACKLE:
                UpdateTackle();
                break;
            case ACTION_MODE_CLAW:
                UpdateClaw();
                mGroundTimer++;
                break;
            case ACTION_MODE_GROUND_TURN:
                UpdateGroundTurn();
                mGroundTimer++;
                break;
            case ACTION_MODE_GROUND_WAIT:
                UpdateGroundWait();
                break;
            case ACTION_MODE_TAKE_OFF:
                ControlTakeOff();
                break;
            case ACTION_MODE_STUN:
                UpdateStun();
                break;
            case ACTION_MODE_SILENCED:
                UpdateSilenced();
                break;
            case ACTION_MODE_AIR_DAMAGE:
                UpdateAirDamage();
                break;
            default:
                if (IsWaitEnd()) {
                    SelectAirAction();
                }
                break;
            }
        }
    }
    UpdateStatus();
    Update();
}

void Em203GreaterDaemon::Draw() {
    DrawRegister();
}

void Em203GreaterDaemon::Damaged(AttackInfo& info, int unused) {
    bool wasSilenced = mStatus.IsSilence();
    info.mForce *= 0.0f;
    if (mLowHp != 0 || info.mSkill == mAbsorbSkill) {
        info.mResult.mAmount = 0;
        info.mIsDamagePopupShown = 0;
        return;
    }
    if (mActionMode == ACTION_MODE_STUN) {
        info.mFlags |= AttackInfo::FLAG_CRITICAL;
    }
    ApplyDamage(info);
    DamagedSub(info);
    if (mActionMode != ACTION_MODE_SPECIAL_BREATH && info.mSkill != 0) {
        if ((info.mSkill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
            if (CanStartAirDamage(mActionMode)) {
                mActionMode = ACTION_MODE_AIR_DAMAGE;
                ResetAction();
                SetControlMode(CONTROL_MODE_PROGRAM);
                SetCtrlModeSub(CTRL_SUB_ATTACK);
                mHitId = BattleTask::Order()->GetHitId();
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 0.5f);
                mModel.SetMotion(0, MOTION_ID::CH_DMA02, 0.0f, 0, 0, 0.1f, 1);
                mActionState = 0;
                SetMoveDistance(atn::Vector3(0.0f, -80.0f, 0.0f));
                mTurnAngle = 0.0f;
                mUnk1974 = 0;
                atn::EffectManager::GetInstance()->GroupClear(this, atn::eff::GROUP_ANY, 1);
            }
        } else if (!wasSilenced && mStatus.IsSilence()) {
            ResetAction();
            mActionMode = ACTION_MODE_SILENCED;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DMA02, 0.0f, 0, 0, 0.1f, 1);
            atn::EffectManager::GetInstance()->GroupClear(this, atn::eff::GROUP_ANY, 1);
            mStatus.SetConditionWithTime(CharaStatus::COND_SILENCE, 600, 0);
            mNextAirAction = AIR_ACTION_NONE;
            if (GameTask::Order()->GetLocalFlag(230) == 0) {
                GameTask::Order()->SetLocalFlag(230, 1);
            }
        }
    }
}

void Em203GreaterDaemon::DamagedSub(AttackInfo& info) {
    if (mStatus.mHP / mStatus.GetMaxHP() < 0.1f && mLowHp == 0) {
        mLowHp = 1;
        if (mStatus.CheckCondition(CharaStatus::COND_SILENCE)) {
            mStatus.ClearCondition(CharaStatus::COND_SILENCE);
            EndSilence();
        }
    }
    if (mActionMode >= ACTION_MODE_AIR_WAIT && mActionMode <= ACTION_MODE_ABSORB && info.mSkill != 0 &&
        info.mKind == AttackInfo::KIND_EXPLOSION) {
        const db::Skill* skill = db::GetSkill(info.mSkill->mEffect.mSubSkillId);
        if (info.mAttacker != 0 && skill != 0 && skill->mId != 0 &&
            skill->mLaunchKind != db::SkillBase::LAUNCH_DIFFUSE_CIRCLES) {
            info.mResultFlags |= AttackInfo::FLAG_NO_EFFECT;
            atn::Vector3 position(mPosition + (info.mAttacker->GetPosition() - mPosition) * 0.5f);
            if (mCenterPoint != 0) {
                atn::Vector3 direction(position - mCenterPoint->mPosition);
                if (direction.GetLength() > 100.0f) {
                    direction.Normalize();
                    direction *= GetRandom(80.0f, 100.0f);
                    position = mCenterPoint->mPosition + direction;
                    position.y += 100.0f;
                }
            }
            SkillEffectManager::instance_->Play(skill, info.mAttacker, 0, position, atn::constant::VEC3_ZERO, 1.0f,
                                                0);
        }
    }
}

bool Em203GreaterDaemon::IsAboutToAttack() {
    if (mActionMode == ACTION_MODE_LASER && mActionState == 0) {
        if (220.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 225.0f) {
            return true;
        }
    } else if (mActionMode == ACTION_MODE_FLARE && mActionState == 1) {
        if (27.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 33.0f) {
            return true;
        }
    }
    return false;
}

void Em203GreaterDaemon::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = 5.0f;
    sphere.mPosition = mModel.GetNodeMatrix("tail")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 10.0f;
    sphere.mPosition = mModel.GetNodeMatrix("head")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 5.0f;
    sphere.mPosition = mModel.GetNodeMatrix("rightmiddle1")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 5.0f;
    sphere.mPosition = mModel.GetNodeMatrix("leftmiddle1")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 20.0f;
    sphere.mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 10.0f;
    sphere.mPosition = mModel.GetNodeMatrix("leftfoot")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 10.0f;
    sphere.mPosition = mModel.GetNodeMatrix("rightfoot")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 1;
}

void Em203GreaterDaemon::UpdateDamageSphere() {
    if (mDamageSpheres.empty()) {
        return;
    }
    int i = 0;
    mDamageSpheres[i].mRadius = 25.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("tail")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 12.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("head")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 8.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("rightmiddle1")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 8.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("leftmiddle1")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 20.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 10.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("leftfoot")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 10.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("rightfoot")->GetTranslation();
}

atn::Vector3 Em203GreaterDaemon::GetTargetPosition(int kind) const {
    atn::Vector3 position(mPosition);
    if (kind == 0) {
        position = mPosition;
    } else {
        position = mModel.GetNodeMatrix("tail")->GetTranslation();
    }
    return position;
}

void Em203GreaterDaemon::MoveOnCurve(const atn::Vector3* points, float rate) {
    atn::Vector3 position(atn::CatmullRom(points[0], points[1], points[2], points[3], rate < 1.0f ? rate : 1.0f));
    atn::Vector3 direction(position - mPosition);
    direction.Normalize();
    atn::Vector3 rotation(atn::GetRotationFromDirection(direction));
    if (mActionMode == ACTION_MODE_FLY) {
        mFlownDistance += (position - mPosition).GetLength();
    }
    mPosition = position;
    atn::Vector3 before(points[1] - points[0]);
    atn::Vector3 current(points[2] - points[1]);
    atn::Vector3 after(points[3] - points[2]);
    if (before.GetSquareLength() < 0.0001f) {
        before = current;
    }
    if (after.GetSquareLength() < 0.0001f) {
        after = current;
    }
    before.Normalize();
    current.Normalize();
    after.Normalize();
    float beforeAngle = atn::GetRotationFromDirection(before).y;
    float currentAngle = atn::GetRotationFromDirection(current).y;
    float afterAngle = atn::GetRotationFromDirection(after).y;
    float start = atn::NormalizeAngle(currentAngle - beforeAngle);
    float end = atn::NormalizeAngle(afterAngle - currentAngle);
    // Never used, but the game holds the trace of it: 0.8f stands in .sdata2 behind the 0.0001f of this function. Same
    // as in Em310Gargoyle::MoveOnCurve, where the tilt is given to the rotation.
    float tilt = -atn::Lerp(start, end, rate);
    tilt *= 0.8f;
    if (mActionMode == ACTION_MODE_FLY) {
        mRotation.y = atn::NormalizeAngle(atn::GetRotationFromDirection(mCenterPosition - mPosition).y) - PI / 2.0f;
    } else {
        mRotation.y = atn::NormalizeAngle(atn::GetRotationFromDirection(mCenterPosition - mPosition).y);
    }
}

void Em203GreaterDaemon::UpdateTarget() {
    CharaTask* target = mTarget;
    int kind = mTargetLineType;
    if (mActionMode == ACTION_MODE_LASER) {
        if (PlayerManager::Order()->GetCharaTop()->GetAttractHate()) {
            mTargetLineType = TARGET_LINE_PLAYER;
        } else {
            mTargetLineType = TARGET_LINE_ALL;
        }
        mTarget = PlayerManager::Order()->GetCharaTop();
    } else if (mActionMode == ACTION_MODE_ABSORB) {
        mTargetLineType = TARGET_LINE_ARGANAN;
        mTarget = mArganan;
    } else {
        mTargetLineType = TARGET_LINE_HATE;
        if (PlayerManager::Order()->GetCharaTop()->GetAttractHate()) {
            mTarget = PlayerManager::Order()->GetCharaTop();
        } else {
            mTarget = mAIData.mTarget;
        }
    }
    if (mTarget == 0) {
        mTarget = PlayerManager::Order()->GetCharaTop();
    }
    if (mTargetLineType != kind || mTarget != target) {
        atn::EffectManager::GetInstance()->GroupClear(mTargetLines, 0, 0);
        ClearTargetLines();
        StartTargetLines();
    }
    UpdateTargetLines();
}

void Em203GreaterDaemon::FlyToNextPoint(int curve) {
    bool arrived = false;
    float step;
    if (mActionMode == ACTION_MODE_FLY) {
        step = 1.0f / mFlySpeed;
    } else {
        step = 1.0f / mHoverSpeed;
    }
    int route[4];  // numbers of the points: the last one, the start, the end, the next one
    if (mActionMode == ACTION_MODE_FLY) {
        int start = GameTask::Order()->GetCurrentScene()->FindMovePoint(
            mFlightStartPoint->mPosition, GetColliMask(), 0, 2, -1.0f, 1);
        int end = GameTask::Order()->GetCurrentScene()->FindMovePoint(mFlightEndPoint->mPosition, GetColliMask(), 0, 2,
                                                                      -1.0f, 1);
        route[1] = mRoutePoint;
        route[0] = mPrevRoutePoint;
        route[2] = GameTask::Order()->GetCurrentScene()->GetNextPoint(route[1], end);
        if (route[2] == 0) {
            route[2] = GameTask::Order()->GetCurrentScene()->GetNextPoint(route[1], start);
        }
        mNextRoutePoint = route[2];
        route[3] = GameTask::Order()->GetCurrentScene()->GetNextPoint(route[2], end);
        if (route[3] == 0) {
            route[3] = GameTask::Order()->GetCurrentScene()->GetNextPoint(route[1], start);
        }
    } else if (mActionMode == ACTION_MODE_HOVER) {
        int start = GameTask::Order()->GetCurrentScene()->FindMovePoint(
            mFlightStartPoint->mPosition, GetColliMask(), 0, 1, -1.0f, 1);
        int end = GameTask::Order()->GetCurrentScene()->FindMovePoint(mFlightEndPoint->mPosition, GetColliMask(), 0, 1,
                                                                      -1.0f, 1);
        route[1] = mRoutePoint;
        route[0] = mPrevRoutePoint;
        route[2] = GameTask::Order()->GetCurrentScene()->GetNextPoint(route[1], end);
        if (route[2] == 0) {
            route[2] = start;
        }
        mNextRoutePoint = route[2];
        route[3] = GameTask::Order()->GetCurrentScene()->GetNextPoint(route[2], end);
        if (route[3] == 0) {
            route[3] = start;
        }
    }
    atn::Vector3 points[4];
    for (int i = 0; i < 4; i++) {
        points[i] = GameTask::Order()->GetCurrentScene()->mMovePointList[route[i] - 1].mPosition;
    }
    if (curve != 0) {
        (points[2] - points[1]).GetLength();  // the result is not used
        mRouteRate += step;
        MoveOnCurve(points, mRouteRate);
        if (mRouteRate >= 1.0f) {
            arrived = true;
        }
    } else {
        float previousLength = (points[0] - mPosition).GetLengthXZ();
        float length = (points[2] - mPosition).GetLengthXZ();
        if (length < previousLength) {
            arrived = true;
        }
    }
    if (arrived) {
        mPrevRoutePoint = mRoutePoint;
        mRoutePoint = route[2];
        mRouteRate = 0.0f;
    }
    if (mDebugDisp != 0) {
        int no = GameTask::Order()->GetCurrentScene()->FindMovePoint(mTarget->GetPosition(), GetColliMask(), 0, 1,
                                                                     -1.0f, 1);
        atn::DrawHelper::instance_->DrawLineSphere(
            GameTask::Order()->GetCurrentScene()->mMovePointList[no - 1].mPosition, 10.0f, 10000.0f, 0xFF0000FF);
    }
}

void Em203GreaterDaemon::SelectAirAction() {
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 target(mTarget->GetPosition());
    float length = (target - mPosition).GetLength();
    if (mLowHp != 0) {
        FindNearFlyPoint();
        StartFly();
        return;
    }
    int next = mNextAirAction;
    if (next == AIR_ACTION_FLY) {
        bool found = FindNearFlyPoint();
        if (mFlightStartPoint == mFlightEndPoint || !found) {
            mNextAirAction = AIR_ACTION_ABSORB;
        } else {
            StartFly();
            if (mFirstFlightDone == 0) {
                mNextAirAction = AIR_ACTION_ABSORB;
                mFirstFlightDone = 1;
            } else {
                mNextAirAction = AIR_ACTION_SKILL;
            }
        }
    } else if (next == AIR_ACTION_ABSORB) {
        StartAbsorbArganan();
        mNextAirAction = AIR_ACTION_FLY;
    } else if (next == AIR_ACTION_NONE) {
        mNextAirAction = AIR_ACTION_FLY;
    } else if (next == AIR_ACTION_SPECIAL_BREATH) {
        StartSpecialBreath();
        mNextAirAction = AIR_ACTION_FLY;
    } else if (next == AIR_ACTION_SKILL) {
        std::vector<int>& skill = mStepSkill[0];
        if (!skill.empty()) {
            switch (skill[mStepSkillIndex]) {
            case 1:
                if (mStatus.mHP / mStatus.mBaseParam.mMaxHP < 0.4f) {
                    StartSpecialBreath();
                } else if (SetChargeSkill(mFlareID)) {
                    StartFlare();
                }
                break;
            case 5:
                StartTackle();
                break;
            case 2:
                StartLaser();
                break;
            case 3:
                if ((float)mStatus.mHP / mStatus.mBaseParam.mMaxHP < 0.5f) {
                    StartBreath();
                } else if (SetChargeSkill(mFlareID)) {
                    StartFlare();
                }
                break;
            }
            mStepSkillIndex++;
            if (mStepSkillIndex >= (int)mStepSkill[mStepNo].size()) {
                mStepSkillIndex = 0;
            }
            if (mStepSkillIndex == 0) {
                int flag = GameTask::Order()->GetLocalFlag(155);
                next = 1;
                if (flag == 0) {
                    next = 2;
                }
            }
        }
        mNextAirAction = next;
    }
}

void Em203GreaterDaemon::SelectGroundAction(int force) {
    if (mLowHp != 0) {
        mNextAirAction = AIR_ACTION_FLY;
        StartTakeOff();
        return;
    }
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 position(mModel.GetNodeMatrix("spine")->GetTranslation());
    atn::Vector3 direction(target - position);
    direction.y = 0.0f;
    float length = direction.GetLength();
    if (length < 0.00001f) {
        direction.Set(0.0f, 0.0f, 1.0f);
        length = 0.1f;
    } else {
        direction.Normalize();
    }
    float limit = -0.5f;
    atn::Vector3 front(GetDirection());
    if (direction.Dot(front) > limit) {
        if (length <= 45.0f + mClawID->mEffect.mRange) {
            if (force == 0 || mActionTimer > mGrandAttackTime) {
                StartClaw();
            }
        } else if (!mStatus.IsSilence()) {
            if (mStatus.mHP / mStatus.GetMaxHP() < 0.4f) {
                mNextAirAction = AIR_ACTION_SPECIAL_BREATH;
            } else {
                mNextAirAction = AIR_ACTION_FLY;
            }
            StartTakeOff();
        } else {
            StartGroundTurn();
        }
    } else {
        StartGroundTurn();
    }
}

void Em203GreaterDaemon::UpdateFly() {
    if (mActionState == 0) {
        float end = mModel.GetMotionEndFrame(0) - 2.0f;
        if (mModel.GetMotionFrame(0) >= end) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 1, 0, 0.1f, 1);
            mActionState = 1;
            mPosition = mFlightStartPoint->mPosition;
            mActionTimer = 0;
        } else {
            mPosition += mMoveDistance / end;
            mRotation.y += mTurnAngle / end;
        }
    } else if (mActionState == 1) {
        int no = GameTask::Order()->GetCurrentScene()->FindMovePoint(mFlightEndPoint->mPosition, GetColliMask(), 0, 2,
                                                                     -1.0f, 1);
        if (mNextRoutePoint == no && mFlownDistance > mFlyingDist) {
            if (mLowHp != 0) {
                if (GameTask::Order()->GetLocalFlag(20) == 0) {
                    GameTask::Order()->SetLocalFlag(20, 1);
                }
            } else {
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02C, 0.0f, 0, 0, 0.1f, 1);
                mActionState = 2;
                mFlownDistance = 0.0f;
                GameScene* scene = GameTask::Order()->GetCurrentScene();
                int end = scene->FindMovePoint(mFlightEndPoint->mPosition, GetColliMask(), 0, 1, -1.0f, 1);
                mMoveDistance = scene->mMovePointList[end - 1].mPosition - mPosition;
                mTurnAngle = atn::NormalizeAngle(
                    atn::GetRotationFromDirection(mCenterPosition - mFlightEndPoint->mPosition).y - mRotation.y);
                return;
            }
        }
        FlyToNextPoint(1);
    } else if (mActionState == 2) {
        float end = mModel.GetMotionEndFrame(0) - 2.0f;
        if (mModel.GetMotionFrame(0) >= end) {
            StartAirWait();
            mRotation.y = atn::GetRotationFromDirection((mCenterPosition - mPosition).GetNormalize()).y;
            GameScene* scene = GameTask::Order()->GetCurrentScene();
            int no = scene->FindMovePoint(mFlightEndPoint->mPosition, GetColliMask(), 0, 1, -1.0f, 1);
            mPosition = scene->mMovePointList[no - 1].mPosition;
        } else {
            mPosition += mMoveDistance / end;
            mRotation.y += mTurnAngle / end;
        }
    }
}

void Em203GreaterDaemon::UpdateFlare() {
    if (mActionState == 0) {
        if (UpdateCharge() && mModel.GetMotionFrame(0) >= 28.0f) {
            SetControlMode(CONTROL_MODE_PROGRAM);
            SetCtrlModeSub(CTRL_SUB_MAGIC);
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= 31.0f) {
            const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GDAEMON_B_FLARE);
            wchar_t text[256];
            atn::swprintf(text, format, mIdTable->mName);
            BattleTask::Order()->AddLogMessage(text);
            atn::Vector3 position(mModel.GetNodeMatrix("chin")->GetTranslation());
            atn::Vector3 direction(mTarget->GetPosition() - position);
            direction.GetNormalize();  // BUG: Normalize was meant, the result is lost
            BattleTask::Order()->Throw(this, mChargeSkill, position, direction, 0, Bullet::FLAG_GUARDABLE, 0, 0.0f,
                                       1.0f);
            mActionState = 2;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 2.0f) {
        StartAirWait();
    }
}

void Em203GreaterDaemon::UpdateBreath() {
    if (mActionState == 0) {
        if (UpdateCharge() && mModel.GetMotionFrame(0) >= 28.0f) {
            SetControlMode(CONTROL_MODE_PROGRAM);
            SetCtrlModeSub(CTRL_SUB_MAGIC);
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK05C, 0.0f, 0, 0, 0.1f, 1);
            CalcBreathRotation();
            mActionTimer = 0;
            mBreathHitId = BattleTask::Order()->GetHitId();
            mUnk1554 = BattleTask::Order()->GetHitId();
            if (GameTask::Order()->GetLocalFlag(150) == 0) {
                GameTask::Order()->SetLocalFlag(150, 1);
            }
            mTargetDistance = (mTarget->GetPosition() - mPosition).GetLengthXZ();
            atn::EffectManager::GetInstance()->SetGroup(this, 1000);
            atn::EffectManager::GetInstance()->PlayEfp(mBs012aEfp, &mModel, 1);
        }
    } else if (mActionState == 1) {
        float end = mModel.GetMotionEndFrame(0);
        if (mModel.GetMotionFrame(0) > end) {
            StartAirWait();
        }
        if (75.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) < 150.0f) {
            if (mBreathActive == 0) {
                mBreathActive = 1;
                mBreathTimer = 0;
                atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
                atn::EffectManager::GetInstance()->SetGroup(this, 1000);
                atn::EffectManager::GetInstance()->PlayEx(&mBs012b01Eff, -1, 5, &mBreathMatrix, 0, 0, 1.0f, 0, 0, -1,
                                                          1);
            }
        } else if (mBreathActive != 0) {
            mBreathActive = 0;
            mBreathTimer = 0;
            atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
        }
        if (mBreathActive != 0) {
            float rate = (mModel.GetMotionFrame(0) - 75.0f) / 75.0f;
            atn::Vector3 direction(0.0f, -1.0f, 0.0f);
            direction.Transform(
                atn::RotMatrixX(atn::math::DegreeToRadian(atn::Lerp(-15.0f, -70.0f, rate))));
            direction.Transform(atn::EulerMatrix(mRotation));
            mBreathMatrix = atn::EulerMatrix(atn::GetRotationFromDirection(direction));
            const atn::Matrix3x4* matrix = mModel.GetNodeMatrix("chin");
            atn::Vector3 position(matrix != 0 ? matrix->GetTranslation() : mPosition);
            mBreathMatrix.SetTranslation(position);
            mBreathTimer++;
            if (mBreathTimer % 3 == 0) {
                atn::Vector3 start;
                atn::Vector3 end;
                start = position;
                end = start + direction * 1000.0f;
                atn::ColliResult entry;
                if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                                  0)) {
                    atn::Vector3 hit(entry.mContact);
                    BattleTask::Order()->Explode(this, mBreathID, mBreathHitId, hit, mRotation, 0.0f, 0, 30, -1, -1,
                                                 1.0f);
                }
            }
            GameTask::Order()->GetCamera().SetShake(1, 0.1f, 0.1f);
        }
    }
}

void Em203GreaterDaemon::UpdateLaser() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0) - 1.0f) {
            mRotation.y = atn::GetRotationFromDirection((mCenterPosition - mPosition).GetNormalize()).y;
            atn::EffectManager::GetInstance()->GroupClear(this, 0, 1);
            StartAirWait();
            return;
        }
        if (mModel.GetMotionFrame(0) >= 10.0f && mModel.GetMotionFrame(0) < 11.0f) {
            if (GameTask::Order()->GetLocalFlag(151) == 0) {
                GameTask::Order()->SetLocalFlag(151, 1);
            }
        }
        if (mModel.GetMotionFrame(0) >= 32.0f && mModel.GetMotionFrame(0) < 33.0f) {
            atn::Vector3 offset(0.0f, 0.0f, 30.0f);
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mBs014aEfp, &mModel, offset, atn::constant::VEC3_ZERO, 2.0f);
        }
        if (mModel.GetMotionFrame(0) >= 212.0f && mModel.GetMotionFrame(0) < 213.0f) {
            SetControlMode(CONTROL_MODE_PROGRAM);
            SetCtrlModeSub(CTRL_SUB_MAGIC);
            atn::EffectManager::GetInstance()->GroupClear(this, 0, 1);
            ShootLasers();
        }
        if (mModel.GetMotionFrame(0) <= 50.0f) {
            // Not used afterwards; the game computes it all the same.
            atn::Vector3 move(0.0f, 0.0f, 400.0f / mModel.GetMotionEndFrame(0));
            float angle = PI / 50.0f;
            float rate = 1.0f / 50.0f;
            mRotation.y += angle;
            mPosition += mMoveDistance * rate;
        } else if (mModel.GetMotionFrame(0) >= 50.0f) {
            UpdateCharge();
        }
        if (mModel.GetMotionFrame(0) >= 20.0f && mModel.GetMotionFrame(0) <= 32.0f) {
            float speed = -190.0f / 12.0f;
            if (mPosition.y > 30.0f) {
                mPosition.y += speed;
            } else {
                mPosition.y = 30.0f;
            }
        }
        if (mModel.GetMotionFrame(0) >= 40.0f && mModel.GetMotionFrame(0) <= 55.0f) {
            float speed = 190.0f / 15.0f;
            if (mPosition.y < 220.0f) {
                mPosition.y += speed;
            } else {
                mPosition.y = 220.0f;
            }
        }
    }
}

void Em203GreaterDaemon::UpdateAbsorb() {
    bool end = true;
    if (mAbsorbCount < mAbsorbNum) {
        end = false;
        if (mActionTimer > mAbsorbTime * 30) {
            mActionTimer = 0;
            Battle::ApplyResult result;
            result.mAmount = mAbsorbValue;
            result.mKind = Battle::ApplyResult::KIND_HIT;
            CharaStatusBase status(mArganan->mStatus);
            status.mHP = status.mHP - mAbsorbValue;
            memcpy(mArganan->GetStatus(), &status, sizeof(status));
            BattleTask::instance_->PopupDamage(result, mArganan->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f), this,
                                               mArganan, 0, 0);
            atn::Vector3 position(mArganan->GetModel()->GetNodeMatrix("spine")->GetTranslation());
            atn::Vector3 target(GetModel()->GetNodeMatrix("spine")->GetTranslation());
            atn::Vector3 direction(target - position);
            direction.Transform(atn::RotMatrixZ(PI / 4.0f));
            HomingParam param;
            param.mTarget = this;
            param.mStraightTime = 5.0f;
            param.mAcceleration = 0.3f;
            param.mSpeedAddMax = mBulletSpeed;
            param.mHomingTime = mLaserID->mEffect.mDuration;
            param.mTurnAngleMax = atn::math::DegreeToRadian(mLimitAngle);
            BattleTask::Order()->Throw(mArganan, mAbsorbSkill, position, direction, &param, Bullet::FLAG_STAY, 0, 0.0f,
                                       1.0f);
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mBs034cEfp, mArganan->GetModel(), 1.0f);
            mAbsorbCount++;
        }
    }
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01A) {
        end = false;
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
        }
        if (mModel.GetMotionFrame(0) > 38.0f && mModel.GetMotionFrame(0) <= 39.0f) {
            GameTask::Order()->GetCamera().SetShake(10, 3.0f, 3.0f);
        }
    }
    if (end && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 2.0f) {
        mAbsorbCount = 0;
        StartAirWait();
    }
}

void Em203GreaterDaemon::UpdateTackle() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartGroundWait();
        return;
    }
    if (mModel.GetMotionFrame(0) <= 42.0f) {
        float rate = 1.0f / 42.0f;
        mPosition += mMoveDistance * rate;
    }
    if (mTackleID != 0) {
        if (mModel.GetMotionFrame(0) < 41.0f && mTackleID != 0 && mModel.GetMotionFrame(0) >= 40.0f) {
            GameTask::Order()->GetCamera().SetShake(10, 1.0f, 2.0f);
            if (GameTask::Order()->GetLocalFlag(160) == 0) {
                GameTask::Order()->SetLocalFlag(160, 1);
            }
        }
    }
    if (mTackleID != 0 && mModel.GetMotionFrame(0) < 44.0f) {
        atn::Vector3 position(mModel.GetNodeMatrix("neck")->GetTranslation());
        BattleTask::Order()->Explode(this, mTackleID, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void Em203GreaterDaemon::UpdateClaw() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.GetLengthXZ();  // the result is not used
    direction.Normalize();
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartGroundWait();
        return;
    }
    if (mModel.GetMotionFrame(0) <= 20.0f) {
        mRotation.y += atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) / 20.0f;
    }
    if ((mModel.GetMotionFrame(0) > 36.0f && mModel.GetMotionFrame(0) < 40.0f) ||
        (mModel.GetMotionFrame(0) > 56.0f && mModel.GetMotionFrame(0) < 60.0f)) {
        atn::Vector3 position(mModel.GetNodeMatrix("spine")->GetTranslation());
        position += GetDirection() * 20.0f;
        BattleTask::Order()->Attack(0, 0, this, mClawID, mHitId, 0.0f, 30, -1);
    } else {
        mHitId = BattleTask::Order()->GetHitId();
    }
}

void Em203GreaterDaemon::UpdateGroundTurn() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    float length = direction.GetLength();
    direction.Normalize();
    float frame = mModel.GetMotionFrame(0);
    if (frame > 21.0f && frame <= 38.0f) {
        mRotation.y += atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) / 17.0f;
        if (length > 50.0f) {
            mPosition += direction * 50.0f * 0.2f;
        }
    } else {
        mTurnEndRotation = atn::GetRotationFromDirection(direction).y;
    }
    if (frame >= mModel.GetMotionEndFrame(0)) {
        SelectGroundAction(0);
    }
}

void Em203GreaterDaemon::ControlTakeOff() {
    float start = 24.999f;
    float length = 20.0f;
    float frame = mModel.GetMotionFrame(0);
    if (frame >= start && frame < start + length) {
        mPosition += mMoveDistance / length * atn::RenderConfig::instance_->GetFrameStep();
        mRotation.y += mTurnAngle / length * atn::RenderConfig::instance_->GetFrameStep();
    } else if (mModel.GetMotionFrame(0) > start + length) {
        mRotation.y = atn::GetRotationFromDirection((mCenterPosition - mPosition).GetNormalize()).y;
    }
    if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0) - 2.0f) {
        StartAirWait();
    }
}

void Em203GreaterDaemon::UpdateStun() {
    if (mActionState == 0) {
        GameCamera& camera = GameTask::Order()->GetCamera();
        if (mModel.GetMotionFrame(0) < 24.0f) {
            atn::Vector3 position(mModel.GetNodeMatrix("neck")->GetTranslation());
            if (mCameraActive == 0) {
                camera.SetTargetChara(this);
                camera.StartAttention(position);
                mCameraActive = 1;
            } else {
                camera.SetTargetChara(this);
                camera.GetAttention().mPosition = position;
            }
        } else if (mCameraActive != 0) {
            camera.SetTargetChara(0);
            camera.StopAttention(0);
            mCameraActive = 0;
        }
        if (mTackleID != 0 && mModel.GetMotionFrame(0) < 36.0f && mTackleID != 0 && mModel.GetMotionFrame(0) >= 35.0f) {
            GameTask::Order()->GetCamera().SetShake(10, 1.0f, 2.0f);
        }
        mPosition += mMoveDistance / mModel.GetMotionEndFrame(0);
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
            mActionTimer = 0;
            mActionState = 1;
        }
    } else if (mActionState == 1) {
        if (mActionTimer > mStunTime * 30) {
            mNextAirAction = AIR_ACTION_SKILL;
            mUnk1974 = 0;
            StartTakeOff();
        }
    }
}

void Em203GreaterDaemon::UpdateSilenced() {
    GameCamera& camera = GameTask::Order()->GetCamera();
    if (mModel.GetMotionFrame(0) < 20.0f) {
        atn::Vector3 position(mModel.GetNodeMatrix("neck")->GetTranslation());
        if (mCameraActive == 0) {
            camera.SetTargetChara(this);
            camera.StartAttention(position);
            mCameraActive = 1;
        } else {
            camera.SetTargetChara(this);
            camera.GetAttention().mPosition = position;
        }
    } else if (mCameraActive != 0) {
        camera.SetTargetChara(0);
        camera.StopAttention(0);
        mCameraActive = 0;
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mUnk1974 = 0;
        StartTackle();
    }
}

void Em203GreaterDaemon::UpdateAirDamage() {
    GameCamera& camera = GameTask::Order()->GetCamera();
    if (mModel.GetMotionFrame(0) < 30.0f) {
        atn::Vector3 position(mModel.GetNodeMatrix("neck")->GetTranslation());
        if (mCameraActive == 0) {
            camera.SetTargetChara(this);
            camera.StartAttention(position);
            mCameraActive = 1;
        } else {
            camera.SetTargetChara(this);
            camera.GetAttention().mPosition = position;
        }
    } else if (mCameraActive != 0) {
        camera.SetTargetChara(0);
        camera.StopAttention(0);
        mCameraActive = 0;
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartAirWait();
    }
    if (mModel.GetMotionFrame(0) <= 20.0f) {
        mPosition += mMoveDistance / (20.0f / mModel.GetMotionSpeed(0));
    } else if (20.0f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 40.0f) {
        mPosition -= mMoveDistance / (20.0f / mModel.GetMotionSpeed(0));
    }
}

void Em203GreaterDaemon::UpdateSpecialBreath() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0)) {
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK05C, 0.0f, 0, 0, 0.1f, 1);
            atn::eff::nbEffGroup(this, 1000);
            atn::EffectManager::GetInstance()->PlayEfp(mBs012aEfp, &mModel, 1.0f);
        }
    } else {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0)) {
            StartAirWait();
        }
        if (80.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) < 150.0f) {
            mModel.SetMotionSpeed(0, 1.0f);
            if (mBreathActive == 0) {
                mBreathActive = 1;
                mBreathTimer = 0;
                atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
                mBulletAngle = 0.0f;
                mBulletTarget = PlayerManager::Order()->GetCharaTop();
            }
        } else if (mBreathActive != 0) {
            mBreathActive = 0;
            mBreathTimer = 0;
        }
        if (mBreathActive != 0) {
            mBreathTimer++;
            if (mBreathTimer % 4 == 0 && mBulletTarget != 0) {
                ShootSpecialBreath(mBulletTarget, mBulletAngle);
                mBulletTarget = mBulletTarget->GetNext();
                if (mBulletTarget == 0) {
                    mBulletTarget = PlayerManager::Order()->GetCharaTop();
                }
                mBulletAngle += PI * 0.6f;
            }
            GameTask::Order()->GetCamera().SetShake(1, 0.1f, 0.1f);
        }
    }
}

void Em203GreaterDaemon::StartAirWait() {
    ResetAction();
    mActionMode = ACTION_MODE_AIR_WAIT;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
    atn::EffectManager::GetInstance()->GroupClear(this, atn::eff::GROUP_ANY, 1);
}

void Em203GreaterDaemon::StartFly() {
    ResetAction();
    mActionMode = ACTION_MODE_FLY;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
    mRoutePoint = GameTask::Order()->GetCurrentScene()->FindMovePoint(
        mFlightStartPoint->mPosition, GetColliMask(), 0, 2, -1.0f, 1);
    mPrevRoutePoint = GameTask::Order()->GetCurrentScene()->FindMovePoint(
        mFlightStartPoint->mPosition, GetColliMask(), 0, 2, -1.0f, 1);
    mMoveDistance = mFlightStartPoint->mPosition - mPosition;
    mRotation.y = atn::GetRotationFromDirection((mCenterPosition - mPosition).GetNormalize()).y;
    mTurnAngle = -PI / 2.0f;
}

void Em203GreaterDaemon::StartFlare() {
    mActionMode = ACTION_MODE_FLARE;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    SetCtrlModeSub(CTRL_SUB_CHANT);
    mHitId = BattleTask::Order()->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
}

void Em203GreaterDaemon::StartBreath() {
    mActionMode = ACTION_MODE_BREATH;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    SetCtrlModeSub(CTRL_SUB_CHANT);
    mHitId = BattleTask::Order()->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
    SetChargeSkill(mBreathID);
}

void Em203GreaterDaemon::StartLaser() {
    mActionMode = ACTION_MODE_LASER;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    SetCtrlModeSub(CTRL_SUB_CHANT);
    mHitId = BattleTask::Order()->GetHitId();
    mActionState = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04A, 1.0f, 0, 0, 0.1f, 1);
    FindFarHoverPoint();
    SetChargeSkill(mLaserID);
}

void Em203GreaterDaemon::StartAbsorbArganan() {
    if (mArganan != 0) {
        mActionMode = ACTION_MODE_ABSORB;
        ResetAction();
        SetControlMode(CONTROL_MODE_PROGRAM);
        SetCtrlModeSub(CTRL_SUB_ATTACK);
        mHitId = BattleTask::Order()->GetHitId();
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
        wchar_t text[256];
        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GDAEMON_B_ABSORB), mIdTable->mName);
        BattleTask::Order()->AddLogMessage(text);
    }
}

void Em203GreaterDaemon::StartTackle() {
    mActionMode = ACTION_MODE_TACKLE;
    ResetAction();
    mGroundTimer = 0;
    SetControlMode(CONTROL_MODE_PROGRAM);
    SetCtrlModeSub(CTRL_SUB_ATTACK);
    mHitId = BattleTask::Order()->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS03, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 target(mCenterPosition);
    target.y = 200.0f;
    mMoveDistance = target - mPosition;
    atn::Vector3 direction(mMoveDistance.x, 0.0f, mMoveDistance.z);
    direction.Normalize();
    mMoveDistance -= direction * 55.0f;
}

void Em203GreaterDaemon::StartClaw() {
    mActionMode = ACTION_MODE_CLAW;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    SetCtrlModeSub(CTRL_SUB_ATTACK);
    mHitId = BattleTask::Order()->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS04, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    direction.Normalize();
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = atn::GetRotationFromDirection(direction).y;
}

void Em203GreaterDaemon::StartGroundTurn() {
    mActionMode = ACTION_MODE_GROUND_TURN;
    ResetAction();
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    direction.Normalize();
    float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction).y - mRotation.y);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    if (angle < 0.0f) {
        mModel.SetMotion(0, MOTION_ID::CH_ATS00L, 0.0f, 0, 1, 0.1f, 1);
    } else {
        mModel.SetMotion(0, MOTION_ID::CH_ATS00R, 0.0f, 0, 1, 0.1f, 1);
    }
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = atn::GetRotationFromDirection(direction).y;
}

void Em203GreaterDaemon::StartSpecialBreath() {
    mActionMode = ACTION_MODE_SPECIAL_BREATH;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    SetCtrlModeSub(CTRL_SUB_ATTACK);
    mHitId = BattleTask::Order()->GetHitId();
    mActionTimer = 0;
    mActionState = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.8f);
    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::GetInstance()->PlayEfp(mEv093Efp, mPosition, mRotation, 1.0f);
}

void Em203GreaterDaemon::CalcBreathRotation() {
    atn::Vector3 position;
    atn::Vector3 offset(0.0f, 0.0f, 10.0f);
    atn::Vector3 rotation;
    offset.Transform(atn::EulerMatrix(mRotation));
    position = mPosition + offset;
    rotation = atn::GetRotationFromDirection(mTarget->GetPosition() - position);
}

void Em203GreaterDaemon::ShootLasers() {
    if (mLaserID == 0) {
        return;
    }
    // Never used. The same attack as Em101LittleZesya::ShootLightSwords, where the 0.5f is still in the constants; here
    // only one more int to float conversion that the compiler counts shows the line. The name is a guess.
    float half = 0.5f * PlayerManager::Order()->GetCount();
    int no = 0;
    for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
        atn::Vector3 position(GetModel()->GetNodeMatrix("spine")->GetTranslation());
        atn::Vector3 offset(0.0f, 0.0f, 30.0f);
        offset.Transform(atn::GetRotationMatrix(*GetModel()->GetNodeMatrix("spine")));
        position += offset;
        float step = 360.0f / PlayerManager::Order()->GetCount();
        atn::Vector3 direction(10.0f, 0.0f, 2.0f);
        direction.Transform(atn::RotMatrixZ(atn::math::DegreeToRadian(step * no)));
        direction.Transform(atn::EulerMatrix(mRotation));
        HomingParam param;
        if (PlayerManager::Order()->GetCharaTop()->GetAttractHate()) {
            if (player != PlayerManager::Order()->GetCharaTop()) {
                continue;
            }
            param.mTarget = PlayerManager::Order()->GetCharaTop();
        } else {
            param.mTarget = player->IsLiving() ? player : PlayerManager::Order()->GetCharaTop();
        }
        param.mStraightTime = 10.0f;
        param.mAcceleration = 0.3f;
        param.mSpeedAddMax = mBulletSpeed;
        param.mHomingTime = mLaserID->mEffect.mDuration;
        param.mTurnAngleMax = atn::math::DegreeToRadian(mLimitAngle);
        BattleTask::Order()->Throw(this, mLaserID, position, direction, &param,
                                   Bullet::FLAG_STAY | Bullet::FLAG_GUARDABLE | Bullet::FLAG_REFLECT, 0, 0.0f, 1.0f);
        no++;
    }
}

void Em203GreaterDaemon::ShootSpecialBreath(CharaTask* target, float angle) {
    if (mSpecialBreathID == 0) {
        return;
    }
    atn::Matrix3x4 matrix(atn::GetRotationMatrix(*GetModel()->GetNodeMatrix("chin")));
    atn::Vector3 position(GetModel()->GetNodeMatrix("chin")->GetTranslation());
    atn::Vector3 direction(2.0f, 0.0f, 2.0f);
    direction.Transform(atn::RotMatrixZ(angle));
    direction.Transform(atn::EulerMatrix(mRotation));
    HomingParam param;
    param.mTarget = target;
    param.mStraightTime = 10.0f;
    param.mAcceleration = 0.6f;
    param.mSpeedAddMax = mBulletSpeed;
    param.mHomingTime = mLaserID->mEffect.mDuration;
    param.mTurnAngleMax = atn::math::DegreeToRadian(mLimitAngle);
    BattleTask::Order()->Throw(this, mSpecialBreathID, position, direction, &param, Bullet::FLAG_STAY, 0, 0.0f, 1.0f);
}

bool Em203GreaterDaemon::SetChargeSkill(const db::Skill* skill) {
    mChargeSkill = skill;
    if (mChargeSkill != 0) {
        mSkill = mChargeSkill;
        return true;
    }
    return false;
}

bool Em203GreaterDaemon::UpdateCharge() {
    mChantFrame = 0.0f;
    mChantTime = 0.0f;
    if (mChargeSkill == 0) {
        return true;
    }
    if (mChargeTimer > mChargeSkill->mCastTime) {
        return true;
    }
    mChargeTimer++;
    mChantFrame = mChargeTimer;
    mChantTime = mChargeSkill->mCastTime;
    return false;
}

atn::Vector3 Em203GreaterDaemon::GetChantCountPos() const {
    return mModel.GetNodeMatrix("neck")->GetTranslation() + atn::Vector3(0.0f, 5.0f, 0.0f);
}

void Em203GreaterDaemon::ClearTargetLines() {
    for (int i = 0; i < 6; i++) {
        mTargetLines[i].Clear();
    }
}

void Em203GreaterDaemon::StartTargetLine(CharaTask* chara, int no, bool attack) {
    atn::Vector3 position(mModel.GetNodeMatrix("head")->GetTranslation());
    atn::Vector3 target(chara->GetModel()->GetNodeMatrix("spine1")->GetTranslation());
    mTargetLines[no].mChara = chara;
    mTargetLines[no].mDirection = target - position;
    mTargetLines[no].mDirection.Normalize();
    mTargetLines[no].mDirection *= 30.0f;
    mTargetLines[no].mTargetMatrix.SetIdentity();
    mTargetLines[no].mTargetMatrix.Rotate(atn::GetRotationFromDirection(mTargetLines[no].mDirection));
    mTargetLines[no].mTargetMatrix.SetTranslation(target);
    atn::Vector3 distance(target - position);
    atn::Vector3 rotation(atn::GetRotationFromDirection(distance));
    float length = distance.GetLength();
    mTargetLines[no].mLineMatrix.SetIdentity();
    mTargetLines[no].mLineMatrix.SetTranslation(position);
    mTargetLines[no].mLineMatrix.Rotate(rotation);
    mTargetLines[no].mLineMatrix.Scale(1.0f, 1.0f, length);
    // The key is not a task here, any address is taken.
    atn::eff::nbEffGroup(mTargetLines, 0);
    if (attack) {
        atn::EffectManager::GetInstance()->PlayEx(&mReadyLineEffect.mTargetEff, -1, 5, &mTargetLines[no].mTargetMatrix,
                                                  0, 0, 1.0f, 0, 0, -1, 1);
    } else {
        atn::EffectManager::GetInstance()->PlayEx(&mIdleLineEffect.mTargetEff, -1, 5, &mTargetLines[no].mTargetMatrix,
                                                  0, 0, 1.0f, 0, 0, -1, 1);
    }
    atn::EffectManager::GetInstance()->PlayEx(&mIdleLineEffect.mLineEff, -1, 5, &mTargetLines[no].mLineMatrix, 0, 0,
                                              1.0f, 0, 0, -1, 1);
}

void Em203GreaterDaemon::StartTargetLines() {
    if (mTargetLineType == TARGET_LINE_HATE) {
        mShowHateLine = 1;
    } else if (mTargetLineType == TARGET_LINE_ARGANAN || mTargetLineType == TARGET_LINE_PLAYER) {
        mShowHateLine = 0;
        StartTargetLine(mTarget, 0, mTargetLineType == TARGET_LINE_PLAYER);
    } else if (mTargetLineType == TARGET_LINE_ALL) {
        mShowHateLine = 0;
        int no = 0;
        for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->IsLiving() &&
                !player->GetStatus()->CheckCondition(CharaStatus::COND_SHADE) &&
                player != mArganan) {
                StartTargetLine(player, no, true);
                no++;
            }
        }
    }
}

void Em203GreaterDaemon::UpdateTargetLines() {
    for (unsigned int i = 0; i < 6; i++) {
        if (mTargetLines[i].mChara == 0) {
            continue;
        }
        atn::Vector3 position(mModel.GetNodeMatrix("head")->GetTranslation());
        atn::Vector3 target(mTargetLines[i].mChara->GetModel()->GetNodeMatrix("spine1")->GetTranslation());
        mTargetLines[i].mDirection = target - position;
        atn::Vector3 distance(target - position);
        atn::Vector3 rotation(atn::GetRotationFromDirection(distance));
        float length = distance.GetLength() / 50.0f;
        mTargetLines[i].mTargetMatrix.SetIdentity();
        mTargetLines[i].mTargetMatrix.Rotate(atn::GetRotationFromDirection(mTargetLines[i].mDirection));
        mTargetLines[i].mTargetMatrix.SetTranslation(target);
        mTargetLines[i].mLineMatrix.SetIdentity();
        mTargetLines[i].mLineMatrix.SetTranslation(position);
        mTargetLines[i].mLineMatrix.Rotate(rotation);
        mTargetLines[i].mLineMatrix.Scale(3.0f, 3.0f, length);
        if (IsAboutToAttack()) {
            if (mTargetLines[i].mIsAttackLine == 0) {
                atn::EffectManager::GetInstance()->SetDisableCallback(1);
                atn::eff::nbEffGroup(&mTargetLines[i], 0);
                atn::EffectManager::GetInstance()->PlayEx(&mAttackLineEffect.mLineEff, -1, 5,
                                                          &mTargetLines[i].mLineMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
                atn::EffectManager::GetInstance()->PlayEx(&mAttackLineEffect.mTargetEff, -1, 5,
                                                          &mTargetLines[i].mTargetMatrix, 0, 0, 2.0f, 0, 0, -1, 1);
                atn::EffectManager::GetInstance()->PlayEx(&mAttackLineEffect.mLineEff, -1, 5,
                                                          &mTargetLines[i].mLineMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
                atn::EffectManager::GetInstance()->SetDisableCallback(0);
            }
            mTargetLines[i].mIsAttackLine = 1;
        } else {
            mTargetLines[i].mIsAttackLine = 0;
        }
    }
}

bool Em203GreaterDaemon::FindNearFlyPoint() {
    if (mFlyPoint.empty()) {
        return false;
    }
    float minLength = 1e16f;
    int index = -1;
    for (unsigned int i = 0; i < mFlyPoint.size(); i++) {
        float length = (mFlyPoint[i]->mPosition - mPosition).GetLengthXZ();
        if (length < minLength) {
            minLength = length;
            index = i;
        }
    }
    int end = index + 2;
    if (end >= mFlyPoint.size()) {
        end -= mFlyPoint.size() - 1;
    }
    mFlightStartPoint = mFlyPoint[index];
    mFlightEndPoint = mFlyPoint[end];
    return true;
}

bool Em203GreaterDaemon::FindFarHoverPoint() {
    if (mHoverPoint.empty()) {
        return false;
    }
    atn::Vector3 target;
    target = atn::constant::VEC3_ZERO;
    target = PlayerManager::Order()->GetCharaTop()->GetPosition();
    float maxLength = 0.0f;
    int index = -1;
    for (unsigned int i = 0; i < mHoverPoint.size(); i++) {
        float length = (mHoverPoint[i]->mPosition - mPosition).GetLengthXZ();
        if (length > maxLength) {
            index = i;
            maxLength = length;
        }
    }
    atn::NormalizeAngle(atn::GetRotationFromDirection(mCenterPosition - mHoverPoint[index]->mPosition).y);
    atn::NormalizeAngle(atn::GetRotationFromDirection(mCenterPosition - mPosition).y);
    mFlightEndPoint = mHoverPoint[index];
    mMoveDistance = mFlightEndPoint->mPosition - mPosition;
    mMoveDistance.y = 0.0f;
    return true;
}

void Em203GreaterDaemon::GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const {
    positions[0] = mModel.GetNodeMatrix("rightshoulder")->GetTranslation();
    positions[1] = mModel.GetNodeMatrix("spine1")->GetTranslation();
    positions[2] = mModel.GetNodeMatrix("leftshoulder")->GetTranslation();
    positions[3] = mModel.GetNodeMatrix("spine")->GetTranslation();
}

// Removed by the linker. Reconstructed from the texts "em203_GreaterDaemon" and "DebugDisp" at 0x80745678, behind those
// of GetMeteorShootPositions, from the members mMindows and mDebugDisp and from Em203GreaterDaemonRed::SetMindows; the
// name and body are not proven.
void Em203GreaterDaemon::SetMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em203_GreaterDaemon");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
}

atn::Vector3 Em203GreaterDaemon::GetMeteorCameraTargetPosition(float rotationY) const {
    return mModel.GetNodeMatrix("neck")->GetTranslation();
}

atn::Vector3 Em203GreaterDaemon::GetKagenuiTargetPosition(const CharaTask* attacker) const {
    atn::Vector3 position(mModel.GetNodeMatrix("head")->GetTranslation());
    position.y += 5.0f;
    position += GetDirection() * 7.0f;
    return position;
}

float Em203GreaterDaemon::GetKagenuiTargetRotate(const atn::Vector3& direction) const {
    return 0.9424779f + mRotation.y;
}

