#include "Em203GreaterDaemonRed.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "GameTextList.h"
#include "HomingBullet.h"
#include "MapTask.h"
#include "PlayerManager.h"
#include "SkillEffectManager.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

static const float HOVER_HEIGHT = 70.0f;

static const char* const sLightNodes[] = {
    "op_backwing_L1",   "op_backwing_L2",   "op_backwing_R1",   "op_backwing_R2",
    "op_frontwing_L1",  "op_frontwing_L2",  "op_frontwing_R1",  "op_frontwing_R2",
    "op_middlewing_L1", "op_middlewing_L2", "op_middlewing_R1", "op_middlewing_R2",
};

inline void Em203GreaterDaemonRed::ResetAction() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mHoverRate = 0.0f;
    mChargeTimer = 0;
    atn::EffectManager::instance_->GroupClear(this, 2000, 1);
    atn::EffectManager::instance_->GroupClear(this, 1000, 1);
}

inline void Em203GreaterDaemonRed::StartWait() {
    ResetAction();
    mActionMode = ACTION_MODE_NORMAL;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.5f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
}

inline void Em203GreaterDaemonRed::StartGroundWait() {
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

inline void Em203GreaterDaemonRed::StartTakeOff() {
    ResetAction();
    mActionMode = ACTION_MODE_TAKE_OFF;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN02, 0.0f, 0, 0, 0.1f, 1);
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    SelectFarPoint();
    mMoveDistance = mNextHoverPoint->mPosition - mPosition;
    mGroundTimer = 0;
}

inline void Em203GreaterDaemonRed::StartThunderBolt(int motionNo) {
    mActionMode = ACTION_MODE_THUNDERBOLT;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_CHANT;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, 0.0f, 1, 0, 0.1f, 1);
    mSkill = mChargeSkill = mThunderBoltID[mLvDown];
}

// Angle about the y axis at which the target is.
inline float Em203GreaterDaemonRed::GetTargetAngle() const {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    direction.Normalize();
    return atn::GetRotationFromDirection(direction).y;
}

inline bool Em203GreaterDaemonRed::IsChargeEnd() {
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

// Looks for the point farthest from the target; returns whether it is another one than the nearest.
inline int Em203GreaterDaemonRed::SelectFarPoint() {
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
    if (mNearestHoverPoint == 0 || mNextHoverPoint == 0 || mNearestHoverPoint == mNextHoverPoint) {
        return 0;
    }
    return 1;
}

inline void Em203GreaterDaemonRed::MoveHeight() {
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

Em203GreaterDaemonRed::Em203GreaterDaemonRed(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mActionState(0), mActionTimer(0), mUnk14BC(0), mSkillListNo(0),
      mNextAirAction(AIR_ACTION_SKILL), mLvDown(0), mLevelOfsBefore(0), mLevelOfsAfter(0), mSkillListIndex(0),
      mAirActionWait(0),
      mCameraActive(0), mHoverRate(0.0f), mNearestHoverPoint(0), mNextHoverPoint(0), mCenterPoint(0.0f, 0.0f, 0.0f),
      mUnk157C(0), mBreathTimer(0), mBreathActive(0), mChargeTimer(0), mThunderBoltTimer(0), mGroundTimer(0),
      mUnk1600(0), mUnk1604(0), mUnk1608(0), mUnk160C(0), mSpecialAttacker(0), mDeathStartPosition(0.0f, 0.0f, 0.0f),
      mDeathEndPosition(0.0f, 0.0f, 0.0f), mDebugDisp(0), mBulletSpeed(3.0f), mGrandTime(10), mGrandAttackTime(35),
      mGrandBreathTime(35), mPlayerHateValueSky(100), mPlayerHateValueGrand(100), mPlayerHateRatioSky(1.0f),
      mPlayerHateRatioGrand(1.0f), mLvDownColor(0.2f, 0.0f, 0.0f, 1.0f) {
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
    Event::String fileName = path + name;
    mParamFile.LoadRequest(fileName.c_str());
    mMoveDistance.Set(0.0f, 0.0f, 0.0f);
    mMb005cEfp.LoadRequest("/effect/ef_mb005c.efp");
    mBs049eEfp.LoadRequest("/effect/ef_bs049e.efp");
    for (int i = 0; i < 2; i++) {
        mLaserID[i] = 0;
        mTackleID[i] = 0;
        mClawID[i] = 0;
        mBreathID[i] = 0;
        mFlareID[i] = 0;
        mThunderBoltID[i] = 0;
    }
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
}

Em203GreaterDaemonRed::~Em203GreaterDaemonRed() {}

bool Em203GreaterDaemonRed::Query() {
    if (!IsLoading() && !mParamFile.IsLoading() && !mLaserChargeEfp.IsLoading() && !mLaserEfp.IsLoading() &&
        !mMb005cEfp.IsLoading() && !mBs049eEfp.IsLoading()) {
        SetTurnRate(1.0f);
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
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
                } else if (strcmp(cell, "PlayerHateValueSky") == 0) {
                    mPlayerHateValueSky = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "PlayerHateValueGrand") == 0) {
                    mPlayerHateValueGrand = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "PlayerHateValueAttHate") == 0) {
                    mPlayerHateValueAttHate = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "PlayerHateRatioSky") == 0) {
                    mPlayerHateRatioSky = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "PlayerHateRatioGrand") == 0) {
                    mPlayerHateRatioGrand = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "PlayerHateRatioAttHate") == 0) {
                    mPlayerHateRatioAttHate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "RecoverHPRateForStun") == 0) {
                    mRecoverHPRateForStun = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "FlySkill") == 0) {
                    int skill = 0;
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mSkillList[0].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "GroundSkill") == 0) {
                    int skill = 0;
                    do {
                        skill = atn::atoi(csv.GetNextCell());
                        mSkillList[1].push_back(skill);
                    } while (skill != 0);
                } else if (strcmp(cell, "StunHPRate") == 0) {
                    float rate = 0.0f;
                    do {
                        rate = atn::atof(csv.GetNextCell());
                        mStunHPRate.push_back(rate);
                    } while (rate != 0.0f);
                } else if (strcmp(cell, "RecoverHPRate") == 0) {
                    float rate = 0.0f;
                    do {
                        rate = atn::atof(csv.GetNextCell());
                        mRecoverHPRate.push_back(rate);
                    } while (rate != 0.0f);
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
                } else if (strcmp(cell, "CenterPoint") == 0) {
                    const gs::WarpPoint* center = scene->FindPoint(atn::atoi(csv.GetNextCell()));
                    if (center != 0) {
                        mCenterPoint = center->mPosition;
                    }
                } else if (strcmp(cell, "LaserID") == 0) {
                    mLaserID[0] = db::GetSkill(::atoi(csv.GetNextCell()));
                    mLaserID[1] = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "TackleID") == 0) {
                    mTackleID[0] = db::GetSkill(::atoi(csv.GetNextCell()));
                    mTackleID[1] = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "ClawID") == 0) {
                    mClawID[0] = db::GetSkill(::atoi(csv.GetNextCell()));
                    mClawID[1] = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "BreathID") == 0) {
                    mBreathID[0] = db::GetSkill(::atoi(csv.GetNextCell()));
                    mBreathID[1] = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "FlareID") == 0) {
                    mFlareID[0] = db::GetSkill(::atoi(csv.GetNextCell()));
                    mFlareID[1] = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "ThunderBoltID") == 0) {
                    mThunderBoltID[0] = db::GetSkill(::atoi(csv.GetNextCell()));
                    mThunderBoltID[1] = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "LevelOfsBefore") == 0) {
                    mLevelOfsBefore = ::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "LevelOfsAfter") == 0) {
                    mLevelOfsAfter = ::atoi(csv.GetNextCell());
                }
            } while (csv.NextLine());
        }
        const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(600) : 0;
        if (point != 0) {
            mPoint600Position = point->mPosition;
        } else {
            mPoint600Position.Set(0.0f, 0.0f, 0.0f);
        }
        UpdateBodyColli();
        return true;
    }
    return false;
}

