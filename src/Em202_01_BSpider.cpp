#include "Em202_01_BSpider.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

#include "BattleTask.h"
#include "Em202SpiderBase.h"
#include "FriendManager.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Color.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "db/Skill.h"

// The points that the spider moves between, which of them are taken, and their positions. The names are descriptive.
static const int POINT_IDS[6] = {178, 122, 127, 109, 125, 112};
static int sPointUsed[6];
static atn::Vector3 sPointPositions[6];

// Sounds of the needle attack: charge and shot. The third one is not used here. The name is descriptive.
static const char* const NEEDLE_SE[3] = {"SE_EM202_008", "SE_EM202_002", "SE_DG001_014"};

inline void Em202_01_BSpider::ResetAction() {
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

inline void Em202_01_BSpider::StopEffects() {
    mNeedleChargeSound.Stop(15, 0);
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
}

inline void Em202_01_BSpider::StartWait() {
    ResetAction();
    mActionMode = ACTION_MODE_NORMAL;
    SetControlMode(CONTROL_MODE_ACTION);
    StopEffects();
}

inline void Em202_01_BSpider::StartStun() {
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

inline float Em202_01_BSpider::GetDistance(const CharaTask* target) const {
    atn::Vector3 position(target->GetPosition());
    return (position - mPosition).GetLength();
}


Em202_01_BSpider::Em202_01_BSpider(atn::Task* parent, int charaId)
    : EnemyTask(parent, charaId), mTarget(0), mActionTimer(0), mUnk14B8(0), mPointIndex(0), mUnk14C0(0),
      mAttackCount(0), mAfterTurnAction(ACTION_MODE_NORMAL), mTurnProgress(0), mTurnStartRotation(0.0f),
      mTurnEndRotation(0.0f),
      mUnk14EC(0), mBodyColor(1.0f, 1.0f, 1.0f, 1.0f) {
    for (int i = 0; i < 6; i++) {
        sPointPositions[i] = GameTask::instance_->GetCurrentScene()->FindMovePoint(POINT_IDS[i])->mPosition;
    }
    mMoveSpeed = 0.5f;
    mCtrlMode = CONTROL_MODE_ACTION;
    for (int i = 0; i < 6; i++) {
        sPointUsed[i] = 0;
    }
    mSk002bEff.LoadRequest("/effect/ef_sk002b.eff");
    mUc001Efp.LoadRequest("/effect/ef_uc001.efp");
    mSk002dEfp.LoadRequest("/effect/ef_sk002d.efp");
    mUc007Efp.LoadRequest("/effect/ef_uc007.efp");
    mSc00301bEfp.LoadRequest("/effect/ef_sc003_01b.efp");
}

Em202_01_BSpider::~Em202_01_BSpider() {}

bool Em202_01_BSpider::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mSk002bEff.IsLoading() &&
        !mUc001Efp.IsLoading() && !mSk002dEfp.IsLoading() && !mUc007Efp.IsLoading() && !mSc00301bEfp.IsLoading()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
        mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS;
        mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP;
        mStatus.mImmuneCondition |= CharaStatus::COND_WEAK_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
        mStatus.mImmuneCondition |= CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
        mMotionSpeeds *= 4.0f;
        mAttackCount = 2;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em202_01_BSpider::Execute() {
    mAIData.mPrevTarget = mAIData.mTarget;
    if (mActionMode >= ACTION_MODE_NEEDLE && mActionMode <= ACTION_MODE_MOVE_TO_POINT) {
        mTargetMode = TARGET_MODE_NONE;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTarget = mAIData.mTarget;
    }
    mAIData.mTarget = mTarget;
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mAIData.mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        } else {
            UpdateMove();
        }
    } else {
        switch (mActionMode) {
            case ACTION_MODE_CROW:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    StartWait();
                } else if (mModel.GetMotionFrame(0) >= 17.0f && mModel.GetMotionFrame(0) <= 22.0f) {
                    CalcBaseMatrix();
                    int hitId = mHitId;
                    const db::Skill* skill = db::GetSkill(db::SKILL_ID_SPIDER_CLAW);
                    BattleTask::instance_->Attack(0, 0, this, skill, hitId, 0.0f, 30, -1);
                }
                break;
            case ACTION_MODE_TACKLE:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    StartWait();
                } else if (mModel.GetMotionFrame(0) >= 12.0f && mModel.GetMotionFrame(0) <= 17.0f) {
                    int hitId = mHitId;
                    const db::Skill* skill = db::GetSkill(db::SKILL_ID_SPIDER_CHARGE);
                    BattleTask::instance_->Attack(0, 0, this, skill, hitId, 0.0f, 30, -1);
                }
                break;
            case ACTION_MODE_NEEDLE:
                UpdateNeedle();
                break;
            case ACTION_MODE_MOVE_TO_POINT:
                if (mPointMove.IsStopped() != 0) {
                    mMoveSpeed = 0.5f;
                    StartNeedle(mTarget);
                } else {
                    UpdateMove();
                }
                break;
            case ACTION_MODE_DEAD:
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
                if (mCtrlMode != CONTROL_MODE_PROGRAM && mTarget != 0) {
                    float distance = GetDistance(mTarget);
                    if (mAttackCount >= 2) {
                        mAttackCount = 0;
                        StartMoveToPoint();
                    } else if (distance < 31.0f) {
                        switch (rand() % 8 + 1) {
                            case 6:
                            case 7:
                                StartCrow(mTarget);
                                break;
                            case 8:
                                StartTackle(mTarget);
                                break;
                        }
                    }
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
    UpdateStatus();
    Update();
}

void Em202_01_BSpider::Draw() {
    atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);
    if (mStatus.IsDefenseDown()) {
        color = gGuardOffColor;
    }
    mBodyColor = Lerp(mBodyColor, color, 0.15f);
    mModel.FindMaterial("em202_body")->SetMatColor(atn::ToGXColor(mBodyColor));
    mModel.FindMaterial("em202_tail")->SetMatColor(atn::ToGXColor(mBodyColor));
    DrawRegister();
}

