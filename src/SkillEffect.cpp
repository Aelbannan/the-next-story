#include "SkillEffect.h"

#include "BattleTask.h"
#include "CharaTask.h"
#include "GameTask.h"
#include "MapManager.h"
#include "MapTask.h"
#include "SkillEffectManager.h"
#include "BattleEffSe.h"
#include "atn/ColliBase.h"
#include "atn/EffectManager.h"
#include "atn/EfpFile.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/Sphere.h"
#include "db/ColliAttrTable.h"

#include <math.h>
#include <string.h>

// 0x80598878
SkillEffect::SkillEffect()
    : mState(STATE_FREE),
      mSkill(0),
      mOwner(0),
      mPosition(0.0f, 0.0f, 0.0f),
      mRotation(0.0f, 0.0f, 0.0f),
      mScale(1.0f),
      mFrame(0),
      mIsAreaEffectShown(0),
      mIsSkillChanged(0) {}

// 0x80598904
SkillEffect::~SkillEffect() {}

// 0x805989A8
void SkillEffect::Start(const db::SkillBase* skill, CharaTask* owner, CharaTask* target,
                        const atn::Vector3& position, const atn::Vector3& rotation, float scale,
                        boost::function<void(SkillEffect*)> callback) {
    if (skill == 0) {
        return;
    }
    mState = STATE_START;
    mSkill = static_cast<const db::Skill*>(skill);
    mOwner = owner;
    if (owner != 0) {
        owner->AddSkillEffect(this);
    }
    mTarget = target;
    mRadius = mSkill->mEffect.mRadius;
    mScale = scale;
    mFrame = 0;
    mCallback = callback;
    mIsAreaEffectShown = 0;
    mIsSkillChanged = 0;

    if (mSkill->mLaunchKind == db::SkillBase::LAUNCH_TARGET) {
        mPosition = mTarget->GetPosition();
        mRotation = mTarget->GetRotation();
    } else if (mSkill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
        mPosition = mOwner->GetPosition();
        mRotation = mOwner->GetRotation();
    } else if (mSkill->mLaunchKind == db::SkillBase::LAUNCH_PLACE) {  // the same as the last branch
        mPosition = position;
        mRotation = rotation;
    } else {
        mPosition = position;
        mRotation = rotation;
    }

    UpdateMatrix();

    mChangedSkill = *skill;
    if (IsMagicCircle(mSkill) || IsRecoverCircle(mSkill)) {
        mChangedSkill.mEffect.mDuration = mSkill->mEffect.mDuration;
        for (int i = 0; i < 4; i++) {
            int rate = mChangedSkill.mStatusChange.mRates[i];
            if (rate > 0) {
                mChangedSkill.mStatusChange.mRates[i] = -MIN(rate, 5);
            } else {
                mChangedSkill.mStatusChange.mRates[i] = -MAX(rate, -5);
            }
        }
        if (mChangedSkill.mType == db::Skill::TYPE_RECOVER_CIRCLE) {
            mChangedSkill.mType = db::Skill::TYPE_MAGIC_CIRCLE;
            const db::Skill* circleSkill = db::GetSkill(db::SKILL_ID_DAMAGE_CIRCLE_TRIAL);
            if (circleSkill != 0) {
                mChangedSkill.mId = circleSkill->mId;
                mChangedSkill.mName = circleSkill->mName;
                mChangedSkill.mHelp = circleSkill->mHelp;
                mChangedSkill.mEffect.mTargetType = circleSkill->mEffect.mTargetType;
                mChangedSkill.mEffect.mSubSkillId = circleSkill->mEffect.mSubSkillId;
                mChangedSkill.mEffect.mLinkSkillId = circleSkill->mEffect.mLinkSkillId;
                mChangedSkill.mLaunchKind = circleSkill->mLaunchKind;
                mChangedSkill.mCondition.mFlags = circleSkill->mCondition.mFlags;
                mChangedSkill.mCondition.mTime = circleSkill->mCondition.mTime;
                mChangedSkill.mFlags = circleSkill->mFlags & ~db::Skill::FLAG_POWERFUL;
                memcpy(mChangedSkill.mAttributes, circleSkill->mAttributes, sizeof(mChangedSkill.mAttributes));
            }
        } else if (mChangedSkill.mType == db::Skill::TYPE_MAGIC_CIRCLE) {
            mChangedSkill.mType = db::Skill::TYPE_RECOVER_CIRCLE;
            const db::Skill* cannonballSkill = db::GetSkill(db::SKILL_ID_HEAL_CANNONBALL);
            const db::Skill* healSkill = db::GetSkill(db::SKILL_ID_HEAL);
            if (cannonballSkill != 0 && healSkill != 0) {
                mChangedSkill.mId = healSkill->mId;
                mChangedSkill.mName = healSkill->mName;
                mChangedSkill.mHelp = healSkill->mHelp;
                mChangedSkill.mEffect.mTargetType = cannonballSkill->mEffect.mTargetType;
                mChangedSkill.mEffect.mSubSkillId = cannonballSkill->mEffect.mSubSkillId;
                mChangedSkill.mEffect.mLinkSkillId = cannonballSkill->mEffect.mLinkSkillId;
                mChangedSkill.mLaunchKind = cannonballSkill->mLaunchKind;
                mChangedSkill.mCondition.mFlags = cannonballSkill->mCondition.mFlags;
                mChangedSkill.mCondition.mTime = cannonballSkill->mCondition.mTime;
                mChangedSkill.mFlags = cannonballSkill->mFlags;
                memcpy(mChangedSkill.mAttributes, cannonballSkill->mAttributes, sizeof(mChangedSkill.mAttributes));
                if ((skill->mFlags & db::Skill::FLAG_POWERFUL) == db::Skill::FLAG_POWERFUL) {
                    mChangedSkill.mEffect.mRadius = cannonballSkill->mEffect.mRadius;
                    mChangedSkill.mEffect.mDuration = cannonballSkill->mEffect.mDuration;
                }
            }
        }
    }
    if ((skill->mFlags & db::Skill::FLAG_TAKE_CIRCLES) == db::Skill::FLAG_TAKE_CIRCLES) {
        SkillEffectManager::instance_->TakeEnemyCircles(mOwner);
    }
}