void Em203GreaterDaemonRed::Execute() {
    if (GameTask::instance_->GetLocalFlag(230) == 1) {
        GameTask::instance_->SetLocalFlag(230, 2);
        GameCamera& camera = GameTask::instance_->GetCamera();
        camera.SetTargetChara(0);
        camera.StopAttention(0);
        mCameraActive = 0;
        mLvDown = 1;
        mPosition = mCenterPoint;
        mRotation = atn::Vector3(0.0f, 0.0f, 0.0f);
        if (mActionMode == ACTION_MODE_DEATH_END) {
            mActionMode = ACTION_MODE_DEATH_END;
            ResetAction();
            SetControlMode(CONTROL_MODE_ACTION);
            mHitId = BattleTask::instance_->GetHitId();
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
            mStatus.mHP = 1.0f;
        } else {
            StartGroundWait();
            mNextAirAction = AIR_ACTION_TACKLE;
            PlayerTask* player = PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_KANAN);
            if (player == 0) {
                player = PlayerManager::instance_->GetCharaTop();
            }
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(player, db::GetSkill(db::SKILL_ID_ANCIENT_SUMMON), battle->GetHitId(), mPosition, mRotation,
                            0.0f, 0, 30, -1, -1, 1.0f);
        }
    }
    mAirActionWait--;
    if (mBreathActive != 0 && UpdateBreathBullet() != 0) {
        mBreathActive = 0;
        mBreathTimer = 0;
    }
    mTarget = mAIData.mTarget;
    if (mTarget == 0) {
        mTarget = PlayerManager::instance_->GetCharaTop();
    }
    mActionTimer++;
    if (PlayerManager::instance_ != 0) {
        PlayerTask* player = PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_KANAN);
        if (player != 0) {
            if (IsDead()) {
                player->GetStatus()->SetTensionRate(1.0f);
            } else {
                player->GetStatus()->AddTension(0.0002f);
                player->GetStatus()->SetTensionRate(3.0f);
            }
        }
    }
    // BUG: the two are exchanged, the file has 2 for before and -2 for after.
    if (mLvDown != 0) {
        mStatus.SetLevelOffset(mLevelOfsBefore);
    } else {
        mStatus.SetLevelOffset(mLevelOfsAfter);
    }
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_FLY:
        case ACTION_MODE_FLY_2:
            TurnToTarget();
            MoveHeight();
            UpdateFly();
            break;
        case ACTION_MODE_LASER:
            UpdateLaser();
            break;
        case ACTION_MODE_FLARE:
            TurnToTarget();
            UpdateFlare();
            break;
        case ACTION_MODE_THUNDERBOLT:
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
        case ACTION_MODE_GROUND_WAIT:
            if ((mStatus.mCondition & CharaStatus::COND_SILENCE) != CharaStatus::COND_SILENCE && mLvDown == 0) {
                mNextAirAction = AIR_ACTION_TAKE_OFF;
                ResetAction();
                mActionMode = ACTION_MODE_TAKE_OFF;
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_WTN02, 0.0f, 0, 0, 0.1f, 1);
                SetControlMode(CONTROL_MODE_PROGRAM);
                mCtrlModeSub = CTRL_SUB_ATTACK;
                SelectFarPoint();
                mMoveDistance = mNextHoverPoint->mPosition - mPosition;
                mGroundTimer = 0;
            } else {
                SelectGroundAction(1);
            }
            mGroundTimer++;
            break;
        case ACTION_MODE_TAKE_OFF:
            UpdateTakeOff();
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
        case ACTION_MODE_THUNDERBOLT_TURN:
            UpdateThunderboltTurn();
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        case ACTION_MODE_SPECIAL_ATTACKED:
            UpdateSpecialAttacked();
            break;
        case ACTION_MODE_DEATH_END:
            break;
        default:
            TurnToTarget();
            MoveHeight();
            if (mAirActionWait <= 0) {
                SelectAirAction();
            }
            break;
        }
    }
    UpdateStatus();
    Update();
    UpdateBodyColli();
    MapTask* map = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentMap() : 0;
    if (map != 0) {
        int cameraId = fabsf(mTarget->GetPosition().y - mPosition.y) < 20.0f ? 1 : 2;
        if (cameraId != map->GetCameraId()) {
            map->SetCameraId(cameraId, 15, -1, 0);
            map->SetDefaultCameraId(cameraId);
        }
    }
}

