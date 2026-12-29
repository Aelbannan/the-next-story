#include "Bullet.h"

#include <boost/function.hpp>
#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "CharaTask.h"
#include "Config.h"
#include "EventHookList.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "ReplayBuffer.h"
#include "SkillEffectManager.h"
#include "atn/ColliUtil.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/static_vector.h"
#include "db/Database.h"

static const char* const SE_NAMES[] = {
    "SE_BTCOM_006", "SE_BTCOM_007", "SE_BTCOM_016", "SE_SP015_001", "SE_BTCOM_102", 0};

Bullet::Bullet()
    : mFlags(0),
      mPosition(0.0f, 0.0f, 0.0f),
      mLastPosition(0.0f, 0.0f, 0.0f),
      mVelocity(0.0f, 0.0f, 0.0f),
      mDistance(0.0f),
      mHitId(0),
      mOwnerKind(0),
      mOwner(0),
      mOwnerEffect(0),
      mEndTime(-1.0f),
      mHitChara(0) {
    mMatrix.SetIdentity();
}

Bullet::~Bullet() {}

void Bullet::Shoot(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
                   CharaTask* owner, int hitId, unsigned int flags, float speed) {
    mOwnerKind = 0;
    mOwner = owner;
    mOwnerEffect = 0;
    mOwnerType = owner->mType;
    ShootMain(param, position, direction, hitId, flags, 1, speed);
    BulletEvent event;
    event.mOwner = owner;
    event.mSkill = param.mSkill->mId;
    event.mPosition = position;
    event.mDirection = direction;
    event.mFlags = flags;
    event.mHoming = 0;
    EventHookList::GetInstance()->Call(EventHookList::EVENT_SHOT, this, &event);
}

void Bullet::ShootFromEffect(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
                             SkillEffect* effect, int hitId, unsigned int flags, float speed) {
    mOwnerKind = 1;
    mOwner = 0;
    mOwnerEffect = effect;
    ShootMain(param, position, direction, hitId, flags, 1, speed);
}

void Bullet::ShootFromType(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
                           int ownerType, int hitId, unsigned int flags, float speed) {
    mOwnerKind = 0;
    mOwner = 0;
    mOwnerEffect = 0;
    mOwnerType = ownerType;
    ShootMain(param, position, direction, hitId, flags, 1, speed);
}

void Bullet::ShootMain(const BulletParam& param, const atn::Vector3& position, const atn::Vector3& direction,
                       int hitId, unsigned int flags, int record, float speed) {
    mFlags = flags | FLAG_USED;
    mParam = param;
    if (speed > 0.0f) {
        mSpeed = speed;
    } else {
        mSpeed = mParam.mSkill->mEffect.mBulletSpeed;
    }
    mVelocity = direction * mSpeed;
    mPosition = position;
    mLastPosition = position;
    mDistance = 0.0f;
    mHitChara = 0;
    UpdateMatrix();
    atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_BULLET);
    if (param.mEff != 0) {
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::GetInstance()->PlayEx(param.mEff, -1, 5, &mMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
    }
    atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    if (hitId < 0) {
        mHitId = BattleTask::instance_->GetHitId();
    } else {
        mHitId = hitId;
    }
    mEndTime = -1.0f;
    mWaitFrame = param.mWaitFrame;
    if (param.mWaitFrame > 0) {
        mFlags |= FLAG_WAIT;
    }
    if (record != 0 && GameTask::Order()->mReplayBuffer != 0) {
        ReplayBulletCommand command;
        command.mType = ReplayBulletCommand::TYPE_FIRE;
        command.mParam = param;
        command.mPosition = position;
        command.mDirection = direction;
        command.mOwner = mOwner;
        command.mOwnerEffect = mOwnerEffect;
        command.mBullet = this;
        GameTask::instance_->mReplayBuffer->AddBulletCommand(command);
    }
}

void Bullet::PlayBulletEffect(const BulletParam& param) {
    atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_BULLET);
    if (param.mEff != 0) {
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEx(param.mEff, -1, 5, &mMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
    }
    atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
}

