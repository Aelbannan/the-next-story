#include "Em205Ogre.h"

#include <boost/bind.hpp>
#include <float.h>
#include <macros.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "SkillEffectManager.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "atn/Vector3.h"
#include "chr/ControlWall.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

Em205Ogre::Em205Ogre(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mAttackDirection(0.0f, 0.0f, 0.0f), mAttackDistance(40.0f),
      mSkillId(db::SKILL_ID_OGRE_ATTACK), mSwingSkillId(db::SKILL_ID_OGRE_SWING), mSpitSkillId(db::SKILL_ID_OGRE_SPIT),
      mWaitFrame(90), mHealCircle(0), mGoToHealCircle(0), mHealCircleMoveHpMin(0), mHealCircleMoveHpMax(100),
      mUnk150C(0) {
    mStatus.mImmuneCondition &= ~CharaStatus::COND_STONE;
    // Both literals are followed by a second zero in the string pool (0x80746837, 0x80746863).
    char name[0x100];
    char path[0x100];
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_em205_00_00.csv\0");
    }
    mDbFile.LoadRequest(path);
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        if (map->GetMapType() == MapTask::MAP_TYPE_DUNGEON && map->GetMapId() == db::DUNGEON_BANDIT_STOREHOUSE &&
            map->GetMapSubId() == 2) {
            mGm001000a02Eff.reset(new (MEMORY_TAG_3, "", "", 0) atn::EffFile);
            mGm001000a02Eff->LoadRequest("/data/eff/gm001_000a02.eff");
        }
    }
    mNoDetect = 1;
    mInfoOffsetY = 4.0f;
}

bool Em205Ogre::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mDbFile.IsLoading()) {
        return false;
    }
    if (mGm001000a02Eff && mGm001000a02Eff->IsLoading()) {
        return false;
    }
    ReadSpecialParameter(mDbFile.GetBuffer(), mDbFile.GetSize());
    mInfoOffsetY = 2.5f * mScale.y;
    if (mGimmick != 0) {
        mGimmick->SetTaskPause(0);
        mGimmick->FreezeTask();
    }
    StartIdle();
    mStatus.mImmuneCondition |= CharaStatus::COND_SLOW;
    mStatus.mImmuneCondition |= CharaStatus::COND_WEAK_SLOW;
    mStatus.mImmuneCondition |= CharaStatus::COND_BETOBETO;
    mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW;
    mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
    return true;
}

void Em205Ogre::ReadSpecialParameter(const char* text, unsigned int size) {
    atn::Csv csv(text, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "SkillId") == 0) {
            mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "SwingSkillId") == 0) {
            mSwingSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "SpitSkillId") == 0) {
            mSpitSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "WaitFrame") == 0) {
            mWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackDistance") == 0) {
            mAttackDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "HealCircleMoveHpMin") == 0) {
            mHealCircleMoveHpMin = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "HealCircleMoveHpMax") == 0) {
            mHealCircleMoveHpMax = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void Em205Ogre::Execute() {
    if (!mRemote || !IsLiving()) {
        UpdateActionMode();
        FindHealCircle();
    }
    UpdateStatus();
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
    UpdateColliShapes();
}

void Em205Ogre::Draw() { DrawRegister(); }

int Em205Ogre::PreDamaged(AttackInfo& info) {
    mIsSphere1Hit = 0;
    if (info.mDamageSphereNo == 1) {
        info.mFlags |= AttackInfo::FLAG_CRITICAL;
        mIsSphere1Hit = 1;
    } else if (mActionMode == ACTION_MODE_SWING && mAction.mState <= 1) {
        info.mForce *= 0.0f;
    }
    return true;
}

void Em205Ogre::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        SetActionMode(ACTION_MODE_DEAD);
        return;
    }
    if (mIsSphere1Hit != 0 || mActionMode != ACTION_MODE_SWING || mAction.mState > 1) {
        SetActionMode(ACTION_MODE_IDLE);
    }
    AlertByDamage(info);
}

void Em205Ogre::StartGuarded(int noPush) {
    SetActionMode(ACTION_MODE_IDLE);
    CharaTask::StartGuarded(1);
}

void Em205Ogre::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_IDLE);
}

