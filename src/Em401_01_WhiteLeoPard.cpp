#include "Em401_01_WhiteLeoPard.h"

#include <boost/bind.hpp>
#include <math.h>
#include <revolution/MTX.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/DrawHelper.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelChunk.h"
#include "atn/NodeChunk.h"
#include "atn/Quaternion.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "chr/ControlBase.h"
#include "db/ColliAttrTable.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

static const int sLocalFlags[] = {31, 32, 33};
static const int sPointIds[] = {200, 201, 202};

// Rotation around y of a character that looks from one position to another. Inferred: inlined in
// Em401_01_WhiteLeoPard::UpdateAction, where the shared functions give other registers. The name is descriptive.
static inline float GetRotationY(const atn::Vector3& from, const atn::Vector3& to) {
    atn::Vector3 direction = to - from;
    return atn::GetRotationFromDirection(direction).y;
}

Em401_01_WhiteLeoPard::Em401_01_WhiteLeoPard(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mUnk14C0(0.0f),
      mBodyTurn(0.0f),
      mUnk14C8(0.0f),
      mBlinkFrame(0),
      mAttackWaitTimer(0),
      mAttackCount(0),
      mMovePointId(9999),
      mPrevAttractHate(0),
      mDebugDisp(0),
      mDamageIgnore(1),
      mReturnEndLength(1000.0f),
      mUpPhysicalAttack(50),
      mInterval(50),
      mAttackTime(1000) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mUnk14F4 = 0.0f;
    mUnk14F8 = 0.0f;
    mPointDistance = 30.0f;
    mUnk1500 = 0.0f;
    mUnk1504 = 0.0f;
    mUnk1508 = 120;
    mUnk150C = 30;
    mUnk1510 = 0;
    mUnk1514 = 0;
    mUnk1518 = 300.0f;
    mUnk151C = 150.0f;
    mUnk1520 = 120.0f;
    mAttackDistance = 30.0f;
    mRushDistance = 50.0f;
    mUnk152C = 10000.0f;
    mUseHateLinePosition = 1;
}

Em401_01_WhiteLeoPard::~Em401_01_WhiteLeoPard() {}

bool Em401_01_WhiteLeoPard::Query() {
    bool result = true;
    if (IsLoading()) {
        result = false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        result = false;
    }
    if (result) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        int nodeNo = mModel.GetNodeNoByName("lefthand", 0);
        if (nodeNo >= 0) {
            atn::Vector3 referencePosition = atn::GetTranslation(*mModel.GetNodeMatrix(mReferenceNodeNo));
            atn::Vector3 handPosition = atn::GetTranslation(*mModel.GetNodeMatrix(nodeNo));
        }
        mTurnRate = 0.1f;
        mMotionSpeeds.x = 0.4f;
        mMotionSpeeds.z = 1.0f;
        mModel.SetNodeCallback(boost::bind(&Em401_01_WhiteLeoPard::NodeCallback, this, _1, _2));
        mModel.AddCallbackNode("neck");
        mModel.AddCallbackNode("waist");
        mModel.SetMotionCallback(boost::bind(&Em401_01_WhiteLeoPard::MotionCallback, this, _1, _2));
        atn::Vector3 limit((float)M_PI / 2, 2 * (float)M_PI / 3, 0.0f);
        mSightControl.SetMaxAngle(limit);
        return true;
    }
    return false;
}

