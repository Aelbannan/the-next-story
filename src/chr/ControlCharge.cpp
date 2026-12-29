#include "chr/ControlCharge.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <boost/bind.hpp>

#include "AIManager.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "Config.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "SetConfig.h"
#include "TacView.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "chr/ControlDive.h"
#include "db/Skill.h"
#include "db/VoiceTable.h"

namespace chr {

inline bool ControlCharge::IsTacViewWind() const {
    return MP::Manager2::Instance() == 0 && Config::instance_->GetPlayerConfig().mTacViewWind != 0 &&
           mOwner->GetCharaId() == db::CHARA_ID_ELZA;
}

ControlCharge::ControlCharge(CharaTask* owner, int startsCharged, const atn::Vector3* position, int useKey0)
    : ControlMoveCursor(owner), mChargeFrame(0.0f), mCharged(0), mFullyCharged(0), mUseKey0(useKey0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHARGE);
    atn::Model& model = *mOwner->GetModel();
    if (mOwner->GetHide() != 0) {
        mOwner->EndHide();
    }
    if (BattleTask::instance_ != 0 && mOwner->HasMainArms()) {
        BattleTask::instance_->PlayChargeEfp(mOwner, mOwner->GetModel());
    }
    mSkill = mOwner->GetSkill();
    const db::Skill* skill;
    if (mOwner->IsPlayer()) {
        skill = mSkill->mWeakSkillId > 0 ? db::GetSkill(mSkill->mWeakSkillId) : mSkill;
    } else {
        skill = mSkill;
    }
    mOwner->SetSkill(skill);
    mRadius = skill->mEffect.mRadius;
    mBasePosition = mOwner->GetPosition();
    if (position != 0) {
        mCursorPosition = *position;
        atn::Vector3 direction(mCursorPosition - mBasePosition);
        direction.y = 0.0f;
        direction.Normalize();
        mOwner->SetRotation(atn::GetRotationFromDirection(direction));
        mHasGoal = 1;
    } else {
        if (!IsTacViewWind()) {
            mCursorPosition = mBasePosition + mOwner->GetDirection() * (10.0f + mRadius);
        } else {
            mCursorPosition = mBasePosition + mOwner->GetDirection() * 20.0f;
        }
        mHasGoal = 0;
    }
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_SKS01A, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    atn::ColliResult entry;
    atn::Vector3 start(mBasePosition);
    atn::Vector3 end(mBasePosition);
    start.y += 5.0f;
    end.y -= 60.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
        mBasePosition = entry.mContact;
    }
    if (startsCharged != 0) {
        mChargeFrame = mSkill->mCastTime;
    }
    owner = mOwner;
    if (!owner->IsPlayer()) {
        CharaTask* target = owner->GetAIData()->mTarget;
        if (target != 0) {
            atn::Vector3 direction(target->GetTargetPosition(1) - owner->GetPosition());
            direction.y = 0.0f;
            mOwner->SetRotation(atn::GetRotationFromDirection(direction));
        }
    }
}