// Turns the attack towards the current target, or straight ahead without one. Inlined, the name is descriptive.
inline void Em205Ogre::SetAttackDirection() {
    mTarget = mAIData.mTarget;
    if (mTarget != 0) {
        mAttackDirection = mTarget->GetPosition() - mPosition;
        mAttackDirection.y = 0.0f;
        if (!(fabsf(mAttackDirection.GetSquareLength()) < FLT_EPSILON)) {
            mAttackDirection.Normalize();
        }
    } else {
        mAttackDirection.Set(0.0f, 0.0f, 1.0f);
        atn::Matrix3x4 matrix = atn::RotMatrix('y', mRotation.y);
        mAttackDirection.Transform(matrix);
    }
}

void Em205Ogre::SetActionMode(int mode) {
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
            SetControlMode(CONTROL_MODE_AI);
            break;
        case ACTION_MODE_APPROACH: {
            mTarget = mAIData.mTarget;
            mAIData.mPointMove.SetTarget(mTarget, mPosition, 0);
            float distance = MAX(3.0f * mCollisionRadius, mAttackDistance);
            mAIData.mPointMove.mGoalDistance = 0.8f * distance;
            mAIData.mPointMove.Start();
            mAction.mEnableControlMotion = 1;
            SetControlMode(CONTROL_MODE_AI);
            break;
        }
        case ACTION_MODE_SWING:
            SetAttackDirection();
            PlayMotion(MOTION_ID::CH_ATS01, 1.0f, 0.0f, 0, 1);
            mAction.mEnableControlMotion = 0;
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_ATTACK;
            break;
        case ACTION_MODE_SPIT:
            SetAttackDirection();
            PlayMotion(MOTION_ID::CH_SK01A, 1.0f, 0.0f, 0, 1);
            mAction.mEnableControlMotion = 0;
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_ATTACK;
            break;
        case ACTION_MODE_MOVE_TO_HEAL_CIRCLE:
            if (mHealCircle != 0) {
                mAIData.mPointMove.SetPosition(mHealCircle->GetPosition(), mPosition, 0.0f,
                                               CharaPointMove::FLAG_ANY_ROTATION);
                mAIData.mPointMove.mGoalDistance = 0.75f * mHealCircle->GetRadius();
                mAIData.mPointMove.Start();
                mGoToHealCircle = 1;
            } else {
                SetActionMode(ACTION_MODE_IDLE);
                break;
            }
            mAction.mEnableControlMotion = 1;
            SetControlMode(CONTROL_MODE_AI);
            break;
        case ACTION_MODE_DEAD:
            if (IsDead() &&
                prevMode != ACTION_MODE_DEAD) {
                SetDead();
            }
            PlayMotion(MOTION_ID::CH_DDA00A, 1.0f, 0.0f, 0, 1);
            mAction.mEnableControlMotion = 0;
            SetControlMode(CONTROL_MODE_AI);
            break;
    }
}

// Remaining hit points in percent, at least 1 while there are any. Inlined, the name is descriptive.
inline int Em205Ogre::GetHpPercent() const {
    int percent = 100.0f * (mStatus.GetMaxHP() > 0 ? mStatus.mHP / mStatus.GetMaxHP() : 0.0f);
    if (percent <= 0 && mStatus.mHP > 0.0f) {
        percent = 1;
    }
    return percent;
}

// Should the ogre go to a healing circle, or stay in it. Inlined, the name is descriptive.
inline bool Em205Ogre::IsHealCircleMove() const {
    int percent = GetHpPercent();
    if (mGoToHealCircle != 0) {
        if (percent >= mHealCircleMoveHpMax) {
            return false;
        }
    } else {
        if ((mSkillEffectFlags & SKILL_EFFECT_HEAL) == SKILL_EFFECT_HEAL) {
            return false;
        }
        if (percent >= mHealCircleMoveHpMin) {
            return false;
        }
    }
    return mHealCircle != 0;
}

