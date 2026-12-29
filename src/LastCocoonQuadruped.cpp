#include "LastCocoonQuadruped.h"

#include <float.h>
#include <macros.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <boost/bind.hpp>
#include <boost/tokenizer.hpp>

#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/Motion.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "chr/ControlBase.h"
#include "chr/ControlStickByQuark.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gmk/ScriptParam.h"
#include "gs/NpcSetPoint.h"
#include "std/vector.h"

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

// Point of the scene for the jumps. The names are descriptive.
struct JumpPoint {
    int mId;
    int mFirstSide;
    int mSecondSide;
};

static const char* const sDamageSphereNodes[3] = {"head", "waist", "spine"};

// Nodes and radius of one capsule. The names are descriptive.
struct CapsuleNode {
    const char* mStart;
    const char* mEnd;
    float mRadius;
};

static const CapsuleNode sCapsuleNodes[5] = {
    {"neck", "ef_eye", 8.0f},
    {"rightleg", "rightfoot", 8.0f},
    {"leftleg", "leftfoot", 8.0f},
    {"rightmiddle1", "rightforearm", 8.0f},
    {"lefthand", "leftforearm", 8.0f},
};

static const JumpPoint sJumpPoints[10] = {
    {601, 1, 0}, {606, 0, 1}, {602, 1, 0}, {607, 0, 1}, {603, 1, 0},
    {608, 0, 1}, {604, 1, 0}, {609, 0, 1}, {605, 1, 0}, {610, 0, 1},
};

static float sTurnMax = atn::math::DegreeToRadian(50.0f);

inline void LastCocoonQuadruped::ResetAction(int action) {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetLocalFlag(140, 0);
    }
    mActionMode = action;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void LastCocoonQuadruped::SetMotion(int motionNo, float blend, int loop) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, blend, loop, 0, 0.1f, 1);
}

inline void LastCocoonQuadruped::StartHold() {
    ResetAction(ACTION_MODE_HOLD);
    SetMotion(MOTION_ID::CH_SK03B, 0.0f, 1);
    mHoldHitCount = 0;
    atn::eff::nbEffGroup(this, 1000);
    atn::EffectManager::instance_->PlayEfp(mBs043aEfp, &mModel, 1.0f);
}

inline void LastCocoonQuadruped::StartHoldEnd() {
    ResetAction(ACTION_MODE_HOLD_END);
    SetMotion(MOTION_ID::CH_SK03D, 0.0f, 0);
    if (mHoldChara != 0) {
        mHoldChara->StartMatHoldRelease();
        mHoldChara = 0;
    }
    atn::EffectManager::instance_->GroupClear(this, 1000, 0);
}

inline void LastCocoonQuadruped::StartShootFromGimmick() {
    ResetAction(ACTION_MODE_SHOOT_FROM_GIMMICK);
    SetMotion(MOTION_ID::CH_SK02B, 0.0f, 1);
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetLocalFlag(140, mGimmickNo);
    }
    mHitBySwordThrow = 0;
}

inline void LastCocoonQuadruped::StartDiveAttack(CharaTask* target) {
    ResetAction(ACTION_MODE_DIVE_ATTACK);
    SetMotion(MOTION_ID::CH_SK02C, 0.0f, 0);
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetLocalFlag(140, 0);
    }
    mDiveTarget = target;
    float rate = 1.0f / 20.0f;
    mFrameMove = target->GetPosition() - mPosition;
    mFrameMove.y = -140.0f;
    mFrameMove *= rate;
}

inline void LastCocoonQuadruped::StartFall() {
    ResetAction(ACTION_MODE_FALL);
    SetMotion(MOTION_ID::CH_SK01C, 0.0f, 0);
    atn::Vector3 direction(0.0f, -140.0f, 40.0f);
    direction.Transform(atn::RotMatrixY(mRotation.y));
    mFrameMove = direction / 45.0f;
    direction.y = 0.0f;
    direction.Normalize();
    mRotation = atn::GetRotationFromDirection(direction);
    mPiyoEfpOn = 0;
}

LastCocoonQuadruped::LastCocoonQuadruped(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mActionState(0), mActionTimer(0), mMoveState(MOVE_STATE_NORMAL),
      mEscapeCount(0),
      mUnk14CC(0), mEscapePosition(0.0f, 0.0f, 0.0f), mEscapeRotation(0.0f, 0.0f, 0.0f), mRoarDone(0), mVictim(0),
      mCatchCount(1), mHoldChara(0), mHoldHitCount(0), mGimmickPosition(0.0f, 0.0f, 0.0f), mFrameMove(0.0f, 0.0f, 0.0f),
      mDiveTarget(0), mBodyTurn(0.0f, 0.0f, 0.0f), mPiyoEfpOn(0), mCameraActive(0), mDebugDisp(0) {
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_last_cocoon.csv");
    Event::String text(point->mUserData);
    Tokenizer tokens(text, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        }
    }
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mBs042aEfp.LoadRequest("ef_bs042a.efp");
    mBs043aEfp.LoadRequest("ef_bs043a.efp");
    mSk043c01Eff.LoadRequest("ef_sk043c_01.eff");
    mSk043aEfp.LoadRequest("ef_sk043a.efp");
    mSk043g01Eff.LoadRequest("ef_sk043g_01.eff");
    mSk043g02Eff.LoadRequest("ef_sk043g_02.eff");
    mUseHateLinePosition = 1;
}

bool LastCocoonQuadruped::Query() {
    if (!IsLoading() && !mParamFile.IsLoading() && !mBs042aEfp.IsLoading() && !mBs043aEfp.IsLoading() &&
        !mSk043c01Eff.IsLoading() && !mSk043aEfp.IsLoading() && !mSk043g01Eff.IsLoading() &&
        !mSk043g02Eff.IsLoading()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        atn::MindowsFolder* folder = mMindows.CreateFolder("LastCocoonQuadruped");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0) {
            if (GameTask::instance_->GetCurrentScene() != 0) {
                // Nothing is read from the file.
                atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
                do {
                    csv.GetNextCell();
                } while (csv.NextLine());
            }
        }
        mTurnRate = 0.125f;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
        for (int i = 0; i < 5; i++) {
            mCapsules[i].SetOwner(this);
            mCapsules[i].SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
            mCapsules[i].ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
        }
        mCharaFlags |= CHARA_FLAG_PASS_WALLS;
        mDeathCapsule.SetAttributeFlags(atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliAttribute::FLAG_PASS_SIGHT |
                                   atn::ColliAttribute::FLAG_PASS_ENEMY);
        mDeathCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mDeathCapsule.SetFlags(atn::ColliBase::FLAG_CHARA);
        mDeathCapsule.SetOwner(this);
        mModel.SetNodeCallback(boost::bind(&LastCocoonQuadruped::NodeCallback, this, _1, _2));
        mModel.AddCallbackNode("neck");
        mModel.AddCallbackNode("waist");
        mModel.AddCallbackNode("spine");
        atn::Vector3 range((float)M_PI / 4, (float)M_PI / 5, 0.0f);
        mSightControl.SetMaxAngle(range);
        return true;
    }
    return false;
}

