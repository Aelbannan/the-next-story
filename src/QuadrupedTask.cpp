#include "QuadrupedTask.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <boost/bind.hpp>

#include "BattleTask.h"
#include "Config.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "MemoryTag.h"
#include "atn/ColliBase.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/ModelChunk.h"
#include "atn/Motion.h"
#include "atn/NodeChunk.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "chr/ControlDropDown.h"
#include "chr/ControlMountle.h"
#include "db/ColliAttrTable.h"

QuadrupedTask::QuadrupedTask(atn::Task* parent, int charaId)
    : EnemyTask(parent, charaId),
      mUnk14B0(0.0f), mBodyTurn(0.0f), mUnk14B8(0.0f), mDebugDisp(0) {
    mUnk14F8 = 0.0f;
    mUnk14FC = 0.0f;
    mTargetDistance = 70.0f;
    mUnk1504 = 0.0f;
    mUnk1508 = 0.0f;
    mWaitFrameMin = 45;
    mWaitFrameRand = 15;
    mUnk1514 = 0;
    mUnk1518 = 0;
    mUnk151C = 300.0f;
    mUnk1520 = 150.0f;
    mUnk1524 = 30.0f;
    mUnk1528 = 70.0f;
    mUnk152C = 10000.0f;
    mUnk1530 = 10000.0f;
    mUseHateLinePosition = 1;
}

QuadrupedTask::~QuadrupedTask() {}

bool QuadrupedTask::Query() {
    bool result = true;
    if (IsLoading()) {
        result = false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        result = false;
    }
    if (result) {
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        int node = mModel.GetNodeNoByName("lefthand", 0);
        if (node >= 0) {
            const atn::Matrix3x4* foot = mModel.GetNodeMatrix(mReferenceNodeNo);
            atn::Vector3 base = foot->GetTranslation();
            const atn::Matrix3x4* hand = mModel.GetNodeMatrix(node);
            atn::Vector3 position = hand->GetTranslation();
            mHandHeight = position.y - base.y;
        }
        mTurnRate = 0.1f;
        mMotionSpeeds.x = 0.4f;
        mMotionSpeeds.z = 1.0f;
        mModel.SetNodeCallback(boost::bind(&QuadrupedTask::NodeCallback, this, _1, _2));
        mModel.AddCallbackNode("neck");
        mModel.AddCallbackNode("waist");
        mModel.SetMotionCallback(boost::bind(&QuadrupedTask::MotionCallback, this, _1, _2));
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO | CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        atn::Vector3 range((float)M_PI / 2, (float)M_PI, 0.0f);
        mSightControl.SetMaxAngle(range);
        return true;
    }
    return false;
}

// Removed by the linker. Reconstructed from the texts "Quadruped" and "DebugDisp" at 0x8075FE44, from the members
// mFolder and mDebugDisp and from Em203GreaterDaemonRed::SetMindows; the name and body are not proven.
void QuadrupedTask::InitMindows() {
    atn::MindowsFolder* folder = mFolder.CreateFolder("Quadruped");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
}

