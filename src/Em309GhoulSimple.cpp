#include "Em309GhoulSimple.h"

#include <boost/bind.hpp>
#include <float.h>
#include <macros.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "EnemyManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlStickByQuark.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

Em309GhoulSimple::Em309GhoulSimple(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mAttackDirection(0.0f, 0.0f, 0.0f), mAttackDistance(40.0f), mWaitFrame(90),
      mSometimeAttackLong(10), mSpeed(3.0f), mMoveDirection(0.0f, 0.0f, 0.0f), mMoveRotation(0.0f, 0.0f, 0.0f),
      mHeadAttackHit(0), mSummonHp(-1.0f), mCanSummon(0), mQueryStep(0), mUnk1654(0) {
    // Both literals are followed by a second zero in the string pool (0x80748DDB, 0x80748E07).
    char name[0x100];
    char path[0x100];
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_em309_01_00.csv\0");
    }
    mDbFile.LoadRequest(path);
    mSk030bEfp.LoadRequest("/effect/ef_sk030b.efp");
    mSummonEfp = "/effect/ef_sk036e.efp";

    mAttackNormal.mSkillId = db::SKILL_ID_GHOUL_ATTACK;
    mAttackNormal.mCoolTime = 90;
    mAttackNormal2.mSkillId = db::SKILL_ID_GHOUL_ALL_AROUND;
    mAttackNormal2.mCoolTime = 150;
    mAttackLong.mSkillId = db::SKILL_ID_GHOUL_SHOCK_WAVE;
    mAttackLong.mCoolTime = 120;
    mAttackLong.mChargeTime = 30;
    mAttackRolling.mSkillId = db::SKILL_ID_GHOUL_ROLL;
    mAttackRolling.mCoolTime = 0;
    mBoss = 1;
}

bool Em309GhoulSimple::Query() {
    if (mQueryStep == 0) {
        if (mDbFile.IsLoading()) {
            return false;
        }
        unsigned int size = mDbFile.GetSize();
        ReadParameter(mDbFile.GetBuffer(), size);
        if (mSummonHp > 0.0f && mSummonEnemy.size() != 0) {
            mSummonEfpFile.LoadRequest(mSummonEfp.c_str());
        }
        mQueryStep++;
    } else {
        if (IsLoading()) {
            return false;
        }
        if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
            return false;
        }
        if (mSk030bEfp.IsLoading()) {
            return false;
        }
        if (mSummonEfpFile.IsLoading()) {
            return false;
        }
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        if (mSummonHp > 0.0f && mSummonEnemy.size() != 0) {
            mCanSummon = 1;
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
        mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS;
        mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP;
        mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
        mStatus.mImmuneCondition |= CharaStatus::COND_BETOBETO;
        StartIdle();
        return true;
    }
    return false;
}

