#include "Em303KrakenFootMp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "db/Database.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em303KrakenFootMp::ResetAction() {
    mUnk14DC = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

inline void Em303KrakenFootMp::ChangeActionMode(int mode) {
    ResetAction();
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em303KrakenFootMp::StartMotion(int motionNo, float blend, int loop, int force) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, blend, loop, force, 0.1f, 1);
}

inline void Em303KrakenFootMp::StartAppearAction() {
    ChangeActionMode(ACTION_MODE_APPEAR);
    SetVisible(1);
    mDeathStarted = false;
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    PlayModelEfp();
    if (mBasePoint != 0) {
        mPosition = mBasePoint->mPosition;
        mRotation.y = mBasePoint->mRotationY;
    }
    StartMotion(MOTION_ID::CH_APA01, 1.0f, 0, 1);
}

inline void Em303KrakenFootMp::StartSwing() {
    ChangeActionMode(ACTION_MODE_SWING);
    StartMotion(MOTION_ID::CH_SK02A, 0.0f, 0, 1);
    atn::Vector3 diff(mTarget->GetPosition().x - mPosition.x, 0.0f, mTarget->GetPosition().z - mPosition.z);
    float angle = atn::GetRotationFromDirection(diff).y;
    // BUG: the motion has just been started, so this always returns.
    if (mModel.GetMotionFrame(0) < 10.0f) {
        return;
    }
    mRotation.y = angle;
}

inline void Em303KrakenFootMp::StartPound() {
    ChangeActionMode(ACTION_MODE_POUND);
    StartMotion(MOTION_ID::CH_SK05A, 0.0f, 0, 1);
    atn::Vector3 diff(mTarget->GetPosition().x - mPosition.x, 0.0f, mTarget->GetPosition().z - mPosition.z);
    float angle = atn::GetRotationFromDirection(diff).y;
    // BUG: the motion has just been started, so this always returns.
    if (mModel.GetMotionFrame(0) < 10.0f) {
        return;
    }
    mRotation.y = angle;
}

inline void Em303KrakenFootMp::StartWait(int time) {
    ChangeActionMode(ACTION_MODE_WAIT);
    mStayTime = time;
}

inline void Em303KrakenFootMp::Move() {
    float power = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move = mPointMove.GetMoveVector();
        power = move.GetLength();
        if (power > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(power, rotation, speed * mMoveSpeed, 0);
}

Em303KrakenFootMp::Em303KrakenFootMp(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mUnk14DC(0), mActionTimer(0), mActionState(0), mYOffset(20.0f), mKraken(0),
      mTarget(0), mSwingSkill(0), mPoundSkill(0), mStayTime(0), mBasePoint(0), mDeathStarted(false), mDeathType(1),
      mDebugDisp(0) {
    mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
    mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_WATER_EFFECT);
    char path[0x100];
    const char* name = strstr(point->mUserData, "db_name=");
    if (name != 0) {
        sprintf(path, "/database/chara/special/%s\0", name + 8);
    } else {
        sprintf(path, "/database/chara/special/db_em303_00_00.csv\0");
    }
    mParamFile.LoadRequest(path);
    mBd006Efp.LoadRequest("/effect/ef_bd006.efp");
}

void Em303KrakenFootMp::SetKraken(Em302KrakenMp* kraken) {
    mKraken = kraken;
}

bool Em303KrakenFootMp::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mParamFile.IsLoading()) {
        return false;
    }
    if (mBd006Efp.IsLoading()) {
        return false;
    }
    atn::MindowsFolder* folder = mMindows.CreateFolder("Em303KrakenFootMp");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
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
    unsigned int size = mParamFile.GetSize();
    ReadParameter(mParamFile.GetBuffer(), size);
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_KYORO);
    mCharaFlags |= CHARA_FLAG_PASS_WALLS;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_OTTOTTO | CharaParamBase::FLAG_NO_FALL);
    mPointMove.SetMovePointType(1);
    ChangeActionMode(ACTION_MODE_NORMAL);
    return true;
}

void Em303KrakenFootMp::ReadParameter(const char* str, unsigned int len) {
    atn::Csv csv(str, len);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "SwingSkillId") == 0) {
            mSwingSkill = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "PoundSkillId") == 0) {
            mPoundSkill = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "YOffset") == 0) {
            mYOffset = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "BasePoint") == 0) {
            mBasePoint = GameTask::instance_->FindPoint(atn::atoi(csv.GetNextCell()));
        }
    } while (csv.NextLine());
}

