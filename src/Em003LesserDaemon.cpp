#include "Em003LesserDaemon.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "HomingBullet.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlMagic.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em003LesserDaemon::SetAction(int mode) {
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_ACTION);
    mActionState = 0;
}

inline void Em003LesserDaemon::StartWait() {
    SetAction(ACTION_MODE_NORMAL);
    mActionTimer = 0;
    mNextTarget = 0;
}

inline void Em003LesserDaemon::TurnTo(const atn::Vector3& position) {
    atn::Vector3 direction = position - mPosition;
    float angle = atn::GetRotationFromDirection(direction).y;
    float move = atn::NormalizeAngle(angle - mRotation.y);
    move *= 0.3f;
    mRotation.y += move;
}

inline void Em003LesserDaemon::StartAttack() {
    SetAction(ACTION_MODE_ATTACK);
    mHitId = BattleTask::instance_->GetHitId();
    mModel.mActiveSetNum = 1;
    mModel.mMotionSets[0].mWeight = 1.0f;
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS00, 0.0f, 0, 0, 0.1f, 1);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mSk040Efp, &mModel, 1.0f);
    mAttackNum++;
}

inline void Em003LesserDaemon::StartDash() {
    SetAction(ACTION_MODE_DASH);
    mHitId = BattleTask::instance_->GetHitId();
    mModel.mActiveSetNum = 1;
    mModel.mMotionSets[0].mWeight = 1.0f;
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
}

inline void Em003LesserDaemon::StartHomingLaser() {
    SetAction(ACTION_MODE_HOMING_LASER);
    CharaTask* target = mAIData.mTarget;
    StartChantControl(target->GetPosition(), target, mHomingLaser);
    atn::eff::nbEffGroup(this, 0);
    atn::EffectManager::instance_->PlayEfp(mSk046aEfp, &mModel, 1.0f);
}

inline void Em003LesserDaemon::StartPenetrateLaser() {
    SetAction(ACTION_MODE_PENETRATE_LASER);
    mModel.mActiveSetNum = 1;
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mSk045aEfp, &mModel, 1.0f);
    mLaserShotsLeft = IsAngry() ? 3 : 1;
    mWarpPointIndex = -1;
}

inline int Em003LesserDaemon::GetFarthestPoint() {
    float max = 0.0f;
    int result = -1;
    for (unsigned int i = 0; i < mWarpPoint.size(); i++) {
        float squareDistance = (mPosition - mWarpPoint[i]).GetSquareLength();
        if (squareDistance > max) {
            result = i;
            max = squareDistance;
        }
    }
    return result;
}

inline void Em003LesserDaemon::ThrowPenetrateLaser(const atn::Vector3& position, const atn::Vector3& target,
                                                   int count) {
    atn::Vector3 forward = target - position;
    forward.Normalize();
    for (int i = 0; i < count; i++) {
        atn::Vector3 direction;
        direction = forward;
        float rate = (i - 0.5f * (count - 1)) / (0.5f * (count - 1));
        direction.Transform(atn::RotMatrix('y', (float)M_PI / 4.0f * rate));
        BattleTask::instance_->Throw(this, mPenetrateLaser, position, direction, 0, 0, 0, 0.0f, 1.0f);
    }
}

inline void Em003LesserDaemon::StartDashToFarthestPoint() {
    int index = -1;
    float max = 0.0f;
    for (unsigned int i = 0; i < mWarpPoint.size(); i++) {
        float squareDistance = (mPosition - mWarpPoint[i]).GetSquareLength();
        if (squareDistance > max) {
            index = i;
            max = squareDistance;
        }
    }
    if (index >= 0 && index < (int)mWarpPoint.size()) {
        mMoveGoal = mWarpPoint[index];
        StartDash();
    }
}

