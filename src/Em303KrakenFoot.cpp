#include "Em303KrakenFoot.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Em302Kraken.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "db/Database.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void Em303KrakenFoot::ResetAction() {
    mUnk14B8 = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

inline void Em303KrakenFoot::ChangeActionMode(int mode) {
    ResetAction();
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em303KrakenFoot::StartMotion(int motionNo, float blend, int loop, int force) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, blend, loop, force, 0.1f, 1);
}

// Lets go of the caught character and moves it out of the wall between it and the foot.
inline void Em303KrakenFoot::ReleaseTarget() {
    if (mCaughtChara != 0) {
        mCaughtChara->SetAttachMatrix(0);
        atn::Vector3 end = mCaughtChara->GetPosition();
        atn::Vector3 start = mPosition;
        start.y = end.y;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            entry.mPosition += entry.mNormal;
            mCaughtChara->SetPosition(entry.mPosition);
        }
        mCaughtChara = 0;
    }
}

inline void Em303KrakenFoot::StartStagger() {
    ChangeActionMode(ACTION_MODE_STAGGER);
    StartMotion(MOTION_ID::CH_DMA00, 0.0f, 0, 1);
    if (mCaughtChara != 0) {
        if (mCaughtChara->IsLiving()) {
            mCaughtChara->StartRelease(-1);
        }
        ReleaseTarget();
    }
}

inline void Em303KrakenFoot::StartHoldEnd() {
    ChangeActionMode(ACTION_MODE_HOLD_END);
    StartMotion(MOTION_ID::CH_SK04A, 0.0f, 0, 1);
    ReleaseTarget();
}

Em303KrakenFoot::Em303KrakenFoot(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mUnk14B8(0), mActionTimer(0), mActionState(0), mYOffset(20.0f), mTarget(0),
      mCaughtChara(0), mSwingSkill(0), mPoundSkill(0), mHoldDamageInterval(0), mCatchDistance(0.0f), mBasePoint(0),
      mStayTime(0), mCatchNotifyFlagKind(-1), mCatchNotifyFlag(0), mKraken(0), mDebugDisp(0) {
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

Em303KrakenFoot::~Em303KrakenFoot() {}

bool Em303KrakenFoot::IsNotAttacking() const {
    if (IsDead()) {
        return true;
    }
    return mActionState != 1 && mActionState != 2;
}

float Em303KrakenFoot::GetCameraShake() {
    float shake = 0.0f;
    float rate = (60.0f - (PlayerManager::instance_->GetCharaTop()->GetPosition() - mPosition).GetLength()) / 60.0f;
    if (rate > 0.0f) {
        if (mActionMode == ACTION_MODE_DEAD && mModel.GetMotionNo(0) == MOTION_ID::CH_DDA00A01 &&
            10.0f < mModel.GetMotionFrame(0) &&
            mModel.GetMotionFrame(0) < 20.0f) {
            shake += 0.5f * rate;
        }
        if (mActionMode == ACTION_MODE_POUND && mModel.GetMotionFrame(0) >= 25.0f &&
            mModel.GetMotionFrame(0) <= 34.0f) {
            shake += 0.5f * rate;
        }
    }
    return shake;
}

void Em303KrakenFoot::SetKraken(Em302Kraken* kraken) {
    mKraken = kraken;
}

bool Em303KrakenFoot::Query() {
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
    atn::MindowsFolder* folder = mMindows.CreateFolder("Em303KrakenFoot");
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
    mCatchPointMatrix = mModel.GetNodeMatrix("catch_point");
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_KYORO);
    mCharaFlags |= CHARA_FLAG_PASS_WALLS;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_OTTOTTO | CharaParamBase::FLAG_NO_FALL);
    mPointMove.SetMovePointType(1);
    ChangeActionMode(ACTION_MODE_NORMAL);
    return true;
}