void LastCocoonQuadruped::Execute() {
    SelectTarget();
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else {
        if (mMoveState == MOVE_STATE_NORMAL && mActionMode != ACTION_MODE_DEATH && mActionMode != ACTION_MODE_ESCAPE) {
            int count = 0;
            atn::Vector3 escapePosition;
            float escapeRotation;
            if (FindEscapePosition(&count, &escapePosition, &escapeRotation)) {
                mEscapeCount++;
                if (mEscapeCount > 5) {
                    mEscapePosition = FindFarPoint(&mJumpPointId, 0, 1);
                    atn::Vector3 next = GetNextPoint(mJumpPointId, 0);
                    mEscapeRotation = atn::GetRotationFromDirection(next - mEscapePosition);
                    mMoveState = MOVE_STATE_JUMP;
                    mRoarDone = 0;
                    mJumpCount = (rand() % 3) * 2 + 4;
                    mEscapeCount = 0;
                } else {
                    mEscapePosition = escapePosition;
                    mEscapeRotation = mRotation;
                    mEscapeRotation.y = escapeRotation;
                }
                StartEscape();
            }
        }
        if (mTarget != 0) {
            bool isSightOff = false;
            switch (mActionMode) {
                case ACTION_MODE_DEATH:
                    UpdateDeath();
                    isSightOff = true;
                    break;
                case ACTION_MODE_NORMAL_ATTACK:
                    UpdateNormalAttack();
                    break;
                case ACTION_MODE_ESCAPE:
                    UpdateEscape();
                    break;
                case ACTION_MODE_ESCAPE_END:
                    UpdateEscapeEnd();
                    break;
                case ACTION_MODE_JUMP:
                    UpdateJump();
                    break;
                case ACTION_MODE_JUMP_BEFORE_CATCH:
                    UpdateJumpBeforeCatch();
                    break;
                case ACTION_MODE_CATCH:
                    UpdateCatch();
                    break;
                case ACTION_MODE_HOLD:
                    UpdateHold();
                    break;
                case ACTION_MODE_HOLD_END:
                    UpdateHoldEnd();
                    break;
                case ACTION_MODE_JUMP_ON_GIMMICK:
                    UpdateJumpOnGimmick();
                    break;
                case ACTION_MODE_SHOOT_FROM_GIMMICK:
                    UpdateShootFromGimmick();
                    break;
                case ACTION_MODE_DIVE_ATTACK:
                    UpdateDiveAttack();
                    break;
                case ACTION_MODE_FALL:
                    UpdateFall();
                    isSightOff = true;
                    break;
                case ACTION_MODE_ROAR:
                    UpdateRoar();
                    break;
                default:
                    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                        SelectAction();
                    }
                    if (mActionMode == ACTION_MODE_NORMAL) {
                        UpdateNormal();
                    }
                    break;
            }
            mSightEnabled = 0;
            if (isSightOff) {
                mSightControl.ClearTarget(0.3f);
            } else {
                mSightControl.SetTargetNode(mTarget->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
            }
            MapTask* map = GameTask::Order()->GetCurrentMap();
            GameCamera& camera = GameTask::Order()->GetCamera();
            switch (mActionMode) {
                case ACTION_MODE_DEATH:
                    if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK04A) {
                        if (map->GetCameraId() != 0) {
                            map->SetCameraId(0, 15, -1, 0);
                            map->SetDefaultCameraId(0);
                        }
                    } else {
                        atn::Vector3 target = mModel.GetNodeMatrix("spine1")->GetTranslation();
                        if (mCameraActive == 0) {
                            camera.SetTargetChara(this);
                            camera.StartAttention(target, false, 0.0f);
                            mCameraActive = 1;
                        } else {
                            camera.SetTargetChara(this);
                            camera.GetAttention().mPosition = target;
                        }
                        if (map->GetCameraId() != 2) {
                            map->SetCameraId(2, 150, -1, 0);
                            map->SetDefaultCameraId(2);
                        }
                    }
                    break;
                case ACTION_MODE_JUMP_ON_GIMMICK:
                case ACTION_MODE_SHOOT_FROM_GIMMICK:
                    if (map->GetCameraId() != 2) {
                        map->SetCameraId(2, 30, -1, 0);
                        map->SetDefaultCameraId(2);
                    }
                    break;
                case ACTION_MODE_DIVE_ATTACK:
                    if (map->GetCameraId() != 0) {
                        map->SetCameraId(0, 30, -1, 0);
                        map->SetDefaultCameraId(0);
                    }
                    break;
                case ACTION_MODE_FALL:
                    if (map->GetCameraId() != 0) {
                        map->SetCameraId(0, 60, -1, 0);
                        map->SetDefaultCameraId(0);
                    }
                    break;
                default:
                    if (map->GetCameraId() != 0) {
                        map->SetCameraId(0, 15, -1, 0);
                        map->SetDefaultCameraId(0);
                    }
                    break;
            }
        }
    }
    mBodyTurn.y *= 0.8f;
    float angle = rotation.y + mBodyTurn.y - mRotation.y;
    if (atn::Abs(angle) > sTurnMax) {
        angle = sTurnMax * (angle / atn::Abs(angle));
    }
    mBodyTurn.y = angle;
    UpdateStatus();
    Update();
    atn::Vector3 center(0.0f, 0.0f, 0.0f);
    mHoldMatrix = mModel.GetMatrix();
    center += mHoldMatrix.GetTranslation();
    mHoldMatrix.ClearTranslation();
    mHoldMatrix.PreMultiply(atn::RotMatrixY((float)M_PI));
    mHoldMatrix.SetTranslation(center);
    mHateLinePosition = mModel.GetNodeMatrix("neck")->GetTranslation();
    mHateLineRadius = 5.0f;
}

void LastCocoonQuadruped::Draw() {
    DrawRegister();
}