void Em309GhoulSimple::ReadParameter(const char* text, unsigned int size) {
    atn::Csv csv(text, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "AttackNormalSkillId") == 0) {
            mAttackNormal.mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackNormalCoolTime") == 0) {
            mAttackNormal.mCoolTime = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackLongSkillId") == 0) {
            mAttackLong.mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackLongChargeTime") == 0) {
            mAttackLong.mChargeTime = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackLonglCoolTime") == 0) {
            mAttackLong.mCoolTime = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackRollingSkillId") == 0) {
            mAttackRolling.mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackDistance") == 0) {
            mAttackDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "WaitFrame") == 0) {
            mWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "SometimeAttackLong") == 0) {
            mSometimeAttackLong = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "HeadAttackStartFlag") == 0) {
            ReadEventFlag(mHeadAttackStartFlag, csv);
        } else if (strcmp(cell, "HeadAttackNotifyFlag") == 0) {
            ReadEventFlag(mHeadAttackNotifyFlag, csv);
        } else if (strcmp(cell, "SummonHp") == 0) {
            mSummonHp = atn::atof(csv.GetNextCell()) / 100.0f;
        } else if (strcmp(cell, "SummonEnemy") == 0) {
            for (;;) {
                int id = atoi(csv.GetNextCell());
                if (id == 0) {
                    break;
                }
                SummonEnemy enemy;
                enemy.mEnemyId = id;
                mSummonEnemy.push_back(enemy);
            }
        } else if (strcmp(cell, "SummonWarpPoint") == 0) {
            for (unsigned int i = 0; i < mSummonEnemy.size(); i++) {
                SummonEnemy& enemy = mSummonEnemy[i];
                enemy.mSummonWarpPoint = atoi(csv.GetNextCell());
            }
        } else if (strcmp(cell, "SummonNotifyFlag") == 0) {
            ReadEventFlag(mSummonNotifyFlag, csv);
        } else if (strcmp(cell, "SummonEfp") == 0) {
            mSummonEfp = csv.GetNextCell();
        } else if (strcmp(cell, "Speed") == 0) {
            mSpeed = atn::atof(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void Em309GhoulSimple::Execute() {
    if (!mRemote || !IsLiving()) {
        UpdateActionMode();
    }
    if (mAttackNormal.mCoolTimer > 0) {
        mAttackNormal.mCoolTimer--;
    }
    if (mAttackNormal2.mCoolTimer > 0) {
        mAttackNormal2.mCoolTimer--;
    }
    if (mAttackLong.mCoolTimer > 0) {
        mAttackLong.mCoolTimer--;
    }
    if (mAttackRolling.mCoolTimer > 0) {
        mAttackRolling.mCoolTimer--;
    }
    UpdateStatus();
    atn::Vector3 position(mPosition);
    atn::Vector3 rotation(mRotation);
    if (mActionMode == ACTION_MODE_ATTACK_ROLLING) {
        if (mAction.mState == 0) {
            mPosition.y += mCollisionRadius * (mModel.GetMotionFrame(0) / mModel.GetMotionEndFrame(0));
        } else {
            mPosition.y += mCollisionRadius;
            mMoveRotation.x += -(float)M_PI / 6.0f;
            mRotation.x = mMoveRotation.x;
        }
    }
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
    if (mActionMode == ACTION_MODE_ATTACK_ROLLING) {
        mPosition = position;
        mRotation = rotation;
    }
    if (mHeadAttackHit != 0) {
        BattleTask::HateStruct* hate = BattleTask::instance_->GetHateStruct(this);
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            int index = hate->GetCharaIndex(player);
            hate->mHateRate[index] = player->IsPlayer() ? 1.0f : 0.3f;
        }
    }
}

void Em309GhoulSimple::Draw() {
    DrawRegister();
}

int Em309GhoulSimple::PreDamaged(AttackInfo& info) {
    if (mAction.mIgnoreDamage) {
        return 0;
    }
    if (mActionMode == ACTION_MODE_HEAD_ATTACKED) {
        if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_THRUST_GHOUL_HEAD) {
            info.mForce *= 0.0f;
            info.mFlags |= AttackInfo::FLAG_CRITICAL;
            return 1;
        }
        return 0;
    }
    info.mForce *= 0.0f;
    if (!mStatus.IsDefenseDown()) {
        info.mFlags |= AttackInfo::FLAG_GUARDED;
    }
    return 1;
}

void Em309GhoulSimple::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        SetActionMode(ACTION_MODE_DEAD);
        return;
    }
    if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_SLASH) {
        atn::Vector3 direction(info.mForce);
        direction.y = 0.0f;
        if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
            direction.Normalize();
            mRotation = atn::GetRotationFromDirection(direction);
            mRotation.y += (float)M_PI;
        }
        StartIdle();
        SetActionMode(ACTION_MODE_ATTACK_ROLLING);
    }
    if (mActionMode == ACTION_MODE_HEAD_ATTACKED && info.mSkill != 0 &&
        info.mSkill->mId == db::SKILL_ID_THRUST_GHOUL_HEAD) {
        SetEventFlag(mHeadAttackNotifyFlag, 1);
        mHeadAttackHit = 1;
    }
}

void Em309GhoulSimple::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_IDLE);
}

// Direction to the target, or to the front if there is none.
inline void Em309GhoulSimple::SetAttackDirection() {
    if (mTarget != 0) {
        mAttackDirection = mTarget->GetPosition() - mPosition;
        mAttackDirection.y = 0.0f;
        if (!(atn::Abs(mAttackDirection.GetSquareLength()) < FLT_EPSILON)) {
            mAttackDirection.Normalize();
        }
    } else {
        mAttackDirection.Set(0.0f, 0.0f, 1.0f);
        mAttackDirection.Transform(atn::RotMatrix('y', mRotation.y));
    }
}