void QuadrupedTask::Execute() {
    if (mCtrlMode == CONTROL_MODE_AI) {
        mCtrlMode = CONTROL_MODE_QUADRUPED;
    }
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    UpdateStatus();
    if (IsDead() && mActionMode != ACTION_MODE_DEAD) {
        SetDead();
    }
    UpdateAction();
    mBodyTurn *= 0.8f;
    float angle = rotation.y + mBodyTurn - mRotation.y;
    if (fabsf(angle) > (float)M_PI / 4) {
        angle = (float)M_PI / 4 * (angle / fabsf(angle));
    }
    mBodyTurn = angle;
    if (mLookTarget != 0) {
        mSightEnabled = 0;
        mSightControl.SetTargetNode(mLookTarget->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
    } else {
        mSightEnabled = 1;
    }
    if (!IsPausedTask() && !mInactive) {
        Update();
    } else {
        float squareDistance = (atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength();
        UpdateEquipModels(squareDistance);
    }
}

void QuadrupedTask::Draw() {
    DrawRegister();
    if (Config::instance_->mDrawCharaColli) {
        atn::DrawHelper::instance_->DrawFan(mPosition.x, 3.0f + mPosition.y, mPosition.z, mRotation.y, 0.0f, 12.0f,
                                            (float)M_PI / 2, 20, 0xFFFF0000);
    }
}

void QuadrupedTask::Damaged(AttackInfo& info, int unused) {
    ApplyDamage(info);
    mSkill = 0;
    if (IsDead()) {
        if (mCtrlMode != CONTROL_MODE_PROGRAM ||
            (mCtrlModeSub != CTRL_SUB_KNOCKDOWN && mCtrlModeSub != CTRL_SUB_FALL_DEAD)) {
            StartKnockdown(info.mDirection * 5.0f, -1, 0);
        }
        Die();
    }
}

void QuadrupedTask::UpdateAction() {
    switch (mActionMode) {
    case ACTION_MODE_NORMAL:
        if (mCtrlMode == CONTROL_MODE_PROGRAM &&
            (mCtrlModeSub == CTRL_SUB_DIVE || mCtrlModeSub == CTRL_SUB_MOUNTLE || mCtrlModeSub == CTRL_SUB_CAUGHT ||
             mCtrlModeSub == 0x12 || mCtrlModeSub == CTRL_SUB_RELEASE ||
             mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN ||
             mCtrlModeSub == CTRL_SUB_ONE_MOTION || mCtrlModeSub == CTRL_SUB_BETRAY_SHADE ||
             mCtrlModeSub == CTRL_SUB_BETRAY_CHARM ||
             mCtrlModeSub == CTRL_SUB_ABSORBED || mCtrlModeSub == CTRL_SUB_STOOL)) {
            mAIData.mStuckCount = 0;
            UpdateMove();
        } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
            atn::Vector3 move = mPosition;
            UpdateMove();
            move -= mPosition;
            bool reset = true;
            if (mInertia > 0.1f && atn::Abs(move.x) < 0.1f && atn::Abs(move.y) < 0.1f &&
                atn::Abs(move.z) < 0.1f) {
                if (++mAIData.mStuckCount > 3) {
                    if (HasLowWallInFront()) {
                        atn::Vector3 front = GetDirection();
                    StartMountle(front);
                    }
                } else {
                    reset = false;
                }
            }
            if (reset) {
                mAIData.mStuckCount = 0;
            }
        } else if (mAIData.mActMode == CharaAIData::ACT_BATTLE_MOVE && mAIData.mActModeSub == 2) {
            AttackAITarget(db::SKILL_ID_MELEE);
        } else {
            atn::Vector3 move = mPosition;
            UpdateMove();
            move -= mPosition;
            if (mInertia > 0.1f && atn::Abs(move.x) < 0.1f && atn::Abs(move.y) < 0.1f &&
                atn::Abs(move.z) < 0.1f) {
                if (++mAIData.mStuckCount > 3 && HasLowWallInFront()) {
                    atn::Vector3 front = GetDirection();
                    StartMountle(front);
                    mAIData.mStuckCount = 0;
                }
            } else {
                mAIData.mStuckCount = 0;
            }
        }
        break;
    case ACTION_MODE_ATTACK:
        if (IsAttackEnd()) {
            mActionMode = ACTION_MODE_NORMAL;
            if (mCtrlModeSub != CTRL_SUB_DAMAGE && mCtrlModeSub != CTRL_SUB_KNOCKDOWN &&
                mCtrlModeSub != CTRL_SUB_STOOL && mCtrlMode != CONTROL_MODE_POINT_MOVE) {
                ResetControl(1, 1, 1);
                if (mCtrlMode == CONTROL_MODE_AI) {
                    mCtrlMode = CONTROL_MODE_QUADRUPED;
                }
            }
        }
        UpdateMove();
        if (BattleTask::instance_ != 0 && IsHitFrame() && mRestHitNum != 0) {
            CalcBaseMatrix();
            int hits = BattleTask::instance_->Attack(0, 0, this, mSkill, mHitId, 0.0f, 30, mRestHitNum);
            if (mRestHitNum > 0) {
                mRestHitNum -= hits;
            }
        }
        break;
    case ACTION_MODE_DEAD:
        if (!IsControlEnd()) {
            UpdateMove();
        } else {
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mInactive = 1;
            UpdateDeadTime();
        }
        break;
    case ACTION_MODE_STONE:
    case ACTION_MODE_PARALYZED:
        UpdateMove();
        break;
    }
}

bool QuadrupedTask::SelectAiAction(CharaTask* chara) {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    CharaAIData* data = chara->GetAIData();
    CharaPointMove* pointMove = &data->mPointMove;
    if (scene == 0) {
        return false;
    }
    int action = data->mActMode;
    if (data->mTarget != 0) {
        float distance = (chara->GetPosition() - data->mTarget->GetPosition()).GetLength();
    }
    if (data->mState == CharaAIData::STATE_INIT) {
        pointMove->mNow =
            scene->FindMovePoint(chara->GetPosition(), chara->GetColliMask(), 0, 0, -1.0f, 1);
    }
    if (data->mBattleMode >= 1) {
        if (data->mActEndFlg) {
            switch (data->mActMode) {
            case CharaAIData::ACT_WAIT:
                mAIData.SetAction(CharaAIData::ACT_MOVE_TO_CHARA);
                if (mAIData.mTime <= 0) {
                    mAIData.mTime = mWaitFrameMin + rand() % mWaitFrameRand;
                }
                break;
            case CharaAIData::ACT_MOVE_TO_POINT:
                mAIData.SetAction(CharaAIData::ACT_BATTLE_MOVE);
                break;
            case CharaAIData::ACT_MOVE_TO_CHARA:
                mAIData.SetAction(CharaAIData::ACT_BATTLE_MOVE);
                break;
            case CharaAIData::ACT_BATTLE_MOVE:
                mAIData.SetAction(CharaAIData::ACT_MOVE_TO_CHARA);
                if (mAIData.mTime <= 0) {
                    mAIData.mTime = mWaitFrameMin + rand() % mWaitFrameRand;
                }
                break;
            }
        }
    } else {
        mAIData.SetAction(CharaAIData::ACT_WAIT);
        mAIData.mTime = 30;
    }
    if (action != data->mActMode) {
        data->mActEndFlg = 0;
    }
    return true;
}

void QuadrupedTask::UpdateMove() {
    atn::Vector3 rotation = mRotation;
    float speed = 0.0f;
    float motionSpeed = 1.0f;
    if (mCtrlMode == CONTROL_MODE_NONE || mCtrlMode == CONTROL_MODE_LOCK || mCtrlMode == CONTROL_MODE_MOTION ||
        mRemote) {
        rotation = mRotation;
    } else if (mCtrlMode == CONTROL_MODE_PLAYER) {
        rotation = mRotation;
    } else if (mCtrlMode == CONTROL_MODE_QUADRUPED) {
        speed = 0.0f;
        rotation = mRotation;
        if (mAIData.mState == CharaAIData::STATE_INIT) {
            SelectAiAction(this);
        }
        SelectAiAction(this);
        switch (mAIData.mActMode) {
        case CharaAIData::ACT_WAIT:
            CalcWaitMove(&speed, &rotation);
            break;
        case CharaAIData::ACT_MOVE_TO_POINT:
            CalcTurnMove(&speed, &rotation);
            break;
        case CharaAIData::ACT_MOVE_TO_HIDE:
            CalcPointMove(&speed, &rotation);
            break;
        case CharaAIData::ACT_MOVE_TO_CHARA:
            CalcBattleMove(&speed, &rotation);
            break;
        case CharaAIData::ACT_BATTLE_MOVE:
            CalcAttackMove(&speed, &rotation);
            break;
        }
        float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
        if (mAIData.mActMode == CharaAIData::ACT_MOVE_TO_CHARA || mAIData.mActMode == CharaAIData::ACT_BATTLE_MOVE) {
            if (atn::Abs(angle) >= atn::math::DegreeToRadian(75.0f)) {
                StartTurnQuadruped(angle);
                return;
            }
        } else if (mAIData.mActMode == CharaAIData::ACT_MOVE_TO_POINT) {
            if (atn::Abs(angle) >= atn::math::DegreeToRadian(45.0f)) {
                StartTurnQuadruped(MAX(atn::math::DegreeToRadian(-90.0f),
                                       MIN(atn::math::DegreeToRadian(90.0f), angle)));
                return;
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        if (mStatus.IsDead()) {
            speed = 0.0f;
            rotation = mRotation;
        } else {
            mPointMove.Update();
            atn::Vector3 direction = mPointMove.GetMoveVector();
            speed = direction.GetLength();
            if (speed > 0.0001f) {
                rotation = atn::GetRotationFromDirection(direction.GetNormalize());
            } else {
                rotation = mRotation;
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    motionSpeed *= mStatus.GetMotionSpeedRate();
    ControlActionSub(speed, rotation, motionSpeed, 0);
}

void QuadrupedTask::ControlActionSub(float speed, const atn::Vector3& targetRotation, float moveSpeed,
                                     int ignoreChara) {
    TurnAndMove(speed, targetRotation, mMoveSpeed * moveSpeed, 0);
}

void QuadrupedTask::TurnAndMove(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara) {
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    float angle = atn::NormalizeAngle(targetRotation.y - rotation.y);
    float step = atn::RenderConfig::instance_->GetFrameStep();
    moveSpeed *= step;
    float y = rotation.y;
    float turnSpeed = mTurnRate;
    float rate = fabsf(angle / (float)M_PI);
    rate *= 0.75f;
    turnSpeed *= 1.0f + rate;
    float rotationSpeed = angle * turnSpeed;
    y += rotationSpeed;
    rotation.y = y;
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
    velocity.x = mInertia * sinf(rotation.y);
    velocity.y = 0.0f;
    velocity.z = mInertia * cosf(rotation.y);
    velocity *= step;
    if (mInertia > 1.0f) {
        velocity *= 2.0f;
    }
    // BUG: asks a new status, mStatus was meant.
    if (!CharaStatus().mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY)) {
        mVelocity.y += step * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    }
    velocity += mPushVelocity;
    mPushVelocity.x *= 0.8f;
    mPushVelocity.z *= 0.8f;
    mPushVelocity.y = 0.0f;
    if (mPushVelocity.GetLength() < 0.1f) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    velocity += mVelocity;
    if (velocity.y < -6.0f) {
        velocity.y = -6.0f;
    }
    if (mActionMode == ACTION_MODE_ATTACK && mModel.GetMotionFrame(0) <= 24.0f) {
        atn::Vector3 front(0.0f, 0.0f, 0.8333333f);
        front.Transform(atn::RotMatrixY(mRotation.y));
        velocity += front * mStatus.GetMotionSpeedRate();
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
    mInWater = entry.mAttribute != 0 && entry.mAttribute->mId == COLLI_ATTR_UNDERWATER;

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
        mRotation = rotation;
    }
    mVelocity = velocity;
    mVelocity.x /= step;
    mVelocity.z /= step;
}

void QuadrupedTask::ControlMotion() {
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

void QuadrupedTask::MotionCallback(atn::MotionBuffer* buffers, int count) {
    for (int i = 0; i < count; i++) {
        const char* name = mModel.mLod[0].mChunk->mNodes[i]->mName;
        if (strcmp(name, "neck") == 0) {
            if (mMainArms == 0) {
                atn::Quaternion rotation;
                rotation = buffers[i].mRotation;
                rotation *= atn::RotQuaternionX(mTurnTwist - 0.7f * mLeanTwist);
                buffers[i].mRotation = rotation;
            }
        } else if (strcmp(name, "spine") == 0) {
            if (mMainArms == 0 && !mHide && !mCrouch) {
                atn::Quaternion rotation = buffers[i].mRotation;
                rotation *= atn::RotQuaternionX(0.9f * mTurnTwist + mLeanTwist);
                buffers[i].mRotation = rotation;
            }
        }
    }
}

void QuadrupedTask::NodeCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node) {
    if (mSightControl.TurnNode(matrix, node)) {
        return;
    }
    const char* name = node.mName;
    if (strcmp(name, "neck") == 0) {
        if (mMainArms == 0) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            atn::Matrix3x4 rotation = atn::RotMatrixY(mTurnTwist - 0.7f * mLeanTwist);
            matrix->PreMultiply(rotation);
            matrix->SetTranslation(translation);
        }
    } else if (strcmp(name, "waist") == 0) {
        if (mCtrlMode != CONTROL_MODE_EVENT) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            atn::Matrix3x4 rotation = atn::EulerMatrix(0.0f, mBodyTurn, 0.1f * mBodyTurn);
            matrix->PreMultiply(rotation);
            matrix->SetTranslation(translation);
        }
    }
}

void QuadrupedTask::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    if (mVaryCollisionRadius) {
        if (mMainArms != 0) {
            if (!GetHide()) {
                mColliSphere.mRadius += 2.0f;
            }
        } else {
            if (mInertia > 2.0f * mMotionSpeeds.x && mMotionSpeeds.z > 2.005f * mMotionSpeeds.x) {
                mColliSphere.mRadius +=
                    2.0f * ((mInertia - 2.0f * mMotionSpeeds.x) / (mMotionSpeeds.z - 2.0f * mMotionSpeeds.x));
            }
        }
    }
    mColliSphere.mRadius *= 1.5f;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start(mPosition.x, mPosition.y + mColliSphere.mRadius, mPosition.z);
    atn::Vector3 end;
    int node = mModel.GetNodeNoByName("tale", 0);
    if (node > -1) {
        end = mModel.GetPose().mNodeMtx[node].GetTranslation();
        end.y -= 1.0f;
    } else {
        end = start;
        end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    }
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
    mHateLinePosition = mModel.GetNodeMatrix("neck")->GetTranslation();
    mHateLineRadius = 3.0f;
}

void QuadrupedTask::StartMountle(const atn::Vector3& direction) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMountleQuadruped(this, direction, 2.5f));
}

