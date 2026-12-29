#include "Em203GreaterDaemonRedMp.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "EnemyManager.h"
#include "GameBgm.h"
#include "HomingBullet.h"
#include "MapTask.h"
#include "PlayerManager.h"
#include "Random.h"
#include "Event/CommonData.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Keyboard.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

static const float HOVER_HEIGHT = 60.0f;

inline void Em203GreaterDaemonRedMp::ResetAction() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mHoverRate = 0.0f;
    mChargeTimer = 0;
}

inline void Em203GreaterDaemonRedMp::StartWait() {
    ResetAction();
    mActionMode = ACTION_MODE_WAIT;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.5f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
    atn::EffectManager::instance_->GroupClear(this, atn::eff::GROUP_ANY, 1);
}

inline void Em203GreaterDaemonRedMp::StartGroundWait() {
    mActionMode = ACTION_MODE_GROUND_WAIT;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN01, 0.0f, 1, 0, 0.1f, 1);
}

inline void Em203GreaterDaemonRedMp::StartArrival() {
    mActionMode = ACTION_MODE_ARRIVAL;
    ResetAction();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
    mMoveStart = mPosition;
    mMoveEnd = mHighInsideHoverPoint[0]->GetPosition();
}

inline void Em203GreaterDaemonRedMp::StartLaser() {
    mActionMode = ACTION_MODE_LASER;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.5f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
    mActionState = 0;
    mChargeSkill = mLaserID;
}

inline void Em203GreaterDaemonRedMp::StartDeath() {
    mDeathStarted = 1;
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_KNOCKDOWN;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA09A, 0.0f, 0, 0, 0.1f, 1);
    mMoveDistance = mCenterPoint - mPosition;
}

inline bool Em203GreaterDaemonRedMp::IsChargeEnd() {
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

inline bool Em203GreaterDaemonRedMp::IsMotionEnd(float rest) const {
    return mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - rest;
}

Em203GreaterDaemonRedMp::Em203GreaterDaemonRedMp(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mTarget(0), mActionState(0), mActionTimer(0), mSkillListNo(0),
      mNextAirAction(AIR_ACTION_SKILL),
      mLaserID(0), mTackleID(0), mClawID(0), mDamageCircleID(0), mThunderBoltID(0), mThunderBoltPreID(0),
      mSkillListIndex(0), mCameraActive(0), mHoverRate(0.0f), mNearestHoverPoint(0), mNextHoverPoint(0), mUnk15C0(0),
      mBreathTimer(0), mBreathActive(0), mChargeTimer(0), mThunderBoltTimer(0), mGroundTimer(0), mStunPhase(0),
      mUnk1618(0), mUnk161C(0), mUnk1620(0), mClawCount(0), mTurnCount(0), mHasOwnerDaemon(0), mOwnerDaemon(0),
      mSubDaemon(0), mSecondHalf(0), mSubDaemonCameraTimer(90), mSubDaemonCameraDone(0), mArrivalDone(0),
      mLaserCount(0), mHandledLaserCount(0), mDeathStarted(0), mDeathCameraTimer(0), mDebugDisp(0), mBulletSpeed(3.0f),
      mGrandTime(10), mGrandAttackTime(35), mGrandBreathTime(35) {
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_em203_02_00.csv");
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
    mUc015Efp.LoadRequest("/effect/ef_uc015.efp");
    mMoveDistance.Set(0.0f, 0.0f, 0.0f);
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
}

bool Em203GreaterDaemonRedMp::Query() {
    if (!IsLoading() && !mParamFile.IsLoading() && !mUc015Efp.IsLoading()) {
        SetTurnRate(1.0f);
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_STONE |
                                    CharaStatus::COND_PARALYSIS | CharaStatus::COND_WEAK_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP | CharaStatus::COND_LEVEL_DOWN | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE | CharaStatus::COND_GUARD_BREAK;
        GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
        const gs::WarpPoint* center = 0;
        if (mParamFile.GetBuffer() != 0 && scene != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "HoverSpeed") == 0) {
                    mHoverSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "BulletSpeed") == 0) {
                    mBulletSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "LimitAngle") == 0) {
                    mLimitAngle = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "AtackedMax") == 0) {
                    mAtackedMax = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "GunPerAttac") == 0) {
                    mGunPerAttac = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "MagicPerAttack") == 0) {
                    mMagicPerAttack = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "StunTime") == 0) {
                    mStunTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "GrandTime") == 0) {
                    mGrandTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "GrandAttackTime") == 0) {
                    mGrandAttackTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "GrandBreathTime") == 0) {
                    mGrandBreathTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ThunderBoltAreaRadius") == 0) {
                    mThunderBoltAreaRadius = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "ThunderBoltNum") == 0) {
                    mThunderBoltNum = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ThunderBoltMax") == 0) {
                    mThunderBoltMax = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ThunderBrankTime") == 0) {
                    mThunderBrankTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ThunderChargeTime") == 0) {
                    mThunderChargeTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ThunderTimeLag") == 0) {
                    mThunderTimeLag = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "1stHoverSkill") == 0) {
                    int skill = 0;
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mSkillList[0][0].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "2ndHoverSkill") == 0) {
                    int skill = 0;
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mSkillList[0][1].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "3rdHoverSkill") == 0) {
                    int skill = 0;
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mSkillList[0][2].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "1stFlySkill") == 0) {
                    int skill = 0;
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mSkillList[1][0].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "2ndFlySkill") == 0) {
                    int skill = 0;
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mSkillList[1][1].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "3rdFlySkill") == 0) {
                    int skill = 0;
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mSkillList[1][2].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "StunHPRate") == 0) {
                    float rate = 0.0f;
                    for (int i = 0; i < 3; i++) {
                        rate = atn::atof(csv.GetNextCell());
                        mStunHPRate.push_back(rate);
                    }
                } else if (strcmp(cell, "CenterPoint") == 0) {
                    center = scene->FindPoint(atn::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "HighInsideHoverPoint") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* hoverPoint = scene->FindPoint(id);
                        if (hoverPoint != 0) {
                            mHighInsideHoverPoint.push_back(hoverPoint);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "HoverDirection") == 0) {
                    int direction = 0;
                    do {
                        direction = atn::atoi(csv.GetNextCell());
                        mHoverDirection.push_back(direction);
                    } while (direction != 0);
                } else if (strcmp(cell, "LaserID") == 0) {
                    const db::Skill* skill = db::GetSkill(::atoi(csv.GetNextCell()));
                    if (skill != 0) {
                        mLaserID = skill;
                    }
                } else if (strcmp(cell, "TackleID") == 0) {
                    const db::Skill* skill = db::GetSkill(::atoi(csv.GetNextCell()));
                    if (skill != 0) {
                        mTackleID = skill;
                    }
                } else if (strcmp(cell, "ClawID") == 0) {
                    const db::Skill* skill = db::GetSkill(::atoi(csv.GetNextCell()));
                    if (skill != 0) {
                        mClawID = skill;
                    }
                } else if (strcmp(cell, "BreathID") == 0) {
                    const db::Skill* skill = db::GetSkill(::atoi(csv.GetNextCell()));
                    if (skill != 0) {
                        mBreathID = skill;
                    }
                } else if (strcmp(cell, "FlareID") == 0) {
                    const db::Skill* skill = db::GetSkill(::atoi(csv.GetNextCell()));
                    if (skill != 0) {
                        mFlareID = skill;
                    }
                } else if (strcmp(cell, "ThunderBoltID") == 0) {
                    const db::Skill* skill = db::GetSkill(::atoi(csv.GetNextCell()));
                    if (skill != 0) {
                        mThunderBoltID = skill;
                    }
                } else if (strcmp(cell, "ThunderBoltPreID") == 0) {
                    const db::Skill* skill = db::GetSkill(::atoi(csv.GetNextCell()));
                    if (skill != 0) {
                        mThunderBoltPreID = skill;
                    }
                } else if (strcmp(cell, "DamageCircleID") == 0) {
                    const db::Skill* skill = db::GetSkill(::atoi(csv.GetNextCell()));
                    if (skill != 0) {
                        mDamageCircleID = skill;
                    }
                } else if (strcmp(cell, "OwnerDaemon") == 0) {
                    mHasOwnerDaemon = 1;
                    mOwnerDaemon = static_cast<Em203GreaterDaemonRedMp*>(
                        EnemyManager::Order()->FindByScriptId(::atoi(csv.GetNextCell())));
                } else if (strcmp(cell, "SubDaemon") == 0) {
                    mSubDaemon = static_cast<Em203GreaterDaemonRedMp*>(
                        EnemyManager::Order()->FindByScriptId(::atoi(csv.GetNextCell())));
                }
            } while (csv.NextLine());
        }
        if (center != 0) {
            mCenterPoint = center->mPosition;
        } else {
            mCenterPoint.Set(0.0f, 0.0f, 0.0f);
        }
        UpdateBodyColli();
        return true;
    }
    return false;
}