void Em202_01_BSpider::Damaged(AttackInfo& info, int unused) {
    if (mActionMode >= ACTION_MODE_JUMP && mActionMode <= ACTION_MODE_NEEDLE) {
        info.mForce = atn::constant::VEC3_ZERO;
    }
    if (!mStatus.IsDefenseDown() && mActionMode != ACTION_MODE_GUARDED && info.mSkill->mType != db::Skill::TYPE_MAGIC) {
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

void Em202_01_BSpider::DamagedSub(AttackInfo& info) {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
        mActionMode = ACTION_MODE_NORMAL;
        ResetAction();
        StopEffects();
    }
    if (IsDead()) {
        StartDeath();
    } else if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
        StartStun();
    }
}

void Em202_01_BSpider::UpdateMove() {
    float distance = 0.0f;
    float rate = 1.0f;
    atn::Vector3 rotation(mRotation);
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move(mPointMove.GetMoveVector());
        distance = move.GetLength();
        if (distance > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
        move = mTarget->GetPosition() - mPosition;
        move.y = 0.0f;
        move.Normalize();
        atn::DirectionToRotation(move);
        mRotation.y = move.y;
        MoveWithoutTurn(distance, rotation, mMoveSpeed * rate);
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
    } else {
        MoveWithTurn(distance, rotation, mMoveSpeed * rate, 0);
    }
}

void Em202_01_BSpider::StartGuarded(int noPush) {
    ResetAction();
    mActionMode = ACTION_MODE_GUARDED;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_DAMAGE;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA12, 0.0f, 0, 0, 0.05f, 1);
}

void Em202_01_BSpider::UpdateNeedle() {
    switch (mNeedleState) {
        case NEEDLE_START:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mNeedleState = NEEDLE_CHARGE;
                atn::eff::nbEffGroup(this, 0);
                atn::EffectManager::instance_->PlayEfp(mSk002dEfp, &mModel, 1.0f);
                mNeedleChargeSound = atn::SE::Play(NEEDLE_SE[0], mPosition, 1.0f, 0, -1);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 1, 0, 0.1f, 1);
            }
            break;
        case NEEDLE_CHARGE:
            mNeedleChargeFrame++;
            if (mNeedleChargeFrame >= 60) {
                mNeedleState = NEEDLE_SHOOT;
                mNeedleChargeFrame = 0;
                atn::EffectManager::instance_->GroupClear(this, 0, 1);
                mNeedleChargeSound.Stop(0, 0);
                atn::SE::Play(NEEDLE_SE[1], mPosition, 1.0f, 0, -1);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02C, 0.0f, 0, 0, 0.1f, 1);
            }
            break;
        case NEEDLE_SHOOT:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                StartWait();
                sPointUsed[mPointIndex] = 0;
            } else if (12.5f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) < 13.5f) {
                mNeedleChargeFrame++;
                if (mNeedleChargeFrame < 15) {
                    mModel.SetMotionFrame(0, 12.0f);
                }
            } else if (mModel.GetMotionFrame(0) >= 7.0f && mModel.GetMotionFrame(0) <= 9.0f) {
                atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
                atn::Vector3 direction = GetDirection();
                BattleTask::Order()->Throw(this, db::GetSkill(db::SKILL_ID_SPIDER_NEEDLE), position, direction, 0, 0, 0,
                                           0.0f, 1.0f);
            }
            break;
    }
}