void Em303KrakenFoot::ReadParameter(const char* str, unsigned int len) {
    atn::Csv csv(str, len);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "SwingSkillId") == 0) {
            mSwingSkill = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "PoundSkillId") == 0) {
            mPoundSkill = db::GetSkill(::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "HoldDamageInterval") == 0) {
            mHoldDamageInterval = ::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "CatchDistance") == 0) {
            mCatchDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "YOffset") == 0) {
            mYOffset = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "BasePoint") == 0) {
            mBasePoint = GameTask::instance_->FindPoint(atn::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "CatchNotifyFlag") == 0) {
            mCatchNotifyFlagKind = csv.GetNextCell()[0] == 'G';
            mCatchNotifyFlag = ::atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void Em303KrakenFoot::Execute() {
    SelectTarget();
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else {
        switch (mActionMode) {
        case ACTION_MODE_APPEAR:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeActionMode(ACTION_MODE_NORMAL);
                mActionState = 0;
            }
            break;
        case ACTION_MODE_CATCH:
            UpdateCatch();
            break;
        case ACTION_MODE_CATCH_MISS:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeActionMode(ACTION_MODE_NORMAL);
            }
            break;
        case ACTION_MODE_HOLD:
            UpdateCarryTarget();
            break;
        case ACTION_MODE_HOLD_END:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeActionMode(ACTION_MODE_NORMAL);
            }
            break;
        case ACTION_MODE_SWING:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                if (mActionState == 0) {
                    StartWaitTime(10);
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
        case ACTION_MODE_STICK:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ChangeActionMode(ACTION_MODE_NORMAL);
            } else if (mModel.GetMotionFrame(0) >= 19.0f && mModel.GetMotionFrame(0) <= 22.0f) {
                BattleTask::Order()->Attack(this, mPoundSkill, mHitId, 0.0f, 30, -1);
            }
            break;
        case ACTION_MODE_WAIT:
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                SetControlMode(CONTROL_MODE_ACTION);
            }
            UpdateMove();
            if (mActionTimer >= mStayTime) {
                ChangeActionMode(ACTION_MODE_NORMAL);
            }
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        default:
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
            UpdateMove();
            SelectAction();
            break;
        }
    }
    mPosition.y = mYOffset;
    UpdateStatus();
    Update();
    MoveCollision();
}

void Em303KrakenFoot::MoveCollision() {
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

void Em303KrakenFoot::Draw() {
    DrawRegister();
}

void Em303KrakenFoot::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_APPEAR || mActionMode == ACTION_MODE_HOLD_END) {
        return;
    }
    if (info.mKind == AttackInfo::KIND_BULLET && info.mSkill != 0 &&
        info.mSkill->mId != db::SKILL_ID_GATHERING_CHAIN_SHOT_2 &&
        info.mSkill->mId != db::SKILL_ID_GATHERING_CHAIN_SHOT_3) {
        return;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em303KrakenFoot::DamagedSub(AttackInfo& info) {
    bool physical = false;
    if (info.mSkill->mType == db::Skill::TYPE_ATTACK) {
        physical = true;
    }
    if (IsDead()) {
        if (physical) {
            StartDeath(1);
        } else {
            StartDeath(2);
        }
    } else {
        StartStagger();
    }
}

void Em303KrakenFoot::UpdateDamageSphere() {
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

PlayerTask* Em303KrakenFoot::GetNearestPlayer() {
    float minSquareLength = 1e16f;
    PlayerTask* result = 0;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (player->IsLiving() && !player->IsUntargetable()) {
            float squareLength = (player->GetPosition() - mPosition).GetSquareLength();
            if (squareLength < minSquareLength) {
                result = player;
                minSquareLength = squareLength;
            }
        }
    }
    return result;
}

void Em303KrakenFoot::SelectTarget() {
    mAIData.mPrevTarget = mAIData.mTarget;
    if (mActionMode == ACTION_MODE_CATCH || mActionMode == ACTION_MODE_CATCH_MISS ||
        mActionMode == ACTION_MODE_HOLD_END || mActionMode == ACTION_MODE_HOLD) {
        mTargetMode = TARGET_MODE_NONE;
    } else {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player->GetAttractHate() &&
            !(player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_CAUGHT)) {
            mTargetMode = TARGET_MODE_NONE;
            mTarget = player;
        } else if (mActionState == 0) {
            mTargetMode = TARGET_MODE_NONE;
            mTarget = GetNearestPlayer();
        } else {
            mTargetMode = TARGET_MODE_AUTO;
            mTarget = mAIData.mTarget;
        }
    }
    mAIData.mTarget = mTarget;
}