void Em303KrakenFootMp::Execute() {
    if (IsLiving()) {
        mDeathStarted = false;
    }
    if (!mRemote) {
        if (IsLiving() && mActionMode != ACTION_MODE_NORMAL && !CanFight()) {
            SetActionMode(ACTION_MODE_NORMAL);
        }
        UpdateActionMode();
    } else {
        if (IsDead() && mActionMode != ACTION_MODE_DEAD) {
            SetDead();
        }
        if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        }
    }
    UpdateStatus();
    Update();
    MoveCollision();
}

void Em303KrakenFootMp::MoveCollision() {
    atn::Vector3 position = mPosition;
    const atn::Matrix3x4* reference = mModel.GetNodeMatrix("reference");
    if (reference != 0) {
        position = reference->GetTranslation();
    }
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = position + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

void Em303KrakenFootMp::Draw() {
    if (mActionMode != ACTION_MODE_HIDDEN) {
        DrawRegister();
    }
}

void Em303KrakenFootMp::StartIdle() {
    ChangeActionMode(ACTION_MODE_NORMAL);
}

void Em303KrakenFootMp::SetActionMode(int mode) {
    if (mAIData.mTarget == 0) {
        return;
    }
    switch (mode) {
    case ACTION_MODE_APPEAR:
        StartAppearAction();
        break;
    case ACTION_MODE_SWING:
        StartSwing();
        break;
    case ACTION_MODE_POUND:
        StartPound();
        break;
    case ACTION_MODE_DEAD:
        StartDeath(2);
        break;
    default:
        ChangeActionMode(ACTION_MODE_NORMAL);
        break;
    }
}

inline void Em303KrakenFootMp::UpdateWait() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        SetControlMode(CONTROL_MODE_ACTION);
    }
    Move();
    if (mActionTimer >= mStayTime) {
        ChangeActionMode(ACTION_MODE_NORMAL);
    }
}

// Walks to the target or back to the base point and selects the next attack.
inline void Em303KrakenFootMp::UpdateNormal() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
            if (mActionState == 1 && mTarget != mPointMove.mTarget) {
                SetControlMode(CONTROL_MODE_ACTION);
            }
        } else {
            switch (mActionState) {
            case 1:
                MoveToChara(mTarget, -1.0f, 0);
                break;
            case 3:
                if (mBasePoint != 0) {
                    MoveToWarpPoint(mBasePoint->mId, 0);
                }
                break;
            }
        }
    }
    Move();
    SelectAction();
}

void Em303KrakenFootMp::UpdateActionMode() {
    mTarget = mAIData.mTarget;
    if (mTarget == 0) {
        mTarget = PlayerManager::instance_->GetCharaTop();
        mAIData.mTarget = mTarget;
    }
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        switch (mActionMode) {
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        case ACTION_MODE_HIDDEN:
            mPosition.y = -10000.0f;
            break;
        default:
            SetControlMode(CONTROL_MODE_ACTION);
            break;
        }
    } else {
        switch (mActionMode) {
        case ACTION_MODE_APPEAR:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeActionMode(ACTION_MODE_NORMAL);
                mActionState = 0;
            }
            break;
        case ACTION_MODE_SWING:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                if (mActionState == 0) {
                    StartWait(10);
                } else {
                    ChangeActionMode(ACTION_MODE_NORMAL);
                }
            } else if (mModel.GetMotionFrame(0) >= 19.0f && mModel.GetMotionFrame(0) <= 23.0f) {
                BattleTask::Order()->Attack(this, mSwingSkill, mHitId, 0.0f, 30, -1);
            }
            break;
        case ACTION_MODE_POUND:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeActionMode(ACTION_MODE_NORMAL);
            } else if (mModel.GetMotionFrame(0) >= 24.0f && mModel.GetMotionFrame(0) <= 28.0f) {
                BattleTask::Order()->Attack(this, mPoundSkill, mHitId, 0.0f, 30, -1);
            }
            break;
        case ACTION_MODE_WAIT:
            UpdateWait();
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        case ACTION_MODE_HIDDEN:
            mPosition.y = -10000.0f;
            break;
        default:
            UpdateNormal();
            break;
        }
    }
    mPosition.y = mYOffset;
}

void Em303KrakenFootMp::UpdateAction() {}