void QuadrupedTask::StartDropDown(const atn::Vector3& velocity) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDropDownQuadruped(this, velocity));
}

void QuadrupedTask::CalcWaitMove(float* speed, atn::Vector3* rotation) {
    if (mAIData.mTime > 0) {
        mAIData.mTime--;
    }
    if (mAIData.mTime <= 0) {
        mAIData.mActEndFlg = 1;
    }
}

void QuadrupedTask::CalcTurnMove(float* speed, atn::Vector3* rotation) {
    *speed = 0.5f;
    atn::Vector3 direction = mAIData.GetTargetPosition(0) - mPosition;
    *rotation = atn::GetRotationFromDirection(direction);
    if (fabsf(atn::NormalizeAngle(rotation->y - mRotation.y)) > (float)M_PI / 4) {
        *rotation = atn::GetRotationFromDirection(direction);
    } else {
        *rotation = mRotation;
    }
    if (mAIData.mTarget != 0) {
        if (mAIData.mTime > 0) {
            mAIData.mTime--;
        }
        if (mAIData.mTime <= 0) {
            mAIData.mActEndFlg = 1;
        }
    }
}

void QuadrupedTask::CalcPointMove(float* speed, atn::Vector3* rotation) {
    CharaPointMove* pointMove = &mAIData.mPointMove;
    pointMove->Update();
    if (pointMove->IsStopped()) {
        mAIData.mActEndFlg = 1;
    }
    atn::Vector3 direction = pointMove->GetMoveVector();
    *speed = direction.GetLength();
    if (*speed > 0.0001f) {
        atn::Vector3 normal = direction.GetNormalize();
        *rotation = atn::GetRotationFromDirection(normal);
    } else {
        *rotation = mRotation;
    }
}

