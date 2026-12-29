#include "Em206EggMonster.h"

#include <float.h>
#include <macros.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "GameEventScript.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "TeamAIManager.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/EventScript.h"

// Argument of TeamAIManager::ExecSetInfoCommand, an order for one team. The names are descriptive.
struct TeamOrder : gs::Command {
    int mSide;      // +0x08, compared with TeamAI::mSide
    int mTeamId;    // +0x0C
    int mUnk10;     // +0x10, never read
    int mUnk14;     // +0x14, only cleared
    int mUnk18;     // +0x18, never read
};

// The enemies of a team, called one team at a time. The names are descriptive.
struct EnemyGroup {
    int mTeamId;     // +0x00
    int mEnemyId[3]; // +0x04, also the numbers of their points in the scene
};

static const EnemyGroup sEnemyGroups[3] = {
    {101, {101, 102, 103}},
    {102, {104, 105, 106}},
    {103, {107, 108, 109}},
};

static atn::Vector3 sSwordScale(1.2f, 1.2f, 1.2f);

// Which side of the line from a to b is a point on. Inlined; the name is descriptive.
static inline float GetSide(const atn::Vector2& a, const atn::Vector2& b, const atn::Vector2& point) {
    atn::Vector2 offset(point.x - a.x, point.y - a.y);
    atn::Vector2 line(b.x - a.x, b.y - a.y);
    return line.Cross(offset);
}

void Em206EggMonster::EndAction() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_NORMAL;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::EffectManager::instance_->GroupClear(this, 1000, 0);
}

inline void Em206EggMonster::StartWeakPoint() {
    if (mWeakPointBroken != 0) {
        GameTask::instance_->SetLocalFlag(0xFC, 1);
    } else {
        GameTask::instance_->SetLocalFlag(0xFC, 3);
    }
    mPhase = PHASE_RUN;
    mRunEffectActive = 1;
    atn::eff::nbEffGroup(this, 200);
    atn::EffectManager* manager = atn::EffectManager::instance_;
    manager->PlayEx(&mUi010bEff, -1, 5, &mEffectMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
}

Em206EggMonster::Em206EggMonster(atn::Task* parent, int charaId)
    : EnemyTask(parent, charaId), mSwordActive(0), mSwordStuck(0), mSwordTimer(0), mSwordTarget(0), mTarget(0),
      mPrevTarget(0), mUnk158C(0), mActionTimer(0), mPhase(PHASE_WALK), mEnemyGroupIndex(0), mCameraTurnTime(-1),
      mQueryStep(0),
      mFastGlow(0), mWeakPointHitCount(0), mGlowTimer(0), mIsPoweredUp(0), mDebugDisp(0) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    atn::Color ambient(0.0f, 0.0f, 0.0f, 1.0f);
    atn::Color diffuse(1.0f, 1.0f, 1.0f, 1.0f);
    atn::Color specular(1.0f, 1.0f, 1.0f, 1.0f);
    atn::Color emission(0.0f, 0.0f, 0.0f, 1.0f);
    mModel.SetMaterialColor("em206_body_l", ambient, diffuse, specular);
    mModel.SetMaterialColor("em206_larm_l", ambient, diffuse, specular);
    mModel.SetMaterialColor("em206_rarm_l", ambient, diffuse, specular);
    mModel.SetMaterialColor("em206_tail_l", ambient, diffuse, specular);
    mBs046b01Eff.LoadRequest("/effect/ef_bs046b_01.eff");
    mSk023aEfp.LoadRequest("/effect/ef_sk023a.efp");
    mUc015Efp.LoadRequest("/effect/ef_uc015.efp");
    mSk016aEfp.LoadRequest("/effect/ef_sk016a.efp");
    mRunEffectActive = 0;
    mUnk16C0 = -1.0f;
    mEffectMatrix.SetIdentity();
    mUi010bEff.LoadRequest("/effect/ef_ui010b.eff");
    mAreaCenter.x = 1772.0f;
    mAreaCenter.y = 1835.0f;
    mLine1Start.x = 1330.76f;
    mLine1Start.y = 1448.36f;
    mLine1End.x = 1358.57f;
    mLine1End.y = 1415.52f;
    mLine2Start.x = 1227.72f;
    mLine2Start.y = 1343.85f;
    mLine2End.x = 1252.02f;
    mLine2End.y = 1314.57f;
    mWeakPointBroken = 0;
    mCanAttack = 1;
    mMustCall = 0;
    mCallWait = 0;
    mCallCount = 0;
    mAttackCount = 0;
    GameTask::instance_->SetLocalFlag(0xFF, 0);
    mMoveSpeed = 0.15f;
    mNormalParam = mParam;
    mWeakParam = db::GetCharaParam("em_dg004Boss_B");
    mUseHateLinePosition = 1;
}

bool Em206EggMonster::Query() {
    if (!IsLoading() && !mBs046b01Eff.IsLoading() && !mSk023aEfp.IsLoading() && !mSk016aEfp.IsLoading() &&
        !mUc015Efp.IsLoading() && !mUi010bEff.IsLoading()) {
        atn::MindowsFolder* folder = mMindows.CreateFolder("em305");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW |
                                    CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_LEVEL_DOWN;
        mMissingMotionFlags &= ~0x2000;
        mNeckSphere.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mNeckSphere.SetOwner(this);
        mTailCapsule.SetOwner(this);
        mTailCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mTailCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
        UpdateParts();
        mPointMove.SetMovePointType(1);
        mTurnRate = 0.03f;
        return true;
    }
    return false;
}