void Em303KrakenFootMp::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_APPEAR) {
        return;
    }
    if (info.mKind == AttackInfo::KIND_BULLET) {
        return;
    }
    ApplyDamage(info);
    if (!mRemote) {
        DamagedSub(info);
    } else {
        DamagedSubRemote(info);
    }
}

void Em303KrakenFootMp::DamagedSub(AttackInfo& info) {
    bool physical = false;
    if (info.mSkill->mType == db::Skill::TYPE_ATTACK) {
        physical = true;
    }
    if (IsDead()) {
        if (!mDeathStarted) {
            if (physical) {
                StartDeath(1);
            } else {
                StartDeath(2);
            }
        }
    } else {
        ChangeActionMode(ACTION_MODE_STAGGER);
        StartMotion(MOTION_ID::CH_DMA00, 0.0f, 0, 1);
    }
}

void Em303KrakenFootMp::UpdateDamageSphere() {
    mDamageSpheres.clear();
    DamageSphere sphere;
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mPosition + mColliOffset;
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
        sphere.mPosition.y -= sphere.mRadius;
    } else {
        sphere.mPosition.y += sphere.mRadius;
    }
    mDamageSpheres.push_back(sphere);
}

void Em303KrakenFootMp::SelectAction() {
    switch (mActionState) {
    case 0:
        if (mActionTimer > 30) {
            atn::Vector3 diff = mTarget->GetPosition() - mPosition;
            diff.y = 0.0f;
            if (diff.GetLength() < 30.0f) {
                StartSwing();
            } else {
                mActionState = 1;
                if (rand() % 2 == 0) {
                    mNextAttackMode = ACTION_MODE_SWING;
                } else {
                    mNextAttackMode = ACTION_MODE_POUND;
                }
            }
        }
        break;
    case 1:
        if (mTarget != 0) {
            float distance = (mTarget->GetPosition() - mPosition).GetLength();
            switch (mNextAttackMode) {
            case ACTION_MODE_SWING:
                if (distance < 60.0f) {
                    StartSwing();
                    mActionState = 2;
                }
                break;
            case ACTION_MODE_POUND:
                if (distance < 60.0f) {
                    StartPound();
                    mActionState = 2;
                }
                break;
            }
        }
        break;
    case 2:
        mActionState = 3;
        break;
    case 3:
        if (mBasePoint != 0) {
            atn::Vector3 diff = mBasePoint->mPosition - mPosition;
            diff.y = 0.0f;
            if (diff.GetLength() < 5.0f) {
                StartWait(5);
                mActionState = 0;
            }
        } else {
            StartWait(5);
            mActionState = 0;
        }
        break;
    }
}

void Em303KrakenFootMp::StartDeath(int type) {
    mDeathType = type;
    mDeathStarted = true;
    ResetAction();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_KNOCKDOWN;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    switch (type) {
    case 1:
        mModel.SetMotion(0, MOTION_ID::CH_DDA00A01, 0.0f, 0, 0, 0.1f, 1);
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mBd006Efp, &mModel, 1.0f);
        break;
    case 2:
        mModel.SetMotion(0, MOTION_ID::CH_DDA00A02, 0.0f, 0, 0, 0.1f, 1);
        break;
    case 3:
        mModel.SetMotionSpeed(0, 0.5f);
        mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
        break;
    }
}

void Em303KrakenFootMp::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
        } else {
            mDeadDone = 1;
            Deactivate();
        }
    } else {
        mDeadTime = 30;
    }
}

void Em303KrakenFootMp::ControlMotion() {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, 1.0f);
}

void Em303KrakenFootMp::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    StartAppearAction();
}

void Em303KrakenFootMp::GetSyncState(SyncState* state) {
    KrakenFootSyncState* foot = static_cast<KrakenFootSyncState*>(state);
    foot->mActionMode = mActionMode;
    foot->mActionState = mAction.mState;
    foot->mDeathType = mDeathType;
}

void Em303KrakenFootMp::SetSyncState(const SyncState* state) {
    const KrakenFootSyncState* foot = static_cast<const KrakenFootSyncState*>(state);
    mDeathType = foot->mDeathType;
    if (foot->mActionMode == ACTION_MODE_DEAD && !mDeathStarted) {
        SetDead();
        StartDeath(mDeathType);
    } else {
        mActionMode = foot->mActionMode;
        mAction.mState = foot->mActionState;
    }
}