// 0x805991E4
void SkillEffect::Finish() {
    if (mCallback) {
        mCallback(this);
    }
    atn::EffectManager::instance_->GroupClear(this, mSkill->mId, 1);
    mSound.Stop(30, 0);
    ClearEff(0);
    mState = STATE_FREE;
    if (mOwner != 0) {
        mOwner->RemoveSkillEffect(this);
        if (mSkill->mId == db::SKILL_ID_ACCELERATE) {
            mOwner->RemoveBufferedSkill(mSkill, mOwner);
        }
    }
    mOwner = 0;
    mTarget = 0;
    mSkill = 0;
    mFrame = 0;
    mCallback.clear();
}

// 0x80599458
void SkillEffect::Update(int isPaused) {
    if (mState == STATE_START) {
        mState = STATE_ACTIVE;
        const atn::EfpFile* effect = BattleEffSe::GetLoopEfp(mSkill->mEffectId);
        float scale = GetEfpScale(1);
        switch (mSkill->mLaunchKind) {
            case db::SkillBase::LAUNCH_TARGET:
            case db::SkillBase::LAUNCH_THROW:
            case db::SkillBase::LAUNCH_STRAIGHT:
            case db::SkillBase::LAUNCH_DIFFUSE:
            case db::SkillBase::LAUNCH_HOMING:
            case db::SkillBase::LAUNCH_PIERCE:
                if (effect != 0) {
                    atn::Sphere sphere(mTarget->GetPosition(), 10.0f);
                    atn::Color color = MapManager::instance_->GetMagicColor(sphere);
                    atn::eff::nbEffGroup(this, mSkill->mId);
                    atn::EffectManager::instance_->PlayEfp(*effect, mTarget->GetModel(), atn::constant::VEC3_ZERO,
                                                           atn::constant::VEC3_ZERO, scale, color);
                }
                break;
            case db::SkillBase::LAUNCH_OWNER:  // the same as above, although Start and STATE_ACTIVE take the owner
                if (effect != 0) {
                    atn::Sphere sphere(mTarget->GetPosition(), 10.0f);
                    atn::Color color = MapManager::instance_->GetMagicColor(sphere);
                    atn::eff::nbEffGroup(this, mSkill->mId);
                    atn::EffectManager::instance_->PlayEfp(*effect, mTarget->GetModel(), atn::constant::VEC3_ZERO,
                                                           atn::constant::VEC3_ZERO, scale, color);
                }
                break;
            case db::SkillBase::LAUNCH_PLACE:
            case db::SkillBase::LAUNCH_THROW_PLACE: {
                bool fail = !FitToGround(mPosition, mRotation,
                                         mSkill->mLaunchKind == db::SkillBase::LAUNCH_THROW_PLACE);
                if (fail) {
                    Finish();
                    return;
                }
                if (effect != 0) {
                    atn::Sphere sphere(mPosition, 10.0f);
                    atn::Color color = MapManager::instance_->GetMagicCircleColor(sphere);
                    atn::eff::nbEffGroup(this, mSkill->mId);
                    atn::EffectManager::instance_->PlayEfp(*effect, mPosition, mRotation, scale, color);
                }
                break;
            }
            case db::SkillBase::LAUNCH_DIFFUSE_CIRCLES:
                break;
        }
        const char* applySe = GetApplySe(mSkill->mEffectId);
        const char* loopSe = GetLoopSe(mSkill->mEffectId);
        atn::SE::Play(applySe, mPosition, 1.0f, 0, -1);
        mSound = atn::SE::Play(loopSe, mPosition, 1.0f, 0, -1);
    } else if (mState == STATE_ACTIVE) {
        if (isPaused == 0) {
            int duration = mSkill->mEffect.mDuration;
            if (mIsSkillChanged != 0) {
                duration = mChangedSkill.mEffect.mDuration;
            }
            if (duration >= 0) {
                if (mFrame >= duration) {
                    mState = STATE_END;
                } else {
                    mFrame++;
                }
            }
            if (mSkill->mId == db::SKILL_ID_ACCELERATE || mSkill->mId == db::SKILL_ID_ANCIENT_BARRIER) {
                if (mOwner != 0 && mOwner->IsFreezeTask()) {
                    mState = STATE_END;
                }
                if (mTarget != 0 && mTarget->IsFreezeTask()) {
                    mState = STATE_END;
                }
            } else {
                if (mOwner != 0 && !mOwner->IsLiving()) {
                    mState = STATE_END;
                }
                if (mTarget != 0 && !mTarget->IsLiving()) {
                    mState = STATE_END;
                }
            }
            if (mSkill->mLaunchKind == db::SkillBase::LAUNCH_THROW_PLACE ||
                mSkill->mLaunchKind == db::SkillBase::LAUNCH_PLACE) {
                if (atn::ColliList::instance_->FindSegmentHitPosition(0, mPosition + atn::Vector3(0.0f, 10.0f, 0.0f),
                                                         mPosition + atn::Vector3(0.0f, -12.0f,
                                                                                  0.0f), atn::ColliList::QUERY_NO_CHARA,
                                                                                  0, 0) == 0) {
                    mState = STATE_END;
                }
            }
            if (mTarget != 0 && mSkill->mLaunchKind == db::SkillBase::LAUNCH_TARGET) {
                mPosition = mTarget->GetPosition();
                mRotation = mTarget->GetRotation();
                mSound.SetPosition(mPosition);
            }
            if (mOwner != 0 && mSkill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
                mPosition = mOwner->GetPosition();
                mRotation = mOwner->GetRotation();
                mSound.SetPosition(mPosition);
            }
        }
    } else if (mState == STATE_END) {
        Finish();
        return;
    }

    UpdateMatrix();
}

