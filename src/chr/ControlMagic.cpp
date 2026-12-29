#include "chr/ControlMagic.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <boost/bind.hpp>

#include "AIManager.h"
#include "ApplySkill.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "MP/Manager2.h"
#include "PlayerManager.h"
#include "Random.h"
#include "TacView.h"
#include "atn/ColliBase.h"
#include "atn/Crc.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/static_vector.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "db/VoiceTable.h"

namespace chr {

static const char* const CHANT_SE_NAME = "SE_BTCOM_031";

static inline bool UsesTension(const db::Skill* skill) {
    return (skill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION;
}

// Color of the magic of a player character.
static inline atn::Color GetMagicColor(const CharaTask* chara) {
    atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);
    switch (db::GetPlayerTypeFromCharaId(chara->GetCharaId())) {
        case db::PLAYER_TYPE_AL:
        case db::PLAYER_TYPE_KANAN_TORN_DRESS:
        case db::PLAYER_TYPE_KANAN:
            color.Set(1.0f, 0.9f, 0.5f, 1.0f);
            break;
        case db::PLAYER_TYPE_YURIS:
            color.Set(1.0f, 0.5f, 0.1f, 1.0f);
            break;
        case db::PLAYER_TYPE_JACKAL:
            color.Set(0.7f, 0.8f, 1.0f, 1.0f);
            break;
        case db::PLAYER_TYPE_MANAMIA:
            color.Set(0.7f, 1.0f, 0.7f, 1.0f);
            break;
    }
    return color;
}

ControlChant::ControlChant(CharaTask* owner, CharaTask* target, const atn::Vector3& position, float range, int time)
    : ControlMoveCursor(owner),
      mChantFrame(0.0f),
      mSpeedRate(1.0f),
      mMagicNext(false),
      mChanted(false),
      mLastEffectStarted(false),
      mUsePosition(false),
      mExplodeScale(1.0f) {
    mMoveByCamera = true;
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHANT);
    atn::Model* model = mOwner->GetModel();
    if (mOwner->GetCrouch() != 0) {
        mOwner->SetCrouch(0);
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SKM00A, 0.0f, 1, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mSkill = mOwner->GetSkill();
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayChantEfp(mOwner, model, GetMagicColor(mOwner));
    }
    mChantSound = atn::SE::Play(CHANT_SE_NAME, mOwner->GetPosition(), 1.0f, 0, -1);
    mCursorPosition = position;
    mRadius = range;
    mBasePosition = mOwner->GetPosition();
    mTarget = target;
    mChantTime = time;
    atn::ColliResult entry;
    atn::Vector3 start(mOwner->GetPosition());
    atn::Vector3 end(mOwner->GetPosition());
    start.y += 5.0f;
    end.y -= 60.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
        mBasePosition = entry.mContact;
    }
    GameUI::instance_->PlayOneshotIcon(GameUI::OneshotParam::TYPE_MAGICSTART, mOwner);
    if (GameVoice::instance_ != 0 && mOwner->IsFriend() &&
        (time > 90 || UsesTension(mSkill))) {
        GameVoice::instance_->PlayBattleVoice(owner, db::VoiceTable::VOICE_CHANT_START_1, 0, 1.0f, 10.0f);
    }
}

ControlChant::~ControlChant() { mChantSound.Stop(5, 0); }