void Em309GhoulSimple::SetActionMode(int mode) {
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
        case ACTION_MODE_APPROACH:
            mTarget = mAIData.mTarget;
            mAIData.mPointMove.SetTarget(mTarget, mPosition, 0);
            mAIData.mPointMove.mGoalDistance = 0.9f * mAttackDistance;
            mAIData.mPointMove.Start();
            mAction.mEnableControlMotion = 1;
            break;
        case ACTION_MODE_ATTACK_NORMAL:
        case ACTION_MODE_ATTACK_NORMAL_2:
        case ACTION_MODE_ATTACK_LONG:
            mTarget = mAIData.mTarget;
            SetAttackDirection();
            if (mActionMode == ACTION_MODE_ATTACK_NORMAL) {
                PlayMotion(MOTION_ID::CH_SK01B, 1.0f, 0.0f, 0, 1);
            } else if (mActionMode == ACTION_MODE_ATTACK_NORMAL_2) {
                PlayMotion(MOTION_ID::CH_SK02B, 1.0f, 0.0f, 0, 1);
            } else {
                PlayMotion(MOTION_ID::CH_SK03A, 1.0f, 0.0f, 0, 1);
            }
            mAction.mHitId = BattleTask::instance_->GetHitId();
            mAction.mNoForce = 1;
            break;
        case ACTION_MODE_ATTACK_ROLLING:
            mMoveDirection = -GetDirection();
            mMoveRotation.Set(0.0f, 0.0f, 0.0f);
            PlayMotion(MOTION_ID::CH_SK04A, 1.0f, 0.0f, 0, 1);
            mAction.mHitId = BattleTask::instance_->GetHitId();
            mAction.mNoForce = 1;
            break;
        case ACTION_MODE_HEAD_ATTACKED:
            PlayMotion(MOTION_ID::CH_DMA04A, 1.0f, 0.0f, 0, 1);
            mAction.mNoForce = 1;
            break;
        case ACTION_MODE_SUMMON:
            PlayMotion(MOTION_ID::CH_SKN_CALL00, 1.0f, 0.0f, 0, 1);
            mAction.mNoForce = 1;
            break;
        case ACTION_MODE_DEAD:
            if (IsDead() &&
                prevMode != ACTION_MODE_DEAD) {
                SetDead();
            }
            PlayMotion(MOTION_ID::CH_DDA00A, 1.0f, 0.0f, 0, 1);
            break;
    }
}