Em003LesserDaemon::Em003LesserDaemon(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mTarget(0),
      mTargetChanged(0),
      mActionState(0),
      mActionTimer(0),
      mPhase(0),
      mAttackNum(0),
      mNormalAttack(0),
      mHomingLaser(0),
      mPenetrateLaser(0),
      mDeadExplodeSkill(0),
      mAttackCount(10000),
      mEnableBarrier(1),
      mBarrierHitsLeft(0),
      mBarrierBreakCount(0),
      mGlowAngle(0.0f),
      mSkinGlow(1.0f),
      mLaserShotsLeft(0),
      mNextActionMode(-1),
      mAfterNextActionMode(-1),
      mAttackRange(35.0f),
      mApproachRange(50.0f),
      mArrowRange(80.0f),
      mDashRange(60.0f),
      mNoBarrierTimer(0),
      mPiyoBarrierBreak(0),
      mPlayerHateRatio(1.0f),
      mEventEndSeen(0),
      mWeaponGlow(0.0f),
      mEventEndGlobalFlag(-1),
      mBarrierLocalFlag(-1),
      mBarrierBreakFlag(-1),
      mIsChild(0),
      mDebugDisp(0) {
    mNextTarget = 0;
    mLastAttackChara = 0;
    for (unsigned int i = 0; i < 6; i++) {
        mWaitCount[i] = 60;
        mAngryWaitCount[i] = 30;
        mAngryCount[i] = 600;
        mBarrierHitCount[i] = 10;
    }
    Event::String path("database/chara/special/");
    Event::String name("db_em003_00_00.csv");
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
    mCm007Efp.LoadRequest("/effect/ef_cm007.efp");
    mSk047aEfp.LoadRequest("/data/effect/ef_sk047a.efp");
    mSk047bEfp.LoadRequest("/data/effect/ef_sk047b.efp");
    mSk047dEfp.LoadRequest("/data/effect/ef_sk047d.efp");
    mSk047eEfp.LoadRequest("/data/effect/ef_sk047e.efp");
    mSk047fEfp.LoadRequest("/data/effect/ef_sk047f.efp");
    mSk045aEfp.LoadRequest("/data/effect/ef_sk045a.efp");
    mSk046aEfp.LoadRequest("/data/effect/ef_sk046a.efp");
    mSk040Efp.LoadRequest("/data/effect/ef_sk040.efp");
    mSk021aEfp.LoadRequest("/data/effect/ef_sk021a.efp");
    mBu040g01Eff.LoadRequest("/effect/ef_bu040g_01.eff");
    mBu040h01Eff.LoadRequest("/effect/ef_bu040h_01.eff");
    mBs007aEfp.LoadRequest("/effect/ef_bs007a.efp");
}

Em003LesserDaemon::~Em003LesserDaemon() {}

bool Em003LesserDaemon::Query() {
    if (!(IsLoading() || (mGimmick != 0 && !mGimmick->IsQueriedTask()) || mParamFile.IsLoading() ||
          mCm007Efp.IsLoading() || mSk047aEfp.IsLoading() || mSk047bEfp.IsLoading() || mSk047dEfp.IsLoading() ||
          mSk047eEfp.IsLoading() || mSk047fEfp.IsLoading() || mSk045aEfp.IsLoading() || mSk046aEfp.IsLoading() ||
          mSk040Efp.IsLoading() || mSk021aEfp.IsLoading() || mBu040g01Eff.IsLoading() || mBu040h01Eff.IsLoading() ||
          mBs007aEfp.IsLoading())) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
        mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS;
        mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_WEAK_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
        const GameScene* scene = GameTask::instance_->GetCurrentScene();
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
            unsigned int size = mParamFile.GetSize();
            atn::Csv csv(mParamFile.GetBuffer(), size);
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "NormalAttackID") == 0) {
                    mNormalAttack = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "HomingLaserID") == 0) {
                    mHomingLaser = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "PenetrateLaserID") == 0) {
                    mPenetrateLaser = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "DeadExplodeSkillID") == 0) {
                    mDeadExplodeSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "DashAttackID") == 0) {
                    mDashAttack = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "EnableBarrier") == 0) {
                    mEnableBarrier = atoi(csv.GetNextCell());
                    if (mEnableBarrier != 0) {
                        mSkinGlow = 1.0f;
                    } else {
                        mSkinGlow = 0.0f;
                    }
                } else if (strcmp(cell, "BarrierHitCount") == 0) {
                    int phase = atoi(csv.GetNextCell()) * 2 - 1;
                    int count = atoi(csv.GetNextCell());
                    mBarrierHitCount[phase - 1] = count;
                    mBarrierHitCount[phase] = count;
                } else if (strcmp(cell, "AttackRange") == 0) {
                    mAttackRange = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "AttackCount") == 0) {
                    mAttackCount = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ApproachRange") == 0) {
                    mApproachRange = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "ArrowRange") == 0) {
                    mArrowRange = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "DashRange") == 0) {
                    mDashRange = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "MoveSpeed") == 0) {
                    mMoveSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "Boss") == 0) {
                    mBoss = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "WaitCount") == 0) {
                    int phase = atoi(csv.GetNextCell()) * 2 - 1;
                    int count = atoi(csv.GetNextCell());
                    mWaitCount[phase - 1] = count;
                    mWaitCount[phase] = count;
                } else if (strcmp(cell, "AngryWaitCount") == 0) {
                    int phase = atoi(csv.GetNextCell()) * 2 - 1;
                    int count = atoi(csv.GetNextCell());
                    mAngryWaitCount[phase - 1] = count;
                    mAngryWaitCount[phase] = count;
                } else if (strcmp(cell, "AngryCount") == 0) {
                    int phase = atoi(csv.GetNextCell()) * 2 - 1;
                    int count = atoi(csv.GetNextCell());
                    mAngryCount[phase - 1] = count;
                    mAngryCount[phase] = count;
                } else if (strcmp(cell, "PiyoBarrierBreak") == 0) {
                    mPiyoBarrierBreak = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "PlayerHateRatio") == 0) {
                    mPlayerHateRatio = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "WarpPointID") == 0) {
                    while (true) {
                        int id = atoi(csv.GetNextCell());
                        if (id <= 0) {
                            break;
                        }
                        const gs::WarpPoint* point = scene->FindPoint(id);
                        if (point != 0) {
                            mWarpPoint.push_back(point->mPosition);
                        }
                    }
                } else if (strcmp(cell, "EventEndGlobalFlag") == 0) {
                    mEventEndGlobalFlag = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "BarrierLocalFlag") == 0) {
                    mBarrierLocalFlag = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "BarrierBreakFlag") == 0) {
                    mBarrierBreakFlag = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "Children") == 0) {
                    for (unsigned int i = 0; i < 2; i++) {
                        Em003LesserDaemon* child = static_cast<Em003LesserDaemon*>(
                            EnemyManager::instance_->FindByScriptId(atoi(csv.GetNextCell())));
                        if (child != 0) {
                            child->mIsChild = 1;
                            mChildren.push_back(child);
                        }
                    }
                }
            } while (csv.NextLine());
        }
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

inline void Em003LesserDaemon::ClearEnemyHate() {
    BattleTask::HateStruct* hate = BattleTask::instance_->GetHateStruct(this);
    if (hate != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            int index = hate->GetCharaIndex(enemy);
            if (index >= 0) {
                hate->mHateRate[index] = 0.0f;
            }
        }
    }
}