void QuadrupedTask::CalcBattleMove(float* speed, atn::Vector3* rotation) {
    if (mAIData.mTarget != 0) {
        if (mAIData.mTime > 0) {
            mAIData.mTime--;
        }
        if (mAIData.mTime <= 0) {
            if (mAIData.mTarget->HasAttacker(this) ? true : mAIData.mTarget->AddAttacker(0) != 0) {
                mAIData.mActEndFlg = 1;
                mAIData.mTarget->AddAttacker(this);
            }
        }
        atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
        *speed = direction.GetLength();
        if (*speed < 0.00001f) {
            *speed = 0.0f;
            *rotation = mRotation;
            mAIData.mActEndFlg = 1;
            return;
        }
        direction.Normalize();
        if (*speed < 0.8f * mTargetDistance) {
            *speed = MIN(1.0f, MAX(mTargetDistance - *speed, 0.41f));
            *rotation = atn::GetRotationFromDirection(-direction);
            rotation->y -= (float)M_PI / 4;
        } else if (*speed > 1.2f * mTargetDistance) {
            *speed = 0.5f;
            atn::Vector3 toTarget = mAIData.GetTargetPosition(0) - mPosition;
            *rotation = atn::GetRotationFromDirection(toTarget);
            if (fabsf(atn::NormalizeAngle(rotation->y - mRotation.y)) > (float)M_PI / 4) {
                *rotation = atn::GetRotationFromDirection(toTarget);
            } else {
                *rotation = mRotation;
            }
        } else {
            *speed = 0.5f;
            *rotation = atn::GetRotationFromDirection(direction);
            rotation->y += (float)M_PI / 2;
        }
    } else {
        mAIData.mActEndFlg = 1;
    }
}