void Bullet::End(int record, int unused) {
    mFlags &= ~(FLAG_USED | FLAG_HIT);
    mFlags |= FLAG_ENDED;
    StopBulletEffect();
    if (record != 0 && GameTask::instance_->mReplayBuffer != 0) {
        ReplayBulletCommand command;
        command.mType = ReplayBulletCommand::TYPE_END;
        command.mBullet = this;
        GameTask::instance_->mReplayBuffer->AddBulletCommand(command);
    }
}

void Bullet::StopBulletEffect() {
    atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_BULLET);
    int clear = (mFlags & FLAG_CLEAR_EFFECT) != 0;
    atn::EffectManager::GetInstance()->GroupClear(this, 0, clear);
    atn::EffectManager::GetInstance()->GroupClear(this, 10, clear);
    atn::EffectManager::GetInstance()->GroupClear(this, 1, 1);
    atn::EffectManager::GetInstance()->GroupClear(this, 11, 1);
    atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
}

void Bullet::UpdateMatrix() {
    if (mEndTime >= 0.0f && (mFlags & FLAG_STICK) == FLAG_STICK && mHitChara != 0) {
        const atn::Matrix3x4* matrix = mHitChara->GetModel()->GetNodeMatrix("spine");
        if ((mFlags & FLAG_NODE_DIRECTION) == FLAG_NODE_DIRECTION) {
            atn::Vector3 translation = matrix->GetTranslation();
            atn::Matrix3x4 rotation(*matrix);
            rotation.ClearTranslation();
            atn::Vector3 angle = atn::GetRotationFromDirection(atn::Vector3(0.0f, 0.0f,
                                                                            -1.0f).GetTransformed(rotation));
            mMatrix.SetIdentity();
            mMatrix.Translate(translation);
            mMatrix.Rotate(angle);
        } else if (matrix != 0) {
            atn::Matrix3x4 rotation(*matrix);
            atn::Vector3 position = mPosition.GetTransformed(*matrix);
            rotation.ClearTranslation();
            atn::Vector3 direction = mVelocity.GetTransformed(rotation);
            atn::Vector3 angle = atn::GetRotationFromDirection(direction.GetNormalize());
            mMatrix.SetIdentity();
            mMatrix.Translate(position);
            mMatrix.Rotate(angle);
        }
    } else {
        atn::Vector3 angle = atn::GetRotationFromDirection(mVelocity.GetNormalize());
        mMatrix.SetIdentity();
        mMatrix.Translate(mPosition);
        mMatrix.Rotate(angle);
    }
}

// Inlined in the two functions that use it; the name is descriptive.
inline void Bullet::Explode(const atn::Vector3& position, const atn::Vector3& direction) {
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    int hit = 0;
    if ((mFlags & FLAG_EXPLODE_NO_DAMAGE) == FLAG_EXPLODE_NO_DAMAGE) {
        BattleTask::Order()->PlayExplosion(mOwner, mParam.mSkill, position, rotation, 0, 0, 1.0f);
    } else {
        hit = BattleTask::Order()->Explode(mOwner, mParam.mSkill, mHitId, position, rotation, mParam.mForce, 0, 30,
                                                 -1, -1, mParam.mExplodeScale);
    }
    GameTask::instance_->SetActionCameraHit(mOwner, position, hit);
}