// 0x80599C70
void SkillEffect::Draw() {
    if (!IsActive()) {
        return;
    }
}

// 0x80599C94
bool SkillEffect::IsTarget(const CharaTask* chara) const {
    const db::SkillBase* skill = mSkill;
    if (IsSkillChanged()) {
        skill = &mChangedSkill;
    }
    if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_OWNER) {
        if (chara != mOwner) {
            return false;
        }
    } else if (skill->mEffect.mTargetType >= 1 && skill->mEffect.mTargetType <= 2) {
        if (!chara->IsSameSide(mOwner, 0)) {
            return false;
        }
    } else if (skill->mEffect.mTargetType >= 3 && skill->mEffect.mTargetType <= 4) {
        if (chara->IsSameSide(mOwner, 1)) {
            return false;
        }
    }
    return true;
}

// 0x80599D64
bool SkillEffect::IsInside(const CharaTask* chara, int checkSide) const {
    if (mState != STATE_ACTIVE) {
        return false;
    }
    if (checkSide != 0 && !IsTarget(chara)) {
        return false;
    }
    const db::SkillBase* skill = mSkill;
    if (IsSkillChanged()) {
        skill = &mChangedSkill;
    }
    if ((skill->mFlags & db::Skill::FLAG_AURA) == db::Skill::FLAG_AURA) {
        const CharaStatus* status = mOwner->GetStatus();
        if (status->CheckCondition(CharaStatus::COND_DEAD) || status->CheckCondition(CharaStatus::COND_SLEEP) ||
            status->CheckCondition(CharaStatus::COND_STONE) || status->CheckCondition(CharaStatus::COND_PARALYSIS) ||
            status->CheckCondition(CharaStatus::COND_SHADE) || status->CheckCondition(CharaStatus::COND_DIZZY) ||
            status->CheckCondition(CharaStatus::COND_CHARM)) {
            return false;
        }
    }
    if (skill->mLaunchKind == db::SkillBase::LAUNCH_PLACE || skill->mLaunchKind == db::SkillBase::LAUNCH_OWNER ||
        skill->mLaunchKind == db::SkillBase::LAUNCH_THROW_PLACE || skill->mLaunchKind == db::SkillBase::LAUNCH_TARGET) {
        atn::Vector3 diff = chara->GetPosition() - mPosition;
        float radius = GetRadius();
        if (diff.GetSquareLength() <= radius * radius) {
            return true;
        }
    }
    return false;
}