void Em003LesserDaemon::UpdateAttack() {
    if (mModel.GetMotionFrame(0) >= 58.0f && mModel.GetMotionFrame(0) <= 68.0f) {
        float angle = atn::NormalizeAngle(2.0f * (float)M_PI * ((mModel.GetMotionFrame(0) - 58.0f) / 10.0f) -
                                          0.15f * (float)M_PI);
        BattleTask::instance_->Attack(0, 0, this, mNormalAttack, mHitId, angle, 30, -1);
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

void Em003LesserDaemon::UpdateBarrier() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        atn::eff::nbEffGroup(&mSk047bEfp, 0);
        atn::EffectManager::instance_->PlayEfp(mSk047bEfp, &mModel, 1.0f);
        StartWait();
        if (mBoss == 1 && mBarrierBreakCount >= 2 && mBarrierLocalFlag >= 0 &&
            GameTask::instance_->GetLocalFlag(mBarrierLocalFlag) == 0) {
            GameTask::instance_->SetLocalFlag(mBarrierLocalFlag, 1);
        }
        atn::SE::Play("SE_SP007_001", mPosition, 1.0f, 0, -1);
    }
    mMoveRate = MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 16.0f) / 12.0f));
    mPosition = atn::Lerp(mMoveStart, mMoveGoal, mMoveRate);
}

inline void Em003LesserDaemon::UpdateApproach() {
    switch (mCtrlMode) {
    case CONTROL_MODE_PROGRAM:
        break;
    case CONTROL_MODE_POINT_MOVE:
        if ((mMoveGoal - mPosition).GetLength() < 20.0f || mActionTimer > 600) {
            SetControlMode(CONTROL_MODE_ACTION);
            StartWait();
        }
        break;
    default:
        StartWait();
        break;
    }
    mGuardStance = 1;
    ControlAction();
}

inline void Em003LesserDaemon::UpdateChildDamaged() {
    switch (mCtrlMode) {
    case CONTROL_MODE_PROGRAM:
    case CONTROL_MODE_POINT_MOVE:
        break;
    default:
        SetControlMode(CONTROL_MODE_ACTION);
        MoveToChara(mTarget, -1.0f, 0);
        break;
    }
    mGuardStance = 1;
    ControlAction();
}

void Em003LesserDaemon::Execute() {
    ClearEnemyHate();
    mTargetChanged = 0;
    mAIData.mPrevTarget = mAIData.mTarget;
    if (mNextTarget != 0) {
        mTargetMode = TARGET_MODE_NONE;
        mTarget = mNextTarget;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTarget = mAIData.mTarget;
    }
    if (mTarget == 0) {
        mTarget = PlayerManager::instance_->GetCharaTop();
    }
    mAIData.mTarget = mTarget;
    if (mAIData.mPrevTarget != mAIData.mTarget) {
        mTargetChanged = 1;
    }

    if (mEventEndSeen == 0 && mEventEndGlobalFlag >= 0 &&
        GameTask::instance_->GetGlobalFlag(mEventEndGlobalFlag) == 1) {
        mEventEndSeen = 1;
        if (IsDead()) {
            StartDeath();
            SetControlMode(CONTROL_MODE_ACTION);
        } else {
            if (mBarrierHitsLeft != 0) {
                atn::EffectManager::instance_->GroupClear(&mSk047bEfp, 0, 0);
                atn::eff::nbEffGroup(&mSk047bEfp, 0);
                atn::EffectManager::instance_->PlayEfp(mSk047bEfp, &mModel, 1.0f);
            }
            ClearChant();
            StartWait();
            SetControlMode(CONTROL_MODE_ACTION);
        }
    }

    if (mAIData.mBattleMode == 0) {
        if (mActionMode != ACTION_MODE_NORMAL && mActionMode != ACTION_MODE_DEAD) {
            return;
        }
    } else {
        if (!IsAngry()) {
            GameUI::instance_->AddBarrierCount(this, mBarrierHitsLeft, mBarrierHitCount[mPhase], 0);
        }
        if (mCtrlMode == CONTROL_MODE_AI) {
            SetControlMode(CONTROL_MODE_ACTION);
        }
        bool isAngry = IsAngry();
        mActionTimer++;
        if (isAngry) {
            mNoBarrierTimer++;
        } else {
            mNoBarrierTimer = 0;
        }
        switch (mActionMode) {
        case ACTION_MODE_ATTACK:
            UpdateAttack();
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        case ACTION_MODE_DASH:
            UpdateDash();
            break;
        case ACTION_MODE_HOMING_LASER:
            UpdateHomingLaser();
            break;
        case ACTION_MODE_PENETRATE_LASER:
            UpdatePenetrateLaser();
            break;
        case ACTION_MODE_BARRIER:
            UpdateBarrier();
            break;
        case ACTION_MODE_APPROACH:
            UpdateApproach();
            break;
        case ACTION_MODE_CHILD_DAMAGED:
            UpdateChildDamaged();
            break;
        default:
            switch (mCtrlMode) {
            case CONTROL_MODE_PROGRAM:
            case CONTROL_MODE_POINT_MOVE:
                break;
            default:
                if (mTarget != 0) {
                    TurnTo(mTarget->GetPosition());
                }
                break;
            }
            mGuardStance = 1;
            ControlAction();
            SelectAction();
            break;
        }
    }
    UpdateStatus();
    Update();
    UpdateGlowColor();
}

void Em003LesserDaemon::StartBombDead() {
    StartDeath();
}