void Em303KrakenFoot::UpdateMove() {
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
        if (mActionMode == ACTION_MODE_HOLD) {
            atn::Vector3 diff = mKraken->GetPosition() - mPosition;
            diff.y = 0.0f;
            if (diff.GetLength() < 70.0f) {
                power = 0.0f;
                speed = 0.0f;
                rotation = mRotation;
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(power, rotation, speed * mMoveSpeed, 0);
}

void Em303KrakenFoot::SelectAction() {
    switch (mActionState) {
    case 0: {
        bool isFree = true;
        if (mKraken != 0) {
            const KrakenFootOrder* order = mKraken->GetNextFootOrder();
            if (order != 0) {
                if (order->mActionMode == ACTION_MODE_WAIT) {
                    StartWaitTime(order->mTime);
                    mActionState = 0;
                } else {
                    mOrderedActionMode = order->mActionMode;
                    mActionState = 1;
                    isFree = false;
                }
            }
        }
        if (isFree && mActionTimer > 30) {
            atn::Vector3 diff = mTarget->GetPosition() - mPosition;
            diff.y = 0.0f;
            if (diff.GetLength() < 30.0f) {
                StartSwing();
            }
        }
        break;
    }
    case 1:
        if (mTarget != 0) {
            float distance = (mTarget->GetPosition() - mPosition).GetLength();
            switch (mOrderedActionMode) {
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
            case ACTION_MODE_STICK:
                if (distance < 60.0f) {
                    StartStick();
                    mActionState = 2;
                }
                break;
            case ACTION_MODE_CATCH:
                if (distance < mCatchDistance) {
                    StartCatch(mTarget);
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
                StartWaitTime(5);
                mActionState = 0;
            }
        } else {
            StartWaitTime(5);
            mActionState = 0;
        }
        break;
    }
}

void Em303KrakenFoot::AppearAtBasePoint() {
    ChangeActionMode(ACTION_MODE_APPEAR);
    SetVisible(1);
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    PlayModelEfp();
    if (mBasePoint != 0) {
        mPosition = mBasePoint->mPosition;
        mRotation.y = mBasePoint->mRotationY;
    }
    StartMotion(MOTION_ID::CH_APA01, 1.0f, 0, 1);
}

void Em303KrakenFoot::StartCatch(CharaTask* target) {
    if (target != 0) {
        ChangeActionMode(ACTION_MODE_CATCH);
        StartMotion(MOTION_ID::CH_SK01A, 0.0f, 0, 1);
        mTarget = target;
        mCaughtChara = 0;
    }
}

bool Em303KrakenFoot::CanCatch(CharaTask* target) {
    bool result = true;
    float length = 1e16f;
    if (target != 0) {
        length = (target->GetPosition() - mPosition).GetSquareLength();
    }
    if (length < mCatchDistance * mCatchDistance) {
        if (target->IsDead()) {
            result = false;
        }
        if (target->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            (target->GetCtrlModeSub() == CTRL_SUB_CAUGHT || target->GetCtrlModeSub() == CTRL_SUB_STONE ||
             target->GetCtrlModeSub() == CTRL_SUB_THRUST_FOR_KRAKEN)) {
            result = false;
        }
    } else {
        result = false;
    }
    return result;
}

void Em303KrakenFoot::UpdateCatch() {
    atn::Vector3 diff(mTarget->GetPosition().x - mPosition.x, 0.0f, mTarget->GetPosition().z - mPosition.z);
    float angle = atn::GetRotationFromDirection(diff).y;
    if (mCaughtChara == 0 && mModel.GetMotionFrame(0) >= 22.0f) {
        mRotation.y = angle;
        if (CanCatch(mTarget)) {
            mCaughtChara = mTarget;
            if (mCaughtChara != 0) {
                if (mCatchPointMatrix != 0) {
                    mCaughtChara->StartCaught(mCatchPointMatrix, 30, MOTION_ID::CH_DMA06B02, -1);
                }
                if (GameTask::instance_ != 0 && !mCaughtChara->IsEnemy()) {
                    int caughtId = mCaughtChara->IsPlayer() ? -1 : mCaughtChara->GetScriptId();
                    if (mCatchNotifyFlagKind == 0) {
                        GameTask::Order()->SetLocalFlag(mCatchNotifyFlag, caughtId);
                    } else if (mCatchNotifyFlagKind == 1) {
                        GameTask::Order()->SetGlobalFlag(mCatchNotifyFlag, caughtId, 0);
                    }
                }
                if (GameVoice::instance_ != 0) {
                    GameVoice::instance_->PlayBattleVoice(mCaughtChara, db::VoiceTable::VOICE_PAIN, 0, 1.0f, 10.0f);
                }
            }
        } else {
            ChangeActionMode(ACTION_MODE_CATCH_MISS);
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ChangeActionMode(ACTION_MODE_HOLD);
        StartMotion(MOTION_ID::CH_SK01C, 0.0f, 1, 1);
        if (mCaughtChara != 0) {
            mCaughtChara->GetModel()->SetMotion(0, MOTION_ID::CH_DMA06B02, 0.0f, 1, 0, 0.1f, 1);
        }
    }
    if (mCaughtChara != 0 &&
        !(mCaughtChara->GetCtrlMode() == CONTROL_MODE_PROGRAM && mCaughtChara->GetCtrlModeSub() == CTRL_SUB_CAUGHT)) {
        if (!mCaughtChara->IsDead()) {
            StartStagger();
        } else {
            mCaughtChara->StartKnockdown(-GetDirection(), -1, 0);
            StartHoldEnd();
        }
    }
}

void Em303KrakenFoot::UpdateCarryTarget() {
    if (mActionTimer > mHoldDamageInterval) {
        mActionTimer = 0;
    }
    CharaTask* target = mCaughtChara;
    if (target == 0 || !target->IsLiving() || target->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
        target->GetCtrlModeSub() != CTRL_SUB_CAUGHT) {
        // BUG: target can be 0 here.
        if (target->IsPlayer() && !target->IsDead()) {
            atn::Vector3 diff = mKraken->GetPosition() - mPosition;
            diff.y = 0.0f;
            if (mKraken->mBattleState == Em302Kraken::BATTLE_STATE_FIGHT) {
                mKraken->StartThrustDamage(this);
                mCaughtChara->StartThrustForKraken(mKraken, mPosition);
                StartHoldEnd();
                return;
            }
        }
        StartStagger();
    } else {
        atn::Vector3 diff = mKraken->GetPosition() - mPosition;
        diff.y = 0.0f;
        float distance = diff.GetLength() - 70.0f;
        diff.Normalize();
        if (distance > 0.0001f) {
            if (distance > 2.0f) {
                distance = 2.0f;
            }
            mPosition += diff * distance;
        }
        atn::Vector3 direction = GetDirection();
        direction.y = 0.0f;
        direction.Normalize();
        atn::Vector3 back = atn::RotMatrix('y', M_PI) * diff.GetNormalize();
        float limit = cos(10.0f * (float)M_PI / 180.0f);
        if (direction.Dot(back) < limit) {
            // BUG: acos is never negative, so it always turns the same way.
            if (atn::NormalizeAngle(acos(direction.Dot(back))) < 0.0f) {
                mRotation.y += 10.0f * (float)M_PI / 180.0f;
            } else {
                mRotation.y -= 10.0f * (float)M_PI / 180.0f;
            }
        }
    }
}

void Em303KrakenFoot::StartSwing() {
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

void Em303KrakenFoot::StartPound() {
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

void Em303KrakenFoot::StartStick() {
    ChangeActionMode(ACTION_MODE_STICK);
    StartMotion(MOTION_ID::CH_SK03A, 0.0f, 0, 1);
    atn::Vector3 diff(mTarget->GetPosition().x - mPosition.x, 0.0f, mTarget->GetPosition().z - mPosition.z);
    float angle = atn::GetRotationFromDirection(diff).y;
    // BUG: the motion has just been started, so this always returns.
    if (mModel.GetMotionFrame(0) < 10.0f) {
        return;
    }
    mRotation.y = angle;
}

void Em303KrakenFoot::StartWaitTime(int time) {
    ChangeActionMode(ACTION_MODE_WAIT);
    mStayTime = time;
}

void Em303KrakenFoot::StartDeath(int type) {
    ResetAction();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_ACTION);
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
    if (mCaughtChara != 0) {
        if (mCaughtChara->IsLiving()) {
            mCaughtChara->StartRelease(-1);
        }
        ReleaseTarget();
    }
}

void Em303KrakenFoot::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
        } else {
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else {
        mDeadTime = 30;
    }
}

void Em303KrakenFoot::ControlMotion() {
    if (mActionMode != ACTION_MODE_HOLD) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
    }
}