int ControlChant::Execute() {
    CharaTask* owner = mOwner;
    atn::Model* model = owner->GetModel();
    const db::Skill* skill;
    int result = 0;
    float rate = BattleTask::instance_->CalcChantSpeed(owner, mSpeedRate);
    if (TacView::instance_ != 0 && TacView::instance_->HasCommand(mOwner, mOwner->GetSkill(), 0) != 0) {
        if (!UsesTension(mOwner->GetSkill())) {
            mChantFrame = MAX(mChantTime - 90.0f, mChantFrame);
        }
        TacView::instance_->NotifySkillStart(mOwner, mOwner->GetSkill());
    }
    if (mOwner->IsPlayer()) {
        rate *= 2.0f;
        int isCancel = 0;
        const db::Skill* baseSkill = GetBaseSkill();
        const db::Skill* fullSkill = mSkill;
        mOwner->SetSkill(mChantFrame >= mChantTime ? fullSkill : baseSkill);
        if (MP::Manager2::instance_ != 0) {
            // Up to 9 for a chant that is cut off, but 1 for the full one. Not certain whether that is wanted.
            mExplodeScale = mChantFrame >= mChantTime ? 1.0f : 9.0f * (mChantFrame / mChantTime);
        }
        skill = mOwner->GetSkill();
        if (skill != 0) {
            mRadius = skill->mEffect.mRadius;
            if (skill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
                mTarget = mOwner;
                mCursorPosition = mOwner->GetPosition() + mOwner->GetDirection() * 0.1f;
            } else {
                mTarget = 0;
            }
        } else {
            mRadius = 1.0f;
            mTarget = 0;
        }
        if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CHANT) != 0) {
            mChantFrame += rate * atn::RenderConfig::instance_->GetFrameStep() *
                           mOwner->GetModel()->GetModelMotionSpeed();
            MoveCursor(0, baseSkill->mEffect.mRadius, 1000.0f, 2.0f * (float)M_PI);
            if (mTarget != 0) {
                mCursorPosition = mTarget->GetPosition();
            }
            if (skill->mLaunchKind == db::SkillBase::LAUNCH_PLACE ||
                skill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
                mCursorPosition = mBasePosition + mOwner->GetDirection() * 0.1f;
            }
        } else if (mChantFrame >= mChantTime || (skill != 0 && mChantFrame >= skill->mCastTime)) {
            mMagicNext = true;
            result = 1;
            if (skill != 0 && fullSkill == skill && skill->mId >= db::SKILL_ID_BIG_BANG &&
                skill->mId <= db::SKILL_ID_SHINING_TENSION) {
                mUsePosition = true;
            }
        } else {
            isCancel = 1;
        }
        if (isCancel) {
            mOwner->SetSkill(0);
            mOwner->ClearChant();
            result = 1;
        }
    } else {
        skill = mOwner->GetSkill();
        mRadius = skill != 0 ? skill->mEffect.mRadius : 1.0f;
        if (!mUsePosition) {
            if (mTarget == 0 || !mTarget->IsLiving()) {
                mCursorPosition = mOwner->mAIData.GetTargetPosition(2);
            } else {
                mCursorPosition = mTarget->GetPosition();
            }
        }
        if (mChantFrame >= mChantTime) {
            mChanted = true;
        }
        if (skill != 0 && mOwner->mAIData.mTargetGimmick == 0 && mOwner->mAIData.mTarget == 0) {
            mChanted = false;
            result = 1;
        }
        if (mChanted) {
            int isClear = 1;
            if (mOwner->mAIData.mTargetGimmick == 0 && mOwner->mAIData.mTarget != 0) {
                CharaTask* target = mOwner->mAIData.mTarget;
                if (target->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                    target->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHANT) {
                    mCursorPosition.y += 5.0f;
                }
                if (skill == 0 || skill->mLaunchKind != db::SkillBase::LAUNCH_HOMING) {
                    atn::Vector3 start(mOwner->GetPosition());
                    start.y += 20.0f;
                    atn::Vector3 end(mCursorPosition);
                    atn::Vector3 direction(end - start);
                    float length = direction.GetLength();
                    direction.Normalize();
                    unsigned int mask = atn::ColliList::QUERY_NO_CHARA | 2;
                    float range = skill != 0 ? skill->mEffect.mRadius : 1.0f;
                    end -= direction * range * 0.8f;
                    if (length > range &&
                        atn::ColliList::GetInstance()->FindSegmentHitPosition(0, start, end,
                                                                              atn::ColliList::QUERY_NO_CHARA | 2, 0,
                                                                              0) != 0) {
                        atn::Vector3 side(direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f)));
                        end = mCursorPosition - side * range * 0.8f;
                        direction = end - start;
                        direction.Normalize();
                        end -= direction;
                        if (atn::ColliList::GetInstance()->FindSegmentHitPosition(0, start, end, mask, 0, 0) != 0) {
                            end = mCursorPosition + side * range * 0.8f;
                            direction = end - start;
                            direction.Normalize();
                            end -= direction;
                            if (atn::ColliList::GetInstance()->FindSegmentHitPosition(0, start, end, mask, 0, 0) != 0) {
                                isClear = 0;
                            } else {
                                mCursorPosition = end + direction;
                            }
                        } else {
                            mCursorPosition = end + direction;
                        }
                    }
                }
            }
            if (isClear || mChantFrame >= mChantTime + 60) {
                if (mTarget == 0 && mOwner->mAIData.mTargetGimmick == 0 && mOwner->mAIData.mTarget != 0) {
                    mTarget = mOwner->mAIData.mTarget;
                }
                mMagicNext = true;
                result = 1;
            }
        }
        mChantFrame += rate * atn::RenderConfig::instance_->GetFrameStep();
    }
    atn::Vector3 way(mCursorPosition - mOwner->GetPosition());
    if (atn::Abs(way.GetSquareLength()) < FLT_EPSILON) {
        CharaTask* target = mOwner->mAIData.mTarget;
        if (target != 0) {
            way = target->GetPosition() - mOwner->GetPosition();
        }
    }
    if (!mOwner->IsPlayer() && !(atn::Abs(way.GetSquareLength()) < FLT_EPSILON)) {
        way.Normalize();
        atn::Vector3 rotation(mOwner->GetRotation());
        rotation.y = atn::GetRotationFromDirection(way).y;
        mOwner->SetRotation(rotation);
    }
    float height = 12.0f;
    if (skill != 0 && (skill->mFlags & db::Skill::FLAG_POWERFUL) != 0) {
        height *= 1.5f;
    }
    if (Config::instance_->mFloatInChant != 0 && mOwner->mPosition.y - mBasePosition.y < height && IsOverheadClear()) {
        atn::Vector3 position(mOwner->GetPosition());
        position.y += 0.08f * rate;
        mOwner->SetPosition(position);
    }
    if (!mLastEffectStarted && mChantFrame >= mChantTime - 90) {
        mLastEffectStarted = true;
        atn::Color color(GetMagicColor(mOwner));
        if (mOwner->IsPlayer()) {
            color.a = 0.3f;
        }
        BattleTask::instance_->PlayChantLoopEfp(mOwner, model, color);
    }
    if (mOwner->IsFriend() && skill != 0 && mTarget != 0 && !mTarget->IsLiving() &&
        mOwner->mAIData.mTarget != 0 &&
        mOwner->IsSameSide(mTarget, 1) == 0) {
        mTarget = mOwner->mAIData.mTarget;
    }
    mOwner->mProgramAction.mTarget = mCursorPosition;
    mOwner->mProgramAction.mRadius = mRadius;
    mOwner->mSkillTarget = mTarget;
    mOwner->mChantFrame = mChantFrame;
    mOwner->mHasChanted = mChanted;
    if (mOwner->GetStatus()->IsSilence()) {
        mMagicNext = false;
        result = 1;
    }
    if (result != 0 && mMagicNext && UsesTension(mOwner->GetSkill()) &&
        !GameTask::instance_->RequestActionCamera(mOwner)) {
        result = 0;
    }
    return result;
}