void Em206EggMonster::UpdateParts() {
    atn::Vector3 neck = mModel.GetNodeMatrix("neck")->GetTranslation();
    mNeckSphere.Set(neck, 20.0f);
    atn::Vector3 tail1 = mModel.GetNodeMatrix("tail1")->GetTranslation();
    atn::Vector3 tail3 = mModel.GetNodeMatrix("tail3")->GetTranslation();
    mTailCapsule.Set(tail1, tail3, 15.0f);
    mHateLinePosition = mModel.GetNodeMatrix("ef_eye")->GetTranslation();
    mHateLineRadius = 0.01f;
}

void Em206EggMonster::Execute() {
    mMotionSpeeds.x = 0.03f;
    if (mQueryStep == 0) {
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) {
                EnemyTask* enemy = EnemyManager::instance_->FindByScriptId(sEnemyGroups[i].mEnemyId[j]);
                if (enemy != 0) {
                    enemy->Deactivate();
                }
            }
        }
        mQueryStep++;
    }
    if (mAIData.mBattleMode != 0) {
        UpdateWeakPointLockOn();
    }
    bool isAttack = false;
    mPrevTarget = mTarget;
    mTarget = mAIData.mTarget;
    mActionTimer++;
    mCallWait--;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_WALK:
            UpdateWalk();
            isAttack = true;
            break;
        case ACTION_MODE_SWING:
            UpdateSwing();
            isAttack = true;
            break;
        case ACTION_MODE_THROW:
            UpdateThrow();
            break;
        case ACTION_MODE_JUMP:
            UpdateJump();
            isAttack = true;
            break;
        case ACTION_MODE_CALL:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                EndAction();
            } else if (mModel.GetMotionFrame(0) >= 55.1f && mModel.GetMotionFrame(0) <= 56.0f) {
                CallEnemies();
                if (GameTask::instance_->GetLocalFlag(0xF8) == 0) {
                    GameTask::instance_->SetLocalFlag(0xF8, 1);
                }
                BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_COCOON_CALL_FRIENDS), mHitId, mPosition,
                                             mRotation, 0.0f, 0, 30,
                                               -1, -1, 1.0f);
            }
            if (mModel.GetMotionFrame(0) >= 50.1f && mModel.GetMotionFrame(0) <= 51.0f &&
                mModel.GetMotionNo(0) == MOTION_ID::CH_SK03A) {
                isAttack = true;
            }
            break;
        case ACTION_MODE_DAMAGE:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                EndAction();
            }
            break;
        case ACTION_MODE_WEAK_POINT:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                EndAction();
            }
            break;
        case ACTION_MODE_HALF_HP:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                EndAction();
            }
            break;
        case ACTION_MODE_DEATH:
            ControlDead();
            break;
        case ACTION_MODE_RUN:
            UpdateWalk();
            isAttack = true;
            break;
        case ACTION_MODE_END_NEAR_TARGET:
            ControlEndNearTarget();
            break;
        case ACTION_MODE_NORMAL:
        default:
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
                    if (mPhase != PHASE_GO_AWAY && mTarget != mAIData.mPrevTarget) {
                        SetControlMode(CONTROL_MODE_ACTION);
                        MoveToChara(mTarget, -1.0f, 0);
                    }
                } else {
                    SetControlMode(CONTROL_MODE_ACTION);
                    MoveToChara(mTarget, -1.0f, 0);
                }
            }
            UpdateMove();
            StartNextAction();
            break;
        }
    }
    if (PlayerManager::instance_->GetCharaTop()->GetAttractHate()) {
        if (GameTask::instance_->GetLocalFlag(0xFD) == 0) {
            GameTask::instance_->SetLocalFlag(0xFD, 1);
        }
    } else if (GameTask::instance_->GetLocalFlag(0xFD) != 0) {
        GameTask::instance_->SetLocalFlag(0xFD, 0);
    }
    if (isAttack) {
        float distance = 20.0f;
        float angle = M_PI;
        if (mActionMode == ACTION_MODE_RUN) {
            distance *= 1.5f;
        }
        if (mActionMode == ACTION_MODE_CALL) {
            distance = 120.0f;
            angle = M_PI * 1.5;
        }
        DamageGimmicks(100, distance, angle);
    }
    UpdateStatus();
    Update();
    UpdateMaterialColor();
    UpdateParts();
    UpdateSword();
    if (IsBetweenLines() && mPhase != PHASE_GO_AWAY) {
        mRunEffectActive = 0;
        atn::EffectManager::instance_->GroupClear(this, 200, 0);
        mPhase = PHASE_GO_AWAY;
        GameTask::instance_->SetLocalFlag(0xFA, 1);
        mActionMode = ACTION_MODE_NORMAL;
    }
}