void Em003LesserDaemon::UpdateGlowColor() {
    static const char* const skinNames[] = {"em003_eye",    "em003_skin01", "em003_skin02",
                                            "em003_skin03", "em003_wep01",  "em003_wep02"};
    static const char* const lightName = "em003_light";
    static const char* const weaponLightName = "em003_wep_light";
    if (mAIData.mBattleMode == 0) {
        return;
    }
    if (mBarrierHitsLeft == 0 && mActionMode != ACTION_MODE_CHILD_DAMAGED) {
        mSkinGlow = MAX(0.1f, mSkinGlow - 0.05f * atn::RenderConfig::instance_->GetFrameStep());
    } else {
        mSkinGlow = MIN(1.0f, mSkinGlow + 0.05f * atn::RenderConfig::instance_->GetFrameStep());
    }
    for (unsigned int i = 0; i < 6; i++) {
        const atn::Material* material = mModel.GetMaterialVariation(skinNames[i]);
        atn::Color color(mSkinGlow, mSkinGlow, mSkinGlow, 1.0f);
        mModel.SetMaterialColor(skinNames[i], color, atn::Color(material->GetSpecColor()),
                                atn::Color(material->GetAmbColor()));
    }

    float light;
    if (mActionMode == ACTION_MODE_DEAD) {
        light = 0.5f * (float)sin(atn::math::DegreeToRadian(mGlowAngle)) + 0.5f;
        light *= 1.0f - MIN(1.0f, mModel.GetMotionFrame(0) / 20.0f);
    } else if (mActionMode == ACTION_MODE_CHILD_DAMAGED) {
        mGlowAngle += 20.0f * atn::RenderConfig::instance_->GetFrameStep();
        if (mGlowAngle >= 360.0f) {
            mGlowAngle -= 360.0f;
        }
        light = 0.5f * (float)sin(atn::math::DegreeToRadian(mGlowAngle)) + 0.5f;
    } else {
        mGlowAngle += 4.0f * atn::RenderConfig::instance_->GetFrameStep();
        if (mGlowAngle >= 360.0f) {
            mGlowAngle -= 360.0f;
        }
        light = 0.5f * (float)sin(atn::math::DegreeToRadian(mGlowAngle)) + 0.5f;
    }
    const atn::Material* material = mModel.GetMaterialVariation(lightName);
    atn::Color color(light, light, light, 1.0f);
    mModel.SetMaterialColor(lightName, color, atn::Color(material->GetSpecColor()),
                            atn::Color(material->GetAmbColor()));

    if (mActionMode == ACTION_MODE_ATTACK || mActionMode == ACTION_MODE_CHILD_DAMAGED) {
        mWeaponGlow += 0.02f;
    } else {
        mWeaponGlow -= 0.02f;
    }
    mWeaponGlow = MAX(0.0f, MIN(1.0f, mWeaponGlow));
    material = mModel.GetMaterialVariation(weaponLightName);
    atn::Color weaponColor(mWeaponGlow, mWeaponGlow, mWeaponGlow, 1.0f);
    mModel.SetMaterialColor(weaponLightName, weaponColor, atn::Color(material->GetSpecColor()),
                            atn::Color(material->GetAmbColor()));
}

void Em003LesserDaemon::Draw() {
    DrawRegister();
}

void Em003LesserDaemon::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_CHILD_DAMAGED) {
        return;
    }
    if (mBarrierHitsLeft != 0) {
        mLastAttackChara = info.mAttacker;
        // BUG: without a test for 0, which info.mAttacker gets further below.
        atn::Vector3 difference = mLastAttackChara->GetPosition() - mPosition;
        if (difference.GetLength() < mAttackRange) {
            mCounterActionMode = ACTION_MODE_ATTACK;
        } else {
            mCounterActionMode = ACTION_MODE_DASH;
        }
        int damage = 0;
        if (mBarrierHitsLeft > 0) {
            if (info.mKind == AttackInfo::KIND_EXPLOSION) {
                damage = 10;
            } else if (info.mKind == AttackInfo::KIND_BULLET) {
                damage = 1;
            } else {
                damage = 3;
            }
            if (info.mSkill != 0) {
                bool isStrong = false;
                if (info.mAttacker != 0 && info.mAttacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_ENCHANT_SWORD) != 0) {
                    db::wp::SP* skills = info.mAttacker->GetStatus()->mSPs.begin();
                    for (unsigned int i = 0; i < info.mAttacker->GetStatus()->mSPs.size(); i++) {
                        if (skills[i].mType == db::wp::SP_TYPE_ENCHANT_SWORD &&
                            skills[i].mValue == CharaParam::ATTRIBUTE_STAR) {
                            isStrong = true;
                        }
                    }
                }
                if (info.mSkill->mAttributes[db::SkillBase::ELEMENT_STAR] > 0.0f || isStrong) {
                    info.mResult.mElement = db::SkillBase::ELEMENT_STAR;
                    damage *= 2;
                }
            }
            mBarrierHitsLeft -= damage;
        }
        atn::Vector3 position = info.mHitPosition;
        atn::Vector3 rotation = atn::GetRotationFromDirection(info.mDirection);
        if (mBarrierHitsLeft <= 0) {
            mBarrierHitsLeft = 0;
            DamageInfo damageInfo;
            damageInfo.mHitId = info.mHitId;
            damageInfo.mTime = info.mTime;
            mDamageInfos.push_back(damageInfo);
            atn::EffectManager::instance_->GroupClear(&mSk047bEfp, 0, 0);
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mSk047fEfp, &mModel, 1.0f);
            atn::SE::Play("SE_SP007_003", mPosition, 1.0f, 0, -1);
            mBarrierBreakCount++;
            if (mBarrierBreakFlag > 0) {
                GameTask::instance_->SetLocalFlag(mBarrierBreakFlag, 1);
            }
            for (unsigned int i = 0; i < mChildren.size(); i++) {
                if (mChildren[i]->GetActionMode() != ACTION_MODE_DEAD) {
                    mChildren[i]->StartChildDeath(0);
                }
            }
            atn::EffectManager::instance_->PlayEx(&mBu040h01Eff, -1, 0, 0, &position, &rotation, 1.0f, 0, 0, -1, 1);
            if (mPiyoBarrierBreak == 0 || info.mSkill == 0 || !info.mSkill->mCondition.Check(CharaStatus::COND_DIZZY)) {
                return;
            }
        } else {
            DamageInfo damageInfo;
            damageInfo.mHitId = info.mHitId;
            damageInfo.mTime = info.mTime;
            mDamageInfos.push_back(damageInfo);
            switch (info.mKind) {
            case AttackInfo::KIND_ATTACK:
            case AttackInfo::KIND_BULLET:
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mSk047dEfp, mPosition, mRotation, 1.0f);
                break;
            case AttackInfo::KIND_EXPLOSION:
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mSk047eEfp, mPosition, mRotation, 1.0f);
                break;
            }
            atn::EffectManager::instance_->PlayEx(&mBu040g01Eff, -1, 0, 0, &position, &rotation, 1.0f, 0, 0, -1, 1);
            atn::SE::Play("SE_UI001_008", mPosition, 1.0f, 0, -1);
            info.mForce *= 0.0f;
            info.mResult.mKind = Battle::ApplyResult::KIND_RESISTED;
            info.mIsPopupShown = 1;
            info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
            info.mResult.mAmount = damage * 10;
            info.mResultFlags |= AttackInfo::FLAG_SHIELD;
            return;
        }
    }
    if (mActionMode != ACTION_MODE_NORMAL || mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        info.mForce *= 0.0f;
    }
    float squareForce = info.mForce.GetSquareLength();
    if (!(fabsf(squareForce) < FLT_EPSILON) && squareForce >= 25.0f) {
        info.mForce.Normalize();
        info.mForce *= 4.9f;
    }
    if (mIsChild != 0) {
        SetAction(ACTION_MODE_CHILD_DAMAGED);
        mActionTimer = 0;
        MoveToChara(mTarget, -1.0f, 0);
        mStatus.SetConditionWithTime(CharaStatus::COND_BOMB, 100, 0);
        return;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em003LesserDaemon::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        StartDeath();
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM &&
        (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN || mCtrlModeSub == CTRL_SUB_PIYO)) {
        if (mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
            StartDamageReaction(mPushVelocity, -1);
        }
        // BUG: StartWait clears the timer.
        mActionTimer += 30;
        StartWait();
    }
}