int ControlCharge::Execute() {
    atn::Model& model = *mOwner->GetModel();
    int result = 0;
    float rate = 1.0f;
    float bonus = 0.0f;
    bonus += rate * mOwner->GetStatus()->CalcBuffSPTotal(db::wp::SP_TYPE_CASTUP, -1) / 100.0f;
    rate += bonus;
    if ((mOwner->GetStatus()->mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        rate *= BattleTask::instance_->GetSpeedUpChargeRate();
    }
    mChargeFrame += rate * atn::RenderConfig::instance_->GetFrameStep();
    if (mOwner->IsPlayer()) {
        if (!IsTacViewWind()) {
            MoveCursor(0, 0.0f, 250.0f, 2.0f * (float)M_PI);
        }
        const db::Skill* skill = mSkill->mWeakSkillId > 0 ? db::GetSkill(mSkill->mWeakSkillId) : mSkill;
        const db::Skill* fullSkill = mSkill;
        mOwner->SetSkill(mChargeFrame >= fullSkill->mCastTime ? fullSkill : skill);
        mRadius = mOwner->GetSkill()->mEffect.mRadius;
        if (model.GetMotionFrame(0) > model.GetMotionEndFrame(0)) {
            model.SetMotion(0, MOTION_ID::CH_SKS01B, 0.0f, 1, 0, 0.1f, 1);
        }
        if (mFullyCharged == 0 && mChargeFrame >= fullSkill->mCastTime) {
            mFullyCharged = 1;
            if (BattleTask::instance_ != 0) {
                BattleTask::instance_->StopChargeEfp(mOwner);
                BattleTask::instance_->PlayChargeFullEfp(mOwner, mOwner->GetModel());
            }
        }
        atn::Vector3 position(mOwner->GetPosition());
        if (position.y - mBasePosition.y < 4.0f && IsOverheadClear() && mSkill->mType == db::Skill::TYPE_MAGIC) {
            position.y += 4.0f * rate / fullSkill->mCastTime;
        }
        mOwner->SetPosition(position);
        int isReleased = 0;
        if (mUseKey0 != 0) {
            isReleased = !atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_UP);
        } else {
            switch (SetConfig::instance_->GetWindKey()) {
                case SetConfig::WIND_KEY_A_RELEASE:
                    isReleased = !Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CHARGE);
                    break;
                case SetConfig::WIND_KEY_A_PRESS:
                    isReleased = !Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CHARGE);
                    break;
                case SetConfig::WIND_KEY_C:
                    isReleased = Config::instance_->GetKeyInput().On(CharaPadData::ACTION_DECIDE);
                    break;
            }
        }
        if (isReleased) {
            if (mUseKey0 == 0 && !IsTacViewWind()) {
                if (mChargeFrame >= skill->mCastTime) {
                    if (mChargeFrame < fullSkill->mCastTime) {
                        BattleTask::instance_->StopChargeEfp(mOwner);
                    }
                    mCharged = 1;
                } else {
                    mOwner->ClearChant();
                    mChargeFrame = 0.0f;
                }
            } else {
                mOwner->ClearChant();
                mChargeFrame = 0.0f;
            }
            result = 1;
        } else if (IsTacViewWind() && mChargeFrame >= 20.0f) {
            if (mUseKey0 == 0 && mOwner->GetCharaId() == db::CHARA_ID_ELZA) {
                TacView::Area wind;
                wind.mKind = TacView::Area::KIND_AREA;
                wind.mPosition = mOwner->GetPosition() + mOwner->GetDirection() * 5.0f;
                wind.mRadius = 100.0f;
                wind.mIsCommand = false;
                TacView::GetInstance()->mArea = wind;
            }
            GameTask::instance_->OpenBattleView();
            result = 1;
        }
        mOwner->mProgramAction.mTarget = mCursorPosition;
        mOwner->mProgramAction.mRadius = mRadius;
        mOwner->mChantFrame = mChargeFrame;
    } else {
        CharaTask* target = mOwner->GetAIData()->mTarget;
        const db::Skill* skill = mOwner->GetSkill();
        if (skill == 0 || (target == 0 && mHasGoal == 0)) {
            mOwner->ClearChant();
            mChargeFrame = 0.0f;
            result = 1;
        } else {
            mRadius = skill->mEffect.mRadius;
            if (mHasGoal == 0) {
                if (skill->mId == db::SKILL_ID_DEATH_SENTENCE || skill->mId == db::SKILL_ID_SHADOW_STITCH) {
                    AiTarget* aiTarget = AIManager::instance_->FindTarget(mOwner, skill);
                    if (aiTarget != 0 && aiTarget->mType == AiTarget::TYPE_CHARA && aiTarget->mChara != 0 &&
                        aiTarget->mChara->IsLiving()) {
                        target = aiTarget->mChara;
                    }
                    mCursorPosition = target->GetKagenuiTargetPosition(mOwner);
                } else {
                    mCursorPosition = target->GetTargetPosition(1);
                    mCursorPosition -= (target->GetPosition() - mOwner->GetPosition()).GetNormalize() * 15.0f;
                }
            }
            if (mChargeFrame >= skill->mCastTime) {
                BattleTask::instance_->StopChargeEfp(mOwner);
                mCharged = 1;
                result = 1;
            }
        }
        mOwner->mChantFrame = mChargeFrame;
    }
    if (result != 0 && mCharged != 0) {
        const db::Skill* skill = mOwner->GetSkill();
        if ((skill->mId == db::SKILL_ID_DEATH_SENTENCE || skill->mId == db::SKILL_ID_SHADOW_STITCH) &&
            (skill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION &&
            !GameTask::instance_->RequestActionCamera(mOwner)) {
            result = 0;
        }
    }
    return result;
}