void Em203GreaterDaemonRedMp::Execute() {
    if (!mRemote) {
        UpdateActionMode();
    } else {
        if (mActionMode == ACTION_MODE_DEAD) {
            mActionTimer++;
            UpdateDeath();
        }
        if (mHandledLaserCount != mLaserCount) {
            ShootLasers(1);
            mHandledLaserCount = mLaserCount;
        }
    }
    if (mSecondHalf != 0) {
        mSubDaemonCameraTimer--;
        if (GameTask::instance_->GetLocalFlag(100) == 0) {
            GameTask::instance_->SetLocalFlag(100, 1);
        }
    }
    if (mActionMode == ACTION_MODE_DEAD) {
        GameCamera& camera = GameTask::instance_->GetCamera();
        mDeathCameraTimer++;
        if (mDeathCameraTimer < 60) {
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
    }
    if (mHasOwnerDaemon == 0 && mSecondHalf != 0 && mSubDaemonCameraDone == 0 && mSubDaemon != 0) {
        GameCamera& camera = GameTask::instance_->GetCamera();
        if (mSubDaemonCameraTimer > 0) {
            atn::Vector3 position(mSubDaemon->GetModel()->GetNodeMatrix("head")->GetTranslation());
            if (mCameraActive == 0) {
                camera.SetTargetChara(this);
                camera.StartAttention(position);
                mCameraActive = 1;
            } else {
                camera.SetTargetChara(this);
                camera.GetAttention().mPosition = position;
            }
        } else {
            mSubDaemonCameraDone = 1;
            if (mCameraActive != 0) {
                camera.SetTargetChara(0);
                camera.StopAttention(0);
                mCameraActive = 0;
            }
        }
    }
    UpdateStatus();
    Update();
    UpdateBodyColli();
    MapTask* map = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentMap() : 0;
    if (map != 0 && mHasOwnerDaemon == 0) {
        int cameraId = fabsf(mTarget->GetPosition().y - mPosition.y) < 20.0f ? 1 : 2;
        if (cameraId != map->GetCameraId()) {
            map->SetCameraId(cameraId, 15, -1, 0);
            map->SetDefaultCameraId(cameraId);
        }
    }
}

void Em203GreaterDaemonRedMp::fn_8029DB54() {}

void Em203GreaterDaemonRedMp::MoveToHoverHeight() {
    float distance = HOVER_HEIGHT - mPosition.y;
    if (mPosition.y > HOVER_HEIGHT) {
        if (ABS(distance) < 1.635f) {
            mPosition.y = HOVER_HEIGHT;
        } else {
            mPosition.y -= 1.635f;
        }
    } else if (mPosition.y < HOVER_HEIGHT) {
        if (ABS(distance) < 2.0f / 3.0f) {
            mPosition.y = HOVER_HEIGHT;
        } else {
            mPosition.y += 2.0f / 3.0f;
        }
    }
}

void Em203GreaterDaemonRedMp::TurnToTarget(float speed) {
    atn::Vector3 rotation(atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition));
    float targetAngle = rotation.y;
    float angle = atn::NormalizeAngle(targetAngle - mRotation.y);
    float step = speed * atn::math::DegreeToRadian(3.0f);
    if (ABS(angle) <= step) {
        mRotation.y = targetAngle;
    } else if (angle <= 0.0f) {
        mRotation.y -= step;
    } else {
        mRotation.y += step;
    }
}