void Em206EggMonster::UpdateMaterialColor() {
    float body;
    float rightArm;
    float leftArm;
    if (mIsPoweredUp != 0) {
        leftArm = rightArm = body = 0.2f * MIN(1.0f, 0.2f * sinf(atn::math::DegreeToRadian(4.0f * mGlowTimer)) + 0.8f) +
                                    0.8f;
    } else {
        if (mFastGlow != 0) {
            leftArm = rightArm = body =
                0.6f * MIN(1.0f, 0.5f * sinf(atn::math::DegreeToRadian(16.0f * mGlowTimer)) + 0.5f) + 0.2f;
        } else {
            leftArm = rightArm = body =
                0.6f * MIN(1.0f, 0.5f * sinf(atn::math::DegreeToRadian(4.0f * mGlowTimer)) + 0.5f) + 0.2f;
        }
        switch (mActionMode) {
        case ACTION_MODE_SWING:
            if (mModel.GetMotionFrame(0) < 20.0f) {
                float rate = 1.0f - mModel.GetMotionFrame(0) / 20.0f;
                body *= rate;
                rightArm *= rate;
                leftArm *= rate;
            } else if (mModel.GetMotionFrame(0) < 76.0f) {
                if (mModel.GetMotionFrame(0) < 71.0f) {
                    rightArm = MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 30.0f) / 20.0f));
                } else {
                    rightArm = MIN(1.0f, MAX(0.0f, 1.0f - (mModel.GetMotionFrame(0) - 71.0f) / 5.0f));
                }
                body = rightArm;
                leftArm = 0.0f;
                int time = 67;
                if (mFastGlow != 0) {
                    time = 16;
                }
                mGlowTimer = time;
            } else {
                float rate = MIN(1.0f, (mModel.GetMotionFrame(0) - 76.0f) / 10.0f);
                body *= rate;
                rightArm *= rate;
                leftArm *= rate;
                int time = 67;
                if (mFastGlow != 0) {
                    time = 16;
                }
                mGlowTimer = time;
            }
            break;
        case ACTION_MODE_JUMP:
            if (mModel.GetMotionFrame(0) < 20.0f) {
                float rate = 1.0f - mModel.GetMotionFrame(0) / 20.0f;
                body *= rate;
                rightArm *= rate;
                leftArm *= rate;
            } else if (mModel.GetMotionFrame(0) < 76.0f) {
                if (mModel.GetMotionFrame(0) < 70.0f) {
                    rightArm = MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 20.0f) / 20.0f));
                } else {
                    rightArm = MIN(1.0f, MAX(0.0f, 1.0f - (mModel.GetMotionFrame(0) - 70.0f) / 5.0f));
                }
                body = rightArm;
                leftArm = rightArm;
                int time = 67;
                if (mFastGlow != 0) {
                    time = 16;
                }
                mGlowTimer = time;
            } else {
                float rate = MIN(1.0f, (mModel.GetMotionFrame(0) - 76.0f) / 10.0f);
                body *= rate;
                rightArm *= rate;
                leftArm *= rate;
                int time = 67;
                if (mFastGlow != 0) {
                    time = 16;
                }
                mGlowTimer = time;
            }
            break;
        }
    }
    atn::Color bodyColor(body, body, body, 1.0f);
    atn::Color rightArmColor(rightArm, rightArm, rightArm, 1.0f);
    atn::Color leftArmColor(leftArm, leftArm, leftArm, 1.0f);
    atn::Color white(1.0f, 1.0f, 1.0f, 1.0f);
    mModel.SetMaterialColor("em206_body_l", bodyColor, white, white);
    mModel.SetMaterialColor("em206_tail_l", bodyColor, white, white);
    mModel.SetMaterialColor("em206_rarm_l", rightArmColor, white, white);
    mModel.SetMaterialColor("em206_larm_l", leftArmColor, white, white);
    mGlowTimer++;
}

void Em206EggMonster::Damaged(AttackInfo& info, int unused) {
    if (info.mAttacker == this) {
        info.mIsPopupShown = 0;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        info.mResult.mAmount = 0;
        info.mIsHateAdded = 1;
        return;
    }
    info.mForce *= 0.0f;
    if (info.mSkill->mType == db::Skill::TYPE_MAGIC && info.mDamageSphereNo == 1 &&
        info.mSkill->mId != db::SKILL_ID_FLARE_SMALL) {
        SetParam(mWeakParam);
        if (GameTask::instance_->GetLocalFlag(0xFC) == 0 && mFastGlow == 0) {
            info.mFlags |= AttackInfo::FLAG_GUARD_BREAK;
            mWeakPointHitCount++;
            if (((float)mStatus.mHP / mStatus.GetMaxHP() < 0.85f || mWeakPointHitCount >= 3) &&
                GameTask::instance_->mIsDungeonFinished == 0) {
                mActionTimer = 0;
                mHitId = BattleTask::instance_->GetHitId();
                mActionMode = ACTION_MODE_WEAK_POINT;
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 0.5f);
                mModel.SetMotion(0, MOTION_ID::CH_DMA02, 0.0f, 0, 0, 0.025f, 1);
                mWeakPointBroken = 1;
                mCanAttack = 1;
                mFastGlow = 1;
                StartWeakPoint();
            } else {
                mActionTimer = 0;
                mHitId = BattleTask::instance_->GetHitId();
                mActionMode = ACTION_MODE_DAMAGE;
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_DMA01, 0.0f, 0, 0, 0.025f, 1);
                mCanAttack = 1;
            }
            if (mWeakPointHitCount <= 3) {
                mMustCall = 1;
            } else {
                mMustCall = 0;
            }
            mIsPoweredUp = 0;
            mAttackCount = 0;
        }
    }
    if (info.mDamageSphereNo == 1) {
        info.mFlags = AttackInfo::FLAG_HEAD_SHOT;
        info.mResultFlags = AttackInfo::FLAG_HEAD_SHOT;
    }
    info.mHitPosition = mDamageSpheres[info.mDamageSphereNo].mPosition;
    info.mHitPosition += info.mDirection * mDamageSpheres[info.mDamageSphereNo].mRadius;
    info.mHitPosition.y += mDamageSpheres[info.mDamageSphereNo].mRadius;
    ApplyDamage(info);
    DamagedSub(info);
    SetParam(mNormalParam);
}

void Em206EggMonster::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        StartDeath();
        return;
    }
    if (GameTask::instance_->GetLocalFlag(0xFC) == 0) {
        float rate = (float)mStatus.mHP / mStatus.GetMaxHP();
        if (rate < 0.5f && GameTask::instance_->mIsDungeonFinished == 0) {
            mActionTimer = 0;
            mHitId = BattleTask::instance_->GetHitId();
            mActionMode = ACTION_MODE_HALF_HP;
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_DMA00, 0.0f, 0, 0, 0.025f, 1);
            StartWeakPoint();
            mMustCall = 1;
        } else if (mEnemyGroupIndex == 0 && rate < 0.7f) {
            mMustCall = 1;
        }
    }
}