void Em309GhoulSimple::UpdateActionMode() {
    mAction.mTimer++;
    if (IsLiving() && (mActionMode == ACTION_MODE_WAIT || mActionMode == ACTION_MODE_APPROACH)) {
        if (!CanFight()) {
            SetActionMode(ACTION_MODE_IDLE);
        } else if (mCanSummon != 0 &&
                   (mStatus.GetMaxHP() > 0 ? mStatus.mHP / mStatus.GetMaxHP() : 0.0f) <= mSummonHp) {
            SetActionMode(ACTION_MODE_SUMMON);
        }
    }
    switch (mActionMode) {
        case ACTION_MODE_IDLE:
            if (CanFight()) {
                SetActionMode(ACTION_MODE_APPROACH);
            }
            UpdateAction();
            break;
        case ACTION_MODE_WAIT:
            if (mAction.mIsEnd) {
                if (mSometimeAttackLong > rand() % 100 && mAttackLong.mCoolTimer <= 0) {
                    SetActionMode(ACTION_MODE_ATTACK_LONG);
                } else {
                    SetActionMode(ACTION_MODE_APPROACH);
                }
            }
            UpdateAction();
            break;
        case ACTION_MODE_APPROACH:
            if (mAIData.mTarget != mTarget) {
                if (mSometimeAttackLong > rand() % 100 && mAttackLong.mCoolTimer <= 0) {
                    SetActionMode(ACTION_MODE_ATTACK_LONG);
                } else {
                    SetActionMode(ACTION_MODE_APPROACH);
                }
            } else {
                int ctrlMode = mTarget->GetCtrlMode();
                int programMode = mTarget->GetCtrlModeSub();
                CountOpponentsInFront(50.0f, 360.0f, 0.0f);  // the result is not used
                if (mAction.mTimer % 10 == 0 && mAttackLong.mCoolTimer <= 0 && ctrlMode == CONTROL_MODE_PROGRAM &&
                    (programMode == CTRL_SUB_CHANT || programMode == CTRL_SUB_CHARGE)) {
                    SetActionMode(ACTION_MODE_ATTACK_LONG);
                } else if (mAction.mIsEnd) {
                    atn::Vector3 difference = mTarget->GetPosition() - mPosition;
                    if (difference.GetSquareLength() < mAttackDistance * mAttackDistance) {
                        if (mAttackNormal.mCoolTimer <= 0) {
                            SetActionMode(ACTION_MODE_ATTACK_NORMAL);
                        }
                    } else {
                        SetActionMode(ACTION_MODE_APPROACH);
                    }
                }
            }
            UpdateAction();
            break;
        case ACTION_MODE_ATTACK_NORMAL:
        case ACTION_MODE_ATTACK_NORMAL_2:
        case ACTION_MODE_ATTACK_LONG:
        case ACTION_MODE_HEAD_ATTACKED:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_ATTACK_ROLLING:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_SUMMON:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_WAIT);
            }
            UpdateAction();
            break;
        case ACTION_MODE_DEAD:
            UpdateDead();
            break;
        default:
            SetActionMode(ACTION_MODE_IDLE);
            break;
    }
}

