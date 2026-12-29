#include "HomingBullet.h"

#include <math.h>

#include "BattleTask.h"
#include "CharaTask.h"
#include "EventHookList.h"
#include "GameTask.h"
#include "PlayerManager.h"
#include "ReplayBuffer.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "chr/ControlAttack.h"
#include "db/Database.h"

HomingBullet::HomingBullet() {}

void HomingBullet::Fire(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
                          CharaTask* owner, const HomingParam& homing, unsigned int flags) {
    mOwnerKind = 0;
    mOwner = owner;
    mOwnerEffect = 0;
    mOwnerType = owner->mType;
    mHoming = homing;
    float speed = homing.mSpeed;
    ShootMain(param, position, direction, homing.mHitId > 0 ? homing.mHitId : -1, flags, 0, speed);
    mTurnAngle = 0.0f;
    if (GameTask::Order()->mReplayBuffer != 0) {
        ReplayBulletCommand command;
        command.mType = ReplayBulletCommand::TYPE_FIRE_HOMING;
        command.mParam = param;
        command.mPosition = position;
        command.mDirection = direction;
        command.mOwner = mOwner;
        command.mOwnerEffect = 0;
        command.mBullet = this;
        GameTask::Order()->mReplayBuffer->AddBulletCommand(command);
    }
    BulletEvent event;
    event.mOwner = owner;
    event.mSkill = param.mSkill->mId;
    event.mPosition = position;
    event.mDirection = direction;
    event.mFlags = flags;
    event.mHoming = &mHoming;
    EventHookList::GetInstance()->Call(EventHookList::EVENT_SHOT, this, &event);
}

void HomingBullet::End(int record, int unused) {
    int isRecorded = (mFlags & FLAG_STAY) == 0;
    Bullet::End(0, unused);
    if (isRecorded) {
        if (GameTask::Order()->mReplayBuffer != 0) {
            ReplayBulletCommand command;
            command.mType = ReplayBulletCommand::TYPE_END_HOMING;
            command.mBullet = this;
            GameTask::Order()->mReplayBuffer->AddBulletCommand(command);
        }
    }
}

void HomingBullet::Execute() {
    float step = atn::RenderConfig::instance_->GetFrameStep();
    if (mEndTime >= 0.0f) {
        mEndTime -= step;
        if (mEndTime <= 0.0f) {
            End(1, 0);
        }
        return;
    }
    if (mDistance >= mParam.mSkill->mEffect.mDistance) {
        End(1, 0);
        return;
    }
    mLastPosition = mPosition;
    mPosition += mVelocity * step;
    mDistance += mSpeed * step;
    if (mHoming.mTarget == 0) {
        End(1, 0);
        return;
    }
    if (mHoming.IsActive()) {
        if (mHoming.mStraightTime > 0.0f) {
            mVelocity = mVelocity.GetNormalize() * mSpeed;
            mHoming.mStraightTime -= step;
        } else {
            atn::Vector3 goal =
                (mHoming.mTarget->GetColliCapsule()->GetStart() + mHoming.mTarget->GetColliCapsule()->GetEnd()) * 0.5f;
            if (mHoming.mTargetNode != 0) {
                const atn::Matrix3x4* matrix = mHoming.mTarget->GetModel()->GetNodeMatrixByCrc(mHoming.mTargetNode);
                if (matrix != 0) {
                    goal = matrix->GetTranslation();
                }
            }
            atn::Vector3 to = goal - mPosition;
            float distance = to.GetLength();
            to.Normalize();
            atn::Vector3 direction = mVelocity;
            float speed = direction.GetLength();
            direction.Normalize();
            float dot = direction.Dot(to);
            if (dot >= cosf(mTurnAngle)) {
                mVelocity = to * mSpeed;
                mTurnAngle = 0.0f;
            } else {
                atn::Vector3 axis = to.Cross(direction);
                if (!axis.IsZero()) {
                    direction.Transform(atn::RotMatrix(axis, -mTurnAngle));
                }
                mVelocity = direction * mSpeed;
                mTurnAngle = MIN(mHoming.mTurnAngleMax, mTurnAngle + mHoming.mTurnAngleMax * 0.1f);
            }
            if ((mFlags & FLAG_END_AT_TARGET) == FLAG_END_AT_TARGET && distance < 1.5f * speed) {
                End(1, 0);
                return;
            }
        }
        mHoming.mHomingTime -= step;
        mSpeed += mHoming.mAcceleration * step;
        float limit = mHoming.mSpeedAddMax + mParam.mSkill->mEffect.mBulletSpeed;
        if (mSpeed > limit) {
            mSpeed = limit;
        }
    }
    UpdateMatrix();
    if ((mFlags & FLAG_BOUNCED) != FLAG_BOUNCED) {
        if (mOwnerKind == 0) {
            if (mParam.mSkill->mLaunchKind == db::SkillBase::LAUNCH_DIFFUSE) {
                CheckMapHit();
            } else {
                CheckHits();
            }
        } else if (mOwnerKind == 1) {
            CheckMapHitEffect();
        }
    }
}