void Em401_01_WhiteLeoPard::Execute() {
    mAttackWaitTimer++;
    if (!IsDead()) {
        SelectTarget();
    } else {
        GameTask::instance_->SetCameraTarget(0);
    }
    if (PlayerManager::instance_->GetCharaTop()->GetAttractHate() && mPrevAttractHate == 0) {
        GameTask::instance_->SetLocalFlag(60, 1);
    }
    atn::Vector3 position = mPosition;
    mPrevAttractHate = PlayerManager::instance_->GetCharaTop()->GetAttractHate();
    atn::Vector3 rotation = mRotation;
    UpdateStatus();
    if (IsDead() && mActionMode != ACTION_MODE_DEAD) {
        SetDead();
    }
    UpdateAction();
    mBodyTurn *= 0.8f;
    float difference = rotation.y + mBodyTurn - mRotation.y;
    if (fabsf(difference) > (float)M_PI / 4) {
        difference = (float)M_PI / 4 * (difference / fabsf(difference));
    }
    mBodyTurn = difference;
    if (mAIData.mTarget != 0) {
        mSightEnabled = 0;
        mSightControl.SetTargetNode(mAIData.mTarget->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
    } else {
        mSightEnabled = 1;
    }
    Update();
    if (GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_BIRD_VIEW) {
        mPointMove.Stop(0, 0, 0);
    }
}

void Em401_01_WhiteLeoPard::Draw() {
    DrawRegister();
    mBlinkFrame = (mBlinkFrame + 1) % 120;
    float rate = mBlinkFrame / 120.0f;
    atn::Material* material = mModel.GetMaterialVariation("em405_efc");
    atn::Color color = atn::Color(material->GetMatColor());
    color.a = 0.5f * (1.0f + sinf(2 * (float)M_PI * rate));
    mModel.SetMaterialColor("em405_efc", color, atn::Color(material->GetSpecColor()),
                            atn::Color(material->GetAmbColor()));
    if (Config::instance_->mDrawCharaColli) {
        atn::DrawHelper::instance_->DrawFan(mPosition.x, 3.0f + mPosition.y, mPosition.z, mRotation.y, 0.0f, 12.0f,
                                            (float)M_PI / 2, 20, 0xFFFF0000);
    }
}

void Em401_01_WhiteLeoPard::SelectTarget() {
    if (GameTask::instance_->GetLocalFlag(61) == 0) {
        if (PlayerManager::instance_->GetCharaTop()->GetAttractHate()) {
            mAIData.mPrevTarget = mAIData.mTarget;
            mTargetMode = TARGET_MODE_NONE;
            mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
        } else {
            mTargetMode = TARGET_MODE_AUTO;
        }
    } else {
        CharaTask* target = 0;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->GetStatus()->IsJobMagic() && player->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
                player->GetCtrlModeSub() >= CTRL_SUB_CHANT &&
                player->GetCtrlModeSub() <= CTRL_SUB_MAGIC_END) {
                target = player;
            }
        }
        if (PlayerManager::instance_->GetCharaTop()->GetAttractHate()) {
            mAIData.mPrevTarget = mAIData.mTarget;
            mTargetMode = TARGET_MODE_NONE;
            mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
        } else if (target != 0) {
            mAIData.mPrevTarget = mAIData.mTarget;
            mTargetMode = TARGET_MODE_NONE;
            mAIData.mTarget = target;
        } else {
            mTargetMode = TARGET_MODE_AUTO;
        }
    }
    GameTask::instance_->SetCameraTarget(0);
    if (mAIData.mTarget != mAIData.mPrevTarget) {
        mPointMove.Reset();
    }
}

void Em401_01_WhiteLeoPard::Damaged(AttackInfo& info, int unused) {
    if (mDamageIgnore) {
        if (info.mKind == AttackInfo::KIND_BULLET) {
            info.mForce *= 2.0f;
        } else {
            if (mActionMode == ACTION_MODE_DASH) {
                info.mResult.mAmount = 0;
                info.mIsPopupShown = 1;
                return;
            }
            if (mActionMode == ACTION_MODE_ATTACK && GameTask::instance_->GetLocalFlag(61) == 1) {
                info.mForce *= 0.0f;
            } else {
                info.mForce *= 0.7f;
                info.mIgnoreFlags |= AttackInfo::FLAG_BACK | AttackInfo::FLAG_CRITICAL;
            }
        }
        GameTask::instance_->GetLocalFlag(61);  // the result is not used
    }
    ApplyDamage(info);
    ReactToDamage(info);
}

void Em401_01_WhiteLeoPard::ReactToDamage(AttackInfo& info) {
    mAttackWaitTimer += mInterval / 8;
    if (mActionMode == ACTION_MODE_DASH_READY && mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub >= CTRL_SUB_DAMAGE &&
        mCtrlModeSub <= CTRL_SUB_KNOCKDOWN) {
        mActionMode = ACTION_MODE_NORMAL;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
        StartDamageReaction(mPushVelocity, -1);
    }
    if (IsDead()) {
        if (!(mCtrlMode == CONTROL_MODE_PROGRAM &&
              (mCtrlModeSub == CTRL_SUB_KNOCKDOWN || mCtrlModeSub == CTRL_SUB_FALL_DEAD))) {
            StartKnockdown(info.mDirection * 5.0f, -1, 0);
        }
        Die();
    }
}