void LastCocoonQuadruped::Damaged(AttackInfo& info, int unused) {
    if (mMoveState == MOVE_STATE_TO_ESCAPE_POINT) {
        return;
    }
    if (mActionMode == ACTION_MODE_ESCAPE) {
        return;
    }
    if (mMoveState == MOVE_STATE_JUMP_ON_GIMMICK || mMoveState == MOVE_STATE_JUMP ||
        mActionMode == ACTION_MODE_DIVE_ATTACK ||
        mActionMode == ACTION_MODE_FALL || mActionMode == ACTION_MODE_ROAR) {
        info.mForce *= 0.0f;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void LastCocoonQuadruped::DamagedSub(AttackInfo& info) {
    bool isReleased = false;
    if (mActionMode == ACTION_MODE_HOLD) {
        mHoldHitCount++;
        if (mHoldHitCount > 3) {
            isReleased = true;
        }
    }
    if (isReleased) {
        StartHoldEnd();
    }
    if (info.mSkill->mId == db::SKILL_ID_LAST_COCOON_QUADRUPED_SWORD_THROW) {
        mHitBySwordThrow = 1;
    }
    if (mStatus.GetHPRate() < 0.5f) {
        mMoveState = MOVE_STATE_TO_ESCAPE_POINT;
        const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(600);
        if (point != 0) {
            mEscapePosition = point->mPosition;
            mEscapeRotation = atn::Vector3(0.0f, point->mRotationY, 0.0f);
            StartEscape();
        } else {
            StartDeath();
        }
    }
}

atn::Vector3 LastCocoonQuadruped::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    position = mDamageSpheres[0].mPosition;
    return position;
}

void LastCocoonQuadruped::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = 1.5f * mCollisionRadius;
    for (int i = 0; i < 3; i++) {
        sphere.mPosition = mModel.GetNodeMatrix(sDamageSphereNodes[i])->GetTranslation();
        mDamageSpheres.push_back(sphere);
    }
    mHasBodyDamageSphere = 0;
}

void LastCocoonQuadruped::UpdateDamageSphere() {
    if (!mDamageSpheres.empty()) {
        for (int i = 0; i < 3; i++) {
            mDamageSpheres[i].mPosition = mModel.GetNodeMatrix(sDamageSphereNodes[i])->GetTranslation();
            if (i == 1) {
                mDamageSpheres[i].mRadius = 10.0f;
            } else if (i == 2) {
                mDamageSpheres[i].mPosition = (mDamageSpheres[0].mPosition + mDamageSpheres[1].mPosition) * 0.5f;
                mDamageSpheres[i].mRadius = 17.0f;
            }
        }
    }
}

void LastCocoonQuadruped::UpdateCollision() {
    mColliSphere.mRadius = 1.5f * mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    float radius = mCollisionRadius;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += MAX(mCollisionHeight - 2.0f * radius, 1.0f);
    mColliCapsule.Set(start, end, radius);
    for (int i = 0; i < 5; i++) {
        float capsuleRadius = sCapsuleNodes[i].mRadius;
        start = mModel.GetNodeMatrix(sCapsuleNodes[i].mStart)->GetTranslation();
        end = mModel.GetNodeMatrix(sCapsuleNodes[i].mEnd)->GetTranslation();
        mCapsules[i].Set(start, end, capsuleRadius);
    }
    radius = 50.0f;
    start = mPosition;
    end = start;
    end.y += 100.0f;
    mDeathCapsule.Set(start, end, radius);
}

void LastCocoonQuadruped::SelectTarget() {
    if (mActionMode == ACTION_MODE_JUMP_BEFORE_CATCH || mActionMode == ACTION_MODE_CATCH) {
        mAIData.mPrevTarget = mAIData.mTarget;
        mTargetMode = TARGET_MODE_NONE;
        mTarget = mVictim;
        mAIData.mTarget = mTarget;
    } else if (mActionMode == ACTION_MODE_HOLD) {
        mAIData.mPrevTarget = mAIData.mTarget;
        mTargetMode = TARGET_MODE_NONE;
        mTarget = mHoldChara;
        mAIData.mTarget = mTarget;
    } else if (mActionMode == ACTION_MODE_DIVE_ATTACK) {
        mAIData.mPrevTarget = mAIData.mTarget;
        mTargetMode = TARGET_MODE_NONE;
        mTarget = mDiveTarget;
        mAIData.mTarget = mTarget;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTarget = mAIData.mTarget;
    }
}

void LastCocoonQuadruped::UpdateMove() {
    float speed = 0.0f;
    float moveSpeed = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_NONE || mCtrlMode == CONTROL_MODE_LOCK || mCtrlMode == CONTROL_MODE_MOTION ||
        mRemote) {
        rotation = mRotation;
    } else if (mCtrlMode == CONTROL_MODE_PLAYER) {
        rotation = mRotation;
    } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 direction = mPointMove.GetMoveVector();
        speed = direction.GetLength();
        if (speed > 0.0001f) {
            rotation = atn::GetRotationFromDirection(direction.GetNormalize());
        } else {
            rotation = mRotation;
        }
    } else if (mCtrlMode == CONTROL_MODE_ACTION) {
        if (mMoveState == MOVE_STATE_NORMAL) {
            atn::Vector3 direction = mTarget->GetPosition() - mPosition;
            float distance = direction.GetLength();
            if (distance < 0.00001f) {
                rotation = mRotation;
                speed = 0.0f;
            } else {
                direction.Normalize();
                if (distance < 30.0f) {
                    speed = 0.0f;
                    float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction).y - mRotation.y);
                    if (atn::Abs(angle) >= atn::math::DegreeToRadian(75.0f)) {
                        StartTurnQuadruped(angle);
                        return;
                    }
                } else {
                    speed = 0.6f;
                    atn::Vector3 difference = mAIData.GetTargetPosition(0) - mPosition;
                    rotation = atn::GetRotationFromDirection(difference);
                    rotation.y -= atn::math::DegreeToRadian(9.0f);
                }
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    TurnAndMove(speed, rotation, moveSpeed, 1);
}