boost::function<void()> ControlCharge::GetNextFunc() const {
    if (mCharged != 0) {
        const db::Skill* skill = mOwner->GetSkill();
        if (skill->mType == db::Skill::TYPE_MAGIC) {
            return boost::bind(&CharaTask::SetProgramControl, mOwner,
                               new (MEMORY_TAG_0, "", "", 0)
                                   ControlChargeAttack(mOwner, mCursorPosition, mHasGoal == 0));
        }
        if ((skill->mId == db::SKILL_ID_DEATH_SENTENCE || skill->mId == db::SKILL_ID_SHADOW_STITCH) &&
            (skill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
            return boost::bind(&CharaTask::SetProgramControl, mOwner,
                               new (MEMORY_TAG_0, "", "", 0)
                                   ControlQuarkSeirenAttack(mOwner, mCursorPosition, mHasGoal == 0, 150.0f));
        }
        if (mOwner->mCharaId == db::CHARA_ID_MP_QUARK || mOwner->mCharaId == db::CHARA_ID_MP_SEIREN ||
            mOwner->mCharaId == db::CHARA_ID_MP_LIZARD_ELITE || mOwner->mCharaId == db::CHARA_ID_MP_GURG_GUARD) {
            return boost::bind(&CharaTask::SetProgramControl, mOwner,
                               new (MEMORY_TAG_0, "", "", 0)
                                   ControlHighJumpAttack(mOwner, mCursorPosition, mHasGoal == 0, 10.0f));
        }
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_0, "", "", 0)
                               ControlHighJumpAttack(mOwner, mCursorPosition, mHasGoal == 0, 150.0f));
    }
    return ControlBase::GetNextFunc();
}

ControlChargeAttackBase::ControlChargeAttackBase(CharaTask* owner, const atn::Vector3& position, float time,
                                                 int adjustGoal)
    : ControlBase(owner), mTimer(time), mTime(time), mHitDone(0) {
    if (mOwner->GetHide() != 0) {
        mOwner->EndHide();
    }
    mStartPosition = mOwner->GetPosition();
    mGoalPosition = position;
    if (adjustGoal != 0) {
        AdjustGoalPosition(mOwner, mStartPosition, mGoalPosition);
    }
    atn::Vector3 direction(mGoalPosition.x - mStartPosition.x, 0.0f, mGoalPosition.z - mStartPosition.z);
    mOwner->SetRotation(atn::GetRotationFromDirection(direction));
}

atn::Vector3 ControlChargeAttackBase::GetDirection() const { return mGoalPosition; }

int ControlChargeAttackBase::IsAttackingFrame() const { return mTimer < 10.0f; }

int ControlChargeAttackBase::IsHitFrame() { return mHitDone != 0 && mTimer > -6.0f; }