void Em003LesserDaemon::ControlMotion() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        return;
    }
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    float speed = mVelocity.GetLength();
    if (mInertia <= 0.01f || speed <= 0.01f) {
        mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        return;
    }
    atn::Vector3 forward = GetDirection();
    atn::Vector3 direction = mVelocity;
    direction.Normalize();
    float dot = forward.Dot(direction);
    if (dot > (float)cos((float)M_PI / 4.0f)) {
        mModel.SetMotion(0, MOTION_ID::CH_GMS00, 0.0f, 1, 0, 0.1f, 1);
    } else if (dot > (float)cos(3.0f * (float)M_PI / 4.0f)) {
        float angle = atn::GetRotationFromDirection(direction).y;
        if (atn::NormalizeAngle(angle - mRotation.y) > 0.0f) {
            mModel.SetMotion(0, MOTION_ID::CH_GMS02, 0.0f, 1, 0, 0.1f, 1);
        } else {
            mModel.SetMotion(0, MOTION_ID::CH_GMS03, 0.0f, 1, 0, 0.1f, 1);
        }
    } else {
        mModel.SetMotion(0, MOTION_ID::CH_GMS01, 0.0f, 1, 0, 0.1f, 1);
    }
    mModel.SetMotionSpeed(0, 1.0f);
}

void Em003LesserDaemon::SelectAction() {
    if (mTarget == 0) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        return;
    }
    if (mLastAttackChara != 0) {
        mTarget = mLastAttackChara;
    }
    atn::Vector3 targetPosition = mTarget->GetPosition();
    float distance = (targetPosition - mPosition).GetLength();
    if (mNextActionMode != NEXT_ACTION_FIRST_DASH && mLastAttackChara != 0) {
        mNextTarget = mLastAttackChara;
        mUnk14E0 = mCounterActionMode;
        if (distance < mAttackRange) {
            mNextActionMode = ACTION_MODE_ATTACK;
        } else {
            mNextActionMode = ACTION_MODE_DASH;
        }
        mLastAttackChara = 0;
    } else if (CountEnemiesInRange(45.0f) >= 3) {
        mNextActionMode = NEXT_ACTION_DASH_AWAY;
    }
    int wait;
    bool isAngry = mBarrierHitsLeft == 0;
    if (isAngry) {
        wait = mAngryWaitCount[mPhase];
    } else {
        wait = mWaitCount[mPhase];
    }
    switch (mPhase) {
    case 0:
    case 2:
    case 4:
        mPhase++;
        if (mEnableBarrier != 0) {
            if (mPhase == 2) {
                mNextActionMode = ACTION_MODE_HOMING_LASER;
            } else if (mPhase == 4) {
                mNextActionMode = ACTION_MODE_DASH;
            }
            StartBarrier();
            mAttackNum = 0;
        }
        break;
    case 1:
        if (mNextActionMode >= 0) {
            StartSelectedAction();
        } else if (mNoBarrierTimer > mAngryCount[mPhase]) {
            StartFarDash();
            mPhase++;
        } else {
            mNextTarget = 0;
            mLastAttackChara = 0;
            if (mActionTimer > wait) {
                if (mAttackNum >= mAttackCount) {
                    StartDashToFarthestPoint();
                    mAttackNum = 0;
                } else if (distance < mAttackRange) {
                    StartAttack();
                } else if (distance < mApproachRange) {
                    if (mCtrlMode != CONTROL_MODE_POINT_MOVE || mTargetChanged != 0) {
                        MoveToChara(mTarget, -1.0f, 0);
                    }
                } else {
                    int count = 1;
                    if (IsAngry()) {
                        count = 2;
                    }
                    if (rand() % count == 0) {
                        StartPenetrateLaser();
                    } else {
                        StartDash();
                    }
                }
            }
        }
        break;
    case 3:
        if (mNextActionMode >= 0) {
            StartSelectedAction();
        } else if (mNoBarrierTimer > mAngryCount[mPhase]) {
            StartFarDash();
            mPhase++;
        } else if (mActionTimer > wait) {
            if (mAttackNum >= mAttackCount) {
                StartDashToFarthestPoint();
                mAttackNum = 0;
            } else if (distance < mAttackRange) {
                StartAttack();
            } else if (distance < mApproachRange) {
                if (mCtrlMode != CONTROL_MODE_POINT_MOVE || mTargetChanged != 0) {
                    MoveToChara(mTarget, -1.0f, 0);
                }
            } else if (distance < mArrowRange) {
                int count = 2;
                if (isAngry) {
                    count = 4;
                }
                if (rand() % count == 0) {
                    StartPenetrateLaser();
                } else {
                    StartDash();
                }
                // BUG: replaces the action that was just started, so the dash never happens.
                StartPenetrateLaser();
            } else {
                int count = 1;
                if (isAngry) {
                    count = 2;
                }
                if (rand() % count == 0) {
                    StartHomingLaser();
                } else {
                    StartDash();
                }
            }
        }
        break;
    case 5:
        if (mNextActionMode >= 0) {
            StartSelectedAction();
        } else if (mNoBarrierTimer > mAngryCount[mPhase]) {
            StartFarDash();
            mPhase = 4;
        } else if (mActionTimer > wait) {
            if (mAttackNum >= mAttackCount) {
                StartDashToFarthestPoint();
                mAttackNum = 0;
            } else if (distance < mAttackRange) {
                StartAttack();
            } else if (distance < mApproachRange) {
                if (mCtrlMode != CONTROL_MODE_POINT_MOVE || mTargetChanged != 0) {
                    MoveToChara(mTarget, -1.0f, 0);
                }
            } else {
                int count = 2;
                if (isAngry && FindDashPosition()) {
                    count = 5;
                }
                switch (rand() % count) {
                case 0:
                    StartPenetrateLaser();
                    break;
                case 1:
                    StartHomingLaser();
                    break;
                default:
                    StartDash();
                    break;
                }
            }
        }
        break;
    }
}