bool Em206EggMonster::HasWeakPoint(wchar_t* name) const {
    if (GameTask::instance_->mIsDungeonFinished == 0 && mParam != 0 && mParam->mWeakPointMessageId > 0 &&
        GameTask::instance_ != 0) {
        const GameMessage* entry = GameTask::instance_->mSystemMessages.GetMessage(mParam->mWeakPointMessageId);
        if (entry != 0) {
            wcscpy(name, entry->mText);
            return true;
        }
    }
    return false;
}

void Em206EggMonster::ControlMotion() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        if (mWeakPointBroken != 0) {
            mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 1, 0, 0.025f, 1);
        } else {
            mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.025f, 1);
        }
    }
}

void Em206EggMonster::UpdateMove() {
    float speed = 0.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 velocity = mPointMove.GetMoveVector();
        speed = velocity.GetLength();
        if (speed > 0.0001f) {
            rotation = atn::GetRotationFromDirection(velocity.GetNormalize());
        }
        if (mPhase == PHASE_WALK) {
            atn::Vector2 position(mPosition.x, mPosition.z);
            atn::Vector2 diff = position - mAreaCenter;
            atn::Vector2 direction(velocity.x, velocity.z);
            if ((float)sqrt(diff.x * diff.x + diff.y * diff.y) > 90.0f &&
                diff.x * direction.x + diff.y * direction.y > 0.0f) {
                speed = 0.0f;
                MoveToChara(mTarget, -1.0f, 0);
            }
            if (speed < 0.0001f && mTarget != 0) {
                atn::Vector3 direction = mTarget->GetPosition() - mPosition;
                direction.y = 0.0f;
                direction.Normalize();
                speed = 0.1f;
                rotation = atn::GetRotationFromDirection(direction);
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_ATTACK) {
            ClearTwist();
        } else {
            UpdateProgramControl();
            return;
        }
    }
    MoveWithTurn(speed, rotation, mMoveSpeed, 1);
}

void Em206EggMonster::StartWalk() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_WALK;
    SetControlMode(CONTROL_MODE_ACTION);
    mUnk158C = -1;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    if (mPhase == PHASE_GO_AWAY) {
        mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 1, 0, 0.025f, 1);
    } else {
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.025f, 1);
    }
    mCanAttack = 1;
}

void Em206EggMonster::StartSwing() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_SWING;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS00, 0.0f, 0, 0, 0.025f, 1);
    mCanAttack = 0;
}

void Em206EggMonster::StartJump() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_JUMP;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.5f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.025f, 1);
    atn::Vector3 direction = mTarget->GetPosition() - mPosition;
    mRotation.y = atn::GetRotationFromDirection(direction).y;
    mCanAttack = 0;
}

void Em206EggMonster::SetGoal() {
    atn::Vector3 position = mGoalPosition;
    mUnk158C = -1;
    atn::Vector3 direction = position - mPosition;
    mGoalDistance = direction.GetLength();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction.GetNormalize());
    mGoalAngle = rotation.y - mRotation.y;
    mGoalAngle = atn::NormalizeDegree(180.0f / (float)M_PI * mGoalAngle);
    mCanAttack = 1;
    mActionTimer = 0;
}

void Em206EggMonster::StartRun() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_RUN;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 1, 0, 0.025f, 1);
}

void Em206EggMonster::StartCall() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_CALL;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.025f, 1);
    mCanAttack = 1;
    mCallWait = 30;
    mCallCount++;
    mMustCall = 0;
}

void Em206EggMonster::StartNextAction() {
    if (mTarget == 0) {
        return;
    }
    switch (SelectAction()) {
    case ACTION_MODE_WALK:
        StartWalk();
        break;
    case ACTION_MODE_SWING:
        StartSwing();
        mAttackCount++;
        break;
    case ACTION_MODE_THROW:
        StartThrow();
        mAttackCount++;
        break;
    case ACTION_MODE_JUMP:
        StartJump();
        mAttackCount++;
        break;
    case ACTION_MODE_RUN:
        StartRun();
        SetGoal();
        break;
    case ACTION_MODE_CALL:
        StartCall();
        break;
    }
    if (mAttackCount >= 10) {
        mIsPoweredUp = 1;
    }
}

int Em206EggMonster::SelectAction() {
    int action = -1;
    if (mMustCall != 0 && mCallWait < 0 && mPhase != PHASE_GO_AWAY && mCallCount < 2) {
        action = ACTION_MODE_CALL;
    } else if (mTarget != 0) {
        atn::Vector3 target = mTarget->GetPosition();
        atn::Vector3 direction = target - mPosition;
        float distance = direction.GetLength();
        float angle = atn::NormalizeDegree(180.0f / (float)M_PI *
                                      (atn::GetRotationFromDirection(direction.GetNormalize()).y - mRotation.y));
        atn::Vector3 start = mPosition;
        atn::Vector3 end = mTarget->GetPosition();
        start.y += 20.0f;
        end.y += 20.0f;
        bool isVisible =
            !atn::ColliList::instance_->FindSegmentHitPosition(0, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0);
        switch (mPhase) {
        case PHASE_WALK:
            if (distance < 60.0f && mCanAttack != 0) {
                if (mIsPoweredUp != 0) {
                    action = rand() % 2 == 0 ? ACTION_MODE_SWING : ACTION_MODE_JUMP;
                } else {
                    action = ACTION_MODE_SWING;
                }
            // BUG: never reached, the first condition is true for every such distance.
            } else if (mIsPoweredUp != 0 && distance < 60.0f && mCanAttack != 0) {
                action = ACTION_MODE_JUMP;
            } else if (mCanAttack != 0) {
                if (isVisible) {
                    action = ACTION_MODE_THROW;
                } else {
                    action = ACTION_MODE_SWING;
                }
            } else {
                action = ACTION_MODE_WALK;
            }
            break;
        case PHASE_RUN:
            if (distance < 60.0f && mCanAttack != 0) {
                action = ACTION_MODE_JUMP;
            } else if (distance < 120.0f && isVisible && mCanAttack != 0) {
                action = ACTION_MODE_THROW;
            } else {
                action = ACTION_MODE_RUN;
            }
            break;
        case PHASE_GO_AWAY:
            action = ACTION_MODE_RUN;
            break;
        }
    }
    if (action == ACTION_MODE_JUMP) {
        GameScene* scene = GameTask::instance_->GetCurrentScene();
        int point = scene->GetMovePointNo(19);
        if (point != 0) {
            atn::Vector3 diff = scene->mMovePointList[point - 1].mPosition - mPosition;
            if (diff.GetLength() < 150.0f) {
                action = ACTION_MODE_THROW;
            }
        }
    }
    return action;
}