void Em203GreaterDaemonRed::Draw() {
    if (mLvDown != 0) {
        mModel.FindMaterial("em203_bodylight")->SetMatColor(atn::ToGXColor(mLvDownColor));
        mModel.FindMaterial("em203_wing1light")->SetMatColor(atn::ToGXColor(mLvDownColor));
        mModel.FindMaterial("em203_wing2light")->SetMatColor(atn::ToGXColor(mLvDownColor));
    } else {
        atn::Color color(0.5f, 0.5f, 0.5f, 1.0f);
        mModel.FindMaterial("em203_bodylight")->SetMatColor(atn::ToGXColor(color));
        mModel.FindMaterial("em203_wing1light")->SetMatColor(atn::ToGXColor(color));
        mModel.FindMaterial("em203_wing2light")->SetMatColor(atn::ToGXColor(color));
    }
    for (int i = 0; i < 12; i++) {
        mModel.SetNodeVisible(sLightNodes[i], mLvDown == 0);
    }
    if (mLvDown != 0) {
        StopModelEfp(1);
    }
    DrawRegister();
}

void Em203GreaterDaemonRed::TurnToTarget() {
    const CharaTask* target = mTarget;
    atn::Vector3 direction(target->GetPosition().x - mPosition.x, 0.0f, target->GetPosition().z - mPosition.z);
    if (direction.IsZero()) {
        mRotation = atn::constant::VEC3_ZERO;
        return;
    }
    atn::Vector3 rotation(atn::GetRotationFromDirection(direction));
    float targetAngle = rotation.y;
    float angle = atn::NormalizeAngle(targetAngle - mRotation.y);
    if (ABS(angle) <= PI / 60.0f) {
        mRotation.y = targetAngle;
    } else if (angle <= 0.0f) {
        mRotation.y -= PI / 60.0f;
    } else {
        mRotation.y += PI / 60.0f;
    }
}

void Em203GreaterDaemonRed::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_DEATH_END || mActionMode == ACTION_MODE_DEAD ||
        mActionMode == ACTION_MODE_SPECIAL_ATTACKED) {
        return;
    }
    bool wasSilenced = mStatus.IsSilence();
    info.mForce = atn::constant::VEC3_ZERO;
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    ApplyDamage(info);
    DamagedSub(info);
    if (info.mSkill != 0 && mLvDown == 0) {
        if ((info.mSkill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
            if (mNextAirAction != AIR_ACTION_TACKLE) {
                mActionMode = ACTION_MODE_AIR_DAMAGE;
                ResetAction();
                SetControlMode(CONTROL_MODE_PROGRAM);
                mCtrlModeSub = CTRL_SUB_ATTACK;
                mHitId = BattleTask::instance_->GetHitId();
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 0.5f);
                mModel.SetMotion(0, MOTION_ID::CH_DMA02, 0.0f, 0, 0, 0.1f, 1);
                SetMoveDistance(atn::Vector3(0.0f, -80.0f, 0.0f));
                atn::EffectManager::instance_->GroupClear(this, atn::eff::GROUP_ANY, 1);
            }
        } else if (!wasSilenced && mStatus.IsSilence()) {
            ResetAction();
            mActionMode = ACTION_MODE_SILENCED;
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DMA02, 0.0f, 0, 0, 0.1f, 1);
            mStatus.SetConditionWithTime(CharaStatus::COND_SILENCE, 600, 0);
            mNextAirAction = AIR_ACTION_TACKLE;
        }
    }
}

void Em203GreaterDaemonRed::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        if (mActionMode != ACTION_MODE_DEATH_END && mActionMode != ACTION_MODE_DEAD) {
            StartDeath();
        }
        mStatus.ClearCondition(CharaStatus::COND_DEAD);
        mStatus.mHP = 1.0f;
    }
}

