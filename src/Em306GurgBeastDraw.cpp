#include "Em306GurgBeast.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// The left stick gives the direction seen from the camera.
inline void Em306GurgBeast::ControlByPad() {
    atn::Vector3 rotation;
    rotation.x = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    rotation.y = 0.0f;
    rotation.z = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    float power = rotation.GetLength();
    if (power < 0.4f) {
        rotation = mRotation;
    } else {
        float cameraRotation = atn::RenderManager::instance_->GetCamera().GetRotation().y;
        atn::DirectionToRotation(rotation);
        rotation.y = cameraRotation - rotation.y;
    }
    MoveRidden(rotation, power);
}

// The nearest one.
inline void Em306GurgBeast::SelectHomePoint() {
    float nearest = 1e16f;
    for (unsigned int i = 0; i < mHomePoints.size(); i++) {
        const gs::WarpPoint* point = mHomePoints[i];
        float squareDistance = (point->mPosition - mPosition).GetSquareLength();
        if (squareDistance < nearest) {
            mHomePoint = point;
            nearest = squareDistance;
        }
    }
}

Em306GurgBeast::Em306GurgBeast(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point),
      mRushTarget(0),
      mRushDirection(0.0f, 0.0f, 0.0f),
      mSkillId(db::SKILL_ID_GURG_BEAST_RUSH),
      mWaitFrame(30),
      mHomePoint(0),
      mUnk1520(0),
      mRidePlayer(0),
      mReride(0),
      mSeatMatrix(0),
      mUnk1534(0),
      mUnk1538(0),
      mUnk153C(0),
      mAttackHitId(0),
      mAttackHitIdTimer(0),
      mHitsRider(0),
      mIsFast(0),
      mNoRiderTime(-1),
      mPlayerHitRest(3),
      mRiderHitRest(3),
      mNoTargetTime(300),
      mMoveLength(0.0f) {
    mRider = 0;
    mRide = 0;
    mRidingPlayer = 0;
    const char* ride = strstr(point->mUserData, "ride=");
    if (ride != 0) {
        mRide = atn::atoi(ride + 5);
    }
    if (strstr(point->mUserData, "rideplayer") != 0) {
        mRidePlayer = 1;
    }
    if (mRidePlayer && strstr(point->mUserData, "reride") != 0) {
        mReride = 1;
    }
    char path[0x100];
    char name[0x100];
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_em306_00_00.csv\0");
    }
    mDbFile.LoadRequest(path);
}

Em306GurgBeast::~Em306GurgBeast() {}

bool Em306GurgBeast::Query() {
    bool result = true;
    if (IsLoading()) {
        result = false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        result = false;
    }
    if (mDbFile.IsLoading()) {
        result = false;
    }
    if (result) {
        ReadParameter(mDbFile.GetBuffer(), mDbFile.GetSize());
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO | CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mRider = EnemyManager::instance_->FindByScriptId(mRide);
        if (mRider != 0) {
            atn::Matrix3x4* seat = mModel.GetNodeMatrix("seatpoint");
            if (seat != 0) {
                mRider->mAttachMatrix = seat;
            }
            if (mRidePlayer) {
                mHitsRider = 1;
            }
        }
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        StartIdle();
    }
    return result;
}

void Em306GurgBeast::ReadParameter(const char* data, unsigned int size) {
    atn::Csv csv(data, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "SkillId") == 0) {
            mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "WaitFrame") == 0) {
            mWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "HomePoint") == 0) {
            const GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
            if (scene != 0) {
                cell = csv.GetNextCell();
                while (cell != 0 && *cell != '\0' && !mHomePoints.full()) {
                    const gs::WarpPoint* point = scene->FindPoint(atoi(cell));
                    if (point != 0) {
                        mHomePoints.push_back(point);
                    }
                    cell = csv.GetNextCell();
                }
            }
        }
    } while (csv.NextLine());
}