void LastCocoonQuadruped::TurnAndMove(float speed, const atn::Vector3& rotation, float moveSpeed, int ignoreChara) {
    atn::Vector3 position = mPosition;
    atn::Vector3 newRotation = mRotation;
    float angle = atn::NormalizeAngle(rotation.y - newRotation.y);
    float step = atn::RenderConfig::instance_->GetFrameStep();
    moveSpeed *= step;
    float y = newRotation.y;
    float rate = fabsf(angle / (float)M_PI);
    rate *= 0.75f;
    float turnSpeed = mTurnRate;
    turnSpeed *= 1.0f + rate;
    float rotationSpeed = angle * turnSpeed;
    y += rotationSpeed;
    newRotation.y = y;
    mInertia *= 0.85f;
    if (mInertia < 0.001f) {
        mInertia = 0.0f;
    }
    if (speed > 1.0f) {
        speed = 1.0f;
    }
    if (speed > 0.4f) {
        speed = (speed - 0.4f) / 0.6f;
        speed *= moveSpeed;
        float limit = 0.25f;
        if (mInertia < 0.5f) {
            limit = 0.0f;
        }
        float rate = fabsf(angle / (float)M_PI) - limit;
        if (rate < 0.0f) {
            rate = 0.0f;
        }
        rate /= 1.0f - limit;
        speed *= 1.0f - 1.5f * rate;
        if (speed < 0.0f) {
            speed = 0.0f;
        }
    } else {
        speed = 0.0f;
    }
    mTurnTwist += 0.25f * (0.7f * angle) - 0.4f * mTurnTwist;
    if (fabsf(mTurnTwist) < 0.001f) {
        mTurnTwist = 0.0f;
    }
    mInertia += 0.26f * speed - 0.125f * mInertia;
    ControlMotion();
    mVelocity.x *= 0.3f;
    mVelocity.z *= 0.3f;

    atn::Vector3 velocity;
    velocity.x = mInertia * sinf(newRotation.y);
    velocity.y = 0.0f;
    velocity.z = mInertia * cosf(newRotation.y);
    velocity *= step;
    if (mInertia > 1.0f) {
        velocity *= 2.0f;
    }
    if (!mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY)) {
        mVelocity.y += step * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    }
    velocity += mPushVelocity;
    mPushVelocity *= 0.8f;
    mPushVelocity.y = 0.0f;
    if (mPushVelocity.GetLength() < 0.1f) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    velocity += mVelocity;
    if (velocity.y < -6.0f) {
        velocity.y = -6.0f;
    }

    atn::Vector3 oldPosition = position;
    atn::ColliResult entry;
    int rotate = 1;  // never changed
    atn::Sphere sphere = GetColliSphere(position);
    unsigned int mask = ignoreChara != 0 ? 0x80000000 : 0;
    if (mType == TYPE_PLAYER) {
        mask |= atn::ColliAttribute::FLAG_PASS_PLAYER;
    } else if (mType == TYPE_FRIEND) {
        mask |= atn::ColliAttribute::FLAG_PASS_FRIEND;
    } else if (mType == TYPE_ENEMY) {
        mask |= atn::ColliAttribute::FLAG_PASS_ENEMY;
    }
    int hit =
        atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, velocity, sphere.mRadius, mask, &mColliCapsule,
                                                 0);
    position = entry.mPosition;
    position -= mColliOffset;
    position.y -= sphere.mRadius;
    if (hit && oldPosition.y - position.y < 0.95f * -velocity.y) {
        velocity.y = 0.0f;
    }

    atn::Vector3 move = velocity + (position - oldPosition);
    float turn = 0.0f;
    if (move.GetSquareLength() > 0.001f && speed > 0.001f) {
        turn = atn::NormalizeAngle(atn::GetRotationFromDirection(move.GetNormalize()).y - mRotation.y);
    }
    turn *= 2.0f;
    mLeanTwist = MAX(MIN(mLeanTwist - 0.5f * turn, (float)M_PI / 3), -(float)M_PI / 3);
    mLeanTwist *= 0.9f;
    if ((mCharaFlags & CHARA_FLAG_ABOVE_ZERO) == CHARA_FLAG_ABOVE_ZERO && position.y < 0.0f) {
        position.y = 0.0f;
    }
    mPosition = position;
    if (rotate) {
        mRotation = newRotation;
    }
    mVelocity = velocity;
    mVelocity.x /= step;
    mVelocity.z /= step;
}

void LastCocoonQuadruped::ControlMotion() {
    if (mCrouch) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl && !mControl->EnableControlMotion()) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_MOTION || mRemote) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_AI && mAIData.mActMode >= CharaAIData::ACT_MOTION_1 &&
        mAIData.mActMode <= CharaAIData::ACT_MOTION_3 && !mAIData.mActEndFlg) {
        return;
    }
    float step = atn::RenderConfig::instance_->GetFrameStep();
    const atn::Motion* walkMotion = mModel.GetMotion(mBaseMotions[BASE_MOTION_WALK]);
    float walkEnd = walkMotion != 0 ? walkMotion->GetLastFrame() : 30.0f;
    if (0.0f == walkEnd) {
        walkEnd = 30.0f;
    }
    const atn::Motion* runMotion = mModel.GetMotion(mBaseMotions[BASE_MOTION_RUN]);
    float runEnd = runMotion != 0 ? runMotion->GetLastFrame() : 30.0f;
    if (0.0f == runEnd) {
        runEnd = 30.0f;
    }
    float walk = mMotionSpeeds.x;
    float run = mMotionSpeeds.z;
    float speed = mInertia / step;
    float rate;
    float walkSpeed;
    float runSpeed;
    if (speed < walk) {
        rate = speed / walk;
        walkSpeed = 1.0f;
        runSpeed = 0.0f;
    } else if (speed < run) {
        rate = 1.0f;
        walkSpeed = 1.0f + (speed - walk) / (run - walk);
        runSpeed = 0.0f;
    } else {
        rate = 2.0f;
        walkSpeed = 0.0f;
        runSpeed = 0.1f * (speed / run - 1.0f) + 1.0f;
    }
    if ((atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength() > 62500.0f) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        if (rate < 0.5f) {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WAIT], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else if (rate < 1.5f) {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WALK], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, walkSpeed);
        } else {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_RUN], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, runSpeed);
        }
    } else {
        mModel.SetActiveSetNum(3);
        float idleBlend = 1.0f - rate;
        if (idleBlend < 0.0f) {
            idleBlend = 0.0f;
        } else if (idleBlend > 1.0f) {
            idleBlend = 1.0f;
        }
        mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WAIT], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotionWeight(0, idleBlend);

        float walkBlend = 1.0f - fabsf(1.0f - rate);
        if (walkBlend < 0.0f) {
            walkBlend = 0.0f;
        } else if (walkBlend > 1.0f) {
            walkBlend = 1.0f;
        }
        mModel.SetMotion(1, mBaseMotions[BASE_MOTION_WALK], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(1, walkSpeed);
        mModel.SetMotionWeight(1, walkBlend);

        float runBlend = rate - 1.0f;
        if (runBlend < 0.0f) {
            runBlend = 0.0f;
        } else if (runBlend > 1.0f) {
            runBlend = 1.0f;
        }
        mModel.SetMotion(2, mBaseMotions[BASE_MOTION_RUN], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(2, runSpeed);
        mModel.SetMotionWeight(2, runBlend);
    }
}

void LastCocoonQuadruped::NodeCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node) {
    if (mSightControl.TurnNode(matrix, node)) {
        return;
    }
    const char* name = node.mName;
    if (strcmp(name, "neck") == 0) {
        if (mMainArms == 0) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            atn::Matrix3x4 rotation = atn::RotMatrixZ(mTurnTwist - 0.7f * mLeanTwist);
            matrix->PreMultiply(rotation);
            matrix->SetTranslation(translation);
        }
    } else if (strcmp(name, "waist") == 0) {
        if (mCtrlMode != CONTROL_MODE_EVENT) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            atn::Matrix3x4 rotation = atn::EulerMatrix(mBodyTurn.y, 0.0f, 0.1f * mBodyTurn.y);
            matrix->PreMultiply(rotation);
            matrix->SetTranslation(translation);
        }
    } else if (strcmp(name, "spine") == 0) {
        if (mCtrlMode != CONTROL_MODE_EVENT) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            atn::Matrix3x4 rotation = atn::EulerMatrix(0.0f, 0.0f, 0.3f * mBodyTurn.y);
            matrix->PreMultiply(rotation);
            matrix->SetTranslation(translation);
        }
    }
}