atn::Vector3 Em206EggMonster::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind == 0) {
        position = mPosition;
    } else if (GameTask::instance_->GetLocalFlag(0xF5) == 0) {
        position = mPosition;
    } else {
        position = mModel.GetNodeMatrix("neck")->GetTranslation();
    }
    return position;
}

void Em206EggMonster::UpdateWalk() {
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        if (mPhase != PHASE_GO_AWAY && mAIData.mTarget != mAIData.mPrevTarget) {
            SetControlMode(CONTROL_MODE_ACTION);
            MoveToChara(mTarget, -1.0f, 0);
        }
    } else if (mPhase == PHASE_GO_AWAY) {
        SetControlMode(CONTROL_MODE_ACTION);
        mPointMove.SetMovePointType(0);
        MoveToMovePoint(172, 0);
    } else {
        SetControlMode(CONTROL_MODE_ACTION);
        MoveToChara(mTarget, -1.0f, 0);
    }
    if (mPhase == PHASE_RUN) {
        mMoveSpeed = 0.85f;
        mModel.SetMotionSpeed(0, 3.0f);
    } else {
        mMoveSpeed = 0.15f;
        mModel.SetMotionSpeed(0, 1.0f);
    }
    UpdateMove();
    if (mPhase != PHASE_GO_AWAY) {
        atn::Vector3 direction = mTarget->GetPosition() - mPosition;
        atn::Vector3 rotation = atn::GetRotationFromDirection(direction.GetNormalize());
        float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
        float distance = direction.GetNormalize().GetLength();
        int time;
        if (mPhase == PHASE_RUN) {
            time = 300;
        } else {
            time = MAX(15, 150 - mAttackCount * 10);
        }
        if (mActionTimer > time && mActionMode != SelectAction()) {
            mActionMode = ACTION_MODE_NORMAL;
            SetControlMode(CONTROL_MODE_ACTION);
        }
    }
}

void Em206EggMonster::UpdateSwing() {
    if (IsAttackEnd()) {
        EndAction();
    }
    if (mModel.GetMotionFrame(0) >= 57.0f && mModel.GetMotionFrame(0) <= 63.0f) {
        const db::Skill* skill = mIsPoweredUp != 0
                                 ? db::GetSkill(db::SKILL_ID_COCOON_SWING_STRONG)
                                 : db::GetSkill(db::SKILL_ID_COCOON_SWING);
        CalcBaseMatrix();
        BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
    } else if (mModel.GetMotionFrame(0) >= 71.0f && mModel.GetMotionFrame(0) <= 76.0f) {
        mModel.SetMotionSpeed(0, 0.3f);
    } else if (fabsf(mModel.GetMotionFrame(0) - 1.0f) < FLT_EPSILON) {
        atn::EffectManager::instance_->PlayEfp(mSk016aEfp, &mModel, 1.0f);
    } else {
        mModel.SetMotionSpeed(0, 1.0f);
    }
}

void Em206EggMonster::UpdateThrow() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    } else if (90.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 95.0f) {
        mSwordTargetPosition = mThrowTarget->GetColliCapsule()->GetShape().mStart;
    } else if (mModel.GetMotionFrame(0) >= 102.1f && mModel.GetMotionFrame(0) <= 103.0f) {
        mSwordActive = 1;
        ThrowSword(mThrowTarget, mSwordTargetPosition);
    }
}

void Em206EggMonster::ThrowSword(CharaTask* target, atn::Vector3 position) {
    atn::EffectManager::instance_->GroupClear(this, 101, 1);
    mSwordStuck = 0;
    mSwordTimer = 150;
    atn::Vector3 start = mModel.GetNodeMatrix("righthand")->GetTranslation();
    mSwordTarget = target;
    mSwordMove = position - start;
    mSwordMove *= 0.15f;
    mSwordMatrix.SetIdentity();
    mSwordMatrix.Rotate(atn::GetRotationFromDirection(mSwordMove));
    mSwordMatrix.Scale(sSwordScale);
    mSwordMatrix.SetTranslation(start);
    atn::eff::nbEffGroup(this, 101);
    atn::EffectManager::GetInstance()->PlayEx(&mBs046b01Eff, -1, 5, &mSwordMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
}

void Em206EggMonster::ControlEndNearTarget() {
    // BUG: the length of a normalized vector is 1, so this always applies.
    if ((mTarget->mPosition - mPosition).GetNormalize().GetLength() < 70.0f ||
        mTarget == PlayerManager::instance_->GetCharaTop()) {
        mActionMode = ACTION_MODE_NORMAL;
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_ATTACK) {
            SetControlMode(CONTROL_MODE_ACTION);
        }
    }
}