boost::function<void()> ControlChant::GetNextFunc() const {
    if (mMagicNext) {
        return boost::bind(&CharaTask::StartMagic, mOwner, mUsePosition, mExplodeScale);
    }
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_1, "", "", 0) ControlMagicEnd(mOwner));
}

ControlMagic::ControlMagic(CharaTask* owner, CharaTask* target, const atn::Vector3& position, int atPosition,
                           float explodeScale)
    : ControlBase(owner), mMagicTime(0.0f), mMagicEndNext(false), mMagicStarted(false), mUsePosition(atPosition),
      mIsSpecialMotion(false), mExplodeScale(explodeScale) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MAGIC);
    const db::Skill* skill = mOwner->GetSkill();
    atn::Model* model = mOwner->GetModel();
    mTarget = target;
    if (target != 0 && !target->IsLiving()) {
        CharaTask* aiTarget = mOwner->GetAIData()->mTarget;
        if (aiTarget != 0 && skill != 0 &&
            (skill->mId == db::SKILL_ID_BIG_BANG || skill->mId == db::SKILL_ID_ABSOLUTE_ZERO)) {
            mTarget = aiTarget;
        }
    }
    if (mTarget == 0) {
        mTarget = mOwner;
    }
    mTargetPosition = position;
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    if (skill != 0) {
        if (UsesTension(skill)) {
            switch (db::GetPlayerTypeFromCharaId(mOwner->GetCharaId())) {
                case db::PLAYER_TYPE_YURIS:
                case db::PLAYER_TYPE_JACKAL:
                    model->SetMotion(0, MOTION_ID::CH_ASA19_02, 0.0f, 0, 0, 0.1f, 1);
                    model->SetMotionSpeed(0, 1.2f);
                    BattleTask::instance_->StopChantEfp(mOwner);
                    mIsSpecialMotion = true;
                    if (skill->mEffectId != 0) {
                        BattleTask::instance_->PlayApplyEfp(skill->mEffectId, 0, 0, mOwner->GetModel(),
                                                            atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f,
                                                            atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                    }
                    break;
                case db::PLAYER_TYPE_KANAN:
                case db::PLAYER_TYPE_MANAMIA:
                case db::PLAYER_TYPE_AL:
                case db::PLAYER_TYPE_KANAN_TORN_DRESS:
                    model->SetMotion(0, MOTION_ID::CH_ASA19_03, 0.0f, 0, 0, 0.1f, 1);
                    if (BattleTask::instance_ != 0) {
                        BattleTask::instance_->StopChantEfp(mOwner);
                    }
                    mIsSpecialMotion = true;
                    if (skill->mEffectId != 0) {
                        BattleTask::instance_->PlayApplyEfp(skill->mEffectId, 0, 0, mOwner->GetModel(),
                                                            atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f,
                                                            atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                    }
                    break;
                default:
                    model->SetMotion(0, MOTION_ID::CH_SKM00_02, 0.0f, 0, 0, 0.1f, 1);
                    break;
            }
        } else if ((skill->mFlags & db::Skill::FLAG_POWERFUL) == db::Skill::FLAG_POWERFUL) {
            model->SetMotion(0, MOTION_ID::CH_SKM00_02, 0.0f, 0, 0, 0.1f, 1);
        } else if (skill->mCastTime <= 0) {
            model->SetMotion(0, MOTION_ID::CH_SKM01, 0.0f, 0, 0, 0.1f, 1);
        } else {
            model->SetMotion(0, MOTION_ID::CH_SKM00B, 0.0f, 0, 0, 0.1f, 1);
        }
    } else {
        model->SetMotion(0, MOTION_ID::CH_SKM00B, 0.0f, 0, 0, 0.1f, 1);
    }
    model->SetMotionSpeed(0, 1.0f);
    if ((mOwner->IsPlayer() || mOwner->IsFriend()) && !mIsSpecialMotion) {
        model->SetMotionFrame(0, Config::instance_->GetPlayerConfig().mMagicCutFrame);
    }
    GameUI::instance_->PlayOneshotIcon(GameUI::OneshotParam::TYPE_SHOOT, mOwner);
    if (mIsSpecialMotion) {
        int voice = db::VoiceTable::VOICE_TENSION_MAX_1;
        if (skill != 0 && (skill->mId == db::SKILL_ID_BIG_BANG || skill->mId == db::SKILL_ID_ANCIENT_SUMMON)) {
            voice = db::VoiceTable::VOICE_TENSION_MAX_2;
        }
        if (mOwner->mVoiceTable != 0 && mOwner->mVoiceTable->GetVoiceName(voice) != 0) {
            char name[256];
            sprintf(name, "%s", mOwner->mVoiceTable->GetVoiceName(voice));
            name[strlen(name) - 1] = 0;
            atn::SE::Play(name, 1.0f, 0, -1);
        }
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->PlayBattleVoice(mOwner, voice, 0, 1.0f, 10.0f);
        }
    } else if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_MAGIC_SHOT_1, 0, 1.0f, 10.0f);
    }
}