void AdjustGoalPosition(CharaTask* owner, const atn::Vector3& start, atn::Vector3& goal) {
    atn::Vector3 direction(goal - start);
    if (direction.GetSquareLengthXZ() < 0.00001f) {
        goal += owner->GetDirection() * 0.01f;
        return;
    }
    direction.Normalize();
    atn::ColliResult entry;
    unsigned int mask = owner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
    atn::Vector3 from(start);
    atn::Vector3 to(goal);
    atn::Vector3 offset;
    from.y += 3.0f;
    to.y += 3.0f;
    bool isRetry = true;
    int count = 0;
    while (isRetry) {
        isRetry = false;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, from, to, mask, 0, 0) != 0) {
            if (GameTask::instance_->GetCurrentScene()->IsNearLowWall(entry.mContact, direction, 6.0f, 0.25881904f) !=
                0) {
                from = entry.mContact + direction * 0.1f;
                isRetry = (from - to).GetSquareLength() > 1.0f;
            } else if (entry.mNormal.Dot(atn::Vector3(0.0f, 1.0f, 0.0f)) > 0.70710677f) {
                from.y += 3.0f;
                to.y += 3.0f;
                isRetry = count < 2;
                count++;
            } else {
                atn::Vector3 way(entry.mContact - from);
                goal = start + direction * (way.GetLength() - owner->mColliSphere.mRadius);
                break;
            }
        }
    }
    float length = 1e16f;
    bool isHit = false;
    for (int i = 0; i < 4; i++) {
        if (i == 0) {
            offset.Set(0.0f, 0.0f, 0.0f);
        } else {
            offset = direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
            offset.Transform(atn::RotMatrix(direction, (float)M_PI * (i + 1) * 0.5f));
            offset *= 2.0f;
        }
        from = start + offset;
        to = goal + offset;
        from.y += 10.0f;
        to.y += 10.0f;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, from, to, mask, 0, 0) != 0) {
            isHit = true;
            atn::Vector3 way(entry.mContact - from);
            float distance = way.GetLength();
            if (distance < length) {
                length = distance - owner->mColliSphere.mRadius;
            }
        }
    }
    if (isHit) {
        goal = start + direction * length;
    }
    from = goal;
    from.y += owner->mColliSphere.mRadius;
    if (atn::ColliList::GetInstance()->FindSphereHit(&entry, from, atn::constant::VEC3_ZERO,
                                                     owner->mColliSphere.mRadius, mask, 0, 0) != 0) {
        goal.x = entry.mPosition.x;
        goal.z = entry.mPosition.z;
        goal.y = MAX(goal.y, entry.mPosition.y - owner->mColliSphere.mRadius);
    }
    float ground;
    float height = goal.y;
    float depth = MP::Manager2::instance_ != 0 ? 50.0f : 30.0f;
    ground = goal.y - depth;
    isHit = false;
    for (int i = 0; i < 4; i++) {
        if (i == 0) {
            offset.Set(0.0f, 0.0f, 0.0f);
        } else {
            offset = owner->GetDirection();
            offset.Transform(atn::RotMatrixY(2.0f * ((float)M_PI * i) / 3.0f));
            offset *= 2.0f;
        }
        from = goal + offset;
        to = goal + offset;
        from.y += 10.0f;
        to.y -= depth;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, from, to, mask, 0, 0) != 0) {
            if (ground < entry.mContact.y) {
                ground = entry.mContact.y;
            }
            isHit = true;
        }
    }
    if (isHit) {
        goal.y = ground;
        if (height - ground > 20.0f && MP::Manager2::instance_ == 0) {
            from = start;
            to = goal;
            from.y += 3.0f;
            to.y += 3.0f;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, from, to, mask, 0, 0) != 0 &&
                entry.mNormal.Dot(atn::Vector3(0.0f, 1.0f, 0.0f)) > 0.9659258f) {
                goal.y = height;
            }
        }
    }
    atn::Vector3 way(goal - start);
    way.y = 0.0f;
    if (way.GetSquareLength() < 0.00001f) {
        goal += owner->GetDirection() * 0.01f;
    } else if (way.GetNormalize().Dot(direction) < 0.0f) {
        goal = start + owner->GetDirection() * 0.001f;
    }
    if (MP::IsVersusBattle()) {
        if (GameTask::instance_->GetCurrentMap()->GetMapId() == 1 &&
            GameTask::instance_->GetCurrentMap()->GetMapSubId() == 5) {
            atn::ColliResult entry;
            atn::Vector3 from(goal);
            atn::Vector3 to(goal);
            from.y += 3.0f;
            to.y -= 100.0f;
            unsigned int mask = owner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, from, to, mask, 0, 0) != 0) {
                goal.y = entry.mContact.y;
            }
        }
    }
}

// Hits everything around the position with a skill.
inline void ControlChargeAttackBase::Hit(const db::Skill* skill, const atn::Vector3& position,
                                         const atn::Vector3& rotation) {
    BattleTask* task = BattleTask::instance_;
    task->Explode(mOwner, skill, task->GetHitId(), position, rotation, 0.0f, 0, 30, -1, -1, 1.0f);
}