void LastCocoonQuadruped::SelectAction() {
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 target = mTarget->GetPosition();
    atn::Vector3 difference = target - mPosition;
    float distance = difference.GetLength();
    if (mMoveState == MOVE_STATE_NORMAL) {
        if (mActionTimer > 60 && distance < 35.0f) {
            StartNormalAttack();
        }
    } else if (mMoveState == MOVE_STATE_JUMP) {
        if (mRoarDone == 0) {
            StartRoar();
            mRoarDone = 1;
        } else {
            bool isJump = true;
            if (mJumpCount <= 0) {
                bool isFound = false;
                atn::Vector3 position;
                int no = 0;
                if (mCatchCount >= 0) {
                    for (GimmickCommon* gimmick = GimmickManager::Order()->GetHead(); gimmick != 0;
                         gimmick = gimmick->GetNext()) {
                        if (gimmick->GetId() == 1109 && gimmick->IsDamageable()) {
                            position = gimmick->GetPosition();
                            no = gimmick->GetNo();
                            atn::Vector3 direction = position - mPosition;
                            float length = direction.GetLength();
                            float angle = atn::NormalizeDegree(atn::RadToDeg(
                                atn::GetRotationFromDirection(direction.GetNormalize()).y - GetRotation().y));
                            if (atn::Abs(angle) <= 360.0f && length < 100.0f) {  // the angle is always smaller
                                isFound = true;
                                break;
                            }
                        }
                    }
                }
                if (isFound) {
                    mCatchCount = 0;
                    mMoveState = MOVE_STATE_JUMP_ON_GIMMICK;
                    StartJumpOnGimmick(no, position);
                    isJump = false;
                } else if (mJumpCount < -2) {
                    mCatchCount++;
                    mMoveState = MOVE_STATE_CHASE;
                    mVictim = mTarget;
                    MakePath(&mJumpCurve, mJumpPointId, &mJumpPointId, 1);
                    StartJumpBeforeCatch();
                    isJump = false;
                }
            }
            if (isJump) {
                mJumpCount--;
                MakePath(&mJumpCurve, mJumpPointId, &mJumpPointId, 0);
                StartJump();
            }
        }
    } else if (mMoveState == MOVE_STATE_CHASE) {
        if (mVictim == 0 || !mVictim->IsLiving()) {
            mMoveState = MOVE_STATE_NORMAL;
            StartNormal();
        }
        // BUG: goes on after StartNormal, also when mVictim is 0.
        atn::Vector3 direction = mVictim->GetPosition() - mPosition;
        float length = difference.GetLength();  // to mTarget, not to mVictim
        float angle = atn::NormalizeDegree(
            atn::RadToDeg(atn::GetRotationFromDirection(direction.GetNormalize()).y - GetRotation().y));
        if (atn::Abs(angle) <= 45.0f && length < 100.0f) {
            atn::Vector3 start = mPosition;
            start.y += 10.0f;
            atn::Vector3 end = target;
            end.y += 10.0f;
            if (atn::ColliList::GetInstance()->FindSegmentHitPosition(0, start, end,
                                                                      atn::ColliAttribute::FLAG_PASS_ENEMY |
                                                                      atn::ColliList::QUERY_NO_CHARA, &mColliCapsule,
                                                                      0) == 0) {
                mMoveState = MOVE_STATE_CATCH;
                StartCatch();
            }
        }
    } else if (mMoveState == MOVE_STATE_CATCH) {
        mMoveState = MOVE_STATE_NORMAL;
        mHoldChara = 0;
    } else if (mMoveState == MOVE_STATE_JUMP_ON_GIMMICK) {
        mMoveState = MOVE_STATE_NORMAL;
    } else if (mMoveState == MOVE_STATE_TO_ESCAPE_POINT) {
        StartDeath();
    }
}

void LastCocoonQuadruped::UpdateNormal() {
    if (mMoveState == MOVE_STATE_CHASE && (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE)) {
        MoveToChara(mVictim, -1.0f, 0);
    }
    UpdateMove();
}

void LastCocoonQuadruped::UpdateDeath() {
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK04A) {
        if (atn::Abs(mModel.GetMotionFrame(0) - 3.0f) < FLT_EPSILON) {
            GameTask::instance_->SetShake(60, 0.3f, 0.3f);
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            SetMotion(MOTION_ID::CH_SK05A, 0.0f, 0);
            GameTask::instance_->SetShake(180, 0.1f, 0.1f);
            atn::SE::Play("SE_EM206_027", mPosition, 1.0f, 0, -1);
        }
    } else {
        if (atn::Abs(mModel.GetMotionFrame(0) - 50.0f) < FLT_EPSILON) {
            GameTask::instance_->SetLocalFlag(91, 1);
        } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mInactive = 1;
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            for (int i = 0; i < 5; i++) {
                mCapsules[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            }
            mDeathCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mDeadDone = 1;
            Deactivate();
            for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                if (enemy->GetCharaIdTable()->mSpecialType == SpecialEnemyBase::TYPE_LAST_COCOON_IMAGO) {
                    atn::Vector3 front(0.0f, 0.0f, 1.0f);
                    front.Transform(atn::RotMatrixY(mRotation.y));
                    enemy->StartAppear(mPosition, front);
                }
            }
        }
    }
}

// Removed by the linker. Reconstructed from the texts "ef_eye" and "" at 0x8075526B, after LastCocoonImago::UpdateDown;
// the name and body are not proven.
void LastCocoonQuadruped::ControlThrust() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Vector3 difference = mModel.GetNodeMatrix("ef_eye")->GetTranslation() - player->GetPosition();
    if (difference.GetLengthXZ() < 30.0f && Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) != 0) {
        player->SetProgramControl(
            new (MEMORY_TAG_3, "", "", 0) chr::ControlThrustForCocoon(player, this, db::SKILL_ID_THRUST_LAST_COCOON));
    }
}

void LastCocoonQuadruped::UpdateNormalAttack() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartNormal();
        return;
    }
    if (mModel.GetMotionFrame(0) < 20.0f) {
        atn::Vector3 direction = mTarget->GetPosition() - mPosition;
        float angle = atn::NormalizeDegree(
            atn::RadToDeg(atn::GetRotationFromDirection(direction.GetNormalize()).y - mRotation.y));
        // BUG: the limit is in radians, the angle in degrees.
        float absAngle = atn::Abs(angle);
        if (absAngle > atn::math::DegreeToRadian(2.0f)) {
            angle = angle / absAngle * atn::math::DegreeToRadian(2.0f);
        }
        mRotation.y += angle;
    }
    if (mModel.GetMotionFrame(0) >= 19.0f && mModel.GetMotionFrame(0) <= 26.0f) {
        CalcBaseMatrix();
        BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_LAST_COCOON_QUADRUPED_ATTACK), mHitId, 0.0f,
                                      30, -1);
    }
}