void Em205Ogre::UpdateActionMode() {
    mAction.mTimer++;
    if (IsLiving() && mActionMode != ACTION_MODE_IDLE && !CanFight()) {
        SetActionMode(ACTION_MODE_IDLE);
        if (mControl.get() == 0 && mCtrlMode == CONTROL_MODE_PROGRAM) {
            SetControlMode(CONTROL_MODE_AI);
        }
    }
    if (IsLiving() && mAIData.mBattleMode != 0) {
        if (mGoToHealCircle == 0) {
            if (IsHealCircleMove()) {
                SetActionMode(ACTION_MODE_MOVE_TO_HEAL_CIRCLE);
            }
        } else if (!IsHealCircleMove()) {
            SetActionMode(ACTION_MODE_IDLE);
            mGoToHealCircle = 0;
        }
    }
    switch (mActionMode) {
        case ACTION_MODE_IDLE:
            if (mCtrlMode == CONTROL_MODE_AI && CanFight()) {
                SetActionMode(ACTION_MODE_APPROACH);
            }
            if (mControl.get() == 0 && mCtrlMode == CONTROL_MODE_PROGRAM) {
                SetControlMode(CONTROL_MODE_AI);
            }
            UpdateAction();
            break;
        case ACTION_MODE_WAIT: {
            atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
            if (difference.GetSquareLength() < mAttackDistance * mAttackDistance) {
                SetActionMode(ACTION_MODE_SWING);
            } else if (mGoToHealCircle == 0 && mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_APPROACH);
            }
            UpdateAction();
            break;
        }
        case ACTION_MODE_APPROACH:
            if (mAIData.mTarget != mTarget) {
                SetActionMode(ACTION_MODE_APPROACH);
            } else {
                atn::Vector3 difference = mTarget->GetPosition() - mPosition;
                float distance = MAX(3.0f * mCollisionRadius, mAttackDistance);
                if (difference.GetSquareLength() < distance * distance) {
                    SetActionMode(ACTION_MODE_SWING);
                } else {
                    if (mModel.GetNodeVisible("op_02_mask") == 0 && mAction.mTimer % 30 == 0 && rand() % 4 == 0) {
                        SetActionMode(ACTION_MODE_SPIT);
                    }
                    if (mAction.mIsEnd) {
                        SetActionMode(ACTION_MODE_APPROACH);
                    }
                }
            }
            UpdateAction();
            break;
        case ACTION_MODE_SWING:
        case ACTION_MODE_SPIT:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_MOVE_TO_HEAL_CIRCLE:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_DEAD:
            UpdateDead();
            break;
        case ACTION_MODE_STONE:
        case ACTION_MODE_PARALYZED:
            UpdateAction();
            break;
        default:
            SetActionMode(ACTION_MODE_IDLE);
            break;
    }
}