void Em309GhoulSimple::UpdateAction() {
    float distance = 0.0f;
    float moveRate = !mStatus.IsSlowOrStopped() ? mSpeed : 0.8f;
    atn::Vector3 rotation(mRotation);
    int isLockMove = 0;
    if (mCtrlMode == CONTROL_MODE_AI) {
        if (mActionMode != ACTION_MODE_ATTACK_LONG && mActionMode != ACTION_MODE_ATTACK_ROLLING &&
            mActionMode != ACTION_MODE_HEAD_ATTACKED && mActionMode != ACTION_MODE_DEAD) {
            mModel.SetMotionSpeed(0, !mStatus.IsSlowOrStopped() ? 2.0f : 0.6f);
        } else {
            mModel.SetMotionSpeed(0, 1.0f);
        }
        switch (mActionMode) {
            case ACTION_MODE_WAIT:
                if (mAction.mTimer > (!mStatus.IsSlowOrStopped() ? mWaitFrame / 8 : mWaitFrame)) {
                    mAction.mIsEnd = 1;
                }
                break;
            case ACTION_MODE_APPROACH: {
                mAIData.mPointMove.Update();
                if (mAIData.mPointMove.IsStopped()) {
                    mAction.mIsEnd = 1;
                }
                atn::Vector3 move(mAIData.mPointMove.GetMoveVector());
                distance = move.GetSquareLength();
                if (distance > 0.0001f) {
                    rotation = atn::GetRotationFromDirection(move.GetNormalize());
                } else {
                    rotation = mRotation;
                }
                break;
            }
            case ACTION_MODE_ATTACK_NORMAL:
            case ACTION_MODE_ATTACK_NORMAL_2: {
                rotation = atn::GetRotationFromDirection(mAttackDirection);
                float frame = mModel.GetMotionFrame(0);
                if (mAction.mState == 0) {
                    if (mActionMode == ACTION_MODE_ATTACK_NORMAL && frame >= 36.0f) {
                        BattleTask::instance_->Attack(this, db::GetSkill(mAttackNormal.mSkillId), mAction.mHitId, 0.0f,
                                                      30, -1);
                        mAction.mState++;
                    } else if (mActionMode == ACTION_MODE_ATTACK_NORMAL_2 && frame >= 40.0f) {
                        BattleTask::instance_->Attack(this, db::GetSkill(mAttackNormal2.mSkillId), mAction.mHitId, 0.0f,
                                                      30, -1);
                        mAction.mState++;
                    }
                } else if (frame >= mModel.GetMotionEndFrame(0)) {
                    mAction.mIsEnd = 1;
                }
                break;
            }
            case ACTION_MODE_ATTACK_LONG: {
                rotation = atn::GetRotationFromDirection(mAttackDirection);
                float frame = mModel.GetMotionFrame(0);
                if (mAction.mState == 0) {
                    if (frame >= mModel.GetMotionEndFrame(0)) {
                        mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
                        mAction.mTimer = 0;
                        mAction.mState++;
                    }
                } else if (mAction.mState == 1) {
                    if (mAction.mTimer > 30) {
                        mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
                        atn::eff::nbEffGroup(&mSk030bEfp, 0);
                        atn::EffectManager::instance_->PlayEfp(mSk030bEfp, &mModel, 1.0f);
                        mAction.mState++;
                    }
                } else if (mAction.mState == 2) {
                    if (frame >= 40.0f) {
                        mAction.mState++;
                    }
                } else {
                    // Three rows of explosions that grow with the motion.
                    if (mAction.mTimer % 2 == 0) {
                        float rate = MIN(MAX((frame - 40.0f) / 28.0f, 0.0f), 1.0f);
                        float length = 330.0f * rate;
                        atn::Vector3 position(mPosition);
                        const atn::Matrix3x4* left = mModel.GetNodeMatrix("lefthand");
                        const atn::Matrix3x4* right = mModel.GetNodeMatrix("righthand");
                        if (left != 0 && right != 0) {
                            position = (left->GetTranslation() + right->GetTranslation()) * 0.5f;
                        }
                        atn::Vector3 offset = mAttackDirection * length;
                        const db::Skill* skill = db::GetSkill(mAttackLong.mSkillId);
                        for (int i = 0; i < 5; i++) {
                            atn::Vector3 target = position + offset;
                            position.y += 2.0f * (i * skill->mEffect.mRadius);
                            BattleTask::instance_->Explode(this, skill, mAction.mHitId, target, mRotation, 0.0f, 0, 30,
                                                           -1, -1, 1.0f);
                        }
                        offset.Transform(atn::RotMatrix('y', -(float)M_PI / 12.0f));
                        for (int i = 0; i < 5; i++) {
                            atn::Vector3 target = position + offset;
                            position.y += 2.0f * (i * skill->mEffect.mRadius);
                            BattleTask::instance_->Explode(this, skill, mAction.mHitId, target, mRotation, 0.0f, 0, 30,
                                                           -1, -1, 1.0f);
                        }
                        offset.Transform(atn::RotMatrix('y', (float)M_PI / 6.0f));
                        for (int i = 0; i < 5; i++) {
                            atn::Vector3 target = position + offset;
                            position.y += 2.0f * (i * skill->mEffect.mRadius);
                            BattleTask::instance_->Explode(this, skill, mAction.mHitId, target, mRotation, 0.0f, 0, 30,
                                                           -1, -1, 1.0f);
                        }
                    }
                    if (frame >= mModel.GetMotionEndFrame(0)) {
                        mAction.mIsEnd = 1;
                    }
                }
                break;
            }
            case ACTION_MODE_ATTACK_ROLLING: {
                // Rolls and bounces off the walls.
                rotation = atn::GetRotationFromDirection(mMoveDirection);
                float frame = mModel.GetMotionFrame(0);
                if (mAction.mState == 0) {
                    if (frame >= mModel.GetMotionEndFrame(0)) {
                        mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 1, 0, 0.1f, 1);
                        mAction.mState++;
                    }
                } else if (mAction.mTimer > 300) {
                    mAction.mIsEnd = 1;
                } else {
                    atn::Sphere sphere = GetColliSphere(mPosition);
                    atn::ColliResult entry;
                    float speed = 10.0f;
                    atn::Vector3 move(mMoveDirection.x * speed, -5.0f, mMoveDirection.z * speed);
                    if (atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius,
                                                                 atn::ColliAttribute::FLAG_PASS_BOSS |
                                                                 atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                        mPosition = entry.mPosition;
                        if ((entry.mFlags & atn::ColliResult::HIT_WALL) == atn::ColliResult::HIT_WALL) {
                            atn::SE::Play("SE_EM309_016", entry.mPosition, 1.0f, 0, -1);
                            atn::Vector3 direction;
                            atn::Vector3 end = sphere.mCenter + mMoveDirection * 50.0f;
                            atn::ColliResult wall;
                            if (atn::ColliList::instance_->FindSegmentHit(&wall, sphere.mCenter, end,
                                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                                direction = mMoveDirection;
                                direction.y = 0.0f;
                                direction.Transform(atn::RotMatrix(wall.mNormal, (float)M_PI));
                                direction = -direction;
                                direction.Normalize();
                            } else {
                                atn::Vector3 next = sphere.mCenter + mMoveDirection;
                                direction = entry.mPosition - next;
                                direction.y = 0.0f;
                                direction.Normalize();
                            }
                            mMoveDirection = direction;
                        }
                    } else {
                        mPosition = entry.mPosition;
                    }
                    float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(-mMoveDirection).y - mRotation.y);
                    angle *= 0.6f;
                    mRotation.y += angle;
                    mPosition.y -= sphere.mRadius;
                }
                if (mAction.mState == 1 && mAction.mTimer % 6 == 0) {
                    BattleTask* battle = BattleTask::instance_;
                    battle->Explode(this, db::GetSkill(mAttackRolling.mSkillId), mAction.mHitId, mPosition, mRotation,
                                    0.0f, 0, 30, -1, -1, 1.0f);
                }
                return;
            }
            case ACTION_MODE_HEAD_ATTACKED: {
                // Turns to the character of the wall slash.
                float frame = mModel.GetMotionFrame(0);
                if (frame <= 25.0f) {
                    float angle = atn::NormalizeAngle(mMoveRotation.y - mRotation.y);
                    angle *= 0.6f;
                    mRotation.y += angle;
                } else {
                    mRotation.y = mMoveRotation.y;
                    if (frame >= mModel.GetMotionEndFrame(0)) {
                        mAction.mIsEnd = 1;
                    }
                }
                return;
            }
            case ACTION_MODE_SUMMON: {
                float frame = mModel.GetMotionFrame(0);
                if (mAction.mState == 0) {
                    if (frame >= 40.0f) {
                        for (unsigned int i = 0; i < mSummonEnemy.size(); i++) {
                            const SummonEnemy& summon = mSummonEnemy[i];
                            EnemyTask* enemy = EnemyManager::instance_ != 0
                                                   ? EnemyManager::instance_->FindByScriptId(summon.mEnemyId)
                                                   : 0;
                            GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
                            const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(summon.mSummonWarpPoint) : 0;
                            if (enemy != 0 && point != 0) {
                                atn::Vector3 position(point->mPosition);
                                atn::Vector3 direction = atn::Vector3(0.0f, 0.0f, 1.0f) *
                                                         atn::RotMatrix('y', point->mRotationY);
                                enemy->Activate();
                                enemy->SetTaskPause(0);
                                enemy->StoreActionMode(ACTION_MODE_NORMAL);
                                enemy->GetStatus()->ResetHpMp();
                                enemy->ClearAiAction(0, 1, 1, 1);
                                enemy->GetAIData()->mBattleMode = 1;
                                enemy->ClearFlag(CHARA_FLAG_UNTARGETABLE);
                                enemy->StartAppear(position, direction);
                                atn::eff::nbEffGroup(&summon, i);
                                atn::EffectManager::instance_->PlayEfp(mSummonEfpFile, enemy->GetModel(), 1.0f);
                            }
                        }
                        SetEventFlag(mSummonNotifyFlag, 1);
                        mAction.mState++;
                    }
                } else if (frame >= mModel.GetMotionEndFrame(0)) {
                    mCanSummon = 0;
                    mAction.mIsEnd = 1;
                }
                break;
            }
        }
    } else {
        UpdateAutoMove();
        return;
    }
    if (isLockMove) {
        MoveWithoutTurn(distance, rotation, moveRate);
    } else {
        MoveWithTurn(distance, rotation, mMoveSpeed * moveRate, 0);
    }
}