ControlChargeAttack::ControlChargeAttack(CharaTask* owner, const atn::Vector3& position, int adjustGoal)
    : ControlChargeAttackBase(owner, position, 20.0f, adjustGoal) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHARGE_ATTACK);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_ATS02, 0.0f, 0, 0, 0.1f, 1);
    if (MP::Manager2::instance_ == 0) {
        mStartPosition.y += 9.0f * MIN(1.0f, (mGoalPosition - mStartPosition).GetLengthXZ() / 20.0f);
    }
    mOwner->SetPosition(mStartPosition);
    model.SetMotionSpeed(0, 1.0f);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

int ControlChargeAttack::Execute() {
    atn::Model& model = *mOwner->GetModel();
    float step = atn::RenderConfig::instance_->GetFrameStep();
    mTimer = mTimer - step;
    float rate = MAX(0.0f, mTimer / 20.0f);
    mOwner->SetPosition(atn::Lerp(mGoalPosition, mStartPosition, rate));
    if (mHitDone == 0 && mTimer <= 0.0f) {
        mHitDone = 1;
        mOwner->ClearChant();
        Hit(mOwner->GetSkill(), mOwner->GetPosition(), mOwner->GetRotation());
        if (mOwner->GetStatus()->HasTensionTime()) {
            const db::Skill* bonusSkill = db::GetSkill(db::SKILL_ID_DIFFUSE_ACCELERATE);
            BattleTask* task = BattleTask::instance_;
            task->ApplySkillInRange(mOwner, bonusSkill, task->GetHitId(), mOwner->GetPosition(), 0, 30, -1, 1);
            if (mOwner->HasBufferedSkill(db::SKILL_ID_DIFFUSE_ACCELERATE, 0) != 0) {
                mOwner->RemoveBufferedSkill(bonusSkill, mOwner);
            }
        }
        CharaTask* owner = mOwner;
        owner->GetStatus()->mMP = MAX(0.0f, owner->GetStatus()->mMP - 0.25f * owner->GetStatus()->mBaseParam.mMaxMP);
        mOwner->GetStatus()->SetConditionWithTime(CharaStatus::COND_NO_SKILL_GAUGE, 150, 0);
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0) - 4.0f) {
        model.SetMotionSpeed(0, 0.2f);
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        return 1;
    }
    return 0;
}

ControlHighJumpAttack::ControlHighJumpAttack(CharaTask* owner, const atn::Vector3& position, int adjustGoal,
                                             float height)
    : ControlChargeAttackBase(owner, position, height > 20.0f ? 50.0f : 20.0f, 0), mJumpHeight(height) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHARGE_ATTACK);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_SKA06, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 0.5f);
    model.SetMotionFrame(0, 12.0f);
    mOwner->StopMove();
    if (adjustGoal != 0) {
        if (mOwner->IsPlayer() || mOwner->IsFriend()) {
            AdjustGoalPosition(mOwner, mStartPosition, mGoalPosition);
        } else {
            atn::Vector3 start(mGoalPosition);
            start.y += 10.0f;
            atn::Vector3 end(start);
            end.y -= 30.0f;
            atn::ColliResult entry;
            unsigned int mask = mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, mask, 0, 0) != 0) {
                mGoalPosition = entry.mContact;
            }
            if ((mGoalPosition - mStartPosition).GetSquareLengthXZ() < 0.00001f) {
                mGoalPosition += mOwner->GetDirection() * 0.01f;
            }
        }
    }
    atn::Vector3 direction(mGoalPosition - mStartPosition);
    if (direction.GetSquareLength() > 0.00001f) {
        mOwner->SetRotation(atn::Vector3(0.0f, atn::GetRotationFromDirection(direction).y, 0.0f));
    }
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayWarpEfp(mOwner, mOwner->GetModel());
    }
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