// 0x80599FB8
float SkillEffect::GetEfpScale(int limitScale) const {
    float scale = 1.0f;
    if (limitScale == 0 || (15.0f <= mRadius && mRadius <= 150.0f)) {
        scale = mRadius / 15.0f;
    }
    scale *= mScale;
    return scale;
}

// 0x8059A000
void SkillEffect::PlayLoopEfp(const atn::Vector3& position) {
    if (mSkill == 0) {
        return;
    }
    const atn::EfpFile* effect = BattleEffSe::GetLoopEfp(mSkill->mEffectId);
    if (effect != 0) {
        atn::eff::nbEffGroup(this, mSkill->mId);
        atn::EffectManager::instance_->PlayEfp(*effect, position, atn::constant::VEC3_ZERO, 1.0f);
    }
}

// 0x8059A0B8
void SkillEffect::PlayEff(const atn::EffFile* eff) {
    if (mIsAreaEffectShown != 0) {
        return;
    }
    atn::EffectManager::instance_->SetDisableCallback(1);
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_SKILL);
    if (atn::EffectManager::instance_->GroupCheck(&mMatrix, 1) == 0) {
        atn::Vector3 offset(0.0f, 5.0f, 0.0f);
        atn::Sphere sphere;
        sphere.mCenter = atn::GetTranslation(mMatrix);
        sphere.mRadius = 2.0f;
        atn::Color color = MapManager::instance_->GetMagicCircleColor(sphere);
        atn::eff::nbEffGroup(&mMatrix, 1);
        atn::EffectManager::instance_->PlayEx(eff, -1, 5, &mMatrix, &offset, 0, (1.0f + mRadius) / 15.0f * mScale,
                                              &color, 0, -1, 1);
    }
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    atn::EffectManager::instance_->SetDisableCallback(0);
    mIsAreaEffectShown = 1;
}

// 0x8059A200
void SkillEffect::ClearEff(int atOnce) {
    if (mIsAreaEffectShown != 0) {
        atn::EffectManager::instance_->SetDisableCallback(1);
        atn::EffectManager::instance_->GroupClear(&mMatrix, 1, atOnce == 0);
        atn::EffectManager::instance_->SetDisableCallback(0);
        mIsAreaEffectShown = 0;
    }
}

// 0x8059A268
bool SkillEffect::IsSkillChanged() const {
    if (mOwner != 0 && mSkill != 0 && mIsSkillChanged != 0) {
        return true;
    }
    return false;
}