void Em205Ogre::UpdateAction() {
    atn::Vector3 rotation = mRotation;
    float distance = 0.0f;
    float moveRate = 1.0f;
    float speed = MAX(mStatus.GetMotionSpeedRate(), 0.5f);
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
            case ACTION_MODE_IDLE:
                UpdateAutoMove();
                break;
            case ACTION_MODE_WAIT:
                if (mAction.mTimer > mWaitFrame) {
                    mAction.mIsEnd = 1;
                }
                break;
            case ACTION_MODE_APPROACH:
            case ACTION_MODE_MOVE_TO_HEAL_CIRCLE: {
                mAIData.mPointMove.Update();
                if (mAIData.mPointMove.IsStopped() != 0) {
                    mAction.mIsEnd = 1;
                }
                atn::Vector3 move = mAIData.mPointMove.GetMoveVector();
                distance = move.GetSquareLength();
                if (distance > 0.0001f) {
                    rotation = atn::GetRotationFromDirection(move.GetNormalize());
                } else {
                    rotation = mRotation;
                }
                if (mActionMode == ACTION_MODE_MOVE_TO_HEAL_CIRCLE) {
                    moveRate = 1.25f;
                }
                moveRate *= mStatus.GetMotionSpeedRate();
                break;
            }
        }
    } else if (mCtrlModeSub == CTRL_SUB_ATTACK) {
        switch (mActionMode) {
            case ACTION_MODE_SWING: {
                rotation = atn::GetRotationFromDirection(mAttackDirection);
                if (mAction.mState >= 2) {
                    float moveSpeed = mMoveSpeed;
                    atn::Vector3 move(0.0f, 0.0f, 0.30769232f * moveSpeed);
                    atn::Matrix3x4 matrix = atn::RotMatrix('y', mRotation.y);
                    move.Transform(matrix);
                    float motionRate = mModel.mMotionSpeed;
                    float step = atn::RenderConfig::instance_->mFrameSpeed * motionRate;
                    step *= speed;
                    mPosition += move * step;
                }
                mModel.SetMotionSpeed(0, speed);
                if (mAction.mState == 0) {
                    if (mModel.GetMotionFrame(0) >= 26.0f) {
                        mAction.mState++;
                        const db::Skill* skill = db::GetSkill(mSkillId);
                        BattleTask::instance_->Attack(0, 0, this, skill, BattleTask::instance_->GetHitId(), 0.0f, 30,
                                                      -1);
                        if (mGm001000a02Eff) {
                            GimmickCommon* gimmick =
                                GimmickManager::instance_ != 0 ? GimmickManager::instance_->FindGimmick(1051, 1) : 0;
                            if (gimmick != 0) {
                                atn::Vector3 position = gimmick->GetCenterPosition();
                                position.y = gimmick->GetPosition().y;
                                atn::EffectManager::instance_->GroupClear(this, 0, 1);
                                atn::eff::nbEffGroup(this, 0);
                                atn::EffectManager::instance_->PlayEx(mGm001000a02Eff.get(), -1, 0, 0, &position, 0,
                                                                      1.0f, 0, 0, -1, 1);
                                atn::SoundHandle sound =
                                    atn::SE::Play("SE_DG010_014", gimmick->GetCenterPosition(), 1.5f, 0, -1);
                                sound.SetSoundRange(500.0f, 1);
                            }
                        }
                    }
                } else if (mAction.mState == 1) {
                    if (mModel.GetMotionFrame(0) >= 35.0f) {
                        if (mAIData.mTarget != 0) {
                            SetAttackDirection();
                        }
                        if (mTarget != 0) {
                            mModel.SetMotion(0, MOTION_ID::CH_ATS02, 0.0f, 0, 1, 0.1f, 1);
                            mAction.mState++;
                        } else {
                            mAction.mState = -1;
                        }
                    }
                } else if (mAction.mState == 2) {
                    if (mModel.GetMotionFrame(0) >= 20.0f) {
                        mAction.mHitId = BattleTask::instance_->GetHitId();
                        mAction.mState++;
                    }
                } else if (mAction.mState == 3) {
                    const db::Skill* skill = db::GetSkill(mSwingSkillId);
                    float rate = MIN(MAX((mModel.GetMotionFrame(0) - 20.0f) / 7.0f, 0.0f), 1.0f);
                    float range = (float)M_PI;  // the swing covers half a turn
                    BattleTask::instance_->Attack(0, 0, this, skill, mAction.mHitId, (float)M_PI / 2 - rate * range, 30,
                                                  -1);
                    if (mModel.GetMotionFrame(0) >= 27.0f) {
                        mAction.mState++;
                    }
                } else if (!mModel.IsMotionLoop(0)) {
                    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                        mAction.mIsEnd = 1;
                    }
                } else {
                    mAction.mIsEnd = 1;
                }
                break;
            }
            case ACTION_MODE_SPIT: {
                rotation = atn::GetRotationFromDirection(mAttackDirection);
                mModel.SetMotionSpeed(0, speed);
                if (mAction.mState == 0) {
                    if (mModel.GetMotionFrame(0) >= 20.0f) {
                        mAction.mState++;
                        const db::Skill* skill = db::GetSkill(mSpitSkillId);
                        atn::Vector3 position = mPosition + atn::Vector3(0.0f, 10.0f, 0.0f);
                        const atn::Matrix3x4* head = mModel.GetNodeMatrix("head");
                        if (head != 0) {
                            position = head->GetTranslation();
                        }
                        atn::Vector3 throwDirection = mAttackDirection;
                        if (mTarget != 0) {
                            throwDirection = mTarget->GetColliCapsule()->GetEnd() - position;
                            if (!(fabsf(throwDirection.GetSquareLength()) < FLT_EPSILON)) {
                                throwDirection.Normalize();
                            }
                        }
                        BattleTask::instance_->Throw(this, skill, position, throwDirection, 0, 0, 0, 0.0f, 1.0f);
                    }
                } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mIsEnd = 1;
                }
                break;
            }
            default:
                mAction.mIsEnd = 1;
                break;
        }
    } else {
        UpdateAutoMove();
        return;
    }
    MoveWithTurn(distance, rotation, mMoveSpeed * moveRate, 0);
}