// Frame of the motion at which the magic starts.
inline float ControlMagic::GetMagicHitFrame() const {
    switch (mOwner->GetModel()->GetMotionNo(0)) {
        case MOTION_ID::CH_SKM00_02:
            return 62.0f;
        case MOTION_ID::CH_SKM01:
            return 24.0f;
        case MOTION_ID::CH_SKM00B:
            return 30.0f;
        case MOTION_ID::CH_ASA19_02:
            return 75.0f;
        case MOTION_ID::CH_ASA19_03:
            return 63.0f;
    }
    return 0.0f;
}

int ControlMagic::Execute() {
    atn::Model* model = mOwner->GetModel();
    const db::Skill* skill = mOwner->GetSkill();
    int result = 0;
    int isHit = 0;
    if (!mMagicStarted) {
        if (model->GetMotionFrame(0) >= GetMagicHitFrame()) {
            isHit = 1;
        }
    } else {
        float step = atn::RenderConfig::instance_->GetFrameStep();
        mMagicTime += step;
    }
    int isHoming = 0;
    if (Config::instance_->GetPlayerConfig().mFlickMagic != 0 && !mMagicStarted &&
        skill->mLaunchKind == db::SkillBase::LAUNCH_STRAIGHT &&
        mTarget != 0 && mTarget != mOwner && mTarget->IsLiving()) {
        atn::Vector3 position(mTarget->GetTargetPosition(2));
        mTargetPosition = position;
        atn::Vector3 way(position.x - mOwner->GetPosition().x, 0.0f, position.z - mOwner->GetPosition().z);
        if (way.GetSquareLength() > 0.00001f) {
            atn::DirectionToRotation(way);
            mOwner->SetRotation(way);
        }
        if (mOwner->IsEnemy() || mTarget->mIsHomingTarget) {
            isHoming = 1;
        }
    }
    if (isHit) {
        mOwner->ClearChant();
        mMagicStarted = true;
        if (skill->mId == db::SKILL_ID_ANCIENT_SUMMON) {
            if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_KANAN_SUMMON) > 0) {
                GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_KANAN_SUMMON_DONE, 1, 0);
                mOwner->GetStatus()->mTension = 0.0f;
            }
            if (AIManager::instance_ != 0 && AIManager::instance_->FindTarget(mOwner, skill) != 0) {
                AIManager::instance_->RemoveTarget(mOwner, skill);
            }
            return 1;
        }
        atn::Vector3 start(mOwner->GetPosition());
        start.y += 20.0f;
        atn::Vector3 direction(mTargetPosition - start);
        float length = direction.GetLength();
        direction.Normalize();
        if (skill->mLaunchKind == db::SkillBase::LAUNCH_STRAIGHT || skill->mLaunchKind == db::SkillBase::LAUNCH_THROW ||
            skill->mLaunchKind == db::SkillBase::LAUNCH_DIFFUSE || skill->mLaunchKind == db::SkillBase::LAUNCH_PIERCE) {
            switch (skill->mId) {
                case db::SKILL_ID_BIG_BANG: {
                    atn::Vector3 position(mUsePosition ? mTargetPosition : mTarget->GetPosition());
                    BattleTask* task = BattleTask::instance_;
                    task->Explode(mOwner, skill, task->GetHitId(), position, atn::constant::VEC3_ZERO, 0.0f, 0, 30, -1,
                                  -1, 1.0f);
                    break;
                }
                case db::SKILL_ID_METEOR:
                case db::SKILL_ID_ABSOLUTE_ZERO:
                case db::SKILL_ID_GIGA_HOLY:
                case db::SKILL_ID_SHINING_TENSION: {
                    atn::Vector3 positions[4];
                    atn::Vector3 flat(direction.x, 0.0f, direction.z);
                    if (!(atn::Abs(flat.GetSquareLength()) < FLT_EPSILON)) {
                        flat.Normalize();
                    }
                    float angle = atn::NormalizeAngle((float)M_PI + atn::GetRotationFromDirection(flat).y);
                    if (mUsePosition) {
                        positions[3] = mTargetPosition;
                        positions[0] = positions[3] - flat * 30.0f +
                                       atn::Vector3(0.0f, 0.0f, 10.0f * RANDOM_RATE() + 20.0f)
                                           .GetTransformed(atn::RotMatrixY(angle + atn::math::DegreeToRadian(150.0f) -
                                                                atn::math::DegreeToRadian(80.0f) * RANDOM_RATE()));
                        positions[1] = positions[3] - flat * 30.0f +
                                       atn::Vector3(0.0f, 0.0f, 10.0f * RANDOM_RATE() + 20.0f)
                                           .GetTransformed(atn::RotMatrixY(angle + atn::math::DegreeToRadian(40.0f) -
                                                                atn::math::DegreeToRadian(80.0f) * RANDOM_RATE()));
                        positions[2] = positions[3] - flat * 30.0f +
                                       atn::Vector3(0.0f, 0.0f, 10.0f * RANDOM_RATE() + 20.0f)
                                           .GetTransformed(atn::RotMatrixY(angle - atn::math::DegreeToRadian(70.0f) -
                                                                atn::math::DegreeToRadian(80.0f) * RANDOM_RATE()));
                    } else {
                        mTarget->GetMeteorShootPositions(positions, direction);
                    }
                    for (int i = 0; i < 4; i++) {
                        atn::Vector3 way(positions[i] - start);
                        float distance = way.GetLength();
                        if (distance > 0.0f) {
                            way.Normalize();
                        }
                        unsigned int flags = Bullet::FLAG_ONLY_CHARAS | Bullet::FLAG_ONLY_TARGET;
                        if (i < 3) {
                            flags |= Bullet::FLAG_EXPLODE_NO_DAMAGE;
                        }
                        BattleTask::instance_->Throw(mOwner, skill, start, way, 0, flags, i * 15, distance, 1.0f);
                    }
                    break;
                }
                default:
                    if (isHoming) {
                        HomingParam homing;
                        homing.mTarget = mTarget;
                        homing.mTurnAngleMax = 0.04f * (float)M_PI;
                        homing.mStraightTime = 0.0f;
                        homing.mHomingTime = length / skill->mEffect.mBulletSpeed;
                        BattleTask::instance_->Throw(mOwner, skill, start, direction, &homing, Bullet::FLAG_GUARDABLE,
                                                     0, 0.0f, 1.0f);
                    } else {
                        BattleTask::instance_->Throw(mOwner, skill, start, direction, 0, 0, 0, 0.0f, mExplodeScale);
                    }
                    break;
            }
        } else if (skill->mLaunchKind == db::SkillBase::LAUNCH_HOMING) {
            if (skill->mId >= db::SKILL_ID_BIG_BANG && skill->mId <= db::SKILL_ID_SHINING_TENSION) {
                atn::static_vector<CharaTask*, 16> targets;
                for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                    if (enemy->IsLiving() && !enemy->IsUntargetable()) {
                        targets.push_back(enemy);
                        if (targets.size() >= 16) {
                            break;
                        }
                    }
                }
                atn::Vector3 front(mOwner->GetDirection());
                front.y += 3.0f;
                front.Normalize();
                int num = skill->mId == db::SKILL_ID_BIG_BANG ? 6 : 4;
                const char* nodes[] = {"neck", "leftarm", "rightarm", "hips", "leftleg", "rightleg"};
                for (int i = 0; i < num; i++) {
                    HomingParam homing;
                    homing.mTarget = targets.size() == 0 ? PlayerManager::instance_->GetCharaTop()
                                                         : targets[rand() % targets.size()];
                    homing.mTurnAngleMax = 0.1f * (float)M_PI;
                    atn::Vector3 way;
                    way = front;
                    float rate = (i - 0.5f * (num - 1)) / (0.5f * (num - 1));
                    way.Transform(atn::RotMatrix(mOwner->GetDirection(), (float)M_PI / 4.0f * rate));
                    homing.mStraightTime = rand() % 5 + 15;
                    homing.mTargetNode = atn::crc32(nodes[i]);
                    BattleTask::instance_->Throw(mOwner, skill, start, way, &homing, Bullet::FLAG_ONLY_CHARAS, 0, 0.0f,
                                                 1.0f);
                }
                if (skill->mId == db::SKILL_ID_BIG_BANG) {
                    atn::Vector3 position(mUsePosition ? mTargetPosition : mTarget->GetPosition());
                    BattleTask* task = BattleTask::instance_;
                    task->Explode(mOwner, db::GetSkill(db::SKILL_ID_BIG_BANG_LOOK), task->GetHitId(), position,
                                  atn::constant::VEC3_ZERO, 0.0f, 0, 30, -1, -1, 1.0f);
                    model->SetMotionSpeed(0, 0.5f);
                }
            } else {
                HomingParam homing;
                homing.mTarget = mTarget;
                BattleTask::instance_->Throw(mOwner, skill, start, direction, &homing, 0, 0, 0.0f, 1.0f);
            }
        } else {
            if (skill->mId == db::SKILL_ID_REVIVE) {
                BattleTask* task = BattleTask::instance_;
                task->ApplySkillInRange(mOwner, skill, task->GetHitId(), mOwner->GetPosition(), 0, 30, -1, 1);
            } else if (skill->mId == db::SKILL_ID_ANCIENT_BARRIER) {
                PlayerTask* player = PlayerManager::instance_->GetCharaTop();
                Battle::ApplyResult result;
                Battle::ApplySkillChara(&result, skill, player, player, 0, Battle::gNullFactor, 0, 0);
                if (skill->mEffectId != 0) {
                    BattleTask::instance_->PlayExplodeEfp(skill->mEffectId, 0, 0, player->GetModel(),
                                                          atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f,
                                                          atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                    BattleTask::instance_->PlayExplodeSe(skill->mEffectId, mOwner->GetPosition(), 1.0f);
                }
                player->GetStatus()->mMP = player->GetStatus()->mBaseParam.mMaxMP;
            } else {
                Battle::ApplyResult result;
                if (!mUsePosition) {
                    Battle::ApplyFactor option;
                    atn::Vector3 position;
                    atn::Vector3 rotation;
                    if (mOwner->GetMagicApplyPosRot(position, rotation)) {
                        Battle::ApplySkillChara(&result, skill, mOwner, mTarget, 0, option, &position, &rotation);
                    } else {
                        Battle::ApplySkillChara(&result, skill, mOwner, mTarget, 0, Battle::gNullFactor, 0, 0);
                    }
                    BattleTask::instance_->PopupDamage(result, mTarget->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f),
                                                       mOwner, mTarget, 0, 1);
                } else {
                    Battle::ApplySkillGround(&result, skill, mOwner, mTargetPosition, mOwner->GetRotation(), 0);
                }
                if (skill->mEffectId != 0) {
                    BattleTask::instance_->PlayApplyEfp(skill->mEffectId, 0, 0, 0, mOwner->GetPosition(),
                                                        mOwner->GetRotation(), 1.0f,
                                                        atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                    BattleTask::instance_->PlayExplodeSe(skill->mEffectId, mOwner->GetPosition(), 1.0f);
                }
            }
            if ((mOwner->IsPlayer() || mOwner->IsFriend()) &&
                IsRecoverCircle(skill) &&
                GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_DG010_PROGRESS) >= 7) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_HEAL_CIRCLE);
            }
        }
        if (GameTask::instance_ != 0 && GameTask::instance_->IsChargeEnabled() &&
            GetCharaSkill(PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_ELZA),
                          PlayerSkillParam::SKILL_AI_ATTACK_1) != 0 && mOwner != 0 &&
            (mOwner->IsPlayer() || mOwner->IsFriend())) {
            switch (db::GetPlayerTypeFromCharaId(mOwner->GetCharaId())) {
                case db::PLAYER_TYPE_KANAN:
                case db::PLAYER_TYPE_AL:
                case db::PLAYER_TYPE_KANAN_TORN_DRESS:
                    if (IsAttackMagic(skill)) {
                        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_DIFFUSE_BARRIER);
                    }
                    break;
                case db::PLAYER_TYPE_JACKAL:
                    if (IsAttackMagic(skill)) {
                        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_DIFFUSE_SLIP);
                    }
                    break;
                case db::PLAYER_TYPE_YURIS:
                    if (IsAttackMagic(skill) && GameTask::instance_ != 0 &&
                        GameTask::instance_->GetChapterNo() >= 204000) {
                        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_ATTACK_CIRCLE);
                    }
                    break;
            }
        }
        if (GameTask::instance_ != 0 && GameTask::instance_->IsBattle()) {
            if (mOwner->IsEnemy()) {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_SKILL, mOwner, skill->mId, 0);
            } else {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_FRIEND_SKILL, mOwner, skill->mId, 0);
            }
        }
        if (GameVoice::instance_ != 0 && (IsHealMagic(skill) || IsSupportMagic(skill)) &&
            mOwner->IsEnemy()) {
            GameVoice::instance_->PlayBattleVoice(0, db::VoiceTable::VOICE_ENEMY_SUPPORT_MAGIC_1, 0x1E, 1.0f, 10.0f);
        }
        if ((IsHealMagic(skill) || IsSupportMagic(skill)) && BattleTask::instance_ != 0) {
            CharaTask* owner = mOwner;
            owner->GetStatus()->AddTension(BattleTask::instance_->GetMagicTension(owner));
        }
        if (UsesTension(skill)) {
            mOwner->GetStatus()->mTension = 0.0f;
            if (AIManager::instance_ != 0 && AIManager::instance_->FindTarget(mOwner, skill) != 0) {
                AIManager::instance_->RemoveTarget(mOwner, skill);
            }
        }
        mOwner->mIsFirstMagic = 0;
    } else if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        if (skill->mCastTime <= 0) {
            if (mOwner->IsEnemy() || mOwner->IsFriend()) {
                mOwner->SetSkill(0);
                mOwner->ClearChant();
                mOwner->ClearAiAction(0, 1, 1, 1);
            }
            result = 1;
        } else {
            mMagicEndNext = true;
            result = 1;
            if (mOwner->mSkill != 0 && mOwner->mSkill->mId == db::SKILL_ID_BIG_BANG) {
                mOwner->GetStatus()->mTension = 0.0f;
            }
        }
    }
    return result;
}