void Em306GurgBeast::Execute() {
    if (!mRemote || !IsLiving()) {
        UpdateActionMode();
    }
    if (mRider != 0) {
        // The rider plays the motions of the beast.
        mRider->Deactivate();
        int count = mModel.GetActiveSetNum();
        mRider->GetModel()->SetActiveSetNum(count);
        for (int i = 0; i < count; i++) {
            mRider->GetModel()->SetMotionWeight(i, mModel.GetMotionWeight(i));
            mRider->GetModel()->SetMotionSpeed(i, mModel.GetMotionSpeed(i));
            mRider->GetModel()->SetMotionFrame(i, mModel.GetMotionFrame(i));
            mRider->GetModel()->SetMotion(i, mModel.GetMotionNo(i), 0.0f, mModel.IsMotionLoop(i), 0, 0.1f, 1);
        }
    }
    UpdateStatus();
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
    UpdateColliCapsule();
    if (mRider != 0) {
        mRider->Update();
        mRider->GetSightControl().Update();
        if (mRidePlayer) {
            if (mRider != 0 && mRiderHitRest == 0) {
                SetActionMode(ACTION_MODE_THROW_OFF);
                mRiderHitRest--;
            } else if (mRider->IsDead()) {
                // The rider is dead: the player can ride the beast.
                mRider->Activate();
                mRider->mAttachMatrix = 0;
                mRider->GetSightControl().ClearTarget(0.3f);
                mRider->GetModel()->SetActiveSetNum(1);
                mRider->GetModel()->SetMotionWeight(0, 1.0f);
                mRider->GetModel()->SetMotionSpeed(0, 1.0f);
                mRider->GetModel()->SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
                mRider = 0;
                BattleTask::instance_->SetHate(0, this, 0);
                ClearAiAction(0, 1, 1, 1);
                mAIData.mTarget = 0;
                SetTeam(0);
                SetActionMode(ACTION_MODE_NO_RIDER);
                mNoRiderTime = 300;
            }
        }
    }
    if (mRidePlayer) {
        PlaceRider();
    }
}

// The capsule reaches from the body to the tail. The orders of the strings and constants show that it
// is no inline member and stands behind Execute.
void Em306GurgBeast::UpdateColliCapsule() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start(mPosition.x, mPosition.y + mColliSphere.mRadius, mPosition.z);
    atn::Vector3 end;
    int nodeNo = mModel.GetNodeNoByName("tail", 0);
    if (nodeNo > -1) {
        end = mModel.GetPose().mNodeMtx[nodeNo].GetTranslation();
        end.y -= 1.0f;
    } else {
        end = start;
        end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    }
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

void Em306GurgBeast::Draw() {
    DrawRegister();
    if (mRider != 0) {
        mRider->DrawRegister();
    }
}

int Em306GurgBeast::PreDamaged(AttackInfo& info) {
    info.mForce *= 0.0f;
    if (mHitsRider) {
        // The rider is hit instead of the beast.
        if (mRider != 0) {
            info.mTarget = mRider;
            mRider->Damaged(info, 1);
            mRiderHitRest--;
        } else if (mRidingPlayer != 0) {
            info.mTarget = mRidingPlayer;
            mRidingPlayer->Damaged(info, 1);
            if (mIsFast) {
                mPlayerHitRest--;
            }
        }
        return 0;
    }
    return 1;
}

void Em306GurgBeast::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        SetActionMode(ACTION_MODE_DEAD);
    }
}

void Em306GurgBeast::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_IDLE);
}