void Em203GreaterDaemonRed::UpdateBodyColli() {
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

void Em203GreaterDaemonRed::InitDamageSphere() {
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

void Em203GreaterDaemonRed::UpdateDamageSphere() {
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

atn::Vector3 Em203GreaterDaemonRed::GetTargetPosition(int kind) const {
    atn::Vector3 position(mPosition);
    if (kind == 0) {
        position = mModel.GetNodeMatrix("head")->GetTranslation();
    } else {
        position = mModel.GetNodeMatrix("tail")->GetTranslation();
    }
    return position;
}

// Removed by the linker. Reconstructed from the 4.0f and 2.0f of atn::CatmullRom at 0x80883C50, between the constants
// of UpdateDamageSphere and SelectAirAction (its other constants have no user left in this file and were removed too),
// and from Em203GreaterDaemon::MoveOnCurve, which stands at the same place; the name and body are not proven.
void Em203GreaterDaemonRed::MoveOnCurve(const atn::Vector3* points, float rate) {
    mPosition = atn::CatmullRom(points[0], points[1], points[2], points[3], rate < 1.0f ? rate : 1.0f);
    mRotation.y = atn::NormalizeAngle(atn::GetRotationFromDirection(mCenterPoint - mPosition).y);
}

void Em203GreaterDaemonRed::SelectAirAction() {
    if (mTarget == 0) {
        return;
    }
    if (mNextAirAction == AIR_ACTION_FLY) {
        if (SelectFarPoint()) {
            StartFly(0);
        }
        mNextAirAction = AIR_ACTION_SKILL;
        mSkillListNo = 0;
    } else if (mNextAirAction == 1) {
        if (SelectFarPoint()) {
            StartFly(1);
        }
        mNextAirAction = AIR_ACTION_SKILL;
        mSkillListNo = 1;
    } else if (mNextAirAction == AIR_ACTION_TACKLE) {
        StartTackle();
    } else if (mNextAirAction == AIR_ACTION_SKILL) {
        int next = 0;
        if (!mSkillList[0].empty()) {
            switch (mSkillList[0][mSkillListIndex]) {
            case SKILL_FLARE:
                mChargeSkill = mFlareID[mLvDown];
                if (mChargeSkill != 0) {
                    mActionMode = ACTION_MODE_FLARE;
                    ResetAction();
                    SetControlMode(CONTROL_MODE_PROGRAM);
                    mCtrlModeSub = CTRL_SUB_CHANT;
                    mModel.SetActiveSetNum(1);
                    mModel.SetMotionWeight(0, 1.0f);
                    mModel.SetMotionSpeed(0, 1.5f);
                    mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
                }
                break;
            case SKILL_HOMING:
                mActionMode = ACTION_MODE_LASER;
                ResetAction();
                SetControlMode(CONTROL_MODE_PROGRAM);
                mCtrlModeSub = CTRL_SUB_CHANT;
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.5f);
                mModel.SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
                mActionState = 0;
                mSkill = mChargeSkill = mLaserID[mLvDown];
                break;
            case SKILL_TACKLE:
                StartTackle();
                break;
            case SKILL_THUNDERBOLT:
                StartThunderBolt(MOTION_ID::CH_SKM00A);
                break;
            }
            mSkillListIndex++;
            if (mSkillListIndex >= (int)mSkillList[0].size()) {
                mSkillListIndex = 0;
            }
            next = mSkillList[0][mSkillListIndex];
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
        StartTakeOff();
    }
}

void Em203GreaterDaemonRed::SelectGroundAction(int force) {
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
    bool thunderBolt = false;
    if (!mSkillList[1].empty() && mSkillList[1][mSkillListIndex] == SKILL_THUNDERBOLT && !mStatus.IsSilence()) {
        thunderBolt = true;
    }
    bool started = false;
    if (thunderBolt) {
        StartThunderboltTurn();
        started = true;
    } else {
        float limit = mActionMode == ACTION_MODE_GROUND_TURN ? 0.0f : 0.5f;
        atn::Vector3 front(GetDirection());
        if (direction.Dot(front) > limit) {
            if (length <= 40.0f + mClawID[mLvDown]->mEffect.mRange) {
                if (force == 0 || mActionTimer > mGrandAttackTime) {
                    StartClaw();
                    started = true;
                }
            } else if (force == 0 || mActionTimer > mGrandBreathTime) {
                StartBreath();
                started = true;
            }
        } else {
            StartGroundTurn();
            started = true;
        }
    }
    if (started) {
        mSkillListIndex++;
        // BUG: this should be mSkillList[1]; the lists of the file have the same length.
        if (mSkillListIndex >= (int)mSkillList[0].size()) {
            mSkillListIndex = 0;
        }
    }
}

inline void Em203GreaterDaemonRed::MoveToPoint() {
    mHoverRate += 1.0f / mHoverSpeed;
    float rate = 0.5f * (1.0f + (float)sin(PI * mHoverRate - PI / 2.0f));
    mPosition = atn::Lerp(mFlightStartPosition, mNextHoverPoint->mPosition, rate);
}

void Em203GreaterDaemonRed::UpdateFly() {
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

void Em203GreaterDaemonRed::UpdateFlare() {
    if (mActionState == 0) {
        if (IsChargeEnd() && mModel.GetMotionFrame(0) >= 28.0f) {
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_MAGIC;
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
        } else if (mModel.GetMotionFrame(0) >= 31.0f && mModel.GetMotionFrame(0) < 32.0f &&
                   mChargeSkill == mFlareID[mLvDown]) {
            wchar_t text[256];
            memset(text, 0, sizeof(text));
            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GDAEMON_R_FLARE), mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
            atn::Vector3 position(mModel.GetNodeMatrix("chin")->GetTranslation());
            atn::Vector3 target(mTarget->GetPosition());
            atn::Vector3 direction(target - position);
            direction.GetNormalize();  // BUG: Normalize was meant, the result is lost
            mStatus.mBaseParam.mSpread = 7.0f;
            mSpreadReduction = 0.0f;
            BattleTask::instance_->Throw(this, mChargeSkill, position, direction, 0, Bullet::FLAG_GUARDABLE, 0, 0.0f,
                                         1.0f);
        }
    }
}

void Em203GreaterDaemonRed::UpdateLaser() {
    if (mActionState == 0) {
        if (IsChargeEnd() && mModel.GetMotionFrame(0) >= 28.0f) {
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_MAGIC;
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
            atn::EffectManager::instance_->GroupClear(this, 1002, 1);
            mActionState = 2;
        } else if (mModel.GetMotionFrame(0) >= 10.0f && mModel.GetMotionFrame(0) < 11.0f) {
            if (GameTask::instance_->GetLocalFlag(151) == 0) {
                GameTask::instance_->SetLocalFlag(151, 1);
            }
        } else if (mModel.GetMotionFrame(0) >= 32.0f && mModel.GetMotionFrame(0) < 33.0f) {
            atn::eff::nbEffGroup(this, 1002);
            atn::EffectManager::instance_->PlayEfp(mLaserChargeEfp, &mModel, atn::Vector3(0.0f, 0.0f, 30.0f),
                                                   atn::constant::VEC3_ZERO, 2.0f);
        } else if (mModel.GetMotionFrame(0) >= 47.0f && mModel.GetMotionFrame(0) < 48.0f) {
            wchar_t text[256];
            memset(text, 0, sizeof(text));
            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_GDAEMON_R_HORMING), mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
            atn::EffectManager::instance_->GroupClear(this, 1002, 1);
            atn::eff::nbEffGroup(this, 1002);
            atn::EffectManager::instance_->PlayEfp(mLaserEfp, &mModel, 1.0f);
            ShootLasers();
            for (int i = 0; i < 32; i++) {
                SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
                if (effect->IsActive() && effect->mOwner->GetType() == TYPE_FRIEND) {
                    atn::EffectManager::instance_->PlayEfp(mMb005cEfp, effect->GetPosition(), effect->mRotation, 1.0f);
                }
            }
        }
    } else if (mActionState == 2) {
        StartWait();
    }
}

void Em203GreaterDaemonRed::UpdateThunderbolt() {
    if (mNextAirAction != AIR_ACTION_TACKLE) {
        TurnToTarget();
    }
    if (mActionState == 0) {
        if (IsChargeEnd() && (mNextAirAction == AIR_ACTION_TACKLE || mModel.GetMotionFrame(0) >= 28.0f)) {
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_MAGIC;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            if (mNextAirAction == AIR_ACTION_TACKLE) {
                mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
            } else {
                mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
            }
            mActionState = 1;
        }
    } else {
        if (mActionState == 1) {
            if (mNextAirAction == AIR_ACTION_TACKLE || mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                SetControlMode(CONTROL_MODE_PROGRAM);
                mCtrlModeSub = CTRL_SUB_ATTACK;
                mActionState = 2;
                mThunderBolts.clear();
                mActionTimer = 0;
            }
        } else if (mActionState == 2) {
            if (mActionTimer >= mThunderBrankTime) {
                mActionState = 3;
                mActionTimer = 0;
            }
        } else if (mActionState == 3) {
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
                    atn::Vector3 difference = GameTask::instance_->GetCamera().mCamera.GetTarget() - center;
                    center += difference * 0.5f;
                    atn::Vector3 pos(center.x - mThunderBoltAreaRadius, 0.0f, center.z - mThunderBoltAreaRadius);
                    pos.x += step * x;
                    pos.z += step * z;
                    bolt.mPosition = pos;
                    bolt.mTime = mThunderBoltTimer;
                    atn::eff::nbEffGroup(this, 1000 + mThunderBolts.size() - 1);
                    atn::EffectManager::instance_->PlayEfp(
                        mBs049eEfp, mThunderBolts[mThunderBolts.size() - 1].mPosition, mRotation, 1.0f);
                    atn::SE::Play("SE_SP016_001", 1.0f, 0, -1);
                }
                mThunderBolts.push_back(bolt);
            }
            if (!mThunderBolts.empty() && mThunderBoltMax % mThunderBolts.size() == 0 &&
                mActionTimer > mThunderTimeLag) {
                mActionTimer = 0;
                mActionState = 2;
            }
        }
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK05A || mModel.GetMotionNo(0) == MOTION_ID::CH_SK01A) {
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                if (mNextAirAction == AIR_ACTION_TACKLE) {
                    mModel.SetMotion(0, MOTION_ID::CH_WTN01, 0.0f, 1, 0, 0.1f, 1);
                } else {
                    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
                }
            } else if (mModel.GetMotionFrame(0) >= 30.0f && mNextAirAction == AIR_ACTION_TACKLE) {
                mModel.SetMotionSpeed(0, 0.65f);
            }
        }
    }
    for (unsigned int i = 0; i < mThunderBolts.size(); i++) {
        if (mThunderBoltTimer == mThunderBolts[i].mTime + mThunderChargeTime) {
            atn::EffectManager::instance_->GroupClear(this, 1000 + i, 1);
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(this, mThunderBoltID[mLvDown], battle->GetHitId(), mThunderBolts[i].mPosition, mRotation,
                            0.0f, 0, 30, -1, -1, 1.0f);
            if (i % 3 == 0) {
                GameTask::instance_->SetShake(5, 1.0f, 3.0f);
                atn::SE::Play("SE_EM203_004", 1.0f, 0, -1);
            }
        } else if (mThunderBoltTimer == mThunderBolts[i].mTime + mThunderChargeTime + 30) {
            atn::EffectManager::instance_->GroupClear(this, 2000 + i, 1);
        }
    }
    int num = mThunderBoltMax * mThunderBoltNum;
    if ((int)mThunderBolts.size() >= num &&
        mThunderBoltTimer >= mThunderBolts[num - 1].mTime + mThunderChargeTime + 30) {
        for (unsigned int i = 0; i < mThunderBolts.size(); i++) {
            atn::EffectManager::instance_->GroupClear(this, 2000 + i, 1);
            atn::EffectManager::instance_->GroupClear(this, 1000 + i, 0);
        }
        mThunderBolts.clear();
        if (mNextAirAction == AIR_ACTION_TACKLE) {
            StartGroundWait();
        } else {
            StartWait();
        }
        mThunderBoltTimer = 0;
    }
    mThunderBoltTimer++;
}