void Em401_01_WhiteLeoPard::UpdateAction() {
    if (mCtrlMode == CONTROL_MODE_AI) {
        mCtrlMode = CONTROL_MODE_QUADRUPED;
    }
    switch (mActionMode) {
    case ACTION_MODE_DASH_READY:
        if (--mRushWait < 0) {
            StartDash();
        }
        if (mDashTarget != 0) {
            mRotation.y = GetRotationY(mPosition, mDashTarget->GetPosition());
        }
        break;
    case ACTION_MODE_DASH:
        UpdateDash();
        break;
    case ACTION_MODE_NORMAL:
        UpdateMove();
        break;
    case ACTION_MODE_ATTACK:
        if (IsAttackEnd()) {
            int mode = mCtrlModeSub;
            mActionMode = ACTION_MODE_NORMAL;
            if (mode != CTRL_SUB_DAMAGE && mode != CTRL_SUB_KNOCKDOWN && mode != CTRL_SUB_STOOL &&
                mCtrlMode != CONTROL_MODE_POINT_MOVE) {
                ResetControl(1, 1, 1);
                if (mCtrlMode == CONTROL_MODE_AI) {
                    mCtrlMode = CONTROL_MODE_QUADRUPED;
                }
            }
        }
        UpdateMove();
        if (BattleTask::instance_ != 0 && IsHitFrame() && mRestHitNum != 0) {
            CalcBaseMatrix();
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_WHITE_LEOPARD_CLAW_WEAK);
            if (GameTask::instance_->GetLocalFlag(61) == 0) {
                int count = 3;
                for (int i = 0; i < 3; i++) {
                    if (GameTask::instance_->GetLocalFlag(sLocalFlags[i]) >= 200) {
                        count--;
                    }
                }
                switch (count) {
                case 3:
                    skill = db::GetSkill(db::SKILL_ID_WHITE_LEOPARD_CLAW_WEAK);
                    break;
                case 2:
                    skill = db::GetSkill(db::SKILL_ID_WHITE_LEOPARD_CLAW_MIDDLE);
                    break;
                default:
                    skill = db::GetSkill(db::SKILL_ID_WHITE_LEOPARD_CLAW_STRONG);
                    break;
                }
            }
            int hit = BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, mRestHitNum);
            if (mRestHitNum > 0) {
                mRestHitNum -= hit;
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

void Em401_01_WhiteLeoPard::UpdateMove() {
    float speed = 0.0f;
    float rate = 1.0f;
    float distance = 1e16f;
    GameScene* scene = GameTask::Order()->GetCurrentScene();
    atn::Vector3 rotation = mRotation;
    atn::Vector3 difference = atn::constant::VEC3_ZERO;
    if (mAIData.mTarget != 0) {
        difference = mAIData.mTarget->GetPosition() - mPosition;
        difference.y = 0.0f;
        distance = difference.GetLengthXZ();
    }
    if (mCtrlMode == CONTROL_MODE_QUADRUPED) {
        if (scene->FindPoint(mMovePointId) == 0) {
            mPointMove.Reset();
            MoveToChara(mAIData.mTarget, -1.0f, 0);
        } else if (GameTask::instance_->GetLocalFlag(61)) {
            mPointMove.Reset();
            MoveToWarpPoint(mMovePointId, 0);
        }
    } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        if (IsDead()) {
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
        if (GameTask::instance_->GetLocalFlag(61) == 0) {
            rate *= 0.7f;
            if (distance < mAttackDistance && mAttackWaitTimer > mInterval) {
                AttackAITarget(db::SKILL_ID_MELEE);
                mAttackWaitTimer = 0;
                mAttackCount++;
                return;
            }
        } else if (mAttackCount >= mAttackTime) {
            const gs::WarpPoint* point = scene->FindPoint(mMovePointId);
            if (point == 0) {
                mMovePointId = sPointIds[rand() % 3];
                mPointMove.Reset();
                MoveToWarpPoint(mMovePointId, 0);
                return;
            }
            if ((point->mPosition - mPosition).GetLengthXZ() < mPointDistance) {
                mPointMove.Reset();
                MoveToChara(mAIData.mTarget, -1.0f, 0);
                mMovePointId = 9999;
                mAttackCount = 0;
                mAttackWaitTimer = 0;
            }
        } else if (mAttackWaitTimer > mInterval) {
            if (distance < mAttackDistance) {
                AttackAITarget(db::SKILL_ID_MELEE);
                mAttackWaitTimer = 0;
                mAttackCount++;
                return;
            }
            if (distance > mRushDistance && mAttackWaitTimer > mInterval * 2) {
                CharaTask* target = mAIData.mTarget;
                if (target != 0) {
                    StartRush(target);
                    mAttackWaitTimer = 0;
                    mAttackCount++;
                    return;
                }
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    ControlActionSub(speed, rotation, rate, 0);
}

void Em401_01_WhiteLeoPard::ControlActionSub(float speed, const atn::Vector3& targetRotation, float moveSpeed,
                                             int ignoreChara) {
    TurnAndMove(speed, targetRotation, mMoveSpeed * moveSpeed, 0);
}

// CharaTask::MoveWithTurn for this enemy.
void Em401_01_WhiteLeoPard::TurnAndMove(float speed, const atn::Vector3& targetRotation, float moveSpeed,
                                        int ignoreChara) {
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    float difference = atn::NormalizeAngle(targetRotation.y - rotation.y);
    float step = atn::RenderConfig::instance_->GetFrameStep();
    moveSpeed *= step;
    float y = rotation.y;
    float turnRate = mTurnRate;
    float turnScale = fabsf(difference / (float)M_PI);
    turnScale *= 0.75f;
    turnRate *= 1.0f + turnScale;
    float turnAngle = difference * turnRate;
    y += turnAngle;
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
        float turn = fabsf(difference / (float)M_PI) - limit;
        if (turn < 0.0f) {
            turn = 0.0f;
        }
        turn /= 1.0f - limit;
        speed *= 1.0f - 1.5f * turn;
        if (speed < 0.0f) {
            speed = 0.0f;
        }
    } else {
        speed = 0.0f;
    }
    mTurnTwist += 0.25f * (0.7f * difference) - 0.4f * mTurnTwist;
    if (fabsf(mTurnTwist) < 0.001f) {
        mTurnTwist = 0.0f;
    }
    mInertia += 0.26f * speed - 0.125f * mInertia;
    ControlMotion();
    mVelocity.x *= 0.3f;
    mVelocity.z *= 0.3f;
    atn::Vector3 move;
    move.x = mInertia * sinf(rotation.y);
    move.y = 0.0f;
    move.z = mInertia * cosf(rotation.y);
    move *= step;
    if (mInertia > 1.0f) {
        move *= 2.0f;
    }
    if (!(mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY))) {
        mVelocity.y += step * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    }
    move += mPushVelocity;
    mPushVelocity.x *= 0.8f;
    mPushVelocity.z *= 0.8f;
    mPushVelocity.y = 0.0f;
    if (mPushVelocity.GetLength() < 0.1f) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    move += mVelocity;
    if (move.y < -6.0f) {
        move.y = -6.0f;
    }
    if (mActionMode == ACTION_MODE_ATTACK && mModel.GetMotionFrame(0) <= 24.0f) {
        atn::Vector3 front(0.0f, 0.0f, 20.0f / 24.0f);
        front.Transform(atn::RotMatrix('y', mRotation.y));
        move += front;
    }
    bool isRotate = true;
    atn::Vector3 prevPosition = position;
    atn::ColliResult entry;
    atn::Sphere shape = GetColliSphere(position);
    unsigned int mask = ignoreChara ? 0x80000000 : 0;
    if (mType == TYPE_PLAYER) {
        mask |= atn::ColliAttribute::FLAG_PASS_PLAYER;
    } else if (mType == TYPE_FRIEND) {
        mask |= atn::ColliAttribute::FLAG_PASS_FRIEND;
    } else if (mType == TYPE_ENEMY) {
        mask |= atn::ColliAttribute::FLAG_PASS_ENEMY;
    }
    int hit =
        atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius, mask, &mColliCapsule, 0);
    position = entry.mPosition;
    position -= mColliOffset;
    position.y -= shape.mRadius;
    if (hit && prevPosition.y - position.y < 0.95f * -move.y) {
        move.y = 0.0f;
    }
    mInWater = entry.mAttribute != 0 && entry.mAttribute->mId == COLLI_ATTR_UNDERWATER;
    atn::Vector3 actual = move + (position - prevPosition);
    float angle = 0.0f;
    if (actual.GetSquareLength() > 0.001f && speed > 0.001f) {
        angle = atn::NormalizeAngle(atn::GetRotationFromDirection(actual.GetNormalize()).y - mRotation.y);
    }
    angle *= 2.0f;
    mLeanTwist = MAX(MIN(mLeanTwist - 0.5f * angle, (float)M_PI / 3), -(float)M_PI / 3);
    mLeanTwist *= 0.9f;
    if ((mCharaFlags & CHARA_FLAG_ABOVE_ZERO) == CHARA_FLAG_ABOVE_ZERO && position.y < 0.0f) {
        position.y = 0.0f;
    }
    mPosition = position;
    if (isRotate) {
        mRotation = rotation;
    }
    mVelocity = move;
    mVelocity.x /= step;
    mVelocity.z /= step;
}

void Em401_01_WhiteLeoPard::ControlMotion() {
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
    float walkLength = mModel.GetMotionLength(mBaseMotions[BASE_MOTION_WALK]);
    if (0.0f == walkLength) {
        walkLength = 1.0f;
    }
    float runLength = mModel.GetMotionLength(mBaseMotions[BASE_MOTION_RUN]);
    if (0.0f == runLength) {
        runLength = 1.0f;
    }
    float walk = mMotionSpeeds.x;
    float run = mMotionSpeeds.z;
    float speed = mInertia / step;
    float blend;
    float walkSpeed;
    float runSpeed;
    if (speed < walk) {
        blend = speed / walk;
        walkSpeed = 1.0f;
        runSpeed = 0.0f;
    } else if (speed < run) {
        blend = 1.0f;
        runSpeed = 0.0f;
        walkSpeed = 1.0f + (speed - walk) / (run - walk);
    } else {
        blend = 2.0f;
        walkSpeed = 0.0f;
        runSpeed = 0.1f * (speed / run - 1.0f) + 1.0f;
    }
    if ((atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength() > 250.0f * 250.0f) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        if (blend < 0.5f) {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WAIT], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else if (blend < 1.5f) {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WALK], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, walkSpeed);
        } else {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_RUN], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, runSpeed);
        }
    } else {
        mModel.SetActiveSetNum(3);
        float idleWeight = 1.0f - blend;
        if (idleWeight < 0.0f) {
            idleWeight = 0.0f;
        } else if (idleWeight > 1.0f) {
            idleWeight = 1.0f;
        }
        mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WAIT], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionWeight(0, idleWeight);
        mModel.SetMotionSpeed(0, 1.0f);
        float walkWeight = 1.0f - fabsf(1.0f - blend);
        if (walkWeight < 0.0f) {
            walkWeight = 0.0f;
        } else if (walkWeight > 1.0f) {
            walkWeight = 1.0f;
        }
        mModel.SetMotion(1, mBaseMotions[BASE_MOTION_WALK], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(1, walkSpeed);
        mModel.SetMotionWeight(1, walkWeight);
        float runWeight = blend - 1.0f;
        if (runWeight < 0.0f) {
            runWeight = 0.0f;
        } else if (runWeight > 1.0f) {
            runWeight = 1.0f;
        }
        mModel.SetMotion(2, mBaseMotions[BASE_MOTION_RUN], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(2, runSpeed);
        mModel.SetMotionWeight(2, runWeight);
    }
}