boost::function<void()> ControlMagic::GetNextFunc() const {
    if (mMagicEndNext) {
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_1, "", "", 0) ControlMagicEnd(mOwner));
    }
    return ControlBase::GetNextFunc();
}

int ControlMagic::IsAttackingFrame() const {
    int result = 0;
    if (mOwner->GetSkill() != 0) {
        float hitFrame = GetMagicHitFrame();
        float frame = mOwner->GetModel()->GetMotionFrame(0);
        if (hitFrame - 10.0f <= frame && frame <= hitFrame) {
            result = 1;
        }
    }
    return result;
}

bool ControlMagic::IsAboutToAttack() const {
    bool result = false;
    if (mOwner->GetSkill() != 0 && GetMagicHitFrame() - 20.0f <= mOwner->GetModel()->GetMotionFrame(0) &&
        !mMagicStarted) {
        result = true;
    }
    return result;
}

atn::Vector3 ControlMagic::GetDirection() const {
    atn::Vector3 start(mOwner->GetPosition());
    start.y += 20.0f;
    atn::Vector3 direction(mTargetPosition - start);
    direction.Normalize();
    return direction;
}

ControlMagicEnd::ControlMagicEnd(CharaTask* owner) : ControlDropDown(owner, atn::constant::VEC3_ZERO) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MAGIC_END);
}

}  // namespace chr