void Em203GreaterDaemonRed::UpdateTackle() {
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
        if (mTackleID[mLvDown] != 0) {
            if (mModel.GetMotionFrame(0) < 41.0f && mModel.GetMotionFrame(0) >= 40.0f) {
                GameTask::instance_->SetShake(10, 1.0f, 2.0f);
            } else if (mModel.GetMotionFrame(0) < 44.0f) {
                atn::Vector3 position(mModel.GetNodeMatrix("neck")->GetTranslation());
                BattleTask::instance_->Explode(this, mTackleID[mLvDown], mHitId, position, mRotation, 0.0f, 0, 30, -1,
                                               -1, 1.0f);
            }
        }
        break;
    }
}

void Em203GreaterDaemonRed::UpdateClaw() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartGroundWait();
        return;
    }
    if (mModel.GetMotionFrame(0) <= 20.0f) {
        mRotation.y += atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) / 20.0f;
    } else if ((mModel.GetMotionFrame(0) > 36.0f && mModel.GetMotionFrame(0) < 40.0f) ||
               (mModel.GetMotionFrame(0) > 56.0f && mModel.GetMotionFrame(0) < 60.0f)) {
        atn::Vector3 position(mModel.GetNodeMatrix("spine")->GetTranslation());
        position += GetDirection() * 20.0f;
        BattleTask::instance_->Attack(0, 0, this, mClawID[mLvDown], mHitId, 0.0f, 30, -1);
    } else {
        mHitId = BattleTask::instance_->GetHitId();
    }
}