void Em003LesserDaemon::StartSelectedAction() {
    switch (mNextActionMode) {
    case ACTION_MODE_HOMING_LASER:
        StartHomingLaser();
        break;
    case ACTION_MODE_PENETRATE_LASER:
        StartPenetrateLaser();
        break;
    case ACTION_MODE_DASH:
        if (FindDashPosition()) {
            StartDash();
        }
        break;
    case NEXT_ACTION_FIRST_DASH:
        mMoveGoal = mFirstDashGoal;
        StartDash();
        break;
    case NEXT_ACTION_DASH_AWAY:
        StartDashToFarthestPoint();
        break;
    case ACTION_MODE_ATTACK:
        StartAttack();
        break;
    }
    mNextActionMode = mAfterNextActionMode;
    mAfterNextActionMode = -1;
}

void Em003LesserDaemon::ControlDead() {
    if (mIsChild != 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            Deactivate();
        }
        return;
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 29) {
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mCm007Efp, &mModel, 1.0f);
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

void Em003LesserDaemon::UpdateDash() {
    switch (mActionState) {
    case 0:
        if (mTarget != 0) {
            atn::Vector3 target;
            target = mMoveGoal;
            atn::Vector3 direction = target - mPosition;
            float angle = atn::GetRotationFromDirection(direction).y;
            float move = atn::NormalizeAngle(angle - mRotation.y);
            move *= 0.3f;
            mRotation.y += move;
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_SK04B, 1.0f, 1, 0, 0.1f, 1);
            mActionState = 1;
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mSk021aEfp, &mModel, 1.0f);
        }
        break;
    case 1: {
        atn::Vector3 target;
        target = mMoveGoal;
        atn::Vector3 move = target - mPosition;
        float distance = move.GetLength();
        if (distance < 3.0f || mActionTimer >= 90) {
            mModel.SetMotion(0, MOTION_ID::CH_SK04C, 1.0f, 0, 0, 0.1f, 1);
            mActionState = 2;
            return;
        }
        move.Normalize();
        move.x *= MIN(distance, 5.0f);
        move.y *= MIN(distance, 5.0f);
        move.z *= MIN(distance, 5.0f);
        atn::ColliResult entry;
        atn::Sphere sphere = GetColliSphere(mPosition);
        atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius,
                                                     atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0);
        atn::Vector3 position;
        position = entry.mPosition;
        position -= mColliOffset;
        position.y -= sphere.mRadius;
        mPosition = position;
        BattleTask::instance_->Attack(0, 0, this, mDashAttack, mHitId, 0.0f, 30, -1);
        break;
    }
    case 2:
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
        }
        break;
    }
}

void Em003LesserDaemon::UpdateHomingLaser() {
    bool isEnd = true;
    if (mActionState == 0 && mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
        case CTRL_SUB_CHANT:
            isEnd = false;
            mGuardStance = 1;
            ControlAction();
            break;
        case CTRL_SUB_MAGIC: {
            const db::Skill* skill = mSkill;
            chr::ControlMagic* control = static_cast<chr::ControlMagic*>(mControl.get());
            bool isThrow = false;
            if (!control->IsMagicStarted() && mModel.GetMotionFrame(0) >= 24.0f) {
                isThrow = true;
            }
            if (isThrow) {
                ClearChant();
                control->SetMagicStarted(true);
                atn::Vector3 position(mPosition);
                position.y += 30.0f;
                atn::Vector3 forward = GetDirection();
                forward.y += 1.0f;
                forward.Normalize();
                int count = 3;
                for (int i = 0; i < count; i++) {
                    atn::Vector3 direction;
                    direction = forward;
                    float rate = (i - 0.5f * (count - 1)) / (0.5f * (count - 1));
                    atn::Vector3 axis = GetDirection();
                    direction.Transform(atn::RotMatrix(axis, (float)M_PI / 4.0f * rate));
                    HomingParam param;
                    param.mTarget = control->GetTarget();
                    param.mStraightTime = rand() % 3 + 2;
                    param.mTurnAngleMax = 0.188495561f;
                    BattleTask::instance_->Throw(this, skill, position, direction, &param, 0, 0, 0.0f, 1.0f);
                }
                atn::SE::Play("SE_EM003_003", position, 1.0f, 0, -1);
            } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                SetProgramControl(new (MEMORY_TAG_1, "", "", 0) chr::ControlMagicEnd(this));
            }
            isEnd = false;
            break;
        }
        case CTRL_SUB_MAGIC_END:
            isEnd = false;
            mGuardStance = 1;
            ControlAction();
            break;
        }
    }
    if (isEnd) {
        mGuardStance = 1;
        ControlAction();
        StartWait();
    }
}