int ControlHighJumpAttack::Execute() {
    int result = 0;
    atn::Model& model = *mOwner->GetModel();
    float step = atn::RenderConfig::instance_->GetFrameStep();
    mTimer = mTimer - step;
    float rate = MAX(0.0f, mTimer / mTime);
    atn::Vector3 position(atn::Lerp(mGoalPosition, mStartPosition, rate));
    position.y += -mJumpHeight * ((2.0f * rate - 1.0f) * (2.0f * rate - 1.0f)) + mJumpHeight;
    mOwner->SetPosition(position);
    if (mHitDone == 0) {
        if (model.GetMotionFrame(0) >= 17.9999f) {
            if (mTimer < 8.0f) {
                model.SetMotionSpeed(0, 1.0f);
            } else {
                model.SetMotionSpeed(0, 0.0f);
            }
        }
        if (mTimer <= 0.0f) {
            mHitDone = 1;
            mOwner->ClearChant();
            const db::Skill* skill = mOwner->GetSkill();
            Hit(skill, mOwner->GetPosition() + mOwner->GetDirection() * 10.0f, mOwner->GetRotation());
            if ((skill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
                mOwner->GetStatus()->mTension = 0.0f;
                if (AIManager::instance_ != 0 && AIManager::instance_->FindTarget(mOwner, skill) != 0) {
                    AIManager::instance_->RemoveTarget(mOwner, skill);
                }
            }
            if (mOwner->IsPlayer() && MP::Manager2::instance_ != 0) {
                CharaStatus* status = mOwner->GetStatus();
                status->mMP = MAX(0.0f, status->mMP - 0.25f * status->mBaseParam.mMaxMP);
                mOwner->GetStatus()->SetConditionWithTime(CharaStatus::COND_NO_SKILL_GAUGE, 150, 0);
            }
        }
    } else {
        if (model.GetMotionFrame(0) >= 30.0f && model.GetMotionFrame(0) <= 34.0f) {
            model.SetMotionSpeed(0, 0.25f);
        } else {
            model.SetMotionSpeed(0, 1.0f);
        }
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->StopWarpEfp(mOwner);
        }
        switch (mOwner->mType) {
            case CharaTask::TYPE_ENEMY:
            case CharaTask::TYPE_FRIEND:
                mOwner->SetSkill(0);
                mOwner->ClearAiAction(0, 1, 1, 1);
                break;
        }
        result = 1;
    }
    return result;
}

void ControlHighJumpAttack::Cancel() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopWarpEfp(mOwner);
    }
}

ControlQuarkSeirenAttack::ControlQuarkSeirenAttack(CharaTask* owner, const atn::Vector3& position, int adjustGoal,
                                                   float height)
    : ControlChargeAttackBase(owner, position, 77.0f, 0), mHeight(height) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHARGE_ATTACK);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_ASA19_01, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    model.SetMotionFrame(0, 0.0f);
    mOwner->StopMove();
    if (adjustGoal != 0) {
        if (mOwner->IsPlayer()) {
            AdjustGoalPosition(mOwner, mStartPosition, mGoalPosition);
        } else {
            atn::Vector3 start(mGoalPosition);
            start.y += 10.0f;
            atn::Vector3 end(start);
            end.y -= 30.0f;
            atn::ColliResult entry;
            unsigned int mask = mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, mask, 0, 0) != 0) {
                mGoalPosition = entry.mContact;
            }
            if ((mGoalPosition - mStartPosition).GetSquareLengthXZ() < 0.00001f) {
                mGoalPosition += mOwner->GetDirection() * 0.01f;
            }
        }
    }
    atn::Vector3 direction(mGoalPosition - mStartPosition);
    if (direction.GetSquareLength() < 0.00001f) {
        direction = mOwner->GetDirection();
    }
    atn::Vector3 rotation(0.0f, atn::GetRotationFromDirection(direction).y, 0.0f);
    if (!mOwner->IsPlayer()) {
        CharaTask* target = mOwner->GetAIData()->mTarget;
        if (target != 0) {
            rotation.y = target->GetKagenuiTargetRotate(direction);
        }
    }
    mOwner->SetRotation(rotation);
    if (mOwner->mVoiceTable != 0 && mOwner->mVoiceTable->GetVoiceName(db::VoiceTable::VOICE_TENSION_MAX_1) != 0) {
        char name[256];
        // the game has a second zero behind the string in .rodata
        sprintf(name, "%s\0", mOwner->mVoiceTable->GetVoiceName(db::VoiceTable::VOICE_TENSION_MAX_1));
        name[strlen(name) - 1] = 0;
        atn::SE::Play(name, 1.0f, 0, -1);
    }
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_TENSION_MAX_1, 0, 1.0f, 10.0f);
    }
}