void LastCocoonQuadruped::UpdateEscape() {
    if (mModel.GetMotionFrame(0) >= 5.0f) {
        ResetAction(ACTION_MODE_ESCAPE_END);
        SetMotion(MOTION_ID::CH_SK01B, 1.0f, 0);
        atn::ColliResult entry;
        mPosition = mEscapePosition;
        atn::Vector3 down(0.0f, -1000.0f, 0.0f);
        if (atn::ColliList::instance_->FindSegmentHit(&entry, mEscapePosition, down + mEscapePosition,
                                                      atn::ColliList::QUERY_ONLY_TREE, &mColliCapsule, 0)) {
            mPosition = entry.mPosition;
        }
        mRotation = mEscapeRotation;
        atn::EffectManager::instance_->GroupClear(this, 101, 1);
    }
}

void LastCocoonQuadruped::UpdateEscapeEnd() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (mMoveState == MOVE_STATE_JUMP || mMoveState == MOVE_STATE_TO_ESCAPE_POINT) {
            StartNormal();
        } else {
            StartNormalAttack();
        }
    }
}

void LastCocoonQuadruped::UpdateJump() {
    if (mActionTimer >= 45) {
        StartNormal();
        return;
    }
    mPosition = mJumpCurve.GetPosition(1.0f / 45.0f * mActionTimer);
    atn::Vector3 previous = mJumpCurve.GetPosition(1.0f / 45.0f * (mActionTimer - 1));
    mRotation = atn::GetRotationFromDirection(mPosition - previous);
    CalcBaseMatrix();
    const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_COCOON_QUADRUPED_ATTACK);
    BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
    if (mDebugDisp != 0) {
        atn::DrawHelper::instance_->DrawLineSphere(mPosition, mStatus.mBaseParam.mRange + skill->mEffect.mRange, 0.0f,
                                                   0xFFFF0000);
    }
}

void LastCocoonQuadruped::UpdateJumpBeforeCatch() {
    if (mActionTimer >= 33) {
        StartNormal();
        return;
    }
    mPosition = mJumpCurve.GetPosition(1.0f / 45.0f * mActionTimer);
    atn::Vector3 previous = mJumpCurve.GetPosition(1.0f / 45.0f * (mActionTimer - 1));
    mRotation = atn::GetRotationFromDirection(mPosition - previous);
    CalcBaseMatrix();
    const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_COCOON_QUADRUPED_ATTACK);
    BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
    if (mDebugDisp != 0) {
        atn::DrawHelper::instance_->DrawLineSphere(mPosition, mStatus.mBaseParam.mRange + skill->mEffect.mRange, 0.0f,
                                                   0xFFFF0000);
    }
}

void LastCocoonQuadruped::UpdateCatch() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (mHoldChara != 0) {
            StartHold();
        } else {
            StartNormal();
        }
        return;
    }
    if (mActionTimer < 24) {
        atn::ColliResult entry;
        atn::Vector3 move = mMoveVector;
        move.y += -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
        atn::ColliResult wallEntry;  // not used
        atn::Sphere sphere = GetColliSphere(mPosition);
        sphere.mRadius += 30.0f;
        sphere.mCenter.y += 30.0f;
        atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius,
                                                 atn::ColliAttribute::FLAG_PASS_ENEMY | atn::ColliList::QUERY_NO_CHARA,
                                                 &mColliCapsule, 0);
        mPosition = entry.mPosition;
        mPosition -= mColliOffset;
        mPosition.y -= sphere.mRadius;
    } else if (mActionTimer == 24) {
        CalcBaseMatrix();
        mHoldChara = 0;
        float rotationY = mRotation.y;
        int hitId = BattleTask::instance_->GetHitId();
        BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_LAST_COCOON_QUADRUPED_LANDING), hitId,
                                      rotationY, 30, -1);
    } else {
        atn::ColliResult entry;
        atn::Vector3 move(0.0f, -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate), 1.0f);
        move.Transform(atn::EulerMatrix(mRotation));
        atn::ColliResult wallEntry;  // not used
        atn::Sphere sphere = GetColliSphere(mPosition);
        sphere.mRadius += 30.0f;
        sphere.mCenter.y += 30.0f;
        atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius,
                                                 atn::ColliAttribute::FLAG_PASS_ENEMY | atn::ColliList::QUERY_NO_CHARA,
                                                 &mColliCapsule, 0);
        mPosition = entry.mPosition;
        mPosition -= mColliOffset;
        mPosition.y -= sphere.mRadius;
    }
}

void LastCocoonQuadruped::UpdateHold() {
    if (mHoldChara == 0 || mHoldChara->GetCtrlModeSub() != CTRL_SUB_MAT_HOLD) {
        StartHoldEnd();
    } else if (mActionTimer % 30 == 0) {
        float amount = 50.0f;
        Battle::ApplyResult result;
        result.mAmount = amount;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        mHoldChara->GetStatus()->ApplyDamage(result.mAmount, 0, 0);
        BattleTask::instance_->PopupDamage(result, mHoldChara->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f), this,
                                           mHoldChara, 0, 0);
        result.mAmount /= -1;
        atn::Vector3 position = GetDamageSphere(0)->mPosition;
        position += atn::Vector3(0.0f, 15.0f, 0.0f);
        mStatus.ApplyDamage(result.mAmount, 0, 0);
        BattleTask::instance_->PopupDamage(result, position, this, this, 0, 0);
    }
}

void LastCocoonQuadruped::UpdateHoldEnd() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartNormal();
    }
}

void LastCocoonQuadruped::UpdateJumpOnGimmick() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartShootFromGimmick();
    } else if (mModel.GetMotionFrame(0) <= 30.0f) {
        atn::Vector3 move;
        move = mFrameMove;
        bool isMoving = mModel.GetMotionFrame(0) <= 5.0f;
        if (!isMoving) {
            move.z = 0.0f;
            move.x = 0.0f;
        }
        mPosition += move;
        if (mModel.GetMotionFrame(0) > 20.0f) {
            const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(600);
            if (point != 0) {
                atn::Vector3 direction = point->mPosition - mPosition;
                float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction).y - mRotation.y);
                mRotation.y += 0.3f * angle;
            }
        } else {
            mRotation.y = atn::GetRotationFromDirection(mFrameMove).y;
        }
    }
}