void Em306GurgBeast::SetActionMode(int mode) {
    if (mRemote) {
        return;
    }
    int prevMode = mActionMode;
    mAction.Clear();
    mActionMode = mode;
    switch (mode) {
    case ACTION_MODE_IDLE:
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_WAIT:
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_READY_TARGET:
    case ACTION_MODE_READY_HOME:
        PlayMotion(MOTION_ID::CH_SK02B, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_RUSH_TARGET:
    case ACTION_MODE_RUSH_HOME:
        PlayMotion(MOTION_ID::CH_SK01A, 1.0f, 0.0f, 0, 1);
        mAction.mHitId = BattleTask::instance_->GetHitId();
        mRotation.y = atn::GetRotationFromDirection(mRushDirection).y;
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_TURN_AROUND:
        PlayMotion(MOTION_ID::CH_SK01C, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_STOP:
        PlayMotion(MOTION_ID::CH_SK02C, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_DEAD:
        if (mTeam == 1) {
            if (IsDead() && prevMode != ACTION_MODE_DEAD) {
                SetDead();
            }
            if (mCtrlMode != CONTROL_MODE_AI) {
                SetControlMode(CONTROL_MODE_AI);
            }
            PlayMotion(MOTION_ID::CH_DDA00A, 1.0f, 0.0f, 0, 1);
            mAction.mEnableControlMotion = 0;
            if (mRider != 0) {
                mRider->Activate();
                mRider->mAttachMatrix = 0;
                mRider->GetSightControl().ClearTarget(0.3f);
                mRider = 0;
            }
        }
        break;
    case ACTION_MODE_NO_RIDER:
        mAction.mEnableControlMotion = 1;
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 1, 0, 0.1f, 1);
        break;
    case ACTION_MODE_GET_ON:
        PlayerManager::instance_->GetCharaTop()->StartRideBeast(this);
        break;
    case ACTION_MODE_RIDDEN:
        mRidingPlayer = PlayerManager::instance_->GetCharaTop();
        if (mRidingPlayer != 0) {
            mSeatMatrix = mModel.GetNodeMatrix("seatpoint");
            if (mSeatMatrix != 0) {
                mRidingPlayer->mAttachMatrix = mSeatMatrix;
            }
        }
        break;
    case ACTION_MODE_THROW_OFF:
        PlayMotion(MOTION_ID::CH_SK02B, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    }
}

void Em306GurgBeast::UpdateActionMode() {
    mAction.mTimer++;
    if (IsLiving() && mActionMode != ACTION_MODE_IDLE && mTeam != 0 && !CanFight() && mRidingPlayer == 0) {
        SetActionMode(ACTION_MODE_IDLE);
    }
    switch (mActionMode) {
    case ACTION_MODE_IDLE:
        if (CanFight()) {
            SetActionMode(ACTION_MODE_WAIT);
        }
        UpdateAction();
        break;
    case ACTION_MODE_WAIT:
        if (mAction.mIsEnd) {
            if (mHomePoint == 0) {
                mRushTarget = mAIData.mTarget;
                if (mRider != 0 && mRushTarget != 0) {
                    if (mRushTarget->GetModel()->GetNodeMatrix("neck") != 0) {
                        mRider->GetSightControl().SetTargetNode(mRushTarget->GetModel(), "neck",
                                                                atn::constant::VEC3_ZERO, 0.3f);
                    } else if (mRushTarget->GetModel()->GetNodeMatrix("head") != 0) {
                        mRider->GetSightControl().SetTargetNode(mRushTarget->GetModel(), "head",
                                                                atn::constant::VEC3_ZERO, 0.3f);
                    } else {
                        mRider->GetSightControl().SetTargetNode(mRushTarget->GetModel(), 0, atn::constant::VEC3_ZERO,
                                                                0.3f);
                    }
                }
                SetActionMode(ACTION_MODE_READY_TARGET);
            } else {
                SetActionMode(ACTION_MODE_READY_HOME);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_READY_TARGET:
    case ACTION_MODE_READY_HOME:
        if (mAction.mIsEnd) {
            SetActionMode(mActionMode == ACTION_MODE_READY_TARGET ? ACTION_MODE_RUSH_TARGET : ACTION_MODE_RUSH_HOME);
        }
        UpdateAction();
        break;
    case ACTION_MODE_RUSH_TARGET:
    case ACTION_MODE_RUSH_HOME:
        if (mAction.mIsEnd) {
            SetActionMode(mAction.mNextMode);
        }
        UpdateAction();
        break;
    case ACTION_MODE_TURN_AROUND:
    case ACTION_MODE_STOP:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_WAIT);
            if (mHomePoint != 0) {
                mAction.mTimer = mWaitFrame;
            }
            if (mHomePoint == 0) {
                SelectHomePoint();
            } else {
                mHomePoint = 0;
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_DEAD:
        if (mTeam == 1) {
            UpdateDead();
        }
        GetOff(0);
        break;
    case ACTION_MODE_NO_RIDER:
        if (mAction.mIsEnd) {
            CharaTask* player = PlayerManager::instance_->GetCharaTop();
            atn::Vector3 difference = mPosition - player->GetPosition();
            if (difference.GetLength() < 20.0f && player->IsNormalMode(0)) {
                if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                    GetOn(player);
                }
                GameUI::IconInfo help;
                help.mHasPriority = 1;
                help.mAction = GameUI::IconInfo::ICON_TALK;
                help.mGimmickAction = GameUI::IconInfo::ICON_SUB_RIDE;
                if (GameUI::instance_->mButtonRHelp.mHasPriority == 0) {
                    GameUI::instance_->mButtonRHelp = help;
                }
            }
            if (!mReride) {
                if (mNoRiderTime >= 0) {
                    mNoRiderTime--;
                }
                if (mNoRiderTime == 0) {
                    SetTeam(1);
                    SetActionMode(ACTION_MODE_IDLE);
                    mHitsRider = 0;
                }
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_GET_ON:
        if (PlayerManager::instance_->GetCharaTop()->GetModel()->GetMotionFrame(0) > 31.0f) {
            SetActionMode(ACTION_MODE_RIDDEN);
        }
        break;
    case ACTION_MODE_RIDDEN:
        if (mRidingPlayer != 0) {
            if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
                UpdateAction();
                break;
            }
            if (mRidingPlayer->IsDead()) {
                GetOff(1);
            }
            if (!mReride) {
                if (mAIData.mTarget == 0 || (mAIData.mTarget != 0 && mAIData.mTarget->IsDead())) {
                    if (mNoTargetTime > 0) {
                        mNoTargetTime--;
                    }
                    if (mNoTargetTime == 0) {
                        SetActionMode(ACTION_MODE_THROW_OFF);
                        break;
                    }
                }
            } else {
                mNoTargetTime = 300;
            }
            ControlByPad();
        } else {
            MoveRidden(mRotation, 0.0f);
        }
        SelectRiddenMotion();
        if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
            GetOff(1);
        } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_Z)) {
            if (GameTask::instance_ != 0) {
                GameTask::instance_->GetCamera().StartRollBack(0, 0, -1.0f);
            }
        } else if (atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            mIsFast = 1;
        } else {
            mIsFast = 0;
        }
        if (mTeam == 1) {
            GetOff(0);
        }
        if (mPlayerHitRest <= 0) {
            SetActionMode(ACTION_MODE_THROW_OFF);
        }
        break;
    case ACTION_MODE_THROW_OFF:
        if (mAction.mState == 0 && mModel.GetMotionFrame(0) >= 30.0f) {
            // The beast throws its rider off.
            if (mRidingPlayer != 0) {
                if (BattleTask::instance_ != 0 && PlayerManager::instance_ != 0 &&
                    PlayerManager::instance_->GetCharaTop() != 0) {
                    BattleTask::instance_->ReplaceChara(this, PlayerManager::instance_->GetCharaTop());
                }
                mRidingPlayer->SetControlMode(CONTROL_MODE_PLAYER);
                mRidingPlayer->StopMove();
                mRidingPlayer->mAttachMatrix = 0;
                atn::Vector3 move = mRidingPlayer->GetDirection();
                move.Transform(atn::RotMatrixY(PI));
                move *= 2.0f;
                mRidingPlayer->mVelocity = move;
                mRidingPlayer->StartKnockdown(move, -1, 0);
                mRidingPlayer = 0;
                if (mNoTargetTime == 0) {
                    SetTeam(1);
                    SetActionMode(ACTION_MODE_IDLE);
                    mHitsRider = 0;
                } else {
                    SetActionMode(ACTION_MODE_NO_RIDER);
                    mNoRiderTime = 300;
                }
            } else if (mRider != 0) {
                mRider->Activate();
                mRider->mAttachMatrix = 0;
                mRider->GetSightControl().ClearTarget(0.3f);
                atn::Vector3 move = mRider->GetDirection();
                move.Transform(atn::RotMatrixY(PI));
                move *= 2.0f;
                mRider->mVelocity = move;
                mRider->StartKnockdown(move, -1, 0);
                mRider = 0;
                BattleTask::instance_->SetHate(0, this, 0);
                ClearAiAction(0, 1, 1, 1);
                mAIData.mTarget = 0;
                SetTeam(0);
                SetActionMode(ACTION_MODE_NO_RIDER);
                mNoRiderTime = 300;
            }
            mAction.mState++;
        }
        mAction.mEnableControlMotion = 0;
        break;
    default:
        SetActionMode(ACTION_MODE_IDLE);
        break;
    }
}

void Em306GurgBeast::UpdateAction() {
    float speed = 0.0f;
    float speedRate = 1.0f;
    atn::Vector3 rotation(mRotation);
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
        case ACTION_MODE_IDLE:
            mAction.mIsEnd = 1;
            break;
        case ACTION_MODE_WAIT:
            if (mAction.mTimer > mWaitFrame) {
                mAction.mIsEnd = 1;
            }
            break;
        case ACTION_MODE_READY_TARGET:
        case ACTION_MODE_READY_HOME: {
            atn::Vector3 target(mHomePoint == 0 ? mRushTarget->GetPosition() : mHomePoint->mPosition);
            atn::Vector3 direction = target - mPosition;
            if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                direction.Normalize();
            }
            mRushDirection = direction;
            mRushDirection.y = 0.0f;
            float frame = mModel.GetMotionFrame(0);
            if (frame >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            if (frame >= 15.0f) {
                rotation = atn::GetRotationFromDirection(mRushDirection);
            }
            break;
        }
        case ACTION_MODE_RUSH_TARGET:
        case ACTION_MODE_RUSH_HOME:
            if (mAction.mState == 0) {
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mState++;
                    mModel.SetMotion(0, MOTION_ID::CH_SK01B, 0.0f, 1, 0, 0.1f, 1);
                }
            } else if (mAction.mState == 1) {
                atn::Vector3 target(mHomePoint == 0 ? mRushTarget->GetPosition() : mHomePoint->mPosition);
                atn::Vector3 direction = target - mPosition;
                direction.y = 0.0f;
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                float turn = 0.003f * PI;
                atn::Vector3 difference = atn::GetRotationFromDirection(direction) -
                                          atn::GetRotationFromDirection(mRushDirection);
                difference.y = atn::NormalizeAngle(difference.y);
                mRushDirection.Transform(atn::RotMatrixY(difference.y > 0.0f ? turn : -turn));
                speed = 1.0f;
                rotation = atn::GetRotationFromDirection(mRushDirection);
                speedRate = 2.0f;
                if (mActionMode == ACTION_MODE_RUSH_TARGET) {
                    if (!mRushTarget->IsLiving() || mRushTarget->IsIgnoreHit(mAction.mHitId, 0)) {
                        mAction.mIsEnd = 1;
                        // 15 degrees
                        if (mRushDirection.Dot(direction) > 0.9659258f) {
                            mAction.mNextMode = ACTION_MODE_STOP;
                        } else {
                            mAction.mNextMode = ACTION_MODE_TURN_AROUND;
                        }
                    } else if (mRushDirection.Dot(direction) < -0.25881904f) {  // 105 degrees
                        mAction.mIsEnd = 1;
                        mAction.mNextMode = ACTION_MODE_STOP;
                    } else if (mAction.mTimer > 180) {
                        mAction.mIsEnd = 1;
                        mAction.mNextMode = ACTION_MODE_READY_TARGET;
                    } else {
                        const db::Skill* skill = db::GetSkill(mSkillId);
                        BattleTask::Order()->Attack(this, skill, mAction.mHitId, 0.0f, skill->mEffect.mDuration, -1);
                    }
                } else {
                    if (mRushDirection.Dot(direction) < -0.25881904f) {
                        mAction.mIsEnd = 1;
                        mAction.mNextMode = ACTION_MODE_TURN_AROUND;
                    } else if (mAction.mTimer > 180) {
                        mAction.mIsEnd = 1;
                        mAction.mNextMode = ACTION_MODE_TURN_AROUND;
                    } else {
                        const db::Skill* skill = db::GetSkill(mSkillId);
                        BattleTask::Order()->Attack(this, skill, mAction.mHitId, 0.0f, skill->mEffect.mDuration, -1);
                    }
                }
            }
            break;
        case ACTION_MODE_TURN_AROUND: {
            float frame = mModel.GetMotionFrame(0);
            if (frame >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            if (frame <= 57.0f) {
                // It slides on while it turns around in 57 frames.
                float distance = 115.0f / 57.0f;
                float step = atn::RenderConfig::Order()->GetFrameStep();
                atn::Vector3 move = mRushDirection * distance;
                move *= step;
                atn::ColliResult entry;
                atn::ColliList::GetInstance()->FindSphereHit(&entry, mColliSphere.mCenter, move, mColliSphere.mRadius,
                                                             atn::ColliAttribute::FLAG_PASS_ENEMY, &mColliCapsule, 0);
                mPosition = entry.mPosition;
                mPosition -= mColliOffset;
                mPosition.y -= mColliSphere.mRadius;
                if ((entry.mFlags & atn::ColliResult::HIT_GROUND) != atn::ColliResult::HIT_GROUND) {
                    mRushDirection.y += Config::Order()->GetGravity();
                } else {
                    mRushDirection.y = 0.0f;
                }
                mRotation.y += PI / 57.0f;
                return;
            }
            break;
        }
        case ACTION_MODE_STOP: {
            float frame = mModel.GetMotionFrame(0);
            if (frame >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            if (frame <= 15.0f) {
                atn::Vector3 velocity(mVelocity);
                float currentSpeed = mInertia;
                MoveWithTurn(speed, rotation, speedRate, 1);
                mVelocity.x = velocity.x;
                mVelocity.z = velocity.z;
                mInertia = currentSpeed;
                return;
            }
            break;
        }
        case ACTION_MODE_NO_RIDER:
            mAction.mIsEnd = 1;
            break;
        case ACTION_MODE_GET_ON:
            break;
        case ACTION_MODE_RIDDEN:
            return;
        }
    } else {
        UpdateAutoMove();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * speedRate, 0);
}

void Em306GurgBeast::MoveRidden(const atn::Vector3& targetRotation, float power) {
    atn::Vector3 position(mPosition);
    atn::Vector3 rotation(mRotation);
    atn::Vector3 front = GetDirection();
    float angle = atn::NormalizeAngle(targetRotation.y - rotation.y);
    float step = atn::RenderConfig::instance_->GetFrameStep();
    angle = MIN(PI / 2.0f, MAX(-PI / 2.0f, angle));
    // The faster it is, the more slowly it turns and stops.
    float brake = 0.1f * MAX(1.0f, 2.0f - mInertia);
    float turn = 0.3f / MAX(1.0f, 0.6f * mInertia);
    mVelocity.x -= mVelocity.x * MIN(1.0f, brake * step);
    mVelocity.z -= mVelocity.z * MIN(1.0f, brake * step);
    float rotationY = rotation.y;
    float turnAngle = angle * turn;
    rotationY += turnAngle;
    rotation.y = rotationY;
    atn::Vector3 move;
    if (power > 0.4f) {
        power = (power - 0.4f) / 0.6f;
        power *= mIsFast ? 1.0f : 0.3f;
        move.Set(0.0f, 0.0f, 0.4f * power);
        move.Transform(atn::RotMatrixY(rotation.y));
    } else {
        move.Set(0.0f, 0.0f, 0.0f);
    }
    move.x *= MIN(1.0f, step);
    move.y *= MIN(1.0f, step);
    move.z *= MIN(1.0f, step);
    if (!mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY)) {
        mVelocity.y += step * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    }
    move += mVelocity;
    if (move.y < -6.0f) {
        move.y = -6.0f;
    }
    int rotate = 1;
    if (mRidingPlayer != 0) {
        mRidingPlayer->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }
    atn::Vector3 prevPosition(position);
    atn::ColliResult entry;
    atn::Sphere sphere = GetColliSphere(position);
    int hit =
        atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius, GetColliMask(),
                                                 &mColliCapsule, 0);
    position = entry.mPosition;
    position -= mColliOffset;
    position.y -= sphere.mRadius;
    if (hit != 0 && (entry.mFlags & atn::ColliResult::HIT_GROUND) == atn::ColliResult::HIT_GROUND) {
        move.y = 0.0f;
    }
    mFloorAttribute = entry.mAttribute != 0 ? entry.mAttribute->mId : -1;
    if (mRidingPlayer != 0) {
        mRidingPlayer->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
    }
    mNoCollisionCount = 0;
    if ((mCharaFlags & CHARA_FLAG_ABOVE_ZERO) == CHARA_FLAG_ABOVE_ZERO && position.y < 0.0f) {
        position.y = 0.0f;
        move.y = 0.0f;
    }
    mMoveLength = move.GetLengthXZ();
    if (mMoveLength >= 2.0f) {
        const db::Skill* skill = db::GetSkill(mSkillId);
        BattleTask::instance_->Attack(this, skill, mAttackHitId, 0.0f, skill->mEffect.mDuration, -1);
    }
    mPosition = position;
    if (rotate) {
        mRotation = rotation;
    }
    mVelocity = move;
    mInertia = move.GetLengthXZ();
    if (mUnk153C && mInertia < 0.4f) {
        mUnk153C = 0;
    }
}