// Middle of the player and the friends that are alive. Always inlined: the registers show the
// call, the order of the constants the place of the definition. The name is descriptive.
void Em202_01_BSpider::GetPartyCenter(atn::Vector3& position) {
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

void Em202_01_BSpider::UpdateTurn() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        switch (mAfterTurnAction) {
            case ACTION_MODE_NORMAL:
                mActionMode = ACTION_MODE_NORMAL;
                break;
            case ACTION_MODE_CROW:
                StartCrow(mTurnTarget);
                break;
            case ACTION_MODE_JUMP_ATTACK:
            case ACTION_MODE_TACKLE:
                StartTackle(mTurnTarget);
                break;
            case ACTION_MODE_NEEDLE:
                StartNeedle(mTurnTarget);
                break;
        }
    } else if (5.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 16.0f) {
        mTurnProgress += 2;
        float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
        mRotation.y = atn::NormalizeAngle(mTurnStartRotation + mTurnProgress * angle / 12.0f);
    }
}

void Em202_01_BSpider::ControlDead() {
    if (mModel.GetMotionNo(0) != MOTION_ID::CH_DDA00A) {
        StartDeath();
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 29) {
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

void Em202_01_BSpider::StartCrow(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_CROW)) {
        ResetAction();
        mActionMode = ACTION_MODE_CROW;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mAttackCount++;
        atn::Vector3 position(target->GetPosition());
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202_01_BSpider::StartTackle(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_TACKLE)) {
        ResetAction();
        mActionMode = ACTION_MODE_TACKLE;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mHitId = BattleTask::instance_->GetHitId();
        atn::Vector3 position(target->GetPosition());
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202_01_BSpider::StartNeedle(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_NEEDLE)) {
        ResetAction();
        mActionMode = ACTION_MODE_NEEDLE;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        // Middle of the player and the friends that are alive.
        atn::Vector3 position;
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player->GetAttractHate()) {
            position = player->GetPosition();
        } else {
            GetPartyCenter(position);
        }
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mNeedleChargeFrame = 0;
        mNeedleState = NEEDLE_START;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202_01_BSpider::StartMoveToPoint() {
    // Looks for the farthest point.
    float maxDistance = 0.0f;
    int index = 0;
    for (int i = 0; i < 6; i++) {
        atn::Vector3 difference = sPointPositions[i] - mPosition;
        if (maxDistance < difference.GetSquareLength()) {
            maxDistance = difference.GetSquareLength();
            index = i;
        }
    }
    int first = index;
    while (sPointUsed[index] != 0) {
        index++;
        if (index >= 6) {
            index = 0;
        }
        if (index == first) {
            break;
        }
    }
    sPointUsed[index] = 1;
    mPointIndex = index;
    MoveToMovePoint(POINT_IDS[index], CharaPointMove::FLAG_EXACT_POINT);
    mActionMode = ACTION_MODE_MOVE_TO_POINT;
    mNeedleChargeFrame = 0;
    mMoveSpeed = 1.0f;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 0, 0, 0.1f, 1);
}

int Em202_01_BSpider::StartTurn(CharaTask* target, int mode) {
    if (mActionMode == ACTION_MODE_TURN) {
        return 0;
    }
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = atn::GetRotationFromDirection(target->GetPosition() - mPosition).y;
    float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
    if (-PI / 8.0f < angle && angle < PI / 8.0f) {
        return 0;
    }
    mTurnProgress = 0;
    mAfterTurnAction = mode;
    mTurnTarget = target;
    mActionMode = ACTION_MODE_TURN;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
    return 1;
}

void Em202_01_BSpider::StartDeath() {
    if (mActionMode == ACTION_MODE_NEEDLE && mNeedleState == NEEDLE_CHARGE) {
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
    }
    StopEffects();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    AddDefeatExp();
}