void HomingBullet::Move(const atn::Matrix3x4* matrix) {
    mMatrix = *matrix;
}

void HomingBullet::ClearUsed() {}

void HomingBullet::HitBack(const atn::Vector3& direction, CharaTask* owner, CharaTask* target) {
    mOwnerKind = 0;
    mOwner = owner;
    mOwnerEffect = 0;
    mOwnerType = owner->mType;
    mHoming.mTarget = target;
    mVelocity = direction * mSpeed;
    mDistance = 0.0f;
    mHoming.mHomingTime = 300.0f;
    mHoming.mStraightTime = 5.0f;
    mFlags &= ~FLAG_BOUNCED;
    UpdateMatrix();
}

int HomingBullet::HitChara(CharaTask* chara, const atn::Vector3& position) {
    if ((mFlags & FLAG_GUARDABLE) == FLAG_GUARDABLE && chara->IsLiving() &&
        (chara->GetGuard() || !chara->IsPlayer())) {
        atn::Vector3 direction = mVelocity;
        direction.y = 0.0f;
        direction.Normalize();
        int type = chara->GetMagicGuardType(mOwner, mParam.mSkill, position, direction);
        if (type != 0) {
            atn::Vector3 textPosition;
            if (chara->GetDamageSphere(0) != 0) {
                textPosition = chara->GetDamageSphere(0)->mPosition;
            } else {
                textPosition = chara->GetPosition();
            }
            textPosition += atn::Vector3(0.0f, 15.0f, 0.0f);
            unsigned int flags = AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_MAGIC_GUARD;
            Battle::ApplyResult result;
            result.mKind = Battle::ApplyResult::KIND_HIT;
            BattleTask::instance_->PopupDamage(result, textPosition, mOwner, chara, flags, 0);
            if (type == 2) {
                int skillGrowth = db::SKILL_GROWTH_MAGIC_REFLECT_2;
                if (chara->IsPlayer()) {
                    skillGrowth = db::SKILL_GROWTH_MAGIC_REFLECT;
                }
                BattleTask::instance_->StartAutoSkill(skillGrowth, chara, mOwner);
                chara->SetProgramControl(
                    new (MEMORY_TAG_3, "", "", 0) chr::ControlHitBackBullet(chara, -mVelocity, this));
                mVelocity.Set(0.0f, 0.55f, 0.0f);
                mPosition = chara->GetPosition() + chara->GetDirection() * 8.0f;
                mPosition.y += 13.0f;
                mHoming.mHomingTime = 0.0f;
                UpdateMatrix();
                mFlags |= FLAG_BOUNCED;
            } else if (type == 4) {
                CharaTask* target = mOwner;
                if (PlayerManager::instance_ != 0 && PlayerManager::instance_->GetCharaTop() != 0) {
                    target = PlayerManager::instance_->GetCharaTop();
                }
                if (target != 0) {
                    atn::Vector3 back = mVelocity;
                    back.y = 0.0f;
                    back.Normalize();
                    back.Transform(atn::RotMatrixY((float)M_PI));
                    back.y = 0.3f;
                    back.Normalize();
                    mHoming.mSpeed = 1.5f;
                    mHoming.mStraightTime = 0.0f;
                    mHoming.mAcceleration = 0.18f;
                    mHoming.mTurnAngleMax = 0.03f * (float)M_PI;
                    mHoming.mHomingTime = 300.0f;
                    mHoming.mSpeedAddMax = 2.3f;
                    float angle = 90.0f;
                    for (int i = 0; i < 2; i++) {
                        if (i % 2 == 0) {
                            mHoming.mTarget = target;
                        } else {
                            mHoming.mTarget = mOwner;
                        }
                        atn::Vector3 way(5.0f, 0.0f, 1.0f);
                        way.Transform(atn::RotMatrixZ(atn::math::DegreeToRadian(angle * i)));
                        way.Transform(atn::EulerMatrix(atn::GetRotationFromDirection(back)));
                        atn::Vector3 start = position + back * 5.0f;
                        int skillId = db::SKILL_ID_ZEFA_REFLECT_FIRE;
                        if (mParam.mSkill->mAttributes[db::SkillBase::ELEMENT_FIRE] > 0.5f) {
                            skillId = db::SKILL_ID_ZEFA_REFLECT_FIRE;
                        } else if (mParam.mSkill->mAttributes[db::SkillBase::ELEMENT_ICE] > 0.5f) {
                            skillId = db::SKILL_ID_ZEFA_REFLECT_ICE;
                        } else if (mParam.mSkill->mAttributes[db::SkillBase::ELEMENT_FOREST] > 0.5f) {
                            skillId = db::SKILL_ID_ZEFA_REFLECT_FOREST;
                        } else if (mParam.mSkill->mAttributes[db::SkillBase::ELEMENT_HOLY] > 0.5f) {
                            skillId = db::SKILL_ID_ZEFA_REFLECT_HOLY;
                        }
                        BattleTask::Order()->Throw(chara, db::GetSkill(skillId), start, way, &mHoming, 0, 0, 0.0f,
                                                   1.0f);
                    }
                    if (chara->IsBoss() == 1 && GameTask::instance_ != 0 &&
                        GameTask::instance_->GetLocalFlag(204) == 0) {
                        GameTask::instance_->SetLocalFlag(204, 1);
                    }
                    atn::SE::Play("SE_DG036_015", 1.0f, 0, -1);
                    End(1, 0);
                }
            } else {
                int skillGrowth = db::SKILL_GROWTH_MAGIC_GUARD_2;
                if (chara->IsPlayer()) {
                    skillGrowth = db::SKILL_GROWTH_MAGIC_GUARD;
                }
                BattleTask::instance_->StartAutoSkill(skillGrowth, chara, mOwner);
                atn::Vector3 back = mVelocity;
                back.Normalize();
                back.x *= -1.0f;
                back.z *= -1.0f;
                back.y = type == 3 ? 0.01f : 1.0f;
                back.Normalize();
                back *= mVelocity.GetLength();
                mVelocity = back;
                mPosition = position;
                mFlags |= FLAG_NO_CHARAS;
                mHoming.mHomingTime = 0.0f;
                UpdateMatrix();
                if (type == 1) {
                    float power = BattleTask::instance_->CalcForce(
                        mParam.mSkill->mEffect.mKnockBackPower - chara->GetStatus()->mBaseParam.mKnockBackResist, 0);
                    atn::Vector3 move = direction * power * 5.0f;
                    chara->StartControlGuard(move, mOwner, 0.1f);
                    atn::SE::Play("SE_BTCOM_015", position, 2.0f, 0, -1);
                }
            }
            return 1;
        }
    }
    return 0;
}

void HomingBullet::Reflect(CharaTask* chara, const atn::Vector3& position, atn::Vector3 direction) {
    mOwner->GetTargetPosition(2);  // the result is not used
    mHoming.mTarget = mOwner;
    mHoming.mSpeed = 0.5f * mSpeed;
    BattleTask::instance_->Throw(chara, mParam.mSkill, position, direction, &mHoming, 0, 0, 0.0f, 1.0f);
}

CharaTask* HomingBullet::GetTarget() {
    return mHoming.mTarget;
}