void Em306GurgBeast::SelectRiddenMotion() {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    if (mMoveLength > 0.3f) {
        atn::Vector3 direction(mVelocity.x, 0.0f, mVelocity.z);
        direction.Normalize();
        atn::Vector3 front = GetDirection();
        if (direction.Dot(front) < (float)cos(PI / 4.0f)) {
            mModel.SetMotion(0, MOTION_ID::CH_SK02C, 0.0f, 0, 0, 0.1f, 1);
        } else {
            mModel.SetMotion(0, MOTION_ID::CH_SK01B, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, MIN(1.3f, MAX(0.5f, 0.5f * mMoveLength)));
        }
    } else {
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 1, 0, 0.1f, 1);
    }
    mAttackHitIdTimer--;
    if (mAttackHitIdTimer < 0) {
        mAttackHitIdTimer = 30;
        mAttackHitId = BattleTask::instance_->GetHitId();
    }
}

void Em306GurgBeast::PlaceRider() {
    if (mRidingPlayer == 0 || mSeatMatrix == 0 || mActionMode == ACTION_MODE_THROW_OFF) {
        return;
    }
        int motionNo = MOTION_ID::CH_RIDE_WTS_03;
        if (mIsFast && mMoveLength >= 4.0f) {
            motionNo = MOTION_ID::CH_RIDE_RNN_00;
        }
        mRidingPlayer->GetModel()->SetActiveSetNum(1);
        mRidingPlayer->GetModel()->SetMotionWeight(0, 1.0f);
        mRidingPlayer->GetModel()->SetMotionSpeed(0, 0.0f);
        mRidingPlayer->GetModel()->SetMotionFrame(0, mModel.GetMotionFrame(0));
        mRidingPlayer->GetModel()->SetMotion(0, motionNo, 0.0f, 1, 0, 0.1f, 1);
        mRidingPlayer->mAttachMatrix = mSeatMatrix;
        mRidingPlayer->SetPosition(mSeatMatrix->GetTranslation());
        mRidingPlayer->SetRotation(mRotation);
        mRidingPlayer->Update();
}