// Motion callback: turns the neck and the spine.
void Em401_01_WhiteLeoPard::MotionCallback(atn::MotionBuffer* buffers, int count) {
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
                atn::Quaternion rotation;
                rotation = buffers[i].mRotation;
                rotation *= atn::RotQuaternionX(0.9f * mTurnTwist + mLeanTwist);
                buffers[i].mRotation = rotation;
            }
        }
    }
}

// Node callback: turns the neck and the waist.
void Em401_01_WhiteLeoPard::NodeCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node) {
    if (mSightControl.TurnNode(matrix, node)) {
        return;
    }
    const char* name = node.mName;
    if (strcmp(name, "neck") == 0) {
        if (mMainArms == 0) {
            atn::Vector3 translation = atn::GetTranslation(*matrix);
            matrix->SetTranslation(0.0f, 0.0f, 0.0f);
            matrix->PreMultiply(atn::RotMatrix('y', mTurnTwist - 0.7f * mLeanTwist));
            matrix->SetTranslation(translation);
        }
    } else if (strcmp(name, "waist") == 0) {
        if (mCtrlMode != CONTROL_MODE_EVENT) {
            atn::Vector3 translation = atn::GetTranslation(*matrix);
            matrix->SetTranslation(0.0f, 0.0f, 0.0f);
            matrix->PreMultiply(atn::EulerMatrix(0.0f, mBodyTurn, 0.1f * mBodyTurn));
            matrix->SetTranslation(translation);
        }
    }
}