// Moves the collision to the nodes of the model.
void Em205Ogre::UpdateColliShapes() {
    atn::Vector3 position = mPosition;
    const atn::Matrix3x4* reference = mModel.GetNodeMatrix("reference");
    if (reference != 0) {
        position = reference->GetTranslation();
    }
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = position + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start = mColliSphere.mCenter;
    if (mActionMode == ACTION_MODE_SWING && mAction.mState >= 2) {
        const atn::Matrix3x4* left = mModel.GetNodeMatrix("leftfoot");
        const atn::Matrix3x4* right = mModel.GetNodeMatrix("rightfoot");
        if (left != 0 && right != 0) {
            start = (left->GetTranslation() + right->GetTranslation()) / 2.0f;
            start.y = mColliSphere.mCenter.y;
        }
    }
    atn::Vector3 end;
    int neck = mModel.GetNodeNoByName("neck", 0);
    if (neck > -1) {
        end = mModel.GetPose().mNodeMtx[neck].GetTranslation();
        end.y -= 1.0f;
    } else {
        end = start;
        end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    }
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
    mDissolveHeight = 1.2f * (end.y - start.y + 2.0f * mColliSphere.mRadius);
}

void Em205Ogre::SetMindows(atn::MindowsFolder* folder) {
    char name[0x100];
    sprintf(name, "Em205 Ogre[%d]\0", mScriptID);
    AddTransformMindows(mMindows.CreateFolder(folder, name));
}

// Looks for the nearest healing circle that applies to the ogre.
void Em205Ogre::FindHealCircle() {
    float nearest = 1e16f;
    mHealCircle = 0;
    if (SkillEffectManager::instance_ != 0) {
        for (unsigned int i = 0; i < 32; i++) {
            SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
            if (effect != 0 && effect->IsActive() && IsRecoverCircle(effect->mSkill) && effect->IsTarget(this)) {
                float distance = (effect->GetPosition() - mPosition).GetLength() - 0.75f * effect->GetRadius();
                if (distance < nearest) {
                    mHealCircle = effect;
                    nearest = distance;
                }
            }
        }
    }
}

void Em205Ogre::InitDamageSphere() {
    DamageSphere sphere;
    mDamageSpheres.clear();
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += sphere.mRadius;
    mDamageSpheres.push_back(sphere);
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em205Ogre::UpdateDamageSphere() {
    if (mDamageSpheres.size() < 2) {
        return;
    }
    mDamageSpheres[0].mRadius = mColliCapsule.GetShape().mRadius;
    mDamageSpheres[0].mPosition = mColliCapsule.GetShape().mStart;
    mDamageSpheres[1].mRadius = 0.5f * mColliCapsule.GetShape().mRadius;
    mDamageSpheres[1].mPosition = mColliCapsule.GetShape().mEnd;
    mDamageSpheres[1].mPosition.y += 0.5f * mColliCapsule.GetShape().mRadius;
}

bool Em205Ogre::GetWallSlashTarget(atn::Vector3& target) const {
    if (mActionMode == ACTION_MODE_DEAD) {
        return false;
    }
    target = mDamageSpheres[1].mPosition;
    return true;
}

boost::function<void()> Em205Ogre::GetSpecialWallSlashFunc(CharaTask* chara) {
    atn::Vector3 target;
    GetWallSlashTarget(target);
    atn::Vector3 returnPosition = static_cast<chr::ControlMoveCursor*>(chara->mControl.get())->GetBasePosition();
    return boost::bind(&CharaTask::SetProgramControl, chara,
                       new (MEMORY_TAG_0, "", "", 0) chr::ControlWallSlash(chara, target, &returnPosition));
}