void LastCocoonQuadruped::UpdateShootFromGimmick() {
    GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(1109, mGimmickNo);
    if (gimmick->IsDamageable() == 0 || mHitBySwordThrow != 0) {
        if (mHitBySwordThrow != 0 && gimmick->IsDamageable() != 0) {
            gmk::ScriptParam param(4);
            gimmick->ScriptTrigger(&param);
        }
        mModel.ClearMotion(3, 1.0f);
        StartFall();
        return;
    }
    if (mActionState == 1) {
        if (mModel.GetMotionFrame(3) >= 10.0f) {
            mModel.SetMotionSpeed(3, 1.0f);
        }
        if (mModel.GetMotionFrame(3) >= 18.0f) {
            mActionState = 2;
            atn::Vector3 position = mPosition + atn::GetFront(mRotation) * 20.0f;
            atn::Vector3 target = mTarget->GetPosition();
            target.y += 5.0f;
            atn::Vector3 direction = target - position;
            float distance = direction.GetLength();
            direction.Normalize();
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_COCOON_QUADRUPED_SWORD_THROW);
            HomingParam homing;
            homing.mTarget = mTarget;
            homing.mTurnAngleMax = (float)M_PI / 25;
            homing.mStraightTime = 0.0f;
            homing.mHomingTime = distance / skill->mEffect.mBulletSpeed;
            BattleTask::instance_->Throw(this, skill, position, direction, &homing, Bullet::FLAG_GUARDABLE, 0, 0.0f,
                                         1.0f);
        }
    } else if (mActionState == 2) {
        if (mModel.GetMotionFrame(3) >= mModel.GetMotionEndFrame(3)) {
            mActionState = 0;
            mModel.ClearMotion(3, 1.0f);
        }
    } else if (mActionTimer > 1200) {
        StartDiveAttack(mTarget);
    } else if (mActionTimer % 120 == 0) {
        mModel.SetMotion(3, MOTION_ID::CH_ATS00, 0.0f, 0, 1, 0.1f, 1);
        mModel.SetMotionSpeed(3, 0.4f);
        mActionState = 1;
    }
    for (int i = 0; i < BattleTask::HOMING_BULLET_MAX; i++) {
        HomingBullet& bullet = BattleTask::instance_->mHomingBullet[i];
        if (bullet.IsUsed() && bullet.GetParam().mSkill != 0 &&
            bullet.GetParam().mSkill->mId == db::SKILL_ID_LAST_COCOON_QUADRUPED_SWORD_THROW &&
            bullet.GetOwner() != this) {
            bullet.AddFlags(Bullet::FLAG_PASS_WALLS);
        }
    }
}

void LastCocoonQuadruped::UpdateDiveAttack() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartNormal();
        return;
    }
    if (mModel.GetMotionFrame(0) <= 20.0f) {
        mPosition += mFrameMove;
    } else if (20.0f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) < 24.0f && mActionState == 0) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_COCOON_QUADRUPED_LANDING);
        BattleTask::Order()->Explode(this, skill, mHitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1,
                                       1.0f);
        mActionState = 1;
    }
    atn::Vector3 direction = mFrameMove;
    direction.y = 0.0f;
    direction.Normalize();
    mRotation = atn::GetRotationFromDirection(direction);
}

void LastCocoonQuadruped::UpdateFall() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartNormal();
        return;
    }
    if (mModel.GetMotionFrame(0) > 80.0f) {
        if (mPiyoEfpOn != 0) {
            BattleTask::instance_->StopPiyoEfp(&mModel);
            mPiyoEfpOn = 0;
        }
        mModel.SetMotionSpeed(0, 1.0f);
    } else if (mModel.GetMotionFrame(0) > 60.0f) {
        if (mPiyoEfpOn == 0) {
            BattleTask::instance_->PlayPiyoEfp(&mModel, &mModel);
            mPiyoEfpOn = 1;
        }
        mModel.SetMotionSpeed(0, 0.075f);
    } else if (mModel.GetMotionFrame(0) <= 10.0f) {
        // Nothing happens before the jump.
    } else if (10.0f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 55.0f) {
        mPosition += mFrameMove;
    }
}

void LastCocoonQuadruped::UpdateRoar() {
    if (atn::Abs(mModel.GetMotionFrame(0) - 3.0f) < FLT_EPSILON) {
        GameTask::instance_->SetShake(60, 0.3f, 0.3f);
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartNormal();
    }
}

void LastCocoonQuadruped::StartNormal() {
    ResetAction(ACTION_MODE_NORMAL);
    if (mPiyoEfpOn != 0) {
        BattleTask::instance_->StopPiyoEfp(&mModel);
        mPiyoEfpOn = 0;
    }
}

void LastCocoonQuadruped::StartDeath() {
    ResetAction(ACTION_MODE_DEATH);
    SetMotion(MOTION_ID::CH_SK04A, 0.0f, 0);
    mDeathCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    atn::SE::Play("SE_EM206_001", mPosition, 1.0f, 0, -1);
}

void LastCocoonQuadruped::StartNormalAttack() {
    ResetAction(ACTION_MODE_NORMAL_ATTACK);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS00, 0.0f, 0, 0, 0.1f, 1);
}

void LastCocoonQuadruped::StartEscape() {
    ResetAction(ACTION_MODE_ESCAPE);
    SetMotion(MOTION_ID::CH_SK01A, 0.0f, 0);
    atn::eff::nbEffGroup(this, 101);
    atn::EffectManager::instance_->PlayEfp(mBs042aEfp, &mModel, 1.0f);
}

void LastCocoonQuadruped::StartJump() {
    ResetAction(ACTION_MODE_JUMP);
    SetMotion(MOTION_ID::CH_RNS00, 0.0f, 1);
    mRotation = atn::GetRotationFromDirection(mJumpCurve.GetPosition(1.0f / 45.0f) - mJumpCurve.GetPosition(0.0f));
}

void LastCocoonQuadruped::StartJumpBeforeCatch() {
    ResetAction(ACTION_MODE_JUMP_BEFORE_CATCH);
    SetMotion(MOTION_ID::CH_RNS00, 0.0f, 1);
    mRotation = atn::GetRotationFromDirection(mJumpCurve.GetPosition(1.0f / 45.0f) - mJumpCurve.GetPosition(0.0f));
}

void LastCocoonQuadruped::StartCatch() {
    ResetAction(ACTION_MODE_CATCH);
    SetMotion(MOTION_ID::CH_SK03A, 0.0f, 0);
    mMoveGoal = mVictim->GetPosition();
    mMoveVector = mMoveGoal - mPosition;
    mMoveVector.y = 0.0f;
    mMoveVector *= 1.0f / 30.0f;
    mRotation = atn::GetRotationFromDirection(mMoveVector.GetNormalize());
}

void LastCocoonQuadruped::StartJumpOnGimmick(int no, atn::Vector3 position) {
    ResetAction(ACTION_MODE_JUMP_ON_GIMMICK);
    SetMotion(MOTION_ID::CH_SK02A, 0.0f, 0);
    mGimmickNo = no;
    mGimmickPosition = position;
    mFrameMove = (mGimmickPosition - mPosition) / 5.0f;
    mFrameMove.y = 140.0f / 30.0f;
    atn::Vector3 direction = mFrameMove;
    direction.y = 0.0f;
    direction.Normalize();
    mRotation = atn::GetRotationFromDirection(direction);
}

void LastCocoonQuadruped::StartRoar() {
    ResetAction(ACTION_MODE_ROAR);
    SetMotion(MOTION_ID::CH_SK04A, 0.0f, 0);
    atn::EffectManager::instance_->GroupClear(this, 1000, 0);
    atn::SE::Play("SE_EM206_001", mPosition, 1.0f, 0, -1);
}