void Em401_01_WhiteLeoPard::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    if (mVaryCollisionRadius) {
        if (mMainArms != 0) {
            if (!GetHide()) {
                mColliSphere.mRadius += 2.0f;
            }
        } else if (mInertia > 2.0f * mMotionSpeeds.x && mMotionSpeeds.z > 2.005f * mMotionSpeeds.x) {
            mColliSphere.mRadius += 2.0f *
                                    ((mInertia - 2.0f * mMotionSpeeds.x) / (mMotionSpeeds.z - 2.0f * mMotionSpeeds.x));
        }
    }
    mColliSphere.mRadius *= 1.5f;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start(mPosition.x, mPosition.y + mColliSphere.mRadius, mPosition.z);
    atn::Vector3 end;
    int nodeNo = mModel.GetNodeNoByName("tale", 0);
    if (nodeNo > -1) {
        end = atn::GetTranslation(mModel.GetPose().mNodeMtx[nodeNo]);
        end.y -= 1.0f;
    } else {
        end = start;
        end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    }
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
    mHateLinePosition = atn::GetTranslation(*mModel.GetNodeMatrix("neck"));
    mHateLineRadius = 3.0f;
}

void Em401_01_WhiteLeoPard::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = 5.0f;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += sphere.mRadius;
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 5.0f;
    sphere.mPosition = atn::GetTranslation(*mModel.GetNodeMatrix("tale"));
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em401_01_WhiteLeoPard::UpdateDamageSphere() {
    if (mDamageSpheres.size() != 0) {
        mDamageSpheres[0].mRadius = 5.0f;
        mDamageSpheres[0].mPosition = mPosition + mColliOffset;
        mDamageSpheres[0].mPosition.y += mDamageSpheres[0].mRadius;
        mDamageSpheres[1].mRadius = 5.0f;
        mDamageSpheres[1].mPosition = atn::GetTranslation(*mModel.GetNodeMatrix("tale"));
        mDamageSpheres[1].mPosition.y -= 5.0f;
    }
}