// 0x8059A29C
bool FitToGround(atn::Vector3& position, atn::Vector3& rotation, int onlyFlat) {
    int fail = 0;
    atn::Vector3 dir = atn::Vector3(0.0f, 0.0f, 1.0f) * atn::EulerMatrix(rotation);

    atn::Vector3 origPos = position;
    atn::Vector3 start = position;
    start += dir * 0.001f;
    start.y += 3.0f;

    atn::Vector3 end = position;
    end += dir * 0.001f;
    end.y -= 350.0f;

    unsigned int mask = atn::ColliAttribute::FLAG_PASS_CIRCLE | atn::ColliList::QUERY_NO_CHARA;
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, mask, 0, 0) != 0) {
        if (onlyFlat != 0 && entry.mNormal.Dot(atn::Vector3(0.0f, 1.0f, 0.0f)) < 0.8660254f) {
            fail = 1;
        } else {
            if (onlyFlat == 0) {
                float minCos = (float)cos(atn::math::DegreeToRadian(50.0f));
                if (entry.mNormal.Dot(atn::Vector3(0.0f, 1.0f, 0.0f)) < minCos) {
                    entry.mNormal = atn::Vector3(0.0f, 1.0f, 0.0f);
                    entry.mPosition.y += 2.0f;
                }
            }
            int isWater = entry.IsAttribute(COLLI_ATTR_WATER);
            position = entry.mPosition;
            rotation = atn::GetRotationFromDirection(entry.mNormal);
            rotation.x += (float)(M_PI / 2);

            float flatCos = (float)cos(atn::math::DegreeToRadian(5.0f));
            if (entry.mNormal.Dot(atn::Vector3(0.0f, 1.0f, 0.0f)) >= flatCos) {
                atn::Vector3 groundStart;
                atn::Vector3 groundEnd;
                atn::Vector3 offset(0.0f, 0.0f, 15.0f);
                float minY = 10000000000000000.0f;
                for (int i = 0; i < 4; i++) {
                    atn::Vector3 wallStart = position + atn::Vector3(0.0f, 1.0f, 0.0f);
                    atn::Vector3 wallEnd = position + offset + atn::Vector3(0.0f, 1.0f, 0.0f);
                    if (atn::ColliList::instance_->FindSegmentHit(&entry, wallStart, wallEnd, mask, 0, 0) != 0) {
                        wallEnd = entry.mPosition;
                        wallEnd += entry.mNormal * 2.0f;
                    }
                    groundStart = wallEnd;
                    groundEnd = wallEnd + atn::Vector3(0.0f, -25.0f, 0.0f);
                    if (atn::ColliList::instance_->FindSegmentHit(&entry, groundStart, groundEnd, mask, 0, 0) != 0) {
                        float stepCos = (float)cos(atn::math::DegreeToRadian(5.0f));
                        if (entry.mNormal.Dot(atn::Vector3(0.0f, 1.0f, 0.0f)) >= stepCos) {
                            if (entry.mPosition.y < minY) {
                                minY = entry.mPosition.y;
                                if (entry.mPosition.y < position.y) {
                                    isWater = entry.IsAttribute(COLLI_ATTR_WATER);
                                }
                            }
                        }
                    }
                    offset.Transform(atn::RotMatrixY((float)(M_PI / 2)));
                }
                if (minY < position.y) {
                    position.y = minY;
                }
            } else {
                position.y += 2.0f;
            }
            if (isWater) {
                MapTask* map = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentMap() : 0;
                if (map != 0 && map->mType == MapTask::MAP_TYPE_DUNGEON &&
                    ((map->mId == db::DUNGEON_CASTLE_BALL && map->mSubId == 3) ||
                     (map->mId == db::DUNGEON_CASTLE_2 && map->mSubId == 3) ||
                     (map->mId == db::DUNGEON_CASTLE_4 && map->mSubId == 3) ||
                     (map->mId == db::DUNGEON_CASTLE_BOMBARDMENT && map->mSubId == 3))) {
                    position.y += 2.0f;
                }
            }
        }
    } else {
        fail = 1;
    }
    return fail == 0;
}