void Em306GurgBeast::GetOn(CharaTask* player) {
    player->SetSeatChara(this);
    SetActionMode(ACTION_MODE_GET_ON);
    mNoRiderTime = -1;
    mPlayerHitRest = 3;
    mAction.mTimer = 0;
    mNoTargetTime = 300;
    if (player->GetHide()) {
        player->EndHide();
    }
    if (player->GetCrouch()) {
        player->SetCrouch(0);
    }
    if (player->mCarriedChara != 0) {
        player->SetCarriedChara(0, 1);
    }
    if (player->HasCannonball()) {
        player->ReleaseCannonball();
    }
    player->EndAttractHate(0);
}

void Em306GurgBeast::GetOff(int release) {
    if (mRidingPlayer != 0) {
        if (BattleTask::instance_ != 0 && PlayerManager::instance_ != 0 &&
            PlayerManager::instance_->GetCharaTop() != 0) {
            BattleTask::instance_->ReplaceChara(this, PlayerManager::instance_->GetCharaTop());
        }
        if (!mRidingPlayer->IsDead()) {
            mRidingPlayer->SetControlMode(CONTROL_MODE_PLAYER);
        }
        mRidingPlayer->StopMove();
        mRidingPlayer->mAttachMatrix = 0;
        // It jumps off to the left side.
        atn::Vector3 move = mRidingPlayer->GetDirection();
        move.Transform(atn::RotMatrixY(-PI / 2.0f));
        move *= 5.0f;
        mRidingPlayer->mVelocity = move;
        mRidingPlayer->SetSeatChara(0);
        mRidingPlayer = 0;
        if (release) {
            SetActionMode(ACTION_MODE_NO_RIDER);
            mNoRiderTime = 300;
        }
    }
}

void Em306GurgBeast::SetMindows(atn::MindowsFolder* folder) {
    char name[0x100];
    sprintf(name, "Em306 GurgBeast[%d]\0", mScriptID);
    AddTransformMindows(mMindows.CreateFolder(folder, name));
}