int Em203GreaterDaemonRedMp::PreDamaged(AttackInfo& info) {
    info.mForce = atn::constant::VEC3_ZERO;
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    return true;
}

void Em203GreaterDaemonRedMp::DamagedSub(AttackInfo& info) {
    if (!mRemote) {
        if (IsDead()) {
            if (mDeathStarted == 0) {
                StartDeath();
            }
        } else if (mStatus.mHP < mStatus.GetMaxHP() * mStunHPRate[mStunPhase]) {
            mStunPhase = mStunPhase + 1 < (int)mStunHPRate.size() - 1 ? mStunPhase + 1 : (int)mStunHPRate.size() - 1;
        }
    }
}

void Em203GreaterDaemonRedMp::UpdateBodyColli() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start;
    atn::Vector3 end;
    start = (mModel.GetNodeMatrix("leftfoot")->GetTranslation() + mModel.GetNodeMatrix("rightfoot")->GetTranslation()) *
            0.5f;
    end = mModel.GetNodeMatrix("head")->GetTranslation();
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

void Em203GreaterDaemonRedMp::InitDamageSphere() {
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

void Em203GreaterDaemonRedMp::UpdateDamageSphere() {
    if (mDamageSpheres.empty()) {
        return;
    }
    int i = 0;
    mDamageSpheres[i].mRadius = 28.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("tail")->GetTranslation();
    mDamageSpheres[i].mPosition.y -= 2.0f;
    i++;
    mDamageSpheres[i].mRadius = 12.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("head")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 10.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("rightmiddle1")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 10.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("leftmiddle1")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 25.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 15.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("leftfoot")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 15.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("rightfoot")->GetTranslation();
}

atn::Vector3 Em203GreaterDaemonRedMp::GetTargetPosition(int kind) const {
    atn::Vector3 position(mPosition);
    if (kind == 0) {
        position = mModel.GetNodeMatrix("head")->GetTranslation();
    } else {
        position = mModel.GetNodeMatrix("tail")->GetTranslation();
    }
    return position;
}

void Em203GreaterDaemonRedMp::SelectAirAction() {
    if (mArrivalDone == 0 && mHasOwnerDaemon != 0) {
        StartArrival();
        return;
    }
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 distance(target - mPosition);
    distance.GetLength();  // the result is not used
    if (mNextAirAction == AIR_ACTION_FLY) {
        if (FindFarHoverPoint()) {
            StartFly(0);
        }
        mNextAirAction = AIR_ACTION_SKILL;
        mSkillListNo = 0;
    } else if (mNextAirAction == 1) {
        if (FindFarHoverPoint()) {
            StartFly(1);
        }
        mNextAirAction = AIR_ACTION_SKILL;
        mSkillListNo = 1;
    } else if (mNextAirAction == AIR_ACTION_SKILL) {
        int next = 0;
        if (!mSkillList[mSkillListNo][mStunPhase].empty()) {
            int skill = mSkillList[mSkillListNo][mStunPhase][mSkillListIndex];
            if (mOwnerDaemon != 0 && mOwnerDaemon->IsLiving()) {
                if (mOwnerDaemon->IsInAir()) {
                    skill = SKILL_TACKLE;
                }
                if (skill == SKILL_TACKLE && !mOwnerDaemon->IsInAir()) {
                    skill = 0;
                }
            }
            switch (skill) {
            case SKILL_FLARE:
                if (SetChargeSkill(mFlareID)) {
                    StartFlare();
                }
                break;
            case SKILL_HOMING:
                StartLaser();
                break;
            case SKILL_TACKLE:
                if (!IsMotionEnd(2.0f)) {
                    return;
                }
                StartTackle();
                break;
            case SKILL_DAMAGE_CIRCLE:
                if (SetChargeSkill(mDamageCircleID)) {
                    StartFlare();
                }
                break;
            case SKILL_THUNDERBOLT:
                if (!IsMotionEnd(2.0f)) {
                    return;
                }
                StartThunderbolt();
                break;
            }
            mSkillListIndex++;
            if (mSkillListIndex >= (int)mSkillList[mSkillListNo][mStunPhase].size() - 1) {
                mSkillListIndex = 0;
            }
            next = mSkillList[mSkillListNo][mStunPhase][mSkillListIndex];
        }
        if (mSkillListNo == 0) {
            if (next != SKILL_TACKLE) {
                mNextAirAction = AIR_ACTION_FLY;
            }
        } else if (mSkillListNo == 1) {
            if (next != SKILL_TACKLE) {
                mNextAirAction = 1;
            }
        }
    } else if (mNextAirAction == AIR_ACTION_LAND) {
        StartGroundWait();
    } else if (mNextAirAction == AIR_ACTION_TAKE_OFF) {
        StartTakeOff(5);
    }
}

void Em203GreaterDaemonRedMp::SelectGroundAction(int force) {
    if (mSecondHalf == 0 && mHasOwnerDaemon == 0 && mStatus.GetHPRate() < 0.6f) {
        StartRoar();
        return;
    }
    if (mOwnerDaemon != 0 && mOwnerDaemon->IsLiving() && !mOwnerDaemon->IsInAir()) {
        mNextAirAction = AIR_ACTION_TAKE_OFF;
        StartTakeOff(5);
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
    float limit = mActionMode == ACTION_MODE_GROUND_TURN ? 0.0f : 0.5f;
    atn::Vector3 front(GetDirection());
    if (direction.Dot(front) > limit) {
        if (length <= 40.0f + mClawID->mEffect.mRange) {
            if (force == 0 || mActionTimer > mGrandAttackTime) {
                if (mClawCount >= 3) {
                    StartOutsideTurn();
                    mClawCount = 0;
                } else {
                    StartClaw();
                    mClawCount++;
                }
                mTurnCount = 0;
            }
        } else if (force == 0 || mActionTimer > mGrandBreathTime) {
            StartBreath();
            mClawCount = 0;
            mTurnCount = 0;
        }
    } else if (mTurnCount >= 1) {
        StartOutsideTurn();
        mTurnCount = 0;
    } else {
        StartGroundTurn();
        mTurnCount++;
    }
}

bool Em203GreaterDaemonRedMp::CanSelectAirAction() {
    return true;
}

inline void Em203GreaterDaemonRedMp::MoveToPoint() {
    mHoverRate += 1.0f / mHoverSpeed;
    float rate = 0.5f * (1.0f + (float)sin(PI * mHoverRate - PI / 2.0f));
    mPosition = atn::Lerp(mFlightStartPosition, mNextHoverPoint->mPosition, rate);
}

void Em203GreaterDaemonRedMp::UpdateFly() {
    if (mActionState == 0) {
        atn::Vector3 point(mNextHoverPoint->GetPosition());
        (point - mPosition).GetLengthXZ();  // the result is not used
        if (mLastHoverPointId == mNextHoverPoint->GetNumber()) {
            mMoveDistance = point - mPosition;
            StartWait();
        } else {
            MoveToPoint();
            if (mHoverRate >= 1.0f) {
                mLastHoverPointId = mNextHoverPoint->mNumber;
            }
        }
    } else if (mActionState == 1) {
        if (mActionTimer <= (int)mHoverSpeed) {
            mPosition += mMoveDistance / mHoverSpeed;
        } else {
            StartWait();
        }
    }
}

void Em203GreaterDaemonRedMp::UpdateFlare() {
    if (mActionState == 0) {
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_CHANT;
        if (IsChargeEnd() && mModel.GetMotionFrame(0) >= 28.0f) {
            SetControlMode(CONTROL_MODE_ACTION);
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
        }
        if (mModel.GetMotionFrame(0) >= 31.0f && mModel.GetMotionFrame(0) < 32.0f) {
            if (mChargeSkill == mFlareID) {
                atn::Vector3 position(mModel.GetNodeMatrix("chin")->GetTranslation());
                atn::Vector3 target(mTarget->GetPosition());
                if (mChargeSkill == mDamageCircleID) {
                    target = mCenterPoint;
                }
                atn::Vector3 direction(target - position);
                direction.GetNormalize();  // BUG: Normalize was meant, the result is lost
                mStatus.mBaseParam.mSpread = 7.0f;
                mSpreadReduction = 0.0f;
                BattleTask::instance_->Throw(this, mChargeSkill, position, direction, 0, 0, 0, 0.0f, 1.0f);
            } else if (mChargeSkill == mDamageCircleID) {
                Battle::ApplyResult result;
                Battle::ApplySkillChara(&result, mDamageCircleID, this, this, 0, Battle::gNullFactor, 0, 0);
            }
        }
    }
}

void Em203GreaterDaemonRedMp::UpdateLaser() {
    if (mActionState == 0) {
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_CHANT;
        if (IsChargeEnd() && mModel.GetMotionFrame(0) >= 28.0f) {
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
            mActionState = 1;
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0)) {
            mActionState = 2;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.5f);
            mModel.SetMotion(0, MOTION_ID::CH_WTN00, 1.0f, 1, 0, 0.1f, 1);
            mActionTimer = 0;
        } else if (mModel.GetMotionFrame(0) >= 47.0f && mModel.GetMotionFrame(0) < 48.0f) {
            ShootLasers(0);
            mLaserCount++;
        }
    } else if (mActionState == 2) {
        StartWait();
    }
}