void Em401_01_WhiteLeoPard::StartDash() {
    mActionMode = ACTION_MODE_DASH;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_RNS00, 0.0f, 1, 0, 0.1f, 1);
    if (mDashTarget != 0) {
        mDashDirection = mDashTarget->GetPosition() - mPosition;
    } else {
        mDashDirection = GetDirection();
    }
    mDashDirection.y = 0.0f;
    mDashDistance = mDashDirection.GetLength();
    mDashDirection.Normalize();
    mDashSpeed = 1.5f;
    mRotation.y = atn::GetRotationFromDirection(mDashDirection).y;
    mRushWait = 20;
}

void Em401_01_WhiteLeoPard::UpdateDash() {
    if (--mRushWait < 0) {
        mActionMode = ACTION_MODE_NORMAL;
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_ATTACK) {
            SetControlMode(CONTROL_MODE_QUADRUPED);
        }
        mAttackWaitTimer = 0;
        return;
    }
    mDashSpeed += 0.3f;
    // BUG: MAX instead of MIN, the dash has its full speed at once.
    mDashSpeed = MAX(mDashSpeed, 6.0f);
    atn::Vector3 move = mDashDirection * mDashSpeed;
    atn::ColliResult entry;
    atn::Sphere shape = GetColliSphere(mPosition);
    atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius,
                                             atn::ColliAttribute::FLAG_PASS_ENEMY | atn::ColliList::QUERY_NO_CHARA,
                                             &mColliCapsule, 0);
    mPosition = entry.mPosition;
    mPosition -= mColliOffset;
    mPosition.y -= shape.mRadius;
    if (mDashSpeed >= 3.0f) {
        BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_WHITE_LEOPARD_RUSH), mHitId, 0.0f, 30, -1);
    }
}

// Removed by the linker. Reconstructed from the texts from "em401_01_WhiteLeoPard" at 0x80749A99 to "AttackTime",
// behind those of all other functions, from the six members after mMindows and from Em204BigMulue::SetMindows; the name
// and body are not proven.
void Em401_01_WhiteLeoPard::InitMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em401_01_WhiteLeoPard");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddBool("DamageIgnore", &mDamageIgnore, 0, 0);
    folder->AddFloat("ReturnEndLength", &mReturnEndLength, 0.0f, 1000.0f, 1.0f, 0, 0);
    folder->AddInt("UpPhysicalAttack", &mUpPhysicalAttack, 0, 10000, 1, 0, 0);
    folder->AddInt("interval", &mInterval, 0, 1000, 1, 0, 0);
    folder->AddInt("AttackTime", &mAttackTime, 0, 1000, 1, 0, 0);
}