void Em206EggMonster::UpdateJump() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    } else if (mModel.GetMotionFrame(0) >= 28.0f && mModel.GetMotionFrame(0) <= 60.0f) {
        atn::Vector3 move(0.0f, -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate), 1.5f);
        move.Transform(atn::RotMatrix('y', mRotation.y));
        atn::ColliResult entry;
        atn::Sphere shape = GetColliSphere(mPosition);
        atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius,
                                                 atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0);
        atn::Vector3 position;
        position = entry.mPosition;
        position -= mColliOffset;
        position.y -= shape.mRadius;
        mPosition = position;
    }
    if (mModel.GetMotionFrame(0) >= 36.0f && mModel.GetMotionFrame(0) <= 60.0f) {
        const db::Skill* skill = mIsPoweredUp != 0
                                 ? db::GetSkill(db::SKILL_ID_COCOON_TACKLE_STRONG)
                                 : db::GetSkill(db::SKILL_ID_COCOON_TACKLE);
        CalcBaseMatrix();
        BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
    }
}

void Em206EggMonster::ControlDead() {
    GameTask* game = GameTask::instance_;
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        bool isEnd = true;
        if (Config::instance_->mIsDemo != 0) {
            if (GameTask::instance_->mPlayTime < 21600) {
                GameTask::instance_->mPlayTime = 21600;
            }
            isEnd = mModel.GetMotionFrame(0) >= 2.0f * mModel.GetMotionEndFrame(0);
        }
        if (isEnd) {
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mNeckSphere.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mTailCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mInactive = 1;
            mDeadDone = 1;
            Deactivate();
            GameTask::instance_->SetLocalFlag(0xF9, 1);
            game->GetCamera().SetTargetChara(0);
            game->GetCamera().GetActionParamChange()->End();
            game->GetCamera().StopAttention(0);
        }
    } else {
        atn::Vector3 position = mModel.GetNodeMatrix("neck")->GetTranslation();
        if (position.y < mPosition.y + 5.0f) {
            position.y = mPosition.y + 5.0f;
        }
        game->GetCamera().SetTargetChara(this);
        game->GetCamera().GetAttention().mPosition = position;
    }
}

void Em206EggMonster::StartThrow() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_THROW;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.025f, 1);
    atn::eff::nbEffGroup(this, 1000);
    atn::EffectManager::instance_->PlayEfp(mSk023aEfp, &mModel, 1.0f);
    mThrowTarget = mTarget;
    atn::Vector3 direction = mThrowTarget->GetPosition() - mPosition;
    mRotation.y = atn::GetRotationFromDirection(direction).y;
    mCanAttack = 0;
}

void Em206EggMonster::StartDeath() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEATH;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.025f, 1);
    mCanAttack = 1;
    mRunEffectActive = 0;
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mUc015Efp, &mModel, 1.0f);
    GameCamera* camera = &GameTask::Order()->GetCamera();
    atn::Vector3 position = mModel.GetNodeMatrix("neck")->GetTranslation();
    GameCamera::Param param = camera->GetDefaultParam();
    camera->SetTargetChara(this);
    param.mPitch = 0.0f;
    param.mAngleOfView = (float)M_PI / 180.0f * 35.0f;
    param.mLength = 15.0f;
    param.mOffsetY = 12.0f;
    camera->StartParamChange(param, 0.05f);
    camera->StartAttention(position);
}

void Em206EggMonster::DamageGimmicks(int damage, float distance, float angle) {
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->GetId() == 0x40F || gimmick->GetId() == 0x410 || gimmick->GetId() == 0x412) {
            atn::Vector3 target = gimmick->GetCenterPosition();
            atn::Vector3 diff(target.x - mPosition.x, 0.0f, target.z - mPosition.z);
            float length = diff.GetLength();
            const atn::ColliSphere* colli = static_cast<const atn::ColliSphere*>(gimmick->GetDamageColli());
            if (colli != 0) {
                length -= colli->GetRadius();
            }
            if (length <= distance) {
                diff.Normalize();
                atn::Vector3 front(0.0f, 0.0f, 1.0f);
                front.Transform(atn::RotMatrix('y', mRotation.y));
                front.y = 0.0f;
                if ((float)acos(diff.Dot(front)) <= angle * 0.5f) {
                    GimmickDamageParam param;
                    memset(&param, 0, sizeof(param));
                    param.mDamage = damage;
                    gimmick->Damaged(&param);
                }
            }
        }
    }
}

void Em206EggMonster::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += 5.0f;
    sphere.mRadius = mCollisionRadius;
    mDamageSpheres.push_back(sphere);
    sphere.mPosition = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    sphere.mPosition.y += 3.0f;
    sphere.mRadius = mCollisionRadius;
    sphere.mFlags = DamageSphere::FLAG_NO_SLASH;
    sphere.mFlags |= DamageSphere::FLAG_NO_TARGET;
    mDamageSpheres.push_back(sphere);
    sphere.mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation() + mColliOffset;
    sphere.mRadius = mCollisionRadius;
    sphere.mFlags = DamageSphere::FLAG_NO_SLASH;
    sphere.mFlags |= DamageSphere::FLAG_NO_MAGIC | DamageSphere::FLAG_NO_TARGET;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em206EggMonster::UpdateDamageSphere() {
    if (mDamageSpheres.empty()) {
        return;
    }
    mDamageSpheres[0].mPosition = mPosition + mColliOffset;
    mDamageSpheres[0].mPosition.y += mDamageSpheres[0].mRadius;
    mDamageSpheres[1].mPosition = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    mDamageSpheres[1].mPosition.y -= 3.0f;
    atn::Vector3 offset(0.0f, 0.0f, 7.0f);
    offset.Transform(atn::RotMatrix('y', mRotation.y));
    mDamageSpheres[2].mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation() + mColliOffset;
    mDamageSpheres[2].mPosition += offset;
}