void Em203GreaterDaemonRed::UpdateGroundTurn() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    float length = direction.GetLength();
    direction.Normalize();
    float frame = mModel.GetMotionFrame(0);
    if (frame > 21.0f && frame <= 38.0f) {
        mRotation.y += atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) / 17.0f;
        if (length < 70.0f || 90.0f < length) {
            mPosition += direction * 80.0f * 0.2f;
        }
    } else {
        mTurnEndRotation = atn::GetRotationFromDirection(direction).y;
    }
    if (frame >= mModel.GetMotionEndFrame(0)) {
        SelectGroundAction(0);
    }
}

void Em203GreaterDaemonRed::UpdateBreath() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    direction.Normalize();
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartGroundWait();
        return;
    }
    if (mModel.GetMotionFrame(0) <= 28.0001f) {
        TurnToTarget();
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

void Em203GreaterDaemonRed::UpdateTakeOff() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0)) {
            mActionState = 1;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
        } else if (mActionTimer > 25) {
            float rate = 1.0f / 35.0f;
            mPosition += mMoveDistance * rate;
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0)) {
            mNextAirAction = 1;
            StartWait();
        }
    }
}

void Em203GreaterDaemonRed::UpdateStun() {
    if (mActionState == 0) {
        GameCamera& camera = GameTask::instance_->GetCamera();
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
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
            mActionTimer = 0;
            mActionState = 1;
        }
        if (mModel.GetMotionFrame(0) < 36.0f && mModel.GetMotionFrame(0) >= 35.0f) {
            GameTask::instance_->SetShake(10, 1.0f, 2.0f);
        }
        mPosition.y += mMoveDistance.y / mModel.GetMotionEndFrame(0);
    } else if (mActionState == 1) {
        if (mActionTimer > mStunTime * 30) {
            StartGroundWait();
        }
    }
}

void Em203GreaterDaemonRed::UpdateSilenced() {
    GameCamera& camera = GameTask::instance_->GetCamera();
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
        StartWait();
    }
}

void Em203GreaterDaemonRed::UpdateAirDamage() {
    GameCamera& camera = GameTask::instance_->GetCamera();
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
        StartWait();
    }
    if (mModel.GetMotionFrame(0) <= 20.0f) {
        mPosition += mMoveDistance * (1.0f / (20.0f / mModel.GetMotionSpeed(0)));
    } else if (20.0f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 40.0f) {
        mPosition -= mMoveDistance * (1.0f / (20.0f / mModel.GetMotionSpeed(0)));
    }
}

void Em203GreaterDaemonRed::UpdateThunderboltTurn() {
    atn::Vector3 target;
    target = mCenterPoint;
    atn::Vector3 direction(target - mPosition);
    direction.y = 0.0f;
    float length = direction.GetLength();
    float frame = mModel.GetMotionFrame(0);
    if (frame > 21.0f && frame <= 38.0f) {
        mRotation.y += atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) / 17.0f;
        if (10.0f < length) {
            direction.Normalize();
            mPosition += direction * 50.0f * 0.2f;
        }
    } else {
        atn::Vector3 toTarget(mTarget->GetPosition().x - mPosition.x, 0.0f, mTarget->GetPosition().z - mPosition.z);
        if (!toTarget.IsZero()) {
            mTurnEndRotation = atn::GetRotationFromDirection(toTarget).y;
        }
    }
    if (frame >= mModel.GetMotionEndFrame(0)) {
        StartThunderBolt(MOTION_ID::CH_WTN01);
    }
}

void Em203GreaterDaemonRed::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mActionMode = ACTION_MODE_DEATH_END;
        ResetAction();
        SetControlMode(CONTROL_MODE_ACTION);
        mHitId = BattleTask::instance_->GetHitId();
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
    } else if (mModel.GetMotionFrame(0) < mModel.GetMotionEndFrame(0) - 10.0f) {
        float rate = mModel.GetMotionFrame(0) / (mModel.GetMotionEndFrame(0) - 10.0f);
        mPosition = atn::Lerp(mDeathStartPosition, mDeathEndPosition, rate);
    }
}

