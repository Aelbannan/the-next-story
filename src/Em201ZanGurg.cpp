#include "Em201ZanGurg.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Color.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em201ZanGurg::StartMotion(int motionNo, int loop) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
}

inline void Em201ZanGurg::StartAttack() {
    mActionMode = ACTION_MODE_NORMAL_ATTACK;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_SK01C, 0);
}

inline void Em201ZanGurg::StartChant() {
    mActionMode = ACTION_MODE_CHANT;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_CHANT;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_SK03A, 1);
    mChantFrame = 0.0f;
    atn::eff::nbEffGroup(this, 0);
    atn::EffectManager::instance_->PlayEfp(mSk026aEfp, &mModel, 1.0f);
}

inline void Em201ZanGurg::StartDamage(const atn::Vector3& direction) {
    mActionMode = ACTION_MODE_DAMAGE;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mRotation.y = atn::GetRotationFromDirection(direction).y;
    StartMotion(MOTION_ID::CH_DMA01, 0);
}

inline void Em201ZanGurg::StartCounter(const CharaTask* attacker) {
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = ACTION_MODE_COUNTER;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_GUARD_COUNTER;
    mRotation.y = atn::GetRotationFromDirection(attacker->GetPosition() - mPosition).y;
    StartMotion(MOTION_ID::CH_SKA06, 0);
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(this, db::VoiceTable::VOICE_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

// Default action: moves or waits, then starts the next attack.
inline void Em201ZanGurg::SelectAction() {
    UpdateDefaultAction();
    if (mTarget != 0) {
        atn::Vector3 target = mTarget->GetPosition();
        atn::Vector3 direction = target - mPosition;
        float distance = direction.GetLength();
        atn::Vector3 rotation = atn::GetRotationFromDirection(direction.GetNormalize());
        float angle = atn::NormalizeDegree(atn::RadToDeg(rotation.y - mRotation.y));  // not used
        if (mUnk14C4 == 0 && mWaitEnd != 0) {
            if (distance < 30.0f) {
                StartAttack();
            } else {
                StartChant();
            }
            mAttackTimer = mWaitTime;
        }
    }
}

Em201ZanGurg::Em201ZanGurg(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mTarget(0),
      mUnk14BC(0),
      mFrame(0),
      mUnk14C4(0),
      mUnk14C8(0),
      mAIType(0),
      mCounterCount(0),
      mAttackSkillId(db::SKILL_ID_ZANGURG_ATTACK),
      mMagicSkillId(db::SKILL_ID_ZANGURG_FLARE_DG006),
      mDebugDisp(0) {
    Event::String path("database/chara/special/");
    Event::String name("db_ch3006_02_00.csv");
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
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mAttackTimer = 0;
    mAttackFrequicy = 10;
    mSk026aEfp.LoadRequest("/effect/ef_sk026a.efp");
}

Em201ZanGurg::~Em201ZanGurg() {}

bool Em201ZanGurg::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mSk026aEfp.IsLoading() &&
        !mParamFile.IsLoading()) {
        ReadParameter(mParamFile.GetBuffer(), mParamFile.GetSize());
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mTurnRate = 0.1f;
        mSightEnabled = 0;
        mModel.SetMaterialColor("em201_arm_l", atn::Color(0.49803925f, 0.49803925f, 0.49803925f, 0.0f),
                    atn::Color(1.0f, 1.0f, 1.0f, 0.0f), atn::Color(1.0f, 1.0f, 1.0f, 0.0f));
        if (mAIType == 1) {
            mWaitTime = 60;
        } else {
            mWaitTime = 150;
        }
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em201ZanGurg::ReadParameter(const char* data, unsigned int size) {
    atn::Csv csv(data, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "AIType") == 0) {
            mAIType = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackSkillId") == 0) {
            mAttackSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "MagicSkillId") == 0) {
            mMagicSkillId = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void Em201ZanGurg::Execute() {
    mTarget = PlayerManager::instance_->GetCharaTop();
    mSightControl.SetTargetNode(mTarget->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
    mFrame++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        mWaitEnd = 0;
        mAttackTimer = mWaitTime;
    } else if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_WAIT:
            UpdateWait();
            break;
        case ACTION_MODE_NORMAL_ATTACK:
            UpdateAttack();
            break;
        case ACTION_MODE_DEAD:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                mInactive = 1;
                mDeadDone = 1;
                Deactivate();
                NotifyDefeat();
            }
            break;
        case ACTION_MODE_CHANT:
            UpdateChant();
            break;
        case ACTION_MODE_MAGIC_SHOT:
            UpdateMagicShot();
            break;
        case ACTION_MODE_DAMAGE:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mActionMode = ACTION_MODE_NORMAL;
                SetControlMode(CONTROL_MODE_ACTION);
                mWaitEnd = 0;
            }
            break;
        case ACTION_MODE_COUNTER:
            UpdateCounter();
            break;
        default:
            SelectAction();
            break;
        }
    }
    mCollisionRadius = 8.0f;
    UpdateStatus();
    Update();
}