void Em203GreaterDaemonRedMp::UpdateThunderbolt() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.5f);
            mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
            mActionTimer = 0;
            mThunderBolts.clear();
        }
    } else if (mActionState == 1) {
        if (mActionTimer >= mThunderBrankTime) {
            mActionState = 2;
            mActionTimer = 0;
        }
    } else if (mActionState == 2) {
        if (mThunderBoltMax * mThunderBoltNum >= (int)mThunderBolts.size() && mActionTimer % mThunderTimeLag == 0) {
            ThunderBolt bolt;
            if (mThunderBolts.empty()) {
                bolt.mPosition = mTarget->GetPosition();
                bolt.mTime = mThunderBoltTimer;
            } else {
                float step = 2.0f * mThunderBoltAreaRadius / 6.0f;
                int x = rand() % (int)(2.0f * mThunderBoltAreaRadius / step);
                int z = rand() % (int)(2.0f * mThunderBoltAreaRadius / step);
                atn::Vector3 center(mTarget->GetPosition());
                atn::Vector3 difference = GameTask::Order()->GetCamera().mCamera.GetTarget() - center;
                center += difference * 0.5f;
                atn::Vector3 pos(center.x - mThunderBoltAreaRadius, 0.0f, center.z - mThunderBoltAreaRadius);
                pos.x += step * x;
                pos.z += step * z;
                bolt.mPosition = pos;
                bolt.mTime = mThunderBoltTimer;
            }
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(this, mThunderBoltPreID, battle->GetHitId(), bolt.mPosition, mRotation, 0.0f, 0, 30, -1, -1,
                            1.0f);
            mThunderBolts.push_back(bolt);
        }
        if (!mThunderBolts.empty() && mThunderBoltMax % mThunderBolts.size() == 0 && mActionTimer > mThunderTimeLag) {
            mActionTimer = 0;
            mActionState = 1;
        }
    }
    for (unsigned int i = 0; i < mThunderBolts.size(); i++) {
        if (mThunderBoltTimer == mThunderBolts[i].mTime + mThunderChargeTime) {
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(this, mThunderBoltID, battle->GetHitId(), mThunderBolts[i].mPosition, mRotation, 0.0f, 0,
                            30, -1, -1, 1.0f);
            if (i % 2 == 0) {
                GameTask::instance_->GetCamera().SetShake(5, 1.0f, 3.0f);
            }
        }
    }
    int num = mThunderBoltMax * mThunderBoltNum;
    if ((int)mThunderBolts.size() >= num &&
        mThunderBoltTimer >= mThunderBolts[num - 1].mTime + mThunderChargeTime + 30) {
        mThunderBolts.clear();
        StartWait();
        mThunderBoltTimer = 0;
    }
    mThunderBoltTimer++;
}