void Em003LesserDaemon::UpdatePenetrateLaser() {
    switch (mActionState) {
    case 0:
        if (mTarget != 0) {
            atn::Vector3 position = mModel.GetNodeMatrix("lefthand")->GetTranslation();
            atn::Vector3 target = (mTarget->GetColliCapsule()->GetStart() + mTarget->GetColliCapsule()->GetEnd()) *
                                  0.5f;
            atn::Vector3 direction = target - position;
            atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
            rotation.x = MAX(-0.1f * (float)M_PI, MIN(0.1f * (float)M_PI, rotation.x));
            float startFrame = mModel.GetMotionEndFrame(0) - 32.0f;
            if (!(mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 18.0f)) {
                if (mModel.GetMotionFrame(0) >= startFrame) {
                    rotation.x *= MIN(1.0f, (mModel.GetMotionFrame(0) - startFrame) / 14.0f);
                } else {
                    rotation.x = 0.0f;
                }
            }
            if (mWarpPointIndex >= 0 && 5.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 8.0f) {
                atn::Vector3 point = mWarpPoint[mWarpPointIndex];
                mPosition = point;
            }
            mRotation = rotation;
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 8.0f) {
                int count = mIsChild != 0 ? 3 : 5;
                ThrowPenetrateLaser(position, target, count);
                mActionState = 1;
            }
        }
        break;
    case 1:
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mLaserShotsLeft--;
            if (mLaserShotsLeft > 0) {
                if (mWarpPoint.size() != 0) {
                    if (mWarpPointIndex < 0) {
                        mWarpPointIndex = GetFarthestPoint();
                    } else {
                        mWarpPointIndex = (mWarpPointIndex + 1) % mWarpPoint.size();
                    }
                    atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
                }
                mModel.SetMotion(0, MOTION_ID::CH_SK03B, 1.0f, 0, 1, 0.1f, 1);
                mActionState = 0;
            } else {
                mModel.SetMotion(0, MOTION_ID::CH_SK03C, 1.0f, 0, 0, 0.1f, 1);
                mActionState = 3;
            }
        }
        break;
    case 3: {
        atn::Vector3 rotation = mRotation;
        if (rotation.x > 0.0f) {
            rotation.x -= MIN(rotation.x, 0.05f);
        } else if (rotation.x < 0.0f) {
            // BUG: MIN instead of MAX, the angle is 0 at once.
            rotation.x -= MIN(rotation.x, -0.05f);
        }
        mRotation = rotation;
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            rotation.x = 0.0f;
            mRotation = rotation;
            StartWait();
        }
        break;
    }
    }
}

bool Em003LesserDaemon::FindDashPosition() {
    atn::Vector3 start = mPosition;
    atn::Vector3 end = mTarget->GetPosition();
    start.y += 10.0f;
    end.y = start.y;
    atn::Vector3 direction = end - start;
    if (direction.GetLength() < mDashRange) {
        return false;
    }
    direction.Normalize();
    end -= direction * 8.0f;
    atn::ColliResult entry;
    if (!atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                       GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        start = end;
        start.y += 5.0f;
        end.y -= 20.0f;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                          GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
            fabsf(entry.mContact.y - mPosition.y) < 5.0f) {
            start = entry.mContact;
            start.y += 0.5f + mColliSphere.mRadius;
            int isHit = atn::ColliList::GetInstance()->FindSphereHit(&entry, start, atn::Vector3(0.0f, 0.0f, 0.0f),
                                                                     mColliSphere.mRadius,
                                                                     GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                                                     0);
            atn::Vector3 position = entry.mPosition;
            position.y -= 0.5f + mColliSphere.mRadius;
            if (!isHit) {
                mMoveGoal = position;
                return true;
            }
            start = mPosition;
            end = position;
            start.y += 10.0f;
            end.y += 10.0f;
            if (!atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                               GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                mMoveGoal = position;
                return true;
            }
        }
    }
    return false;
}

void Em003LesserDaemon::StartDeath() {
    if (mIsChild != 0) {
        StartChildDeath(1);
        return;
    }
    SetAction(ACTION_MODE_DEAD);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    atn::EffectManager::instance_->GroupClear(&mSk047bEfp, 0, 0);
    AddDefeatExp();
    for (unsigned int i = 0; i < mChildren.size(); i++) {
        if (mChildren[i]->GetActionMode() != ACTION_MODE_DEAD) {
            mChildren[i]->StartChildDeath(0);
        }
    }
    mNextTarget = 0;
    mLastAttackChara = 0;
}

void Em003LesserDaemon::StartChildDeath(int explode) {
    mStatus.SetDead();
    SetAction(ACTION_MODE_DEAD);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA00, 0.0f, 0, 0, 0.1f, 1);
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    atn::EffectManager::instance_->GroupClear(&mSk047bEfp, 0, 0);
    if (explode) {
        mHitId = BattleTask::instance_->GetHitId();
        atn::Vector3 position = mPosition;
        position.y += 10.0f;
        BattleTask::instance_->Explode(this, mDeadExplodeSkill, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    } else {
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mCm007Efp, &mModel, 1.0f);
    }
    mNextTarget = 0;
    mLastAttackChara = 0;
}

inline int Em003LesserDaemon::GetNearestPoint() {
    int result = -1;
    float min = 1e16f;
    for (unsigned int i = 0; i < mWarpPoint.size(); i++) {
        float squareDistance = (mMoveStart - mWarpPoint[i]).GetSquareLength();
        if (squareDistance < min) {
            result = i;
            min = squareDistance;
        }
    }
    return result;
}