bool LastCocoonQuadruped::FindEscapePosition(int* count, atn::Vector3* position, float* rotationY) {
    (*count)++;
    if (*count > 5) {
        return true;
    }
    bool isAttacked = false;
    float attackRotation = 0.0f;
    float length = 40.0f;
    atn::Vector3 attackPosition(0.0f, 0.0f, 0.0f);
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->IsRunning() || !player->IsAttackingFrame()) {
            continue;
        }
        if (player->GetCtrlModeSub() == CTRL_SUB_ATTACK || player->GetCtrlModeSub() == CTRL_SUB_ATTACK_NEXT) {
            if (BattleTask::instance_->FindAttackHitSphere(player, this, player->GetSkill(), -1, 0.0f) >= 0) {
                attackPosition = player->GetPosition();
                attackRotation = player->GetRotation().y;
                length = 30.0f;
                isAttacked = true;
                break;
            }
        } else if (player->GetCtrlModeSub() == CTRL_SUB_MAGIC) {
            if (player->GetSkill() != 0 && player->GetSkill()->mType == db::Skill::TYPE_MAGIC) {
                atn::Vector3 direction = player->GetControlDirection().GetNormalize();
                atn::Vector3 start = player->GetPosition();
                start.y += 20.0f;
                atn::Vector3 end = start + direction * 1000.0f;
                atn::ColliResult entry;
                if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, 0, player->GetColliCapsule(), 0) &&
                    (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA &&
                    entry.mOwner->GetOwner() == this) {
                    attackPosition = mPosition;
                    attackRotation = atn::GetRotationFromDirection(direction).y;
                    length = 40.0f;
                    isAttacked = true;
                    break;
                }
            }
        } else if (player->GetCtrlModeSub() == CTRL_SUB_CHARGE_ATTACK) {
            atn::Vector3 goal = player->GetControlDirection();
            if (BattleTask::instance_->FindExplodeHitSphere(player, this, player->mSkill, -1, goal, 1, -1) >= 0) {
                attackPosition = goal;
                attackRotation = player->GetRotation().y;
                isAttacked = true;
                break;
            }
        } else {
            attackPosition = player->GetPosition();
            attackRotation = player->GetRotation().y;
            isAttacked = true;
            break;
        }
    }
    if (isAttacked) {
        FindSidePosition(position, rotationY, attackPosition, attackRotation, length);
        return true;
    }
    return false;
}

void LastCocoonQuadruped::FindSidePosition(atn::Vector3* position, float* rotationY, const atn::Vector3& center,
                                           float angle, float length) {
    atn::ColliResult entry;
    atn::Vector3 move(0.0f, 0.0f, length);
    atn::Vector3 start = center;
    start.y += mColliSphere.mRadius;
    atn::Vector3 farthest;
    float maxSquareDistance = 0.0f;
    float farthestRotation = mRotation.y;
    for (int i = 0; i < 2; i++) {
        float side = (float)M_PI * i + angle - (float)M_PI / 2;
        atn::Vector3 end = atn::RotMatrixY(side) * move;
        atn::ColliList::instance_->FindSphereHit(&entry, start, end, mColliSphere.mRadius,
                                                 atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0);
        end = entry.mPosition;
        float squareDistance = (end - start).GetSquareLength();
        if (squareDistance > maxSquareDistance) {
            farthestRotation = atn::NormalizeAngle((float)M_PI + side);
            maxSquareDistance = squareDistance;
            farthest = end;
        }
    }
    *position = farthest;
    *rotationY = farthestRotation;
}

atn::Vector3 LastCocoonQuadruped::FindFarPoint(int* id, int isSecondSide, int isFirstSide) {
    atn::Vector3 result = atn::constant::VEC3_ZERO;
    atn::Vector3 center = atn::constant::VEC3_ZERO;
    int count = 0;
    center.Set(0.0f, 0.0f, 0.0f);
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (player->IsRunning() || player->IsPlayer()) {
            count++;
            center += player->GetPosition();
        }
    }
    float rate = 1.0f / count;
    center *= rate;
    int farthestId = 0;
    float maxSquareDistance = 0.0f;
    for (int i = 0; i < 10; i++) {
        const JumpPoint& jump = sJumpPoints[i];
        if (jump.mSecondSide == isSecondSide && jump.mFirstSide == isFirstSide) {
            const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(jump.mId);
            if (point != 0) {
                float squareDistance = (point->mPosition - center).GetSquareLength();
                if (squareDistance > maxSquareDistance) {
                    maxSquareDistance = squareDistance;
                    result = point->mPosition;
                    farthestId = point->mId;
                }
            }
        }
    }
    if (id != 0) {
        *id = farthestId;
    }
    return result;
}

atn::Vector3 LastCocoonQuadruped::GetNextPoint(int id, int* nextId) {
    atn::Vector3 result = atn::constant::VEC3_ZERO;
    int next = 0;
    for (int i = 0; i < 10; i++) {
        if (id == sJumpPoints[i].mId) {
            next = i == 9 ? sJumpPoints[0].mId : sJumpPoints[i + 1].mId;
        }
    }
    const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(next);
    if (point != 0) {
        result = point->mPosition;
    }
    if (nextId != 0) {
        *nextId = next;
    }
    return result;
}

bool LastCocoonQuadruped::MakePath(atn::NaturalCubicCurve* path, int id, int* lastId, int toFirstPoint) {
    int last = 0;
    int middle = 0;
    atn::Vector3 middlePosition = atn::constant::VEC3_ZERO;
    atn::Vector3 lastPosition = atn::constant::VEC3_ZERO;
    atn::Vector3 startPosition = atn::constant::VEC3_ZERO;
    for (int i = 0; i < 10; i++) {
        if (id == sJumpPoints[i].mId) {
            int next = i + 1;
            if (next == 10) {
                next = 0;
            }
            middle = sJumpPoints[next].mId;
            if (toFirstPoint != 0) {
                last = 600;
            } else {
                int second = next + 1;
                if (second == 10) {
                    second = 0;
                }
                last = sJumpPoints[second].mId;
            }
            break;
        }
    }
    const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
    if (point != 0) {
        startPosition = point->mPosition;
    }
    point = GameTask::Order()->GetCurrentScene()->FindPoint(middle);
    if (point != 0) {
        middlePosition = point->mPosition;
    }
    point = GameTask::Order()->GetCurrentScene()->FindPoint(last);
    if (point != 0) {
        lastPosition = point->mPosition;
    }
    std::vector<atn::Vector3> points;
    points.push_back(startPosition);
    points.push_back(middlePosition);
    points.push_back(lastPosition);
    path->Create(points);
    if (lastId != 0) {
        *lastId = last;
    }
    return true;
}

bool LastCocoonQuadruped::IsAboutToAttack() {
    return mActionMode == ACTION_MODE_SHOOT_FROM_GIMMICK && mActionState == 1;
}