void Em309GhoulSimple::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start(mColliSphere.mCenter);
    atn::Vector3 end;
    int spine = mModel.GetNodeNoByName("spine1", 0);
    if (spine > -1) {
        end = mModel.GetPose().mNodeMtx[spine].GetTranslation();
    } else {
        end = start;
        end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    }
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

void Em309GhoulSimple::InitDamageSphere() {
    DamageSphere sphere;
    mDamageSpheres.clear();
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += sphere.mRadius;
    mDamageSpheres.push_back(sphere);
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em309GhoulSimple::UpdateDamageSphere() {
    if (mDamageSpheres.size() < 2) {
        return;
    }
    mDamageSpheres[0].mRadius = mColliCapsule.GetShape().mRadius;
    mDamageSpheres[0].mPosition = mColliCapsule.GetShape().mStart;
    mDamageSpheres[1].mRadius = 0.5f * mColliCapsule.GetShape().mRadius;
    mDamageSpheres[1].mPosition = mColliCapsule.GetShape().mEnd;
    mDamageSpheres[1].mPosition.y += 0.5f * mColliCapsule.GetShape().mRadius;
}

atn::Vector3 Em309GhoulSimple::GetTargetPosition(int kind) const {
    atn::Vector3 position(mPosition);
    if (kind == 0) {
        position = mPosition;
    } else if (GetEventFlag(mHeadAttackStartFlag) > 0 && mDamageSpheres.size() >= 2) {
        position = mDamageSpheres[1].mPosition;
    } else {
        position = mPosition;
    }
    return position;
}

bool Em309GhoulSimple::GetWallSlashTarget(atn::Vector3& target) const {
    if (mCtrlMode != CONTROL_MODE_AI || mActionMode == ACTION_MODE_ATTACK_ROLLING || mDamageSpheres.size() < 2) {
        return false;
    }
    float radius = mColliCapsule.GetRadius();
    target = mDamageSpheres[1].mPosition + GetDirection() * radius * 0.8f;
    return true;
}

boost::function<void()> Em309GhoulSimple::GetSpecialWallSlashFunc(CharaTask* chara) {
    StartIdle();
    SetActionMode(ACTION_MODE_HEAD_ATTACKED);
    mMoveRotation = chara->GetPosition() - mPosition;
    mMoveRotation.y = 0.0f;
    atn::DirectionToRotation(mMoveRotation);
    atn::Vector3 target;
    GetWallSlashTarget(target);
    const db::Skill* skill = db::GetSkill(db::SKILL_ID_THRUST_GHOUL_HEAD);
    chara->mPrevSkill = chara->GetSkill();
    chara->mSkill = skill;
    return boost::bind(&CharaTask::SetProgramControl, chara,
                       new (MEMORY_TAG_0, "", "", 0) chr::ControlThrustForGhoul(chara, this, "neck"));
}

void Em309GhoulSimple::SetMindows(atn::MindowsFolder* folder) {
    char name[0x100];
    sprintf(name, "Em309 GhoulLight[%d]\0", mScriptID);
    atn::MindowsFolder* root = mMindows.CreateFolder(folder, name);
    AddTransformMindows(root);
    atn::MindowsFolder* attack = root->AddFolder("AttackNormal");
    attack->AddInt("SkillID", &mAttackNormal.mSkillId, 0, 999999, 1, 0, 0);
    attack->AddInt("CoolTime", &mAttackNormal.mCoolTime, 0, 999999, 1, 0, 0);
    attack = root->AddFolder("AttackLong");
    attack->AddInt("SkillID", &mAttackNormal.mSkillId, 0, 999999, 1, 0, 0);
    attack->AddInt("ChargeTime", &mAttackNormal.mChargeTime, 0, 999999, 1, 0, 0);
    attack->AddInt("CoolTime", &mAttackNormal.mCoolTime, 0, 999999, 1, 0, 0);
    attack = root->AddFolder("AttackRolling");
    attack->AddInt("SkillID", &mAttackNormal.mSkillId, 0, 999999, 1, 0, 0);
    root->AddFloat("AttackDistance", &mAttackDistance, 0.0f, 9999.0f, 1.0f, 0, 0);
    root->AddInt("WaitFrame", &mWaitFrame, 0, 999, 1, 0, 0);
    root->AddInt("SometimeAttackLong", &mSometimeAttackLong, 0, 999, 1, 0, 0);
}