void Em203GreaterDaemonRedMp::UpdateTackle() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 distance(target - mPosition);
    distance.GetLengthXZ();  // the result is not used
    switch (mActionState) {
    case 0:
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartGroundWait();
            return;
        }
        if (mActionTimer <= 42) {
            float rate = 1.0f / 42.0f;
            mPosition += mMoveDistance * rate;
        }
        if (mTackleID != 0 && mModel.GetMotionFrame(0) < 41.0f) {
            if (mTackleID != 0 && mModel.GetMotionFrame(0) >= 40.0f) {
                GameTask::instance_->SetShake(10, 1.0f, 2.0f);
            }
        }
        if (mTackleID != 0 && mModel.GetMotionFrame(0) < 44.0f) {
            atn::Vector3 position(mModel.GetNodeMatrix("neck")->GetTranslation());
            BattleTask::instance_->Explode(this, mTackleID, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        }
        break;
    }
}

void Em203GreaterDaemonRedMp::UpdateClaw() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 distance(target - mPosition);
    distance.GetLengthXZ();  // the result is not used
    distance.Normalize();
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
        position += GetDirection() * 35.0f;
        BattleTask::instance_->Attack(0, 0, this, mClawID, mHitId, 0.0f, 30, -1);
    } else {
        mHitId = BattleTask::instance_->GetHitId();
    }
}

void Em203GreaterDaemonRedMp::UpdateGroundTurn() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    float length = direction.GetLength();
    direction.Normalize();
    float frame = mModel.GetMotionFrame(0);
    if (frame > 21.0f && frame <= 38.0f) {
        mRotation.y += atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) / 17.0f;
        if (mMoveWithTurn != 0) {
            mPosition = atn::Lerp(mMoveStart, mMoveEnd, (frame - 21.0f) / 17.0f);
        } else if (length < 85.0f) {
            mPosition += direction * -85.0f * 0.2f;
        }
    } else {
        mTurnEndRotation = atn::GetRotationFromDirection(direction).y;
    }
    if (frame >= mModel.GetMotionEndFrame(0)) {
        if (mBreathAfterTurn != 0) {
            StartBreath();
        } else {
            SelectGroundAction(0);
        }
    }
}

void Em203GreaterDaemonRedMp::UpdateBreath() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    direction.Normalize();
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartGroundWait();
        return;
    }
    if (mModel.GetMotionFrame(0) <= 28.0001f) {
        TurnToTarget(1.0f);
    }
    if (mBreathActive == 0 && mModel.GetMotionFrame(0) > 42.0f) {
        mBreathActive = 1;
        mBreathTimer = 33;
        mBreathHitId = BattleTask::instance_->GetHitId();
        atn::Vector3 position(mModel.GetNodeMatrix("chin")->GetTranslation());
        position += GetDirection() * 20.0f;
        position.y = 0.0f;
        mBreathStart = position;
        mBreathRotation = mRotation;
    }
}

void Em203GreaterDaemonRedMp::UpdateRoar() {
    if (mSecondHalf == 0 && mModel.GetMotionFrame(0) > 30.0f) {
        mSecondHalf = 1;
        if (GameBgm::instance_ != 0) {
            GameBgm::instance_->ChangeBgm(0x8B8, 1.0f, 15, 1, 0);
        }
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartGroundWait();
    }
}

void Em203GreaterDaemonRedMp::UpdateArrival() {
    float rate = mModel.GetMotionFrame(0) / 54.0f;
    mPosition = atn::Lerp(mMoveStart, mMoveEnd, 1.0f < rate ? 1.0f : rate);
    if (mModel.GetMotionFrame(0) > 70.0f && mModel.GetMotionFrame(0) < 80.0f) {
        mModel.SetMotionFrame(0, 190.0f);
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mArrivalDone = 1;
        StartWait();
    }
}