void Em201ZanGurg::Draw() {
    DrawRegister();
}

void Em201ZanGurg::Damaged(AttackInfo& info, int unused) {
    info.mForce *= 0.0f;
    if (mAIType == 1) {
        mStatus.mBaseParam.mDef -= rand() % 50 + 300;
    } else {
        if (info.mAttacker != 0) {
            if (info.mKind == AttackInfo::KIND_ATTACK) {
                info.mAttacker->StartGuarded(1);
                StartCounter(info.mAttacker);
            }
        } else {
            info.mIsHateAdded = 1;
        }
        info.mResult.mKind = Battle::ApplyResult::KIND_HIT;
        info.mIsPopupShown = 1;
        info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mResult.mAmount = 0;
        info.mResultFlags |= AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_NO_DAMAGE;
        DamageInfo damage;
        damage.mHitId = info.mHitId;
        damage.mTime = info.mTime;
        mDamageInfos.push_back(damage);
        return;
    }
    ApplyDamage(info);
    DamagedSub(info);
    mAttackTimer -= 20;
    if (mAIType == 1) {
        mStatus.mBaseParam.mDef = 5000.0f;
    }
}

void Em201ZanGurg::DamagedSub(AttackInfo& info) {
    if (info.mResult.mAmount != 0 && mAIType == 1) {
        StartDamage(-info.mDirection);
        ClearChant();
    }
    if (IsDead()) {
        ClearConditionEffect();
        ClearBufferedSkills();
        ClearAiAction(0, 1, 1, 1);
        ClearChant();
        mActionMode = ACTION_MODE_DEAD;
        StartMotion(MOTION_ID::CH_DDA00A, 0);
        AddDefeatExp();
    }
}

void Em201ZanGurg::UpdateMove() {
    float speed = 0.0f;
    atn::Vector3 rotation = mRotation;
    atn::Vector3 target = mTarget->GetPosition();
    atn::Vector3 direction = target - mPosition;
    float distance = direction.GetLength();  // not used
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move = mPointMove.GetMoveVector();
        speed = move.GetLength();
        if (speed > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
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

void Em201ZanGurg::UpdateDefaultAction() {
    if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
        if (mCtrlMode == CONTROL_MODE_ACTION) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            if (mAIType == 0) {
                mModel.SetMotion(0, MOTION_ID::CH_SK05C, 0.0f, 1, 0, 0.1f, 1);
            } else {
                mModel.SetMotion(0, MOTION_ID::CH_WTS00, 0.0f, 1, 0, 0.1f, 1);
            }
            mAttackTimer--;
            if (mAttackTimer <= 0) {
                mWaitEnd = 1;
            }
            return;
        }
        SetControlMode(CONTROL_MODE_ACTION);
    }
    UpdateMove();
}

void Em201ZanGurg::UpdateWait() {
    if (mAttackTimer < 0) {
        atn::Vector3 target = mTarget->GetPosition();
        atn::Vector3 direction = target - mPosition;
        float distance = direction.GetLength();
        atn::Vector3 rotation = atn::GetRotationFromDirection(direction.GetNormalize());
        float angle = atn::NormalizeDegree(atn::RadToDeg(rotation.y - mRotation.y));  // not used
        if (rand() % (100 / mAttackFrequicy) == 0 || distance > 30.0f) {
            mActionMode = ACTION_MODE_NORMAL;
            SetControlMode(CONTROL_MODE_ACTION);
            mWaitEnd = 1;
        } else {
            mAttackTimer = mWaitTime;
        }
    } else {
        mAttackTimer--;
    }
}