void Em206EggMonster::UpdateWeakPointLockOn() {
    if (GameTask::instance_->GetLocalFlag(0xFF) == 0 && mWeakPointBroken == 0) {
        GameTask* game = GameTask::instance_;
        atn::Sphere target;
        target.mCenter = mDamageSpheres[1].mPosition;
        target.mRadius = mDamageSpheres[1].mRadius;
        GameUI::IconInfo mark;
        atn::Segment line;
        if (game->mCamera.GetMode() == game->mCamera.GetPrevMode() &&
            (game->mCamera.GetMode() == GameCamera::MODE_SHOOT || game->mCamera.GetMode() == GameCamera::MODE_CONTROL ||
             game->mCamera.GetMode() == GameCamera::MODE_CROUCH)) {
            line.mStart = game->GetCamera().mCamera.GetPosition();
            line.mEnd = game->GetCamera().mCamera.GetTarget();
            line.mEnd -= line.mStart;
            line.mEnd.Normalize();
            line.mEnd *= 800.0f;
            line.mEnd += line.mStart;
            atn::Sphere sphere = target;
            sphere.mRadius *= 1.4f;
            float distance = sphere.mCenter.GetDistance(game->GetCamera().mCamera.GetPosition());
            atn::Vector3 corner0(-target.mRadius, -target.mRadius, 0.0f);
            atn::Vector3 corner1(target.mRadius, target.mRadius, 0.0f);
            atn::Matrix3x4 matrix = game->GetCamera().mCamera.mInverseViewMtx;
            matrix.m[0][3] = 0.0f;
            matrix.m[1][3] = 0.0f;
            matrix.m[2][3] = 0.0f;
            corner0.Transform(matrix);
            corner1.Transform(matrix);
            atn::Vector3 screen0 = target.mCenter + corner0;
            screen0 = atn::RenderManager::instance_->GetScreenPosition(screen0);
            atn::Vector3 screen1 = target.mCenter + corner1;
            screen1 = atn::RenderManager::instance_->GetScreenPosition(screen1);
            atn::Vector2 center((screen0.x + screen1.x) * 0.5f, (screen0.y + screen1.y) * 0.5f);
            atn::Vector2 size(fabsf(screen0.x - screen1.x) * 0.5f, fabsf(screen0.y - screen1.y) * 0.5f);
            bool isLockOn = false;
            if (atn::IsOverlap(line, sphere) && IsSightClear(line.mStart, sphere.mCenter, sphere.mRadius)) {
                isLockOn = true;
                GameUI::instance_->StartAspectEvent(target.mCenter + corner0, target.mCenter + corner1);
                GameTask::instance_->SetLocalFlag(0xFF, 1);
                mCameraTurnTime = 45;
                GameCamera& camera = GameTask::Order()->GetCamera();
                atn::Vector3 position = mModel.GetNodeMatrix("neck")->GetTranslation();
                camera.TurnOnlyTo(position);
                atn::SE::Play("SE_UICOM_011", 1.0f, 0, -1);
            }
            if (!isLockOn && distance < 800.0f) {
                atn::Vector3 screen(center.x, center.y, screen0.z);
                GameUI::instance_->AddTargetLock(target.mCenter, screen, size, distance);
            }
        }
    }
    if (mCameraTurnTime >= 0) {
        mCameraTurnTime--;
        GameCamera& camera = GameTask::Order()->GetCamera();
        if (mCameraTurnTime < 0) {
            camera.mTurnOnly = 0;
            camera.mIsTurning = 0;
        } else {
            atn::Vector3 position = mModel.GetNodeMatrix("neck")->GetTranslation();
            camera.ChangeTurnTarget(position);
        }
    }
}

int Em206EggMonster::IsLookTarget() {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetLocalFlag(0xFF) == 0 && mWeakPointBroken == 0) {
        return 1;
    }
    return 0;
}

void Em206EggMonster::CallEnemies() {
    if (mEnemyGroupIndex >= 3) {
        return;
    }
    atn::Vector3 position;
    atn::Vector3 offset(0.0f, 80.0f, 0.0f);
    const gs::WarpPoint* point = GameTask::instance_->FindPoint(sEnemyGroups[mEnemyGroupIndex].mEnemyId[0]);
    if (point != 0) {
        position = point->mPosition + offset;
        ReviveEnemy(EnemyManager::instance_->FindByScriptId(sEnemyGroups[mEnemyGroupIndex].mEnemyId[0]), position);
    }
    point = GameTask::instance_->FindPoint(sEnemyGroups[mEnemyGroupIndex].mEnemyId[1]);
    if (point != 0) {
        position = point->mPosition + offset;
        ReviveEnemy(EnemyManager::instance_->FindByScriptId(sEnemyGroups[mEnemyGroupIndex].mEnemyId[1]), position);
    }
    point = GameTask::instance_->FindPoint(sEnemyGroups[mEnemyGroupIndex].mEnemyId[2]);
    if (point != 0) {
        position = point->mPosition + offset;
        ReviveEnemy(EnemyManager::instance_->FindByScriptId(sEnemyGroups[mEnemyGroupIndex].mEnemyId[2]), position);
    }
    TeamOrder order;
    order.mSide = 2;
    order.mTeamId = sEnemyGroups[mEnemyGroupIndex].mTeamId;
    order.mUnk10 = 4;
    order.mUnk18 = 1;
    order.mUnk14 = 0;
    TeamAIManager::instance_->ExecSetInfoCommand(&order);
    mEnemyGroupIndex++;
}

void Em206EggMonster::ReviveEnemy(CharaTask* chara, atn::Vector3& position) {
    if (chara != 0 &&
        (chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) ||
         chara->GetAIData()->mBattleMode == 0)) {
        chara->SetDeadDone(0);
        chara->MeltTask();
        chara->Activate();
        chara->ResumeTask();
        chara->GetStatus()->ResetHpMp();
        chara->StoreActionMode(ACTION_MODE_NORMAL);
        chara->ClearAiAction(0, 1, 1, 1);
        chara->SetPosition(position);
        chara->SetRotation(atn::Vector3(0.0f, 0.0f, 0.0f));
        chara->mVelocity = atn::Vector3(0.0f, -0.1f, 0.0f);
        chara->Update();
        chara->GetAIData()->mBattleMode = 1;
        chara->StartDropDown(atn::constant::VEC3_ZERO);
    }
}