void Em203GreaterDaemonRedMp::UpdateGroundWait() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 distance(target - mPosition);
    distance.GetLengthXZ();  // the result is not used
    if (mGroundTimer > mGrandTime * 30 && !(mOwnerDaemon != 0 && mOwnerDaemon->IsInAir() && mOwnerDaemon->IsLiving())) {
        mNextAirAction = AIR_ACTION_TAKE_OFF;
        StartTakeOff(5);
    } else {
        SelectGroundAction(1);
    }
}

void Em203GreaterDaemonRedMp::UpdateTakeOff() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0)) {
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
        } else {
            if (mActionTimer > 25) {
                float rate = 1.0f / 35.0f;
                mPosition += mMoveDistance * rate;
                TurnToTarget(3.0f);
            }
            if (mTackleID != 0 && mModel.GetMotionFrame(0) < 22.0f) {
                if (mTackleID != 0 && mModel.GetMotionFrame(0) >= 21.0f) {
                    // The tests are left over from UpdateTackle; the body is empty in the game.
                }
            }
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0)) {
            mNextAirAction = 1;
            StartWait();
        }
    }
}

void Em203GreaterDaemonRedMp::UpdateDeath() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            if (mActionMode == ACTION_MODE_DEAD) {
                mActionState = 2;
                mPosition.y = 0.0f;
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mUc015Efp, mPosition, mRotation, 2.5f);
            } else {
                mActionState = 1;
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
            }
            mActionTimer = 0;
        }
        if (mActionMode == ACTION_MODE_DEAD) {
            if (mModel.GetMotionFrame(0) >= 25.0f) {
                float speed = 0.05f + mModel.GetMotionSpeed(0);
                mModel.SetMotionSpeed(0, 1.0f < speed ? 1.0f : speed);
            } else if (mModel.GetMotionFrame(0) >= 8.0f) {
                float speed = mModel.GetMotionSpeed(0) - 0.05f;
                mModel.SetMotionSpeed(0, 0.2f > speed ? 0.2f : speed);
            }
        }
        if (mModel.GetMotionFrame(0) < 36.0f && mModel.GetMotionFrame(0) >= 35.0f) {
            GameTask::instance_->SetShake(10, 1.0f, 2.0f);
        }
        mPosition.y += mMoveDistance.y / mModel.GetMotionEndFrame(0);
        if (mPosition.y < 0.0f) {
            mPosition.y = 0.0f;
        }
    } else if (mActionState == 1) {
        if (mActionTimer > mStunTime * 30) {
            StartGroundWait();
        }
    } else if (mActionState == 2) {
        if (mActionTimer >= 120) {
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mInactive = 1;
            mDeadDone = 1;
            SetTaskPause(1);
            Deactivate();
            GameCamera& camera = GameTask::instance_->GetCamera();
            if (mCameraActive != 0) {
                camera.SetTargetChara(0);
                camera.StopAttention(0);
                mCameraActive = 0;
            }
        }
    }
}

void Em203GreaterDaemonRedMp::StartFly(int type) {
    if (type == 0) {
        mActionMode = ACTION_MODE_HOVER;
        mSkillListNo = 0;
    } else if (type == 1) {
        mActionMode = ACTION_MODE_FLY;
        mSkillListNo = 1;
    }
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.5f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
    mFlightStartPosition = mPosition;
}

void Em203GreaterDaemonRedMp::StartFlare() {
    mActionMode = ACTION_MODE_FLARE;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.5f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
}

void Em203GreaterDaemonRedMp::StartThunderbolt() {
    mActionMode = ACTION_MODE_THUNDERBOLT;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
}

void Em203GreaterDaemonRedMp::StartTackle() {
    mActionMode = ACTION_MODE_TACKLE;
    ResetAction();
    mUnk1618 = 0;
    mGroundTimer = 0;
    mClawCount = 0;
    mTurnCount = 0;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS03, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 target(mTarget->GetPosition());
    target.y = 0.0f;
    mMoveDistance = target - mPosition;
    atn::Vector3 direction(mMoveDistance.x, 0.0f, mMoveDistance.z);
    direction.Normalize();
    mMoveDistance -= direction * 85.0f;
}

void Em203GreaterDaemonRedMp::StartClaw() {
    mActionMode = ACTION_MODE_CLAW;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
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

void Em203GreaterDaemonRedMp::StartGroundTurn() {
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
    mMoveWithTurn = 0;
    mBreathAfterTurn = 0;
}

void Em203GreaterDaemonRedMp::StartOutsideTurn() {
    StartGroundTurn();
    mMoveStart = mPosition;
    atn::Vector3 direction(mTarget->GetPosition() - mCenterPoint);
    direction.y = 0.0f;
    if (direction.GetSquareLength() > 0.000001f) {
        direction.Normalize();
    } else {
        direction.Set(0.0f, 0.0f, 1.0f);
    }
    mMoveEnd = mCenterPoint - direction * 200.0f;
    mTurnEndRotation = atn::GetRotationFromDirection(-direction).y;
    mMoveWithTurn = 1;
    mBreathAfterTurn = 1;
}

void Em203GreaterDaemonRedMp::StartBreath() {
    mActionMode = ACTION_MODE_BREATH;
    ResetAction();
    mHitId = BattleTask::instance_->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS06, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    direction.Normalize();
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = atn::GetRotationFromDirection(direction).y;
}

void Em203GreaterDaemonRedMp::StartRoar() {
    mActionMode = ACTION_MODE_ROAR;
    ResetAction();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
}

void Em203GreaterDaemonRedMp::StartTakeOff(int next) {
    ResetAction();
    mActionMode = ACTION_MODE_TAKE_OFF;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN02, 0.0f, 0, 0, 0.1f, 1);
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    FindFarHoverPoint();
    mMoveDistance = mNextHoverPoint->mPosition - mPosition;
    mGroundTimer = 0;
    mClawCount = 0;
    mTurnCount = 0;
}