void Bullet::Execute() {
    float step = atn::RenderConfig::instance_->GetFrameStep();
    if (mEndTime >= 0.0f) {
        mFlags |= FLAG_HIT;
        UpdateMatrix();
        mEndTime -= step;
        if (mEndTime <= 0.0f) {
            if ((mFlags & FLAG_EXPLODE) == FLAG_EXPLODE && mParam.mExplodeEfp != 0) {
                atn::Vector3 position = mHitChara != 0 ? atn::GetTranslation(mMatrix) : mPosition;
                atn::Vector3 direction =
                    mHitChara != 0 ? atn::GetRotationMatrix(mMatrix) * atn::Vector3(0.0f, 0.0f, 1.0f) : mVelocity;
                Explode(position, direction);
            }
            End(1, 0);
        }
        return;
    }
    if (mWaitFrame > 0) {
        UpdateMatrix();
        mWaitFrame--;
        return;
    }
    if (mDistance >= mParam.mSkill->mEffect.mDistance ||
        (mParam.mDistanceMax > 1.0f && mDistance >= mParam.mDistanceMax)) {
        if ((mParam.mSkill->mFlags & db::Skill::FLAG_HIT_AT_END) == db::Skill::FLAG_HIT_AT_END ||
            (mParam.mDistanceMax > 1.0f && mDistance >= mParam.mDistanceMax)) {
            atn::ColliResult entry;
            entry.mPosition = entry.mContact = mPosition;
            entry.mContactNormal = entry.mNormal = -mVelocity.GetNormalize();
            entry.mHitType = atn::ColliResult::HIT_TYPE_FACE;
            HitEntry(entry);
        }
        End(1, 0);
        return;
    }
    mLastPosition = mPosition;
    mPosition += mVelocity * step;
    mDistance += mSpeed * step;
    if ((mParam.mSkill->mLaunchKind == db::SkillBase::LAUNCH_THROW ||
         mParam.mSkill->mLaunchKind == db::SkillBase::LAUNCH_THROW_PLACE) &&
        ((mParam.mSkill->mFlags & db::Skill::FLAG_SLIP) != db::Skill::FLAG_SLIP ||
         (mFlags & FLAG_SPHERE) != FLAG_SPHERE)) {
        mVelocity.y += step * (-98.1f / (float)(Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    }
    if ((mFlags & FLAG_RISE) == FLAG_RISE) {
        if (mVelocity.y < 0.0f) {
            mVelocity.y *= 0.8f;
        }
        mVelocity.y += 5.0f *
                       (step * -(-98.1f / (float)(Config::instance_->mFrameRate * Config::instance_->mFrameRate)));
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

void Bullet::Move(const atn::Matrix3x4* matrix) {
    float step = atn::RenderConfig::instance_->GetFrameStep();
    if (mEndTime >= 0.0f) {
        mEndTime -= step;
        if (mEndTime <= 0.0f) {
            End(1, 0);
        }
        return;
    }
    mLastPosition = mPosition;
    mPosition += mVelocity * step;
    mDistance += mSpeed * step;
    if (mParam.mSkill->mLaunchKind == db::SkillBase::LAUNCH_THROW ||
        mParam.mSkill->mLaunchKind == db::SkillBase::LAUNCH_THROW_PLACE) {
        mVelocity.y += -98.1f / (float)(Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    }
    UpdateMatrix();
}

void Bullet::CheckHits() {
    if (SkillEffectManager::instance_ != 0 && IsHealMagic(mParam.mSkill) == 0) {
        SkillEffect* effect = SkillEffectManager::GetInstance()->FindEffect(0, 0, db::SkillBase::FLAG_REFLECT_SHOTS);
        if (effect != 0 && effect->mOwner != 0 && mOwner != 0 && effect->mOwner->IsSameSide(mOwner, 1) == 0) {
            atn::Segment segment;
            segment.mStart = mLastPosition;
            segment.mEnd = mPosition;
            atn::Sphere sphere;
            sphere.mCenter = effect->GetPosition();
            sphere.mRadius = effect->GetRadius() * 1.1f;
            atn::ColliResult entry;
            if ((segment.mStart - segment.mEnd).GetSquareLength() > 2.0f &&
                atn::HitSegmentSphere(&entry, segment, sphere) != 0) {
                atn::SE::Play(SE_NAMES[4], mOwner->GetPosition(), 0.75f, 0, -1);
                atn::Vector3 normal = entry.mPosition - sphere.mCenter;
                if (!(atn::Abs(normal.GetSquareLength()) < FLT_EPSILON)) {
                    normal.Normalize();
                }
                mVelocity.GetLength();  // the result is not used
                float dot = normal.Dot(mVelocity);
                atn::Vector3 velocity = mVelocity - normal * 2.0f * dot;
                velocity += mVelocity * 0.75f;
                velocity += mVelocity.Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) * (RANDOM_RATE() * 0.4f - 0.2f);
                velocity.Normalize();
                velocity *= mVelocity.GetLength();
                if ((mFlags & FLAG_REFLECT) == FLAG_REFLECT) {
                    Reflect(effect->mOwner, entry.mPosition, velocity);
                    End(1, 0);
                } else {
                    mVelocity = velocity;
                    mPosition = entry.mPosition + mVelocity;
                    UpdateMatrix();
                }
                return;
            }
            if ((mPosition - sphere.mCenter).GetSquareLength() < sphere.mRadius * sphere.mRadius) {
                atn::SE::Play(SE_NAMES[4], mOwner->GetPosition(), 0.75f, 0, -1);
                End(1, 0);
                return;
            }
        }
    }
    unsigned int mask = atn::ColliAttribute::FLAG_PASS_SHOT | 2;
    if ((mFlags & FLAG_ONLY_CHARAS) == FLAG_ONLY_CHARAS) {
        mask |= atn::ColliList::QUERY_ONLY_CHARA;
    }
    if ((mFlags & FLAG_NO_CHARAS) == FLAG_NO_CHARAS) {
        mask |= atn::ColliList::QUERY_NO_CHARA;
    }
    if (mOwner != 0 && mOwner->IsFriend() && mDistance <= 4.0f * mSpeed) {
        mask |= atn::ColliList::QUERY_ONLY_CHARA;
    }
    atn::ColliResult entry;
    const atn::ColliBase* ignore = mOwner->GetColliCapsule();
    if ((mParam.mSkill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP && mDistance > mSpeed) {
        ignore = 0;
    }
    int hit;
    if ((mFlags & FLAG_SPHERE) == FLAG_SPHERE) {
        hit = atn::ColliList::instance_->FindSphereHit(&entry, mLastPosition, mPosition - mLastPosition,
                                                       mParam.mSkill->mEffect.mRadius, mask, ignore, 0);
    } else {
        hit = atn::ColliList::instance_->FindSegmentHit(&entry, mLastPosition, mPosition, mask, ignore, 0);
    }
    if (hit != 0 && (mFlags & FLAG_PASS_WALLS) == FLAG_PASS_WALLS &&
        (entry.mFlags & atn::ColliResult::HIT_GROUND) != atn::ColliResult::HIT_GROUND &&
        (entry.mFlags & atn::ColliResult::HIT_CHARA) != atn::ColliResult::HIT_CHARA) {
        hit = 0;
    }
    if (hit != 0 && (mFlags & FLAG_ONLY_TARGET) == FLAG_ONLY_TARGET &&
        (entry.mFlags & atn::ColliResult::HIT_CHARA) == atn::ColliResult::HIT_CHARA &&
        entry.mOwner->GetOwner() != GetTarget()) {
        hit = 0;
    }
    if (hit != 0) {
        HitEntry(entry);
    }
}

CharaTask* Bullet::GetTarget() {
    return 0;
}

void Bullet::Reflect(CharaTask* chara, const atn::Vector3& position, atn::Vector3 direction) {
    atn::Vector3 target = mOwner->GetTargetPosition(2);
    direction = target - position;
    direction.GetNormalize();  // BUG: Normalize was meant, the result is lost
    BattleTask::instance_->Throw(chara, mParam.mSkill, position, direction, 0, 0, 0, 0.0f, 1.0f);
}

// Inlined in the next function; the name is descriptive.
inline void Bullet::Stick(const atn::Matrix3x4& matrix) {
    atn::Matrix3x4 inverse = atn::GetInverse(matrix);
    mPosition.Transform(inverse);
    if (mPosition.GetLength() > 1.5f) {
        mPosition.Normalize();
        mPosition *= 1.5f;
    }
    inverse.ClearTranslation();
    mVelocity.Transform(inverse);
}

void Bullet::HitEntry(const atn::ColliResult& entry) {
    atn::Vector3 move = mPosition - mLastPosition;
    atn::Vector3 direction(0.0f, 0.0f, 0.0f);
    if (move.IsZero()) {
        move.z = 1.0f;
    }
    direction = move.GetNormalize();
    int hit = 1;
    int type = 2;
    if (entry.mOwner != 0 && (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA) {
        type = 0;
        mHitChara = (CharaTask*)entry.mOwner->GetOwner();
        if (HitChara(mHitChara, entry.mPosition) != 0) {
            return;
        }
    } else if (entry.mOwner != 0 &&
               (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_GIMMICK) == atn::ColliBase::FLAG_GIMMICK) {
        if ((mFlags & FLAG_NO_DAMAGE) != FLAG_NO_DAMAGE &&
            (mParam.mExplodeEfp == 0 || (mParam.mExplodeEfp != 0 && mParam.mSkill->mEffect.mEffectDelay == 0))) {
            int damage = mParam.mSkill->mEffect.mMagicDamage;
            if (mOwner != 0) {
                damage += (int)(mParam.mSkill->mEffect.mAtkRate * mOwner->GetStatus()->mBaseParam.mAtk);
            }
            int power = mParam.mSkill->mEffect.mKnockBackPower;
            GimmickDamageParam param;
            memset(&param, 0, sizeof(param));
            param.mDamage = damage;
            param.mDirection = direction;
            param.mPosition = entry.mPosition;
            param.mSkill = mParam.mSkill;
            param.mAttacker = mOwner;
            GimmickCommon* gimmick = (GimmickCommon*)entry.mOwner->GetOwner();
            switch (gimmick->GetKind()) {
            case GimmickCommon::KIND_FRAGILE_OBJECT:
                if (power >= 2) {
                    int id = gimmick->GetId() % 1000;
                    if (id == 58 || id == 107 || id == 123) {
                        gimmick->Damaged(&param);
                    } else if (BattleTask::instance_ != 0 && !BattleTask::instance_->IsBurstArrow(mParam.mSkill)) {
                        gimmick->Damaged(&param);
                    }
                    type = 2;
                }
                break;
            case GimmickCommon::KIND_FLY_OBJ_MANAGER:
                gimmick->Damaged(&param);
                type = 6;
                break;
            case GimmickCommon::KIND_BRAZIER:
            case GimmickCommon::KIND_WAIT_OBJECT:
            case GimmickCommon::KIND_LAND_MINE:
            case GimmickCommon::KIND_SPARK_CUBE:
                gimmick->Damaged(&param);
                type = 2;
                break;
            }
        }
    } else if (entry.mNormal.y > 0.9f) {
        type = 3;
    }
    if (hit == 0) {  // always 1 here
        return;
    }
    hit = mHitChara != 0;
    atn::Vector3 position = entry.mPosition;
    atn::Vector3 rotation = atn::GetRotationFromDirection(entry.mNormal);
    if ((mParam.mSkill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP) {
        if (mHitChara == 0) {
            if ((mFlags & FLAG_SPHERE) == FLAG_SPHERE) {
                return;
            }
            if (entry.mNormal.y > 0.9f) {
                mPosition = entry.mContact + entry.mNormal;
                mFlags |= FLAG_ONLY_CHARAS | FLAG_SPHERE;
                mVelocity.Set(0.0f, 0.0f, 1e-9f);
                mSpeed = 1.0f;
                mDistance = mParam.mSkill->mEffect.mDistance - 15.0f * (30.0f * mSpeed);
                UpdateMatrix();
                atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_BULLET);
                atn::EffectManager::GetInstance()->GroupSkip(this, 0, 1);
                atn::EffectManager::GetInstance()->GroupSkip(this, 10, 1);
                atn::EffectManager::GetInstance()->GroupSetFlag(this, 0, atn::eff::NB_EMIT::FLAG_STOPPED);
                atn::EffectManager::GetInstance()->GroupSetFlag(this, 10, atn::eff::NB_EMIT::FLAG_STOPPED);
                atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            } else {
                atn::Vector3 normal = entry.mNormal.Dot(mVelocity) * entry.mNormal;
                atn::Vector3 tangent = mVelocity - normal;
                mVelocity = -normal * 0.2f + tangent * 0.2f;
                mSpeed = mVelocity.GetLength();
                mPosition = entry.mContact + entry.mNormal;
            }
            return;
        }
        mFlags |= FLAG_BOUNCED;
        mFlags &= ~FLAG_SPHERE;
        mFlags &= ~FLAG_ONLY_CHARAS;
        mVelocity.y = 0.0f;
        if (mVelocity.GetSquareLength() > 1.0f) {
            mVelocity *= -1.0f;
            mVelocity.Normalize();
        } else {
            mVelocity = mHitChara->GetDirection().Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) + mHitChara->GetDirection();
            mVelocity.Normalize();
        }
        mVelocity = (mVelocity + atn::Vector3(0.0f, 2.5f, 0.0f)) * 0.5f;
        mSpeed = mVelocity.GetLength();
        mDistance = mParam.mSkill->mEffect.mDistance - 30.0f * mSpeed;
        type = -1;
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_BULLET);
        atn::EffectManager::instance_->GroupClrFlag(this, 0, atn::eff::NB_EMIT::FLAG_STOPPED);
        atn::EffectManager::instance_->GroupClrFlag(this, 10, atn::eff::NB_EMIT::FLAG_STOPPED);
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    }
    if (mParam.mExplodeEfp != 0 && (mFlags & FLAG_NO_DAMAGE) != FLAG_NO_DAMAGE) {
        if (mParam.mSkill->mEffect.mEffectDelay == 0) {
            Explode(position, entry.mNormal);
        } else {
            mFlags |= FLAG_STAY | FLAG_STICK | FLAG_EXPLODE;
            atn::SE::Play(SE_NAMES[3], position, 1.0f, 0, -1);
            if (mHitChara != 0 && (mFlags & FLAG_NO_DAMAGE) != FLAG_NO_DAMAGE &&
                mParam.mSkill->mEffect.mLinkSkillId > 0) {
                const db::Skill* skill = db::GetSkill(mParam.mSkill->mEffect.mLinkSkillId);
                int hitId = BattleTask::Order()->GetHitId();
                int no = BattleTask::Order()->FindBulletHitSphere(mOwner, mHitChara, skill, hitId, position, 0,
                                                                  mOwnerType);
                BattleTask::Order()->ApplyBulletHit(mOwner, mHitChara, no, skill, hitId, position,
                                                       (mPosition - mLastPosition).GetNormalize(), mParam.mForce, 10);
            }
        }
    } else {
        if (mHitChara != 0 && (mFlags & FLAG_NO_DAMAGE) != FLAG_NO_DAMAGE) {
            int no = BattleTask::Order()->FindBulletHitSphere(mOwner, mHitChara, mParam.mSkill, mHitId, position, 0,
                                                              mOwnerType);
            if (no >= 0) {
                atn::Vector3 way = mPosition - mLastPosition;
                if (way.IsZero()) {
                    way = mHitChara->GetDirection();
                } else {
                    way.Normalize();
                }
                type = BattleTask::Order()->ApplyBulletHit(mOwner, mHitChara, no, mParam.mSkill, mHitId, position, way,
                                                              mParam.mForce, 10);
            }
            if ((mParam.mSkill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP) {
                type = -1;
            }
        }
        if (type != 0 && (mFlags & FLAG_NO_HIT_EFFECT) == FLAG_NO_HIT_EFFECT) {
            type = -1;
        }
        if (type >= 0) {
            atn::Vector3 angle = atn::GetRotationFromDirection(-direction);
            if (type == 0 && mHitChara != 0 && mHitChara->IsDead()) {
                BattleTask::Order()->PlayHitEfp(position, angle, mParam.mSkill->mHitEffectType, 1);
            } else {
                BattleTask::Order()->PlayHitEfp(position, angle, mParam.mSkill->mHitEffectType, type);
            }
            if (mParam.mSkill != 0 && mParam.mSkill->mEffectId == 1466) {
                atn::SE::Play(SE_NAMES[3], position, 1.0f, 0, -1);
            } else if (type == 0) {
                atn::SE::Play(SE_NAMES[0], position, 1.0f, 0, -1);
            } else if (type == 4) {
                atn::SE::Play(SE_NAMES[2], position, 1.0f, 0, -1);
            } else {
                atn::SE::Play(SE_NAMES[1], position, 1.0f, 0, -1);
            }
        }
        const db::Skill* skill = db::GetSkill(mParam.mSkill->mEffect.mSubSkillId);
        if (skill != 0 && IsMagicCircle(skill) != 0 && (mFlags & FLAG_NO_DAMAGE) != FLAG_NO_DAMAGE) {
            SkillEffectManager::instance_->Play(skill, mOwner, mHitChara, position, rotation, 1.0f,
                                                0);
        }
        GameTask::instance_->SetActionCameraHit(mOwner, entry.mContact, hit);
    }
    if ((mParam.mSkill->mFlags & db::Skill::FLAG_SLIP) != db::Skill::FLAG_SLIP &&
        mParam.mSkill->mLaunchKind != db::SkillBase::LAUNCH_PIERCE) {
        if ((mFlags & FLAG_STAY) == FLAG_STAY) {
            if ((mFlags & FLAG_STICK) == FLAG_STICK) {
                mEndTime = (float)mParam.mSkill->mEffect.mEffectDelay;
            } else {
                mEndTime = 30.0f;
            }
        } else {
            End(1, 0);
        }
    }
    if (mParam.mSkill->mLaunchKind != db::SkillBase::LAUNCH_PIERCE) {
        mPosition = entry.mPosition;
    }
    if ((mFlags & FLAG_STICK) == FLAG_STICK) {
        if (mHitChara != 0 && mHitChara->IsLiving() && mHitChara->IsBoss() != 1) {
            atn::Vector3 way = mPosition - mLastPosition;
            if (atn::Abs(way.GetSquareLength()) < FLT_EPSILON) {
                way.Set(0.0f, 0.0f, 0.1f);
            }
            mHitChara->StartHitReaction(mHitId, way.GetNormalize() * mParam.mForce, position, 1, 0, 0);
        }
        mPosition = position;
        if (mHitChara != 0) {
            const atn::Matrix3x4* matrix = GetHitChara()->GetModel()->GetNodeMatrix("spine");
            if (matrix != 0) {
                Stick(*matrix);
            }
        }
    }
    if (GameVoice::instance_ != 0 && rand() % 2 == 0 && mParam.mSkill->mId >= db::SKILL_ID_FIREWORK_ARROW_1 &&
        mParam.mSkill->mId <= db::SKILL_ID_FIREWORK_ARROW_3 &&
        GameTask::instance_ != 0 && !GameTask::instance_->IsBattle() && mOwner != 0) {
        atn::static_vector<CharaTask*, 16> charas;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (charas.full()) {
                break;
            }
            if (player != mOwner && player->IsLoading() == 0 && !player->IsFreezeTask() && player->mVoiceTable != 0 &&
                (player->GetPosition() - mOwner->GetPosition()).GetSquareLength() < 10000.0f) {
                charas.push_back(player);
            }
        }
        for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
            if (charas.full()) {
                break;
            }
            if (npc != mOwner && npc->IsLoading() == 0 && !npc->IsFreezeTask() && npc->mVoiceTable != 0 &&
                (npc->GetPosition() - mOwner->GetPosition()).GetSquareLength() < 10000.0f) {
                charas.push_back(npc);
            }
        }
        if (!charas.empty()) {
            GameVoice::instance_->OpenVoiceMessage(charas[rand() % charas.size()],
                                                   db::VoiceTable::MESSAGE_FIREWORK_ARROW, 10.0f);
        }
    }
    if (GameTask::instance_ != 0 && mParam.mSkill != 0 &&
        (mParam.mSkill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
        GameTask::instance_->SetShake(15, 1.0f, 1.0f);
    }
}

void Bullet::CheckMapHit() {
    unsigned int mask = atn::ColliAttribute::FLAG_PASS_SHOT | atn::ColliList::QUERY_NO_CHARA | 2;
    if ((mFlags & FLAG_ONLY_CHARAS) == FLAG_ONLY_CHARAS) {
        mask |= atn::ColliList::QUERY_ONLY_CHARA;
    }
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, mLastPosition, mPosition, mask, 0, 0) != 0) {
        BattleTask::Order()->ApplySkillInRange(mOwner, mParam.mSkill, mHitId, mPosition, 0, 30, -1, 1);
        End(1, 0);
    }
}

void Bullet::CheckMapHitEffect() {
    unsigned int mask = atn::ColliAttribute::FLAG_PASS_SHOT | atn::ColliList::QUERY_NO_CHARA | 2;
    if ((mFlags & FLAG_ONLY_CHARAS) == FLAG_ONLY_CHARAS) {
        mask |= atn::ColliList::QUERY_ONLY_CHARA;
    }
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, mLastPosition, mPosition, mask, 0, 0) != 0) {
        mOwnerEffect->PlayLoopEfp(entry.mPosition);
        End(1, 0);
    }
}

int Bullet::HitChara(CharaTask* chara, const atn::Vector3& position) {
    return 0;
}