void Em203GreaterDaemonRed::UpdateSpecialAttacked() {
    if (mActionState >= 2) {
        return;
    }
    float step = 1.0f;
    atn::RenderConfig::MBlur param = atn::RenderConfig::instance_->GetMotionBlur();
    param.mEnabled = 1;
    atn::RenderConfig::instance_->mMotionBlur = param;
    if (mActionState == 0) {
        if (mActionTimer >= 55) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 0.5f);
            mModel.SetMotion(0, MOTION_ID::CH_DMA09A, 0.0f, 0, 0, 0.01f, 1);
            GameCamera& camera = GameTask::instance_->GetCamera();
            atn::Vector3 position(mModel.GetNodeMatrix("neck")->GetTranslation());
            camera.SetTargetChara(this);
            camera.StartAttention(position);
            mActionState = 1;
        } else if (mActionTimer < 40) {
            step = 0.1f;
        }
    } else {
        GameCamera& camera = GameTask::instance_->GetCamera();
        atn::Vector3 position(mModel.GetNodeMatrix("neck")->GetTranslation());
        camera.SetTargetChara(this);
        camera.GetAttention().mPosition = position;
        float frame = mModel.GetMotionFrame(0);
        if (frame > 30.0f) {
            camera.SetTargetChara(0);
            camera.StopAttention(0);
            param = atn::RenderConfig::instance_->GetMotionBlur();
            param.mEnabled = 0;
            atn::RenderConfig::instance_->mMotionBlur = param;
            atn::RenderConfig::instance_->SetFrameStep(1.0f);
            GameTask::instance_->SetLocalFlag(21, 1);
            mActionState++;
        } else if (21.0f <= frame && frame <= 22.0f) {
            GameTask::instance_->StartFadeColor(-1, 10, 0, -5.0f);
            step = 0.75f;
        } else if (frame < 15.0f) {
            atn::Vector3 direction(mSpecialAttacker->GetPosition() - mPosition);
            direction.y = 0.0f;
            direction.Normalize();
            mPosition -= direction * 0.5f;
            mPosition.y += 2.5f;
            atn::Vector3 front(GetDirection());
            direction = atn::Lerp(front, direction, 0.3f);
            if (frame > 10.0f) {
                mModel.SetMotionSpeed(0, 0.25f);
                step = 0.75f;
            }
        } else {
            mPosition.y += 2.5f;
            mModel.SetMotionSpeed(0, 0.25f);
            step = 0.75f;
        }
    }
    atn::RenderConfig::instance_->SetFrameStep(step);
    GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_KANAN_SUMMON, 0, 0);
}

int Em203GreaterDaemonRed::GetAttackedSpecialType(CharaTask* attacker) {
    return mActionMode == ACTION_MODE_DEATH_END ? 9 : 0;
}

void Em203GreaterDaemonRed::StartAttackedSpecialType(int type, CharaTask* attacker) {
    atn::Vector3 direction(mPosition - attacker->GetPosition());
    direction.y = 0.0f;
    direction.Normalize();
    if (type == 9) {
        mSpecialAttacker = attacker;
        mActionMode = ACTION_MODE_SPECIAL_ATTACKED;
        ResetAction();
        SetControlMode(CONTROL_MODE_ACTION);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_KANAN_SUMMON, 0, 0);
    }
}

void Em203GreaterDaemonRed::StartFly(int type) {
    if (type == 0) {
        mActionMode = ACTION_MODE_FLY;
        mSkillListNo = 0;
    } else if (type == 1) {
        mActionMode = ACTION_MODE_FLY_2;
        mSkillListNo = 1;
    }
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.5f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
    mFlightStartPosition = mPosition;
}

void Em203GreaterDaemonRed::StartTackle() {
    mActionMode = ACTION_MODE_TACKLE;
    ResetAction();
    mGroundTimer = 0;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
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

void Em203GreaterDaemonRed::StartClaw() {
    mActionMode = ACTION_MODE_CLAW;
    ResetAction();
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS04, 0.0f, 0, 0, 0.1f, 1);
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = GetTargetAngle();
}

void Em203GreaterDaemonRed::StartGroundTurn() {
    mActionMode = ACTION_MODE_GROUND_TURN;
    ResetAction();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = GetTargetAngle();
    if (atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) < 0.0f) {
        mModel.SetMotion(0, MOTION_ID::CH_ATS00L, 0.0f, 0, 1, 0.1f, 1);
    } else {
        mModel.SetMotion(0, MOTION_ID::CH_ATS00R, 0.0f, 0, 1, 0.1f, 1);
    }
}

void Em203GreaterDaemonRed::StartBreath() {
    mActionMode = ACTION_MODE_BREATH;
    ResetAction();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS06, 0.0f, 0, 0, 0.1f, 1);
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = GetTargetAngle();
}

void Em203GreaterDaemonRed::StartThunderboltTurn() {
    ResetAction();
    mActionMode = ACTION_MODE_THUNDERBOLT_TURN;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = GetTargetAngle();
    if (atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) < 0.0f) {
        mModel.SetMotion(0, MOTION_ID::CH_ATS00L, 0.0f, 0, 1, 0.1f, 1);
    } else {
        mModel.SetMotion(0, MOTION_ID::CH_ATS00R, 0.0f, 0, 1, 0.1f, 1);
    }
}

void Em203GreaterDaemonRed::StartDeath() {
    mActionMode = ACTION_MODE_DEAD;
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA09A, 0.0f, 0, 0, 0.1f, 1);
    mDeathEndPosition = mDeathStartPosition = mPosition;
    atn::ColliResult entry;
    atn::Vector3 start(mPosition);
    atn::Vector3 end(mPosition);
    start.y += 5.0f;
    end.y -= 10000.0f;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_ONLY_TREE, 0, 0)) {
        mDeathEndPosition = entry.mPosition;
    }
}