void QuadrupedTask::CalcAttackMove(float* speed, atn::Vector3* rotation) {
    CharaPointMove* pointMove = &mAIData.mPointMove;
    if (mAIData.mTarget != 0) {
        if (mAIData.mActModeSub == 0) {
            pointMove->Update();
            if (pointMove->mNext == pointMove->mDest) {
                pointMove->Stop(0, 0, 0);
            } else {
                atn::Vector3 direction = pointMove->GetMoveVector();
                *speed = direction.GetLength();
                if (*speed > 0.0001f) {
                    *rotation = atn::GetRotationFromDirection(direction.GetNormalize());
                } else {
                    *rotation = mRotation;
                }
            }
            if (pointMove->IsStopped()) {
                mAIData.mActModeSub = 1;
            }
        } else if (mAIData.mActModeSub == 1) {
            mAIData.mActFrame++;
            atn::Vector3 direction = mAIData.GetTargetPosition(0) - mPosition;
            direction.y = 0.0f;
            *speed = direction.GetLength();
            float radius = mAIData.mTarget->GetCollisionRadius();
            *speed -= radius;
            if (*speed > mStatus.mBaseParam.mRange) {
                *rotation = atn::GetRotationFromDirection(direction);
            } else {
                *speed = 0.0f;
                *rotation = mRotation;
                mAIData.mActModeSub = 2;
            }
        } else if (mAIData.mActModeSub == 2) {
            mAIData.mActFrame = 0;
            mAIData.mActModeSub = 3;
            mAIData.mTarget->RemoveAttacker(this);
        } else if (mAIData.mActModeSub == 3) {
            *speed = 2.0f;
            *rotation = mRotation;
            atn::Vector3 direction = mAIData.GetTargetPosition(0) - mPosition;
            if (atn::NormalizeAngle(rotation->y - atn::GetRotationFromDirection(direction).y) > 0.0f) {
                rotation->y += 2.0f * (float)M_PI / 180.0f;
            } else {
                rotation->y -= 2.0f * (float)M_PI / 180.0f;
            }
            if (++mAIData.mActFrame > 30) {
                mAIData.mActFrame = 0;
                mAIData.mActEndFlg = 1;
            }
        }
    } else {
        mAIData.mActEndFlg = 1;
    }
}