// Removed by the linker. Reconstructed from the place of the weak CharaManager<PlayerTask>::GetCharaTop before
// its first use and from Em203GreaterDaemon::CalcBreathRotation; the name and body are not proven.
void Em203GreaterDaemonRedMp::AimBreath() {
    atn::Vector3 offset(0.0f, 0.0f, 10.0f);
    offset.Transform(atn::EulerMatrix(mRotation));
    mBreathStart = mPosition + offset;
    mBreathRotation = atn::GetRotationFromDirection(
        PlayerManager::Order()->GetCharaTop()->GetPosition() - mBreathStart);
}

int Em203GreaterDaemonRedMp::UpdateBreathBullet() {
    if (mBreathID == 0) {
        return 1;
    }
    if (mBreathTimer >= 120) {
        return 1;
    }
    if (mBreathTimer >= 33) {
        atn::Vector3 direction(0.0f, 0.0f, 30.0f);
        atn::Matrix3x4 matrix = atn::EulerMatrix(mBreathRotation);
        direction.Transform(matrix);
        atn::Vector3 position(mBreathStart + direction * (mBreathTimer - 33));
        BattleTask::Order()->Explode(this, mBreathID, mBreathHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        BreathHit hit;
        hit.mTime = mBreathTimer + 1;
        hit.mPosition = position;
        mBreathHits.push_back(hit);
        if (mBreathTimer % 4 == 0) {
            atn::SE::Play("SE_MB003_003", position, 1.0f, 0, -1);
        }
    }
    for (unsigned int i = 0; i < mBreathHits.size(); i++) {
        if (mBreathTimer == mBreathHits[i].mTime) {
            GameTask::instance_->SetShake(1, 0.2f, 0.1f);
        }
    }
    mBreathTimer++;
    return 0;
}

// Removed by the linker. Reconstructed from the place of the weak atn::RotMatrixZ (0x802A3D60) before its first use and
// from Em203GreaterDaemon::ShootSpecialBreath, which stands at the same place; the name and body are not proven.
void Em203GreaterDaemonRedMp::ShootFlare(float angle) {
    if (mFlareID == 0) {
        return;
    }
    atn::Vector3 position(GetModel()->GetNodeMatrix("chin")->GetTranslation());
    atn::Vector3 direction(2.0f, 0.0f, 2.0f);
    direction.Transform(atn::RotMatrixZ(angle));
    direction.Transform(atn::EulerMatrix(mRotation));
    BattleTask::Order()->Throw(this, mFlareID, position, direction, 0, 0, 0, 0.0f, 1.0f);
}

bool Em203GreaterDaemonRedMp::SetChargeSkill(const db::Skill* skill) {
    mChargeSkill = skill;
    return skill != 0;
}

void Em203GreaterDaemonRedMp::ShootLasers(int leaderOnly) {
    if (mLaserID == 0) {
        return;
    }
    int count = PlayerManager::Order()->GetCount();
    std::vector<CharaTask*> targets;
    if (leaderOnly) {
        targets.push_back(PlayerManager::Order()->GetLeader());
    } else {
        for (CharaTask* chara = PlayerManager::Order()->GetCharaTop(); chara != 0;
             chara = static_cast<PlayerTask*>(chara)->GetNext()) {
            if (chara->IsLiving()) {
                targets.push_back(chara);
            }
        }
        for (CharaTask* chara = EnemyManager::Order()->GetCharaTop(); chara != 0;
             chara = static_cast<EnemyTask*>(chara)->GetNext()) {
            if (chara->IsLiving() && !chara->IsSameSide(this, 1) && static_cast<EnemyTask*>(chara)->GetIsComPlayer()) {
                targets.push_back(chara);
            }
        }
    }
    float step = 360.0f / targets.size();
    for (unsigned int i = 0; i < targets.size(); i++) {
        CharaTask* target = targets[i];
        atn::Vector3 position(GetModel()->GetNodeMatrix("spine")->GetTranslation());
        atn::Vector3 offset(0.0f, 0.0f, 30.0f);
        offset.Transform(atn::EulerMatrix(mRotation));
        offset.Transform(atn::GetRotationMatrix(*GetModel()->GetNodeMatrix("spine")));
        position += offset;
        float angle = GetRandomFloat(0.0f, 180.0f);
        atn::Vector3 direction(0.0f, 0.0f, 10.0f);
        direction.Transform(atn::RotMatrixY(atn::math::DegreeToRadian(90.0f)));
        direction.Transform(atn::RotMatrixZ(atn::math::DegreeToRadian(angle)));
        direction.Transform(atn::EulerMatrix(mRotation));
        HomingParam param;
        param.mTarget = target;
        param.mStraightTime = 10.0f;
        param.mAcceleration = 0.3f;
        param.mSpeedAddMax = mBulletSpeed;
        param.mHomingTime = mLaserID->mEffect.mDuration;
        param.mTurnAngleMax = atn::math::DegreeToRadian(mLimitAngle);
        BattleTask::Order()->Throw(this, mLaserID, position, direction, &param,
                                   Bullet::FLAG_STAY | Bullet::FLAG_GUARDABLE, 0, 0.0f, 1.0f);
    }
}

int Em203GreaterDaemonRedMp::FindNearHoverPoint(int unused) {
    if (mHighInsideHoverPoint.empty()) {
        return 0;
    }
    float minLength = 1e16f;
    int index = -1;
    for (unsigned int i = 0; i < mHighInsideHoverPoint.size(); i++) {
        float length = (mHighInsideHoverPoint[i]->mPosition - mPosition).GetLengthXZ();
        if (length < minLength) {
            minLength = length;
            index = i;
        }
    }
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    int no = scene->FindMovePoint(mHighInsideHoverPoint[index]->mPosition, GetColliMask(), 0, 1, -1.0f, 1);
    mNearestHoverPoint = &scene->mMovePointList[no - 1];
    return 1;
}

int Em203GreaterDaemonRedMp::FindFarHoverPoint() {
    if (mHighInsideHoverPoint.empty()) {
        return 0;
    }
    float maxLength = 0.0f;
    int index = -1;
    for (int i = 0; i < mHighInsideHoverPoint.size(); i++) {
        atn::Vector3 target(mTarget->GetPosition());
        float length = (mHighInsideHoverPoint[i]->mPosition - target).GetLengthXZ();
        if (length > maxLength) {
            maxLength = length;
            index = i;
        }
    }
    if (index < 0 || index >= (int)mHighInsideHoverPoint.size()) {
        return 0;
    }
    FindNearHoverPoint(1);
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    int no = scene->FindMovePoint(mHighInsideHoverPoint[index]->mPosition, GetColliMask(), 0, 1, -1.0f, 1);
    mNextHoverPoint = &scene->mMovePointList[no - 1];
    if (mNearestHoverPoint == 0 || mNextHoverPoint == 0) {
        return 0;
    }
    return mNearestHoverPoint != mNextHoverPoint;
}

void Em203GreaterDaemonRedMp::GetSyncState(SyncState* state) {
    DaemonSyncState* daemon = static_cast<DaemonSyncState*>(state);
    daemon->mActionMode = mActionMode;
    daemon->mActionState = mAction.mState;
    daemon->mSecondHalf = mSecondHalf;
    daemon->mLaserCount = mLaserCount;
}

void Em203GreaterDaemonRedMp::SetSyncState(const SyncState* state) {
    const DaemonSyncState* daemon = static_cast<const DaemonSyncState*>(state);
    if (daemon->mActionMode == ACTION_MODE_DEAD && mDeathStarted == 0) {
        StartDeath();
    }
    if (mSecondHalf == 0 && daemon->mSecondHalf != 0 && GameBgm::instance_ != 0) {
        GameBgm::instance_->ChangeBgm(0x8B8, 1.0f, 15, 1, 0);
    }
    mActionMode = daemon->mActionMode;
    mAction.mState = daemon->mActionState;
    mSecondHalf = daemon->mSecondHalf;
    mLaserCount = daemon->mLaserCount;
}

void Em203GreaterDaemonRedMp::StartIdle() {
    StartWait();
}

void Em203GreaterDaemonRedMp::SetActionMode(int mode) {}

void Em203GreaterDaemonRedMp::UpdateActionMode() {
    PlayerTask* player = PlayerManager::Order()->GetCharaTop();
    if (mBreathActive != 0 && UpdateBreathBullet() != 0) {
        mBreathActive = 0;
        mBreathTimer = 0;
    }
    mTarget = mAIData.mTarget;
    if (mTarget == 0) {
        mTarget = player;
    }
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_HOVER:
        case ACTION_MODE_FLY:
            TurnToTarget(2.0f);
            UpdateFly();
            break;
        case ACTION_MODE_LASER:
            UpdateLaser();
            break;
        case ACTION_MODE_FLARE:
            TurnToTarget(1.0f);
            UpdateFlare();
            break;
        case ACTION_MODE_THUNDERBOLT:
            TurnToTarget(1.0f);
            UpdateThunderbolt();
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
        case ACTION_MODE_BREATH:
            UpdateBreath();
            mGroundTimer++;
            break;
        case ACTION_MODE_ROAR:
            UpdateRoar();
            break;
        case ACTION_MODE_ARRIVAL:
            UpdateArrival();
            break;
        case ACTION_MODE_GROUND_WAIT:
            UpdateGroundWait();
            mGroundTimer++;
            break;
        case ACTION_MODE_TAKE_OFF:
            UpdateTakeOff();
            break;
        case ACTION_MODE_DEAD:
            UpdateDeath();
            mGroundTimer++;
            break;
        default:
            TurnToTarget(1.0f);
            MoveToHoverHeight();
            if (CanSelectAirAction()) {
                SelectAirAction();
            }
            break;
        }
    }
    fn_8029DB54();
    if (mDebugDisp != 0) {
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'T')) {
            StartTackle();
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'L')) {
            StartThunderbolt();
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'M')) {
            if (SetChargeSkill(mDamageCircleID)) {
                StartFlare();
            }
        }
    }
}

void Em203GreaterDaemonRedMp::UpdateAction() {}

bool Em203GreaterDaemonRedMp::IsInAir() {
    if (mActionMode == ACTION_MODE_TACKLE) {
        return false;
    }
    if (mActionMode == ACTION_MODE_TAKE_OFF) {
        return true;
    }
    return mPosition.y > 30.0f;
}

// Removed by the linker. Reconstructed from the texts from "em203_GreaterDaemon" at 0x80745EFF to "GroundBreathTime",
// behind those of all other functions, from the members with these names and from Em302KrakenMp::CreateMindows; the
// name and body are not proven.
void Em203GreaterDaemonRedMp::InitMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em203_GreaterDaemon");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddInt("AttackedMax", &mAtackedMax, 0, 1000, 1, 0, 0);
    folder->AddInt("GunPerAttack", &mGunPerAttac, 0, 1000, 1, 0, 0);
    folder->AddInt("GroundWaitTime", &mGrandTime, 0, 1000, 1, 0, 0);
    folder->AddInt("GroundAttackTime", &mGrandAttackTime, 0, 1000, 1, 0, 0);
    folder->AddInt("GroundBreathTime", &mGrandBreathTime, 0, 1000, 1, 0, 0);
}