int Em203GreaterDaemonRed::UpdateBreathBullet() {
    if (mBreathID[mLvDown] == 0) {
        return 1;
    }
    if (mBreathTimer >= 120) {
        return 1;
    }
    if (mBreathTimer >= 33) {
        atn::Vector3 direction(0.0f, 0.0f, 30.0f);
        direction.Transform(atn::EulerMatrix(mBreathRotation));
        atn::Vector3 position(mBreathStart + direction * (mBreathTimer - 33));
        BattleTask::Order()->Explode(this, mBreathID[mLvDown], mBreathHitId, position, mRotation, 0.0f, 0, 30, -1,
                                           -1, 1.0f);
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

atn::Vector3 Em203GreaterDaemonRed::GetChantCountPos() const {
    return mModel.GetNodeMatrix("neck")->GetTranslation() + atn::Vector3(0.0f, 0.0f, 0.0f);
}

void Em203GreaterDaemonRed::ShootLasers() {
    // BUG: this tests the address of the array instead of mLaserID[mLvDown].
    if (mLaserID == 0) {
        return;
    }
    int no = 0;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        atn::Vector3 position(GetModel()->GetNodeMatrix("spine")->GetTranslation());
        atn::Vector3 offset(0.0f, 0.0f, 30.0f);
        offset.Transform(atn::EulerMatrix(mRotation));
        offset.Transform(atn::GetRotationMatrix(*GetModel()->GetNodeMatrix("spine")));
        position += offset;
        float step = 360.0f / PlayerManager::instance_->GetCount();
        atn::Vector3 direction(0.0f, 0.0f, 10.0f);
        direction.Transform(atn::RotMatrixY(atn::math::DegreeToRadian(90.0f)));
        direction.Transform(atn::RotMatrixZ(atn::math::DegreeToRadian(step * no)));
        direction.Transform(atn::EulerMatrix(mRotation));
        HomingParam param;
        if (PlayerManager::instance_->GetCharaTop()->GetAttractHate()) {
            if (player != PlayerManager::instance_->GetCharaTop()) {
                continue;
            }
            param.mTarget = player;
        } else {
            param.mTarget = player->IsLiving() ? player : PlayerManager::instance_->GetCharaTop();
        }
        param.mStraightTime = 10.0f;
        param.mAcceleration = 0.3f;
        param.mSpeedAddMax = mBulletSpeed;
        param.mHomingTime = mLaserID[mLvDown]->mEffect.mDuration;
        param.mTurnAngleMax = atn::math::DegreeToRadian(mLimitAngle);
        BattleTask::instance_->Throw(this, mLaserID[mLvDown], position, direction, &param,
                                     Bullet::FLAG_STAY | Bullet::FLAG_GUARDABLE | Bullet::FLAG_REFLECT, 0, 0.0f, 1.0f);
        no++;
    }
}

int Em203GreaterDaemonRed::FindNearHoverPoint(int unused) {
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

bool Em203GreaterDaemonRed::IsAboutToAttack() {
    if (mActionMode == ACTION_MODE_LASER && mActionState == 1) {
        if (44.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 49.0f) {
            return true;
        }
    } else if (mActionMode == ACTION_MODE_FLARE && mActionState == 1) {
        if (30.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 33.0f) {
            return true;
        }
    }
    return false;
}

void Em203GreaterDaemonRed::GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const {
    positions[0] = mModel.GetNodeMatrix("rightshoulder")->GetTranslation();
    positions[1] = mModel.GetNodeMatrix("spine1")->GetTranslation();
    positions[2] = mModel.GetNodeMatrix("leftshoulder")->GetTranslation();
    positions[3] = mModel.GetNodeMatrix("spine")->GetTranslation();
}

atn::Vector3 Em203GreaterDaemonRed::GetMeteorCameraTargetPosition(float rotationY) const {
    return mModel.GetNodeMatrix("neck")->GetTranslation();
}

atn::Vector3 Em203GreaterDaemonRed::GetKagenuiTargetPosition(const CharaTask* attacker) const {
    atn::Vector3 position(mModel.GetNodeMatrix("head")->GetTranslation());
    position.y += 10.0f;
    position += GetDirection() * 10.0f;
    return position;
}

// Removed by the linker. Reconstructed from the texts from "em203_GreaterDaemon" at 0x80745B4E to
// "PlayerHateRatioGround", behind those of GetMeteorShootPositions, from the 100.0f (0x80883D14) before the constant of
// GetKagenuiTargetRotate, from the members with these names and from Em203GreaterDaemonRedMp::InitMindows;
// the name and body are not proven.
void Em203GreaterDaemonRed::SetMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em203_GreaterDaemon");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddColorRGB("LvDownColor", &mLvDownColor, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddInt("GroundWaitTime", &mGrandTime, 0, 1000, 1, 0, 0);
    folder->AddInt("GroundAttackTime", &mGrandAttackTime, 0, 1000, 1, 0, 0);
    folder->AddInt("GroundBreathTime", &mGrandBreathTime, 0, 1000, 1, 0, 0);
    folder->AddInt("PlayerHateValueGround", &mPlayerHateValueGrand, 0, 1000, 1, 0, 0);
    folder->AddInt("PlayerHateValueGAttHate", &mPlayerHateValueAttHate, 0, 1000, 1, 0, 0);
    folder->AddFloat("PlayerHateRatioGround", &mPlayerHateRatioGrand, 0.0f, 100.0f, 0.1f, 0, 0);
}

float Em203GreaterDaemonRed::GetKagenuiTargetRotate(const atn::Vector3& direction) const {
    return 0.9424779f + mRotation.y;
}