int ControlQuarkSeirenAttack::Execute() {
    CharaTask* owner = mOwner;
    int result = 0;
    atn::Model& model = *owner->GetModel();
    float step = atn::RenderConfig::instance_->GetFrameStep();
    mTimer = mTimer - step;
    if (model.GetMotionFrame(0) < 61.0f) {
        owner->SetPosition(mStartPosition);
    } else {
        owner->SetPosition(mGoalPosition);
    }
    if (mHitDone == 0 && mTimer <= 0.0f) {
        mHitDone = 1;
        mOwner->SetPosition(mGoalPosition);
        mOwner->ClearChant();
        const db::Skill* skill = mOwner->GetSkill();
        Hit(skill, mOwner->GetPosition() + mOwner->GetDirection() * 10.0f, mOwner->GetRotation());
        if ((skill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
            mOwner->GetStatus()->mTension = 0.0f;
            if (AIManager::instance_ != 0 && AIManager::instance_->FindTarget(mOwner, skill) != 0) {
                AIManager::instance_->RemoveTarget(mOwner, skill);
            }
        }
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        switch (mOwner->mType) {
            case CharaTask::TYPE_ENEMY:
            case CharaTask::TYPE_FRIEND:
                mOwner->SetSkill(0);
                mOwner->ClearAiAction(0, 1, 1, 1);
                break;
        }
        result = 1;
    }
    return result;
}

void ControlQuarkSeirenAttack::Cancel() {}

boost::function<void()> ControlQuarkSeirenAttack::GetNextFunc() const {
    if (mHitDone != 0) {
        if ((mOwner->GetPosition() - mGoalPosition).GetSquareLength() < 900.0f) {
            return boost::bind(&CharaTask::SetProgramControl, mOwner,
                               new (MEMORY_TAG_0, "", "", 0) ControlBackStep(mOwner, mStartPosition, 0));
        }
    }
    return ControlBase::GetNextFunc();
}

ControlZanTackle::ControlZanTackle(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHARGE_ATTACK);
    atn::Model& model = *mOwner->GetModel();
    if (mOwner->GetHide() != 0) {
        mOwner->EndHide();
    }
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    mOwnerTurnRate = mOwner->mTurnRate;
    mHitId = BattleTask::instance_->GetHitId();
}

int ControlZanTackle::Execute() {
    float move = 0.0f;
    atn::Model& model = *mOwner->GetModel();
    int result = 0;
    atn::Vector3 rotation(mOwner->GetRotation());
    if (model.GetMotionNo(0) == MOTION_ID::CH_SK04A) {
        if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
            model.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 1, 0, 0.1f, 1);
        }
    } else if (model.GetMotionNo(0) == MOTION_ID::CH_SK04B) {
        move = 1.0f;
        if (mOwner->IsPlayer()) {
            float speed = mOwner->GetCharaId() == db::CHARA_ID_MP_BERITH ? 0.05f : 0.03f;
            rotation.y += speed * ((float)M_PI *
                                   -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0));
            if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CHARGE) == 0) {
                model.SetMotion(0, MOTION_ID::CH_SK04C, 0.0f, 0, 0, 0.1f, 1);
            }
        }
        atn::Vector3 position(mOwner->GetPosition() + mOwner->GetDirection() * 5.0f);
        BattleTask* task = BattleTask::instance_;
        task->Explode(mOwner, db::GetSkill(db::SKILL_ID_TACKLE), mHitId, position, rotation, 0.0f, 0, 30, -1, -1, 1.0f);
    } else if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        result = 1;
    }
    mOwner->ControlActionSub(move, rotation, 2.5f, 0);
    mOwner->ClearFlag(CharaTask::CHARA_FLAG_STEEP);
    mOwner->ClearFlag(CharaTask::CHARA_FLAG_EDGE);
    return result;
}

void ControlZanTackle::Cancel() {}

}  // namespace chr