void Em201ZanGurg::UpdateAttack() {
    if (IsAttackEnd()) {
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
        mWaitEnd = 0;
    }
    if (mModel.GetMotionFrame(0) >= 15.0f && mModel.GetMotionFrame(0) <= 18.0f) {
        const db::Skill* skill = db::GetSkill(mAttackSkillId);
        CalcBaseMatrix();
        BattleTask::instance_->Attack(this, skill, mHitId, 0.0f, 30, -1);
    }
    if (mModel.GetMotionFrame(0) >= 1.0f && mModel.GetMotionFrame(0) <= 14.0f) {
        atn::Vector3 rotation = mTarget->GetPosition() - mPosition;
        rotation.Normalize();
        atn::DirectionToRotation(rotation);
        mRotation.y = atn::NormalizeAngle(mRotation.y + (rotation.y - mRotation.y) * 0.1f);
    }
}

void Em201ZanGurg::UpdateChant() {
    mSkill = db::GetSkill(mMagicSkillId);
    mChantTime = mSkill->mCastTime;
    if (mChantFrame < mSkill->mCastTime) {
        mChantFrame += 1.0f;
        if (mModel.GetMotionFrame(0) >= 20.0f) {
            mModel.SetMotionSpeed(0, 0.1f);
        }
        if (mChantFrame == mSkill->mCastTime) {
            mActionMode = ACTION_MODE_MAGIC_SHOT;
            mCtrlModeSub = CTRL_SUB_MAGIC;
            float frame = mModel.GetMotionFrame(0);
            mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionFrame(0, frame);
            mModel.SetMotionSpeed(0, 0.5f);
            mMagicTargetPosition = mTarget->GetPosition();
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
            if (GameVoice::instance_ != 0) {
                GameVoice::instance_->PlayBattleVoice(this, db::VoiceTable::VOICE_MAGIC_SHOT_1, 0, 1.0f, 10.0f);
            }
        }
    }
}

void Em201ZanGurg::UpdateMagicShot() {
    mSkill = db::GetSkill(mMagicSkillId);
    if (mModel.GetMotionFrame(0) >= 30.0f && mModel.GetMotionFrame(0) <= 37.0f) {
        mModel.SetMotionSpeed(0, 1.0f);
        atn::Vector3 rotation = mMagicTargetPosition - mPosition;
        rotation.Normalize();
        atn::DirectionToRotation(rotation);
        mRotation.y = atn::NormalizeAngle(mRotation.y + (rotation.y - mRotation.y) * 0.3f);
    }
    if (mChantFrame > 0.0f && mModel.GetMotionFrame(0) >= 32.0f) {
        atn::Vector3 position = mModel.GetNodeMatrix("rightwepoint")->GetTranslation();
        atn::Vector3 direction = mMagicTargetPosition - position;
        direction.Normalize();
        BattleTask::instance_->Throw(this, mSkill, position, direction, 0, 0, 0, 0.0f, 1.0f);
        mChantFrame = 0.0f;
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
        mWaitEnd = 0;
        mChantFrame = 0.0f;
    }
}

void Em201ZanGurg::UpdateCounter() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_ACTION);
    } else if (mModel.GetMotionFrame(0) >= 19.0f && mModel.GetMotionFrame(0) <= 21.0f) {
        const db::Skill* skill = db::GetSkill(mAttackSkillId);
        CalcBaseMatrix();
        mIsGuardCounter = 1;
        BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
        mIsGuardCounter = 0;
    } else if (fabsf(mModel.GetMotionFrame(0) - 10.0f) < FLT_EPSILON) {
        mCounterCount++;
        if (mCounterCount > 2) {
            GameTask::instance_->SetLocalFlag(102, 1);
        }
    }
}

// Removed by the linker. Reconstructed from the texts "em305", "DebugDisp", "WaitTime" and "AttackFrequicy" at
// 0x8074444C, behind those of all other functions, and from Em302Kraken::CreateMindows;
// the name and body are not proven.
void Em201ZanGurg::InitMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em305");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddInt("WaitTime", &mWaitTime, 0, 1000, 1, 0, 0);
    folder->AddInt("AttackFrequicy", &mAttackFrequicy, 1, 100, 1, 0, 0);
}