bool Em206EggMonster::IsBetweenLines() {
    if (mDebugDisp != 0) {
        atn::Vector3 points[4];
        points[0].Set(mLine1Start.x, -90.0f, mLine1Start.y);
        points[1].Set(mLine1End.x, -90.0f, mLine1End.y);
        points[2].Set(mLine2Start.x, -90.0f, mLine2Start.y);
        points[3].Set(mLine2End.x, -90.0f, mLine2End.y);
        atn::Color yellow(255.0f, 255.0f, 0.0f, 255.0f);
        atn::DrawHelper::instance_->DrawLine(points[0], points[1], 1000.0f, yellow.ToArgb());
        atn::Color magenta(255.0f, 0.0f, 255.0f, 255.0f);
        atn::DrawHelper::instance_->DrawLine(points[2], points[3], 1000.0f, magenta.ToArgb());
    }
    atn::Vector2 position(mPosition.x, mPosition.z);
    if (GetSide(mLine1Start, mLine1End, position) * GetSide(mLine1Start, mLine1End, mAreaCenter) < 0.0f &&
        GetSide(mLine2Start, mLine2End, position) * GetSide(mLine2Start, mLine2End, mAreaCenter) > 0.0f) {
        return true;
    }
    return false;
}

void Em206EggMonster::UpdateSword() {
    if (mSwordActive == 0) {
        return;
    }
    mSwordTimer--;
    if (mSwordTimer < 0) {
        atn::Vector3 position = mSwordMatrix.GetTranslation();
        if (mSwordTarget != 0) {
            position = mSwordTarget->GetPosition();
            atn::Vector3 front(0.0f, 0.0f, 1.0f);
            front.Transform(atn::RotMatrix('y', mSwordTarget->GetRotation().y));
            position += front;
        }
        const db::Skill* skill = mIsPoweredUp != 0
                                 ? db::GetSkill(db::SKILL_ID_COCOON_SWORD_STRONG)
                                 : db::GetSkill(db::SKILL_ID_COCOON_SWORD);
        BattleTask::instance_->Explode(this, skill, 2000, position, atn::constant::VEC3_ZERO, 0.0f, 0, 30, -1, -1,
                                       1.0f);
        atn::SE::Play("SE_EM206_035", 1.0f, 0, -1);
        GameTask::instance_->SetShake(10, 1.5f, 1.5f);
        mSwordActive = 0;
        atn::EffectManager::instance_->GroupClear(this, 101, 1);
        mSwordStuck = 0;
    } else if (mSwordStuck != 0) {
        if (mSwordTarget != 0) {
            mSwordMatrix.SetIdentity();
            mSwordMatrix.RotateY(M_PI);
            mSwordMatrix.Scale(sSwordScale);
            mSwordMatrix.SetTranslation(atn::Vector3(3.0f, 0.0f, 0.0f));
            atn::Matrix3x4 matrix = *mSwordTarget->GetModel()->GetNodeMatrix("spine");
            mSwordMatrix.PreMultiply(matrix);
        } else {
            atn::Vector3 rotation = atn::GetRotationFromDirection(mSwordMove);
            mSwordMatrix.SetIdentity();
            mSwordMatrix.Scale(sSwordScale);
            mSwordMatrix.SetTranslation(atn::Vector3(3.0f, 0.0f, 0.0f));
            atn::Matrix3x4 matrix;
            matrix.SetIdentity();
            matrix.Rotate(rotation);
            matrix.SetTranslation(mSwordHitPosition);
            mSwordMatrix.PreMultiply(matrix);
        }
    } else {
        atn::Vector3 start = mSwordMatrix.GetTranslation();
        atn::Vector3 end = start + mSwordMove;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliAttribute::FLAG_PASS_SHOT | 2,
                                                      &mColliCapsule, 0)) {
            CharaTask* chara = 0;
            if (entry.mOwner != 0 &&
                (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA) {
                chara = static_cast<CharaTask*>(entry.mOwner->GetOwner());
            }
            if (chara == this) {
                mSwordMatrix.SetTranslation(end);
            } else if (chara != 0) {
                atn::Vector3 direction = mSwordMove;
                direction.Normalize();
                direction *= 2.0f;
                mSwordStuck = 1;
                mSwordTimer = 60;
                mSwordTarget = static_cast<CharaTask*>(entry.mOwner->GetOwner());
                atn::SE::Play("SE_SP015_001", entry.mPosition, 1.0f, 0, -1);
                if (chara->GetCtrlMode() != CONTROL_MODE_LOCK) {
                    const db::Skill* skill = mIsPoweredUp != 0
                                             ? db::GetSkill(db::SKILL_ID_COCOON_SWORD_STRONG)
                                             : db::GetSkill(db::SKILL_ID_COCOON_SWORD);
                    BattleTask::instance_->ApplyBulletHit(this, mSwordTarget, 0, skill, 10000,
                                                          mSwordMatrix.GetTranslation(), mSwordMove, 0.0f, 30);
                    if (!mSwordTarget->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
                        mSwordTarget->StartDamageReaction(direction, MOTION_ID::CH_DMA00);
                    }
                }
            } else {
                mSwordStuck = 1;
                mSwordTimer = 10;
                mSwordTarget = 0;
                mSwordHitPosition = entry.mPosition;
                atn::Vector3 rotation = atn::GetRotationFromDirection(-mSwordMove);
                BattleTask::instance_->PlayHitEfp(entry.mPosition, rotation, 1, 2);
            }
        } else {
            mSwordMatrix.SetTranslation(end);
        }
    }
}

bool Em206EggMonster::IsAboutToAttack() {
    if (mActionMode == ACTION_MODE_THROW && 80.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 105.0f) {
        return true;
    }
    return false;
}