void Em003LesserDaemon::StartBarrier() {
    SetAction(ACTION_MODE_BARRIER);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
    atn::eff::nbEffGroup(&mSk047bEfp, 0);
    atn::EffectManager::instance_->PlayEfp(mSk047aEfp, &mModel, 1.0f);
    mBarrierHitsLeft = mBarrierHitCount[mPhase];
    mMoveStart = mPosition;
    mMoveGoal = mPosition;
    mMoveRate = 0.0f;
    if (mChildren.size() == 0) {
        return;
    }

    // The three change places in a triangle. Everyone gets a goal and then a point to dash to.
    int no = rand() % 3;
    int action = mNextActionMode;
    atn::Vector3 forward = GetDirection();
    atn::Vector3 side(20.0f, 0.0f, 0.0f);
    side.Transform(atn::RotMatrix('y', mRotation.y));
    atn::Vector3 position[3];
    position[no] = mMoveStart;
    position[(no + 1) % 3] = mMoveStart + side + forward;
    position[(no + 2) % 3] = mMoveStart - side + forward;
    mMoveGoal = position[0];

    int nearest = GetNearestPoint();
    atn::Vector3 goal[3];
    if (nearest < 3) {
        goal[no] = mWarpPoint[nearest + 3];
        goal[(no + 1) % 3] = mWarpPoint[(nearest + 1) % 3 + 3];
        goal[(no + 2) % 3] = mWarpPoint[(nearest + 2) % 3 + 3];
    } else {
        nearest -= 3;
        goal[no] = mWarpPoint[nearest];
        goal[(no + 1) % 3] = mWarpPoint[(nearest + 1) % 3];
        goal[(no + 2) % 3] = mWarpPoint[(nearest + 2) % 3];
    }
    mFirstDashGoal = goal[0];
    mNextActionMode = NEXT_ACTION_FIRST_DASH;
    mAfterNextActionMode = rand() % 2 ? action : -1;
    for (unsigned int i = 0; i < mChildren.size(); i++) {
        mChildren[i]->Activate();
        mChildren[i]->GetStatus()->ResetHpMp();
        mChildren[i]->GetStatus()->mHP = mStatus.mHP;
        mChildren[i]->SetPosition(mPosition);
        mChildren[i]->SetRotation(mRotation);
        mChildren[i]->mPhase = mPhase;
        mChildren[i]->StartBarrier();
        mChildren[i]->mMoveGoal = position[i + 1];
        mChildren[i]->mFirstDashGoal = goal[i + 1];
        mChildren[i]->mNextActionMode = NEXT_ACTION_FIRST_DASH;
        mChildren[i]->mAfterNextActionMode = rand() % 2 ? action : -1;
    }
    if (GameTask::instance_->GetLocalFlag(250) == 0) {
        GameTask::instance_->SetLocalFlag(250, 1);
    }
}

void Em003LesserDaemon::StartFarDash() {
    if (mWarpPoint.size() == 0) {
        StartWait();
        return;
    }
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_APPROACH;
    mActionState = 0;
    mActionTimer = 0;
    float max = 0.0f;
    int farthest = 0;
    if (mTarget != 0) {
        for (unsigned int i = 0; i < mWarpPoint.size(); i++) {
            float distance = (mWarpPoint[i] - mTarget->GetPosition()).GetLength();
            if (distance > max) {
                farthest = i;
                max = distance;
            }
        }
    } else {
        farthest = 0;
    }
    for (unsigned int i = 0; i < mChildren.size(); i++) {
        if (mChildren[i]->GetActionMode() != ACTION_MODE_DEAD) {
            mChildren[i]->StartChildDeath(0);
        }
    }
    mMoveGoal = mWarpPoint[farthest];
    StartDash();
}

// Number of players and enemies of the other side within this distance.
int Em003LesserDaemon::CountEnemiesInRange(float distance) {
    int count = 0;
    atn::Vector3 position = mPosition;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->IsDead() && (player->GetPosition() - position).GetSquareLength() < distance * distance) {
            count++;
        }
    }
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (!enemy->IsDead() && !enemy->IsSameSide(this, 1) &&
            (enemy->GetPosition() - position).GetSquareLength() < distance * distance) {
            count++;
        }
    }
    return count;
}

// Removed by the linker. Reconstructed from the 15 texts from "Em003_LesserDaemon" at 0x80743982 to "BarrierHitCount3",
// behind those of all other functions, from the members with these names and from EnemyQuarkFirst::SetMindows; the name
// and body are not proven.
void Em003LesserDaemon::InitMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("Em003_LesserDaemon");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddInt("Phase", &mPhase, 0, 5, 1, 0, 0);
    folder->AddInt("AngryCount1", &mAngryCount[0], 0, 10000, 1, 0, 0);
    folder->AddInt("WaitCount1", &mWaitCount[0], 0, 10000, 1, 0, 0);
    folder->AddInt("AngryWaitCount1", &mAngryWaitCount[0], 0, 10000, 1, 0, 0);
    folder->AddInt("AngryCount2", &mAngryCount[2], 0, 10000, 1, 0, 0);
    folder->AddInt("WaitCount2", &mWaitCount[2], 0, 10000, 1, 0, 0);
    folder->AddInt("AngryWaitCount2", &mAngryWaitCount[2], 0, 10000, 1, 0, 0);
    folder->AddInt("AngryCount3", &mAngryCount[4], 0, 10000, 1, 0, 0);
    folder->AddInt("WaitCount3", &mWaitCount[4], 0, 10000, 1, 0, 0);
    folder->AddInt("AngryWaitCount3", &mAngryWaitCount[4], 0, 10000, 1, 0, 0);
    folder->AddInt("BarrierHitCount1", &mBarrierHitCount[0], 0, 10000, 1, 0, 0);
    folder->AddInt("BarrierHitCount2", &mBarrierHitCount[2], 0, 10000, 1, 0, 0);
    folder->AddInt("BarrierHitCount3", &mBarrierHitCount[4], 0, 10000, 1, 0, 0);
}
