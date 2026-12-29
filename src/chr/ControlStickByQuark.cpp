#include "chr/ControlStickByQuark.h"

#include <float.h>
#include <macros.h>
#include <math.h>
#include <stdlib.h>

#include <boost/bind.hpp>

#include "ApplySkill.h"
#include "Arms.h"
#include "Bullet.h"
#include "Em302Kraken.h"
#include "EnemyManager.h"
#include "EnemyQuarkStand.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "MemoryTag.h"
#include "PopupTask.h"
#include "BattleEffSe.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliBase.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "gmk/ScriptParam.h"
#include "gmk/Cannonball.h"
#include "chr/ControlDamage.h"
#include "chr/ControlDropDown.h"
#include "chr/ControlExtern.h"
#include "db/Database.h"

namespace chr {

ControlStickByQuark::ControlStickByQuark(CharaTask* owner, EnemyQuarkStand* quark)
    : ControlBase(owner), mQuark(quark), mEscaped(false), mStruck(false), mThrownOff(false), mRestSwingCount(30) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_STICK_BY_QUARK);
}

int ControlStickByQuark::Execute() {
    EnemyQuarkStand* quark = mQuark;
    int result = 0;
    atn::Model& model = *mOwner->GetModel();
    if (mStruck) {
        model.SetMotionSpeed(0, model.GetMotionFrame(0) < 60.0f ? 0.5f : 1.0f);
        if (mThrownOff) {
            if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
                result = 1;
            }
        } else {
            if (mOwner->IsPlayer()) {
                GameUI::instance_->mIsLeverShown = 1;
                if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE) != 0) {
                    mRestSwingCount--;
                    if (mRestSwingCount <= 0) {
                        mEscaped = true;
                    }
                }
            }
            if (mEscaped && model.GetMotionFrame(0) >= 86.0f) {
                quark->mIsStickReleased = true;
                result = 1;
            }
            if (!mEscaped && model.GetMotionFrame(0) >= 88.0f) {
                mThrownOff = true;
                mOwner->SetPosition(mOwner->GetAttachMatrix()->GetTranslation());
                mOwner->SetRotation(atn::GetRotationFromDirection(-mQuark->GetDirection()));
                mOwner->mAttachMatrix = 0;
            }
        }
    }
    if (quark->GetActionMode() == EnemyQuarkStand::ACTION_MODE_FALL ||
        quark->GetActionMode() == EnemyQuarkStand::ACTION_MODE_DOWN ||
        quark->GetActionMode() == EnemyQuarkStand::ACTION_MODE_BATTLE_END) {
        result = 1;
    }
    if (mOwner->GetAttachMatrix() != 0) {
        mOwner->SetPosition(mOwner->GetAttachMatrix()->GetTranslation());
    }
    if (result && mOwner->mAttachMatrix != 0) {
        mOwner->SetPosition(mOwner->GetAttachMatrix()->GetTranslation());
        mOwner->SetRotation(atn::GetRotationFromDirection(-mQuark->GetDirection()));
        mOwner->mAttachMatrix = 0;
    }
    return result;
}

void ControlStickByQuark::StartStrike() {
    mStruck = true;
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_DMA17, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    model.SetMotionFrame(0, 28.0f);
    mOwner->mAttachMatrix = mQuark->GetModel()->GetNodeMatrix("rightwepoint");
}

boost::function<void()> ControlStickByQuark::GetNextFunc() const {
    if (mEscaped) {
        EnemyQuarkStand* quark = mQuark;
        atn::Vector3 direction(quark->GetPosition() - mOwner->GetPosition());
        direction.y = 0.0f;
        direction.Normalize();
        if (quark->mStickDirection == 0) {
            direction = direction.Cross(atn::Vector3(0.0f, -1.0f, 0.0f));
        } else {
            direction = direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
        }
        return boost::bind(&CharaTask::StartDive, mOwner, direction);
    }
    return boost::bind(&CharaTask::StartGetUp, mOwner);
}

void ControlStickByQuark::Cancel() { mOwner->mAttachMatrix = 0; }

ControlThrust::ControlThrust(CharaTask* owner, CharaTask* target, atn::Vector3 offset, int canRepeat)
    : ControlBase(owner), mTarget(target), mRepeatable(canRepeat), mRepeatCount(0), mRewinding(0) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THRUST);
    float angle = target->GetRotation().y;
    atn::Vector3 position(offset);
    position.Transform(atn::RotMatrixY(angle));
    position += target->GetPosition();
    mApproachTurn = (PI + angle - mOwner->GetRotation().y) / 24.0f;
    GameTask::instance_->GetCamera().KeepView();
    mApproachMove = atn::Vector3(position - mOwner->GetPosition()) / 24.0f;
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOS04, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

inline bool ControlThrust::CanRepeat() const { return mRepeatable != 0 && mRepeatCount < 2 && mTarget != 0; }

inline void ControlThrust::Hit(const atn::Vector3& position, const atn::Vector3& rotation) {
    BattleTask* battle = BattleTask::instance_;
    battle->Explode(mOwner, db::GetSkill(db::SKILL_ID_THRUST_MURUU), battle->GetHitId(), position, rotation, 0.0f, 0,
                    30, -1, -1, 1.0f);
}

int ControlThrust::Execute() {
    atn::Model& model = *mOwner->GetModel();
    atn::Vector3 position(mOwner->GetPosition());
    atn::Vector3 rotation(mOwner->GetRotation());
    if (mRewinding != 0) {
        if (mRepeatable != 0 && mRepeatCount < 2 && mTarget != 0 && mTarget->IsLiving() && GameUI::instance_ != 0) {
            GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_ATTACK);
            help.mReactionIndex = 1;
            GameUI::instance_->mButtonRHelp = help;
        }
        if (model.GetMotionFrame(0) <= 42.0f) {
            model.SetMotionSpeed(0, 1.0f);
            mRewinding = 0;
        }
    } else if (model.GetMotionFrame(0) >= 0.0f && model.GetMotionFrame(0) < 24.0f) {
        GameTask::instance_->mCamera.mThrustRate = model.GetMotionFrame(0) / 24.0f;
        position += mApproachMove;
        rotation.y += mApproachTurn;
    } else if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0) - 24.0f &&
               model.GetMotionFrame(0) <= model.GetMotionEndFrame(0)) {
        GameTask::instance_->mCamera.mThrustRate = (model.GetMotionEndFrame(0) - model.GetMotionFrame(0)) / 24.0f;
        position.x -= 1.1f * mApproachMove.x;
        position.y -= mApproachMove.y;
        position.z -= 1.1f * mApproachMove.z;
        rotation.y -= mApproachTurn;
    } else {
        GameTask::instance_->mCamera.mThrustRate = 1.0f;
        if (model.GetMotionFrame(0) > 54.0f && model.GetMotionFrame(0) <= 55.0f) {
            Hit(mOwner->GetPosition(), mOwner->GetRotation());
            GameTask::instance_->mCamera.SetShake(10, 0.3f, 0.3f);
            if (mRepeatCount >= 1) {
                atn::SE::Play("SE_SP009_002", mOwner->GetPosition(), 1.5f, 0, -1);
            }
        }
        bool repeat = CanRepeat() && mTarget->IsLiving();
        if (repeat) {
            if (model.GetMotionFrame(0) > 42.0f && model.GetMotionFrame(0) <= 75.0f && repeat &&
                GameUI::instance_ != 0) {
                GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_ATTACK);
                help.mReactionIndex = 1;
                GameUI::instance_->mButtonRHelp = help;
            }
            if (model.GetMotionFrame(0) > 55.0f && model.GetMotionFrame(0) <= 75.0f &&
                atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                mRepeatCount++;
                mRewinding = 1;
                model.SetMotionSpeed(0, -1.5f);
                atn::SE::Play("SE_UICOM_011", 1.0f, 0, -1);
                if (GameUI::instance_ != 0) {
                    GameUI::instance_->ClearButtonHelp();
                }
            }
        }
        if (mTarget != 0 && mTarget->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            GameCamera& camera = GameTask::instance_->mCamera;
            if (model.GetMotionFrame(0) > 42.0f && model.GetMotionFrame(0) <= 75.0f) {
                atn::RenderConfig::MBlur param = atn::RenderConfig::instance_->GetMotionBlur();
                param.mEnabled = 1;
                atn::RenderConfig::instance_->SetMotionBlur(param);
                atn::RenderConfig::Order()->SetFrameStep(0.4f);
                camera.SetTargetChara(mOwner);
                camera.mThrustLengthRate = 0.3f * ((model.GetMotionFrame(0) - 42.0f) / 35.0f) + 1.0f;
            } else {
                atn::RenderConfig::MBlur param = atn::RenderConfig::instance_->GetMotionBlur();
                param.mEnabled = 0;
                atn::RenderConfig::instance_->SetMotionBlur(param);
                atn::RenderConfig::instance_->SetFrameStep(1.0f);
                camera.SetTargetChara(0);
                camera.mThrustLengthRate = 1.0f;
            }
        }
    }
    mOwner->SetPosition(position);
    mOwner->SetRotation(rotation);
    return model.GetMotionFrame(0) >= model.GetMotionEndFrame(0);
}

ControlThrustForCrab::ControlThrustForCrab(CharaTask* owner, CharaTask* target) : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THRUST_FOR_CRAB);
    // Setting y on its own is inferred: the constructor needs the instructions that this leaves before scheduling.
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    position.y = -20.451f;
    position += target->GetPosition();
    mApproachMove = atn::Vector3(position - mOwner->GetPosition()) / 40.0f * 1.5f;
    mReturnMove = atn::Vector3(mOwner->GetPosition() - position) / 25.0f;
    atn::Vector3 rotation(owner->GetRotation());
    rotation.y = atn::GetRotationFromDirection(position - mOwner->GetPosition()).y;
    mOwner->SetRotation(rotation);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOS04_02, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.5f);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

inline void ControlThrustForCrab::Hit(const atn::Vector3& position, const atn::Vector3& rotation) {
    BattleTask* battle = BattleTask::instance_;
    battle->Explode(mOwner, db::GetSkill(db::SKILL_ID_THRUST_SPIDER), 1000, position, rotation, 0.0f, 0, 30, -1, -1,
                    1.0f);
}

int ControlThrustForCrab::Execute() {
    atn::Model& model = *mOwner->GetModel();
    atn::Vector3 position(mOwner->GetPosition());
    if (model.GetMotionFrame(0) >= 0.0f && model.GetMotionFrame(0) < 40.0f) {
        model.SetMotionSpeed(0, 1.5f);
        position += mApproachMove;
    } else if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0) - 25.0f &&
               model.GetMotionFrame(0) <= model.GetMotionEndFrame(0)) {
        model.SetMotionSpeed(0, 1.0f);
        position += mReturnMove;
    } else {
        model.SetMotionSpeed(0, 1.0f);
    }
    mOwner->SetPosition(position);
    if (model.GetMotionFrame(0) >= 41.0f && model.GetMotionFrame(0) < 43.0f) {
        Hit(mOwner->GetPosition(), mOwner->GetRotation());
        GameTask::instance_->GetCamera().SetShake(10, 0.3f, 0.3f);
    }
    return model.GetMotionFrame(0) >= model.GetMotionEndFrame(0);
}

ControlThrustForKraken::ControlThrustForKraken(CharaTask* owner, Em302Kraken* target, const atn::Vector3 position)
    : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THRUST_FOR_KRAKEN);
    if (target->GetCharaIdTable()->mSpecialType == SpecialEnemyBase::TYPE_EM302) {
        atn::EffectManager::instance_->PlayEfp(target->mBd004Efp, mOwner->GetMainArms()->GetModelBase(), 1.0f);
    }
    mStartPosition = position;
    mStartPosition.y = 70.0f + target->GetPosition().y;
    mTargetPosition = target->GetPosition();
    mTargetPosition.y = 70.0f + target->GetPosition().y;
    atn::Vector3 direction(position - mTargetPosition);
    direction.y = 0.0f;
    direction.Normalize();
    mEndPosition = mTargetPosition + direction * 30.0f;
    mStartDirection = direction;
    mEndDirection = direction;
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOS04_01, 1.0f, 0, 1, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    model.SetMotionFrame(0, 23.0f);
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

inline void ControlThrustForKraken::Hit(const atn::Vector3& position, const atn::Vector3& rotation) {
    BattleTask* battle = BattleTask::instance_;
    battle->Explode(mOwner, db::GetSkill(db::SKILL_ID_THRUST_KRAKEN), 1000, position, rotation, 0.0f, 0, 30, -1, -1,
                    1.0f);
}

int ControlThrustForKraken::Execute() {
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    atn::Vector3 position(mOwner->GetPosition());
    atn::Vector3 rotation(mOwner->mRotation);
    if (frame > 23.0f && frame <= 62.0f) {
        mOwner->mAttachMatrix = 0;
        float rate = (model.GetMotionFrame(0) - 23.0f) / 39.0f;
        position = atn::Lerp(mStartPosition - mEndDirection * 45.0f, mTargetPosition, rate);
        rotation = atn::Lerp(mStartDirection, mEndDirection, rate);
        atn::DirectionToRotation(rotation);
    } else if (model.GetMotionFrame(0) > 62.0f && model.GetMotionFrame(0) <= 112.0f) {
        position = mTargetPosition;
    } else if (model.GetMotionFrame(0) > 112.0f && model.GetMotionFrame(0) <= 153.0f) {
        float rate = (model.GetMotionFrame(0) - 112.0f) / 41.0f;
        position = atn::Lerp(mTargetPosition, mEndPosition, rate);
    }
    mOwner->SetPosition(position);
    mOwner->SetRotation(rotation);
    if (model.GetMotionFrame(0) >= 48.0f && model.GetMotionFrame(0) < 50.0f) {
        Hit(model.GetNodeMatrix("rightwepoint")->GetTranslation(), mOwner->mRotation);
    }
    return model.GetMotionFrame(0) >= model.GetMotionEndFrame(0);
}

atn::Vector3 ControlThrustForKraken::GetPosition() const {
    return mTargetPosition + (mTargetPosition - mStartPosition).GetNormalize() * 30.0f;
}

// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
ControlThrustForQuarkStand::ControlThrustForQuarkStand(CharaTask* owner, CharaTask* target, int kind)
    : ControlBase(owner), mTarget(target), mKind(kind), mHitDone(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THRUST_FOR_QUARK_STAND);
    atn::Model& model = *mOwner->GetModel();
    int motion = mKind == 2 ? MOTION_ID::CH_IOS04_09 : MOTION_ID::CH_IOS04_05;
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, motion, 1.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    mStartPosition = mOwner->GetPosition();
    mGoalPosition = target->GetPosition();
    if (mKind == 2) {
        atn::Vector3 direction(mStartPosition - mGoalPosition);
        direction.y = 0.0f;
        direction.Normalize();
        mOwner->SetRotation(atn::GetRotationFromDirection(direction));
        mGoalPosition += direction * 30.0f;
    } else {
        atn::Vector3 direction(mStartPosition - mGoalPosition);
        direction.y = 0.0f;
        direction.Normalize();
        mOwner->SetRotation(atn::GetRotationFromDirection(direction));
    }
    mMoveDirection = mOwner->GetDirection();
}

inline void ControlThrustForQuarkStand::Hit(const db::Skill* skill, const atn::Vector3& position,
                                            const atn::Vector3& rotation) {
    BattleTask* battle = BattleTask::instance_;
    battle->Explode(mOwner, skill, battle->GetHitId(), position, rotation, 0.0f, 0, 30, -1, -1, 1.0f);
}

int ControlThrustForQuarkStand::Execute() {
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    if (frame <= 20.0001f) {
        if (mKind != 2) {
            atn::Vector3 position(atn::Lerp(mStartPosition, mGoalPosition, model.GetMotionFrame(0) / 20.0f));
            mOwner->SetPosition(position);
        } else {
            atn::Vector3 position(mGoalPosition);
            mOwner->SetPosition(position);
        }
        atn::RenderConfig::instance_->mMotionBlur.mEnabled = 1;
    } else if (mKind == 2) {
        atn::RenderConfig::instance_->mMotionBlur.mEnabled = !(frame >= 180.0f);
        if (model.GetMotionFrame(0) >= 120.0f && model.GetMotionFrame(0) < 165.0f) {
            float speed = atn::RenderConfig::instance_->GetFrameStep() - 0.05f;
            atn::RenderConfig::instance_->SetFrameStep(0.3f > speed ? 0.3f : speed);
            if (mHitDone == 0 && model.GetMotionFrame(0) >= 130.0f) {
                mHitDone = 1;
            }
        } else {
            atn::RenderConfig::instance_->SetFrameStep(1.0f);
        }
    } else if (frame <= 26.0001f) {
    } else if (frame <= 60.0001f) {
        atn::RenderConfig::instance_->mMotionBlur.mEnabled = 0;
        atn::RenderConfig::instance_->SetFrameStep(1.0f);
        if (mHitDone == 0 && model.GetMotionFrame(0) > 55.0f) {
            mHitDone = 1;
            mOwner->ClearChant();
            const db::Skill* skill = mOwner->GetSkill();
            atn::Vector3 position(model.GetNodeMatrix("rightwepoint")->GetTranslation());
            Hit(skill, position, mOwner->GetRotation());
        }
    } else if (frame > 90.0001f) {
        atn::Vector3 position(mOwner->GetPosition());
        position += mMoveDirection * (55.0f / 30.0f);
        mOwner->SetPosition(position);
        atn::Vector3 rotation(mOwner->GetRotation());
        rotation.y = atn::NormalizeAngle(rotation.y + PI / (model.GetMotionEndFrame(0) - 90.0f));
        mOwner->SetRotation(rotation);
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        mOwner->mInertia = 0.0f;
        mOwner->mVelocity = atn::constant::VEC3_ZERO;
        return 1;
    }
    return 0;
}

void ControlThrustForQuarkStand::Cancel() {
    atn::RenderConfig::instance_->SetFrameStep(1.0f);
    atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
}

ControlThrustForGhoul::ControlThrustForGhoul(CharaTask* owner, CharaTask* target, const char* node)
    : ControlBase(owner), mTarget(target), mTimer(15.0f), mHitDone(false), mReturnStarted(false) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THRUST_FOR_GHOUL);
    mStartPosition = mOwner->GetPosition();
    mGoalPosition = mTarget->GetPosition();
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IMS06B_01, 1.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    atn::Vector3 direction(mGoalPosition - mStartPosition);
    direction.y = 0.0f;
    mOwner->SetRotation(atn::GetRotationFromDirection(direction));
    mPosition = mStartPosition;
}

int ControlThrustForGhoul::Execute() {
    atn::Model& model = *mOwner->GetModel();
    mTimer -= atn::RenderConfig::instance_->GetFrameStep() * model.GetMotionSpeed(0);
    float frame = model.GetMotionFrame(0);
    if (frame <= 15.0001f) {
        float speed = atn::RenderConfig::instance_->GetFrameStep() - 0.05f;
        atn::RenderConfig::instance_->SetFrameStep(0.5f > speed ? 0.5f : speed);
        atn::RenderConfig::Order()->SetMotionBlurEnabled(1);
        float rate = model.GetMotionFrame(0) / 15.0f;
        atn::Vector3 target(mTarget->GetPosition());
        atn::Vector3 position(atn::Lerp(mStartPosition, target, rate));
        mOwner->SetPosition(position);
        mPosition = position;
        mPosition.y += 20.0f * rate;
    } else if (frame <= 65.0001f) {
        atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
        atn::RenderConfig::instance_->SetFrameStep(1.0f);
        if (!mHitDone && model.GetMotionFrame(0) > 30.0f) {
            mHitDone = true;
            mOwner->ClearChant();
            const db::Skill* skill = mOwner->GetSkill();
            atn::Vector3 position(model.GetNodeMatrix("rightwepoint")->GetTranslation());
            BattleTask* battle = BattleTask::instance_;
            battle->Explode(mOwner, skill, battle->GetHitId(), position, mOwner->GetRotation(), 0.0f, 0, 30, -1, -1,
                            1.0f);
            GameTask::instance_->GetCamera().SetShake(6, 0.0f, 2.0f);
        }
        mPosition = mOwner->GetPosition();
        mPosition.y += 20.0f;
    } else if (frame <= 80.0001f) {
        if (!mReturnStarted) {
            atn::Vector3 move(mOwner->GetDirection() * -25.0f);
            mGoalPosition = mOwner->GetPosition() + move;
            atn::Vector3 start(mOwner->GetPosition());
            start.y += 10.0f;
            atn::Vector3 end(start + move);
            atn::ColliResult entry;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                move = mOwner->GetDirection() * -25.0f;
                move.Transform(atn::RotMatrixY(0.9424779f));
                mGoalPosition = mOwner->GetPosition() + move;
                end = start + move;
                if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                              0)) {
                    move = mOwner->GetDirection() * -25.0f;
                    move.Transform(atn::RotMatrixY(-0.9424779f));
                    mGoalPosition = mOwner->GetPosition() + move;
                    end = start + move;
                    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                                  0)) {
                        move = mOwner->GetDirection() * -20.0f;
                        mGoalPosition = mOwner->GetPosition() + move;
                    }
                }
            }
            start = mGoalPosition;
            start.y += 10.0f;
            end = mGoalPosition;
            end.y -= 10.0f;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                mGoalPosition = entry.mContact;
            }
            mStartPosition = mOwner->GetPosition();
            mReturnStarted = true;
        }
        float rate = 1.0f - (model.GetMotionFrame(0) - 65.0f) / 15.0f;
        mOwner->SetPosition(atn::Lerp(mGoalPosition, mStartPosition, rate));
        mPosition = atn::Lerp(mOwner->GetPosition(), mTarget->GetPosition(), rate);
        mPosition.y += 20.0f * rate;
    } else {
        mPosition = mOwner->GetPosition();
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        mOwner->mInertia = 0.0f;
        mOwner->mVelocity = atn::constant::VEC3_ZERO;
        return 1;
    }
    return 0;
}

atn::Vector3 ControlThrustForGhoul::GetPosition() const { return mPosition; }

void ControlThrustForGhoul::UpdateMotionCallback() {}

void ControlThrustForGhoul::Cancel() {
    atn::RenderConfig::instance_->SetFrameStep(1.0f);
    atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
}

ControlThrustForCocoon::ControlThrustForCocoon(CharaTask* owner, CharaTask* target, int skillId)
    : ControlBase(owner), mTarget(target), mSkillId(skillId), mHitDone(false) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THRUST_FOR_COCOON);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOS04_08, 0.0f, 0, 1, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    mGoalAngle = atn::NormalizeAngle(PI + target->GetRotation().y);
    mGoalPosition = target->GetPosition();
    mStartPosition = mOwner->GetPosition();
}

inline void ControlThrustForCocoon::Hit(const atn::Vector3& position, const atn::Vector3& rotation) {
    BattleTask* battle = BattleTask::instance_;
    battle->Explode(mOwner, db::GetSkill(mSkillId), battle->GetHitId(), position, rotation, 0.0f, 0, 30, -1, -1, 1.0f);
}

int ControlThrustForCocoon::Execute() {
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    atn::Vector3 position(mOwner->GetPosition());
    atn::Vector3 rotation(mOwner->GetRotation());
    if (frame < 25.0f) {
        position = atn::Lerp(mStartPosition, mGoalPosition, model.GetMotionFrame(0) / 30.0f);
        rotation.y += 0.1f * atn::NormalizeAngle(mGoalAngle - rotation.y);
    } else if (frame > 175.0f) {
        float rate = MIN(1.0f, (model.GetMotionFrame(0) - 175.0f) / 50.0f);
        position = atn::Lerp(mGoalPosition, mStartPosition, rate);
    } else {
        position = mGoalPosition;
        rotation.y = mGoalAngle;
        GameTask::instance_->GetCamera().mThrustRate = 1.0f;
        if (!mHitDone && model.GetMotionFrame(0) > 140.0f) {
            mHitDone = true;
            Hit(model.GetNodeMatrix("rightwepoint")->GetTranslation(), mOwner->GetRotation());
        }
    }
    rotation.x = atn::NormalizeAngle(rotation.x);
    rotation.y = atn::NormalizeAngle(rotation.y);
    rotation.z = atn::NormalizeAngle(rotation.z);
    mOwner->SetPosition(position);
    mOwner->SetRotation(rotation);
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        return 1;
    }
    if (!mTarget->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) &&
        model.GetMotionFrame(0) >= 240.0f) {
        return 1;
    }
    return 0;
}

ControlAbsorbed::ControlAbsorbed(CharaTask* owner) : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ABSORBED);
    mOwner->ClearChant();
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_DMN00, 0.0f, 1, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlAbsorbed::Execute() { return 0; }

int ControlStickSword::Execute() {
    if (mTarget->GetModel()->GetMotionFrame(0) >= mTarget->GetModel()->GetMotionEndFrame(0)) {
        mTarget->SetDead();
        return 1;
    }
    return 0;
}

int ControlStickSwordSp::Execute() {
    atn::Model& model = *mOwner->GetModel();
    switch (mStep) {
        case 0:
            if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
                model.SetActiveSetNum(1);
                model.SetMotionWeight(0, 1.0f);
                model.SetMotion(0, MOTION_ID::CH_DMA10B, 0.0f, 0, 0, 0.1f, 1);
                model.SetMotionSpeed(0, 1.0f);
                BulletParam param(mBullet->GetParam());
                const atn::EfpFile* efp = BattleEffSe::GetApplyEfp(param.mSkill->mId);
                if (efp != 0) {
                    atn::EffectManager::instance_->PlayEfp(*efp, &model, 1.0f);
                }
                mBullet->End(0, 1);
                mStep = 1;
            }
            break;
        case 1:
            if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
                mOwner->SetDead();
                return 1;
            }
            break;
    }
    return 0;
}

int ControlStickSwordSp::IsEnd() const {
    int result = 0;
    atn::Model& model = *mOwner->GetModel();
    if (mStep == 1 && model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        result = 1;
    }
    return result;
}

int ControlMatHoldGuard::Execute() {
    if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        mOwner->SetDead();
        return 1;
    }
    atn::Model& model = *mOwner->GetModel();
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        atn::RenderConfig::instance_->SetFrameStep(1.0f);
        return 1;
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0) - 8.0f) {
        float speed = model.GetMotionSpeed(0) - 0.1f;
        model.SetMotionSpeed(0, 0.05f > speed ? 0.05f : speed);
    }
    if (mOwner->IsPlayer()) {
        GameUI::instance_->mIsEventButtonShown = 1;
        if (mRestPressCount > 0 && Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) != 0) {
            mRestPressCount--;
        }
    }
    atn::Matrix3x4 matrix(*mHoldMatrix);
    matrix.Translate(-5.0f, 0.0f, -9.0f);
    atn::Vector3 target(atn::GetTranslation(matrix));
    atn::Vector3 direction;
    CharaTask* owner = mOwner;
    atn::Vector3 position(atn::Lerp(owner->GetPosition(), target, 0.2f));
    owner->SetPosition(position);
    matrix.m[0][3] = 0.0f;
    matrix.m[1][3] = 0.0f;
    matrix.m[2][3] = 0.0f;
    const atn::Vector3 forward(0.0f, 0.0f, 1.0f);
    direction = forward;
    direction.Transform(matrix);
    atn::Vector3 rotation(atn::GetRotationFromDirection(direction));
    mOwner->SetRotation(rotation);
    if (mRestPressCount <= 0) {
        atn::RenderConfig::instance_->SetFrameStep(1.0f);
        return 1;
    }
    return 0;
}

boost::function<void()> ControlMatHoldGuard::GetNextFunc() const {
    if (mRestPressCount <= 0) {
        return boost::bind(&CharaTask::StartGuardCounter, mOwner, -mOwner->GetDirection());
    }
    return ControlBase::GetNextFunc();
}

void ControlMatHoldGuard::Cancel() { atn::RenderConfig::instance_->SetFrameStep(1.0f); }

ControlMatHoldPre::ControlMatHoldPre(CharaTask* owner, CharaTask* holder) : ControlBase(owner), mHolder(holder) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MAT_HOLD);
    mOwner->ClearChant();
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotionSpeed(0, mHolder->GetModel()->GetMotionSpeed(0));
    model.SetMotion(0, MOTION_ID::CH_IOA07A, 0.0f, 0, 0, 0.1f, 1);
}

int ControlMatHoldPre::Execute() {
    atn::Model& model = *mOwner->GetModel();
    model.SetMotionSpeed(0, mHolder->GetModel()->GetMotionSpeed(0));
    if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        mOwner->SetDead();
        return 1;
    }
    atn::Vector3 direction(mHolder->GetPosition() - mOwner->GetPosition());
    direction.y = 0.0f;
    atn::DirectionToRotation(direction);
    atn::Vector3 rotation;
    rotation = mOwner->GetRotation();
    rotation.y += 0.3f * atn::NormalizeAngle(direction.y - rotation.y);
    mOwner->SetRotation(rotation);
    return 0;
}

ControlMatHold::ControlMatHold(CharaTask* owner, atn::Matrix3x4* node)
    : ControlBase(owner), mAttachMatrix(node), mRestPressCount(20) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MAT_HOLD);
    mOwner->ClearChant();
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    atn::Model& model = *mOwner->GetModel();
    mOwner->mAttachMatrix = mAttachMatrix;
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotionSpeed(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA07B, 0.0f, 1, 0, 0.1f, 1);
}

int ControlMatHold::Execute() {
    if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        mOwner->mAttachMatrix = 0;
        mOwner->SetDead();
        return 1;
    }
    if (mOwner->IsPlayer()) {
        GameUI::instance_->mIsEventButtonShown = 1;
        if (mRestPressCount > 0 && Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) != 0) {
            mRestPressCount--;
        }
    }
    if (mRestPressCount <= 0) {
        Cancel();
        return 1;
    }
    return 0;
}

boost::function<void()> ControlMatHold::GetNextFunc() const {
    if (mRestPressCount <= 0) {
        return boost::bind(&CharaTask::StartGuardCounter, mOwner, -mOwner->GetDirection());
    }
    return ControlBase::GetNextFunc();
}

void ControlMatHold::Cancel() {
    if (mOwner->mAttachMatrix != 0) {
        atn::Vector3 direction(atn::GetRotationMatrix(*mOwner->mAttachMatrix) * atn::Vector3(0.0f, 0.0f, 1.0f));
        mOwner->SetRotation(atn::GetRotationFromDirection(direction));
        mOwner->CalcBaseMatrix();
    }
    mOwner->mAttachMatrix = 0;
}

ControlMatHoldRelease::ControlMatHoldRelease(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MAT_HOLD_RELEASE);
    if (mOwner->mAttachMatrix != 0) {
        atn::Vector3 direction(atn::GetRotationMatrix(*mOwner->mAttachMatrix) * atn::Vector3(0.0f, 0.0f, 1.0f));
        mOwner->SetRotation(atn::GetRotationFromDirection(direction));
        mOwner->CalcBaseMatrix();
    }
    mOwner->mAttachMatrix = 0;
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_DMA12_01, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlMatHoldRelease::Execute() {
    atn::Model& model = *mOwner->GetModel();
    if (model.GetMotionFrame(0) < 25.0f) {
        atn::Vector3 direction(-mOwner->GetDirection());
        mOwner->SetPushVelocity(direction * 0.33f);
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        return 1;
    }
    return 0;
}

ControlMatHoldDamage::ControlMatHoldDamage(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MAT_HOLD_DAMAGE);
    if (mOwner->mAttachMatrix != 0) {
        atn::Vector3 direction(atn::GetRotationMatrix(*mOwner->mAttachMatrix) * atn::Vector3(0.0f, 0.0f, 1.0f));
        mOwner->SetRotation(atn::GetRotationFromDirection(direction));
        mOwner->CalcBaseMatrix();
    }
    mOwner->mAttachMatrix = 0;
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA07C, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlMatHoldDamage::Execute() {
    CharaTask* owner = mOwner;
    atn::Model& model = *owner->GetModel();
    if (model.GetMotionFrame(0) < 64.0f) {
        atn::Vector3 move(0.0f, Config::instance_->GetGravity(), -0.46875f);
        move.Transform(atn::EulerMatrix(owner->GetRotation()));
        atn::ColliResult entry;
        atn::Sphere sphere(mOwner->GetColliSphere(mOwner->GetPosition()));
        atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius,
                                                     atn::ColliList::QUERY_NO_CHARA, mOwner->GetColliCapsule(), 0);
        atn::Vector3 position;
        position = entry.mPosition;
        position -= mOwner->GetColliOffset();
        position.y -= sphere.mRadius;
        mOwner->SetPosition(position);
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        Battle::ApplyResult result;
        result.mAmount = 10000;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        atn::Vector3 position(mOwner->GetPosition());
        position += atn::Vector3(0.0f, 15.0f, 0.0f);
        BattleTask::instance_->PopupDamage(result, position, 0, mOwner, 0, 0);
        mOwner->SetDead();
        return 1;
    }
    return 0;
}

ControlThrown::ControlThrown(CharaTask* owner, const atn::Vector3& target, int time)
    : ControlBase(owner), mTargetPosition(target), mTimer(time), mRestSwingCount(15), mRecover(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THROWN);
    mOwner->ClearChant();
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetGuard()) {
        mOwner->SetGuard(0);
    }
    float frames = (float)time;
    mVelocity = (mTargetPosition - mOwner->GetPosition()) / frames;
    mVelocity.y -= 0.5f * (frames * (0.5f * Config::instance_->GetGravity()));
    atn::Vector3 direction((mTargetPosition - mOwner->GetPosition()).GetNormalize());
    direction.y = 0.0f;
    mOwner->SetRotation(atn::GetRotationFromDirection(direction));
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotionSpeed(0, 1.0f);
    if (mOwner->HasCannonball()) {
        model.SetMotion(0, MOTION_ID::CH_IOA08B, 0.0f, 1, 0, 0.1f, 1);
        mStep = STEP_WITH_CANNONBALL;
    } else {
        model.SetMotion(0, MOTION_ID::CH_IOA08A, 0.0f, 1, 0, 0.1f, 1);
        mStep = STEP_THROWN;
    }
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_EARTHQUAKE_FALL, 0, 1.0f, 10.0f);
    }
}

int ControlThrown::Execute() {
    atn::Model& model = *mOwner->GetModel();
    mOwner->SetPosition(mOwner->GetPosition() + mVelocity);
    mVelocity.y += atn::RenderConfig::instance_->GetFrameStep() * (0.5f * Config::instance_->GetGravity());
    mTimer--;
    switch (mStep) {
        case STEP_WITH_CANNONBALL:
            if (mTimer < 0) {
                if (mOwner->HasCannonball()) {
                    gmk::Cannonball* ball = mOwner->mCannonball;
                    mOwner->ReleaseCannonball();
                    gmk::ScriptParam param;
                    param.mState = gmk::Cannonball::STATE_SHOT;
                    param.mPosition = mTargetPosition;
                    param.mChara = 0;
                    param.mValue0 = 1;
                    ball->ScriptTrigger(&param);
                }
                return 1;
            }
            break;
        case STEP_THROWN:
            if (mOwner->IsPlayer() && mRestSwingCount > 0 && mTimer > 30) {
                GameUI::instance_->mIsLeverShown = 1;
                if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE) != 0) {
                    mRestSwingCount--;
                }
                if (mRestSwingCount <= 0) {
                    mRecover = 1;
                }
            }
            if (mRecover != 0 && model.GetMotionFrame(0) >= 30.0f) {
                model.SetActiveSetNum(1);
                model.SetMotionWeight(0, 1.0f);
                model.SetMotionSpeed(0, 1.0f);
                model.SetMotion(0, MOTION_ID::CH_IOA08C, 0.0f, 0, 0, 0.1f, 1);
                mStep = STEP_RECOVERS;
            }
            break;
        case STEP_RECOVERS:
            if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
                model.SetActiveSetNum(1);
                model.SetMotionWeight(0, 1.0f);
                model.SetMotionSpeed(0, 1.0f);
                model.SetMotion(0, MOTION_ID::CH_SKM00C, 0.0f, 1, 0, 0.1f, 1);
                mStep = STEP_FALLS;
            }
            break;
        case STEP_FALLS:
            if (mTimer < 0) {
                return 1;
            }
            break;
    }
    return 0;
}

atn::Vector3 ControlThrown::GetPosition() const { return mTargetPosition; }

ControlThrownAway::ControlThrownAway(CharaTask* owner, atn::Matrix3x4* matrix, int time)
    : ControlBase(owner), mAttachMatrix(matrix), mTimer(time) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THROWN_AWAY);
    mOwner->mAttachMatrix = mAttachMatrix;
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_DMN02, 0.0f, 1, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

ControlThrownAway::~ControlThrownAway() {
    if (mOwner != 0) {
        mOwner->SetAttachMatrix(0);
    }
}

int ControlThrownAway::Execute() {
    if (mOwner->mAttachMatrix != 0) {
        atn::Vector3 rotation(atn::GetRotationMatrix(*mOwner->mAttachMatrix) * atn::Vector3(0.0f, 0.0f, 1.0f));
        atn::DirectionToRotation(rotation);
        rotation.x = rotation.z = 0.0f;
        mOwner->SetRotation(rotation);
        mOwner->SetPosition(mOwner->GetAttachMatrix()->GetTranslation());
    }
    mTimer--;
    if (mTimer < 0) {
        return 1;
    }
    return 0;
}

atn::Vector3 ControlThrownAway::GetPosition() const {
    atn::Vector3 position(mOwner->GetPosition());
    position.y -= 10.0f;
    return position;
}

ControlThrownAvoid::ControlThrownAvoid(CharaTask* owner, atn::Matrix3x4* node, const atn::Vector3& velocity)
    : ControlBase(owner), mAttachMatrix(node), mVelocity(velocity) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THROWN_AVOID);
    mOwner->mAttachMatrix = mAttachMatrix;
    if (mOwner->mAttachMatrix != 0) {
        atn::Vector3 rotation(atn::GetRotationMatrix(*mOwner->mAttachMatrix) * atn::Vector3(0.0f, 0.0f, 1.0f));
        atn::DirectionToRotation(rotation);
        rotation.x = rotation.z = 0.0f;
        mOwner->SetRotation(rotation);
        mOwner->SetPosition(mOwner->GetAttachMatrix()->GetTranslation());
    }
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA08D, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlThrownAvoid::Execute() {
    atn::Model& model = *mOwner->GetModel();
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        return 1;
    }
    if (model.GetMotionFrame(0) >= 8.0f) {
        mOwner->mAttachMatrix = 0;
        float speed = PSVECMag((const Vec*)&mVelocity);
        atn::Vector3 rotation(atn::GetRotationFromDirection(mVelocity));
        mOwner->MoveWithoutTurn(speed, rotation, 1.5f);
    } else if (mOwner->mAttachMatrix != 0) {
        atn::Matrix3x4 matrix(*mOwner->mAttachMatrix);
        matrix.m[0][3] = 0.0f;
        matrix.m[1][3] = 0.0f;
        matrix.m[2][3] = 0.0f;
        atn::Vector3 rotation;
        rotation = atn::Vector3(0.0f, 0.0f, 1.0f);
        rotation.Transform(matrix);
        atn::DirectionToRotation(rotation);
        rotation.x = rotation.z = 0.0f;
        mOwner->SetRotation(rotation);
        CharaTask* owner = mOwner;
        owner->SetPosition(atn::GetTranslation(*owner->mAttachMatrix));
    }
    return 0;
}

atn::Vector3 ControlThrownAvoid::GetPosition() const {
    atn::Vector3 position(0.0f, -5.0f, 0.5f);
    position.Transform(atn::RotMatrixY(mOwner->GetRotation().y));
    position += mOwner->GetPosition();
    return position;
}

boost::function<void()> ControlThrownAvoid::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlDropDown(mOwner, mVelocity));
}

ControlCaughtSkelton::ControlCaughtSkelton(CharaTask* owner, CharaTask* holder) : ControlBase(owner), mHolder(holder) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THROWN);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        owner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotionSpeed(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_CRN00, 0.0f, 1, 0, 0.1f, 1);
    mHoldMatrix = mHolder->GetModel()->GetNodeMatrix("rightwepoint");
    mOwner->SetPosition(mHoldMatrix->GetTranslation());
}

int ControlCaughtSkelton::Execute() {
    mOwner->SetPosition(mHoldMatrix->GetTranslation());
    mOwner->SetRotation(mHolder->GetRotation());
    return 0;
}

ControlThrownSkelton::ControlThrownSkelton(CharaTask* owner, const atn::Vector3& target, const db::Skill* skill)
    : ControlBase(owner), mSkill(skill), mTargetPosition(target) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THROWN);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        owner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotionSpeed(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.2f, 1);
    mDirection = mTargetPosition - mOwner->GetPosition();
    mDirection.Normalize();
    atn::Vector3 rotation(atn::GetRotationFromDirection(mDirection));
    rotation.x += 1.5707964f;
    mOwner->SetRotation(rotation);
    mOwner->mAttachMatrix = 0;
}

int ControlThrownSkelton::Execute() {
    atn::ColliResult entry;
    atn::Vector3 start(mOwner->GetPosition() + mDirection * 5.0f);
    atn::Vector3 end(mOwner->GetPosition() + mDirection * 30.0f);
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, mOwner->GetColliMask(),
                                                      mOwner->GetColliCapsule(), 0)) {
        mOwner->SetPosition(entry.mContact);
        mDirection.y = 0.0f;
        mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
        BattleTask* battle = BattleTask::instance_;
        battle->Explode(mOwner, mSkill, battle->GetHitId(), entry.mContact, mOwner->GetRotation(), 0.0f, 0, 30, -1, -1,
                        1.0f);
        return 1;
    }
    mOwner->SetPosition(mOwner->GetPosition() + mDirection * 10.0f);
    return 0;
}

boost::function<void()> ControlThrownSkelton::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlThrownBreakSkelton(mOwner));
}

ControlThrownBreakSkelton::ControlThrownBreakSkelton(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THROWN);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotionSpeed(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
}

int ControlThrownBreakSkelton::Execute() {
    if (mOwner->GetModel()->GetMotionFrame(0) >= mOwner->GetModel()->GetMotionEndFrame(0)) {
        return 1;
    }
    mOwner->ControlActionSub(0.0f, mOwner->GetRotation(), 1.0f, 0);
    return 0;
}

boost::function<void()> ControlThrownBreakSkelton::GetNextFunc() const {
    return boost::bind(&CharaTask::StartRevival, mOwner, 1);
}

ControlThreadCatch::ControlThreadCatch(CharaTask* owner, CharaTask* catcher, int playSound)
    : ControlBase(owner), mStep(0), mCatcher(catcher), mHoldStrength(90), mPlaySound(playSound) {
    if (mOwner->GetActionMode() != CharaTask::ACTION_MODE_DEAD) {
        mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    }
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THREAD_CATCH);
    mOwner->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mOwner->ClearChant();
    mOwner->EndAttractHate(1);
    if (mOwner->GetHide()) {
        owner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    mPushVelocity = mOwner->GetPosition() - catcher->GetPosition();
    mPushVelocity.y = 0.0f;
    mPushVelocity.Normalize();
    mPushVelocity *= 15.0f;
    mOwner->SetPushVelocity(mPushVelocity);
    mOwner->SetRotation(atn::GetRotationFromDirection(mPushVelocity));
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA09A, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

ControlThreadCatch::~ControlThreadCatch() { mHoldSound.Stop(3, 0); }

int ControlThreadCatch::Execute() {
    if (mStep == 0) {
        mOwner->MoveWithTurn(0.0f, atn::GetRotationFromDirection(mPushVelocity), mOwner->mMoveSpeed, 0);
        atn::Model& model = *mOwner->GetModel();
        if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
            model.SetActiveSetNum(1);
            model.SetMotionWeight(0, 1.0f);
            model.SetMotion(0, MOTION_ID::CH_DDA00B02, 0.0f, 1, 0, 0.1f, 1);
            model.SetMotionSpeed(0, 1.0f);
            mStep = 1;
            mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THREAD_CATCH_2);
            if (mPlaySound != 0) {
                mHoldSound = atn::SE::Play("SE_EM202_013", mOwner->GetPosition(), 1.0f, 0, -1);
            }
        }
    } else if (mStep == 1) {
        if (mOwner->IsPlayer()) {
            GameUI::instance_->mIsLeverShown = 1;
            if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE) != 0) {
                mHoldStrength -= 5;
            }
        }
        if (mHoldStrength <= 0) {
            mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
            return 1;
        }
        mHoldSound.SetPosition(mOwner->GetPosition());
    }
    return 0;
}

void ControlThreadCatch::Cancel() { mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE); }

boost::function<void()> ControlThreadCatch::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlThreadRelease(mOwner));
}

ControlThreadDead::ControlThreadDead(CharaTask* owner, CharaTask* enemy) : ControlBase(owner), mEnemy(enemy) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THREAD_DEAD);
    mOwner->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA09B, 1.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(owner, db::VoiceTable::VOICE_DEATH_1, 0x1E, 1.0f, 10.0f);
    }
}

int ControlThreadDead::Execute() {
    if (mOwner->GetModel()->GetMotionFrame(0) >= mOwner->GetModel()->GetMotionEndFrame(0)) {
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        return 1;
    }
    return 0;
}

void ControlThreadDead::Cancel() { mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE); }

ControlThreadRelease::ControlThreadRelease(CharaTask* owner) : ControlBase(owner) {
    atn::Model& model = *mOwner->GetModel();
    if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        model.SetActiveSetNum(1);
        model.SetMotionWeight(0, 1.0f);
        model.SetMotion(0, MOTION_ID::CH_DDA00B02, 0.0f, 1, 0, 0.1f, 1);
        model.SetMotionSpeed(0, 1.0f);
        mDead = 1;
    } else {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_THREAD_RELEASE);
        model.SetActiveSetNum(1);
        model.SetMotionWeight(0, 1.0f);
        model.SetMotion(0, MOTION_ID::CH_DMA03B02, 0.0f, 0, 0, 0.1f, 1);
        model.SetMotionSpeed(0, 1.0f);
        mDead = 0;
    }
}

int ControlThreadRelease::Execute() {
    if (mDead != 0) {
        return 1;
    }
    atn::Model& model = *mOwner->GetModel();
    return model.GetMotionFrame(0) >= model.GetMotionEndFrame(0);
}

ControlBoundShade::ControlBoundShade(CharaTask* owner, int time, int skillId, int count)
    : ControlBase(owner), mStep(0), mHoldTime(time), mTime(0), mRestSwingCount(count), mSkillId(skillId) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_BOUND_SHADE);
    if (mOwner->IsPlayer()) {
        mOwner->mPrevCtrlMode = CharaTask::CONTROL_MODE_PLAYER;
    } else {
        mOwner->mPrevCtrlMode = CharaTask::CONTROL_MODE_AI;
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetGuard()) {
        mOwner->SetGuard(0);
    }
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_PMN_12A_00, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlBoundShade::Execute() {
    atn::Model& model = *mOwner->GetModel();
    if (mStep == 0) {
        if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
            mStep++;
            model.SetActiveSetNum(1);
            model.SetMotionWeight(0, 1.0f);
            model.SetMotion(0, MOTION_ID::CH_DMA09_03, 0.0f, 1, 0, 0.1f, 1);
            model.SetMotionSpeed(0, 1.0f);
        }
    } else {
        mTime++;
        if (mTime > mHoldTime) {
            return 1;
        }
        if (mOwner->IsPlayer()) {
            GameUI::instance_->mIsLeverShown = 1;
            if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE) != 0) {
                mRestSwingCount--;
            }
            if (mRestSwingCount <= 0) {
                return 1;
            }
        }
    }
    return 0;
}

boost::function<void()> ControlBoundShade::GetNextFunc() const {
    if (mRestSwingCount > 0) {
        return DoubleFunction(boost::bind(&CharaTask::ResetControl, mOwner, false, false, false),
                              boost::bind(&CharaTask::ExplodeSkill, mOwner, mSkillId, mOwner, mOwner, 0));
    }
    return boost::bind(&CharaTask::SetControlMode, mOwner, mOwner->GetPrevCtrlMode());
}

int ControlThrownSimple::Execute() {
    CharaTask* owner = mOwner;
    owner->SetPosition(owner->GetPosition() + mVelocity);
    int rate = Config::instance_->mFrameRate;
    float step = atn::RenderConfig::instance_->GetFrameStep();
    float gravity = 0.5f * (-98.1f / (float)(rate * rate));
    mVelocity.y += step * gravity;
    mTimer--;
    return 0;
}

atn::Vector3 ControlThrownSimple::GetPosition() const { return mPosition; }

ControlAbsorbedHP::ControlAbsorbedHP(CharaTask* owner, CharaTask* attacker, const db::Skill* skill)
    : ControlBase(owner), mRestSwingCount(30), mDamageTimer(3) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ABSORBED_HP);
    mAttacker = attacker;
    mSkill = skill;
    atn::Vector3 offset(0.0f, 0.0f, 15.0f);
    atn::Matrix3x4 matrix = atn::RotMatrix('y', mAttacker->GetRotation().y);
    offset.Transform(matrix);
    mGoalPosition = mAttacker->GetPosition() + offset;
    atn::Vector3 rotation(atn::Vector3(0.0f, PI + mAttacker->GetRotation().y, 0.0f));
    mOwner->SetRotation(rotation);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotionSpeed(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA10A, 0.0f, 0, 0, 0.1f, 1);
}

int ControlAbsorbedHP::Execute() {
    atn::Model& model = *mOwner->GetModel();
    if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        mOwner->SetDead();
        return 1;
    }
    if (model.GetMotionNo(0) == MOTION_ID::CH_IOA10A) {
        if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
            model.SetActiveSetNum(1);
            model.SetMotionWeight(0, 1.0f);
            model.SetMotionSpeed(0, 1.0f);
            model.SetMotion(0, MOTION_ID::CH_IOA10B, 0.0f, 1, 0, 0.1f, 1);
        }
        atn::Vector3 position;
        position = mOwner->GetPosition();
        position = atn::Lerp(position, mGoalPosition, 0.3f);
        mOwner->SetPosition(position);
    } else {
        mDamageTimer--;
        if (mDamageTimer < 0) {
            mDamageTimer = 30;
            Battle::ApplyResult result;
            Battle::ApplySkillChara(&result, mSkill, mAttacker, mOwner, 0, Battle::gNullFactor, 0, 0);
            atn::Vector3 position(mOwner->GetDamageSphere(0)->mPosition);
            position += atn::Vector3(0.0f, 15.0f, 0.0f);
            BattleTask::instance_->PopupDamage(result, position, mAttacker, mOwner, 0, 0);
            mAttacker->GetStatus()->ApplyDamage(-result.mAmount, 0, 0);
            position = mAttacker->GetDamageSphere(0)->mPosition;
            position += atn::Vector3(0.0f, 15.0f, 0.0f);
            wchar_t text[32];
            swprintf(text, sizeof(text) / sizeof(text[0]), L"%d", result.mAmount);
            PopupTask::instance_->AddPopup(PopupTask::TYPE_HEAL, text, position, 0, 0, 1, false, 0, 0,
                                           PopupTask::SIZE_NORMAL, -1, -1);
        }
        if (mOwner->IsPlayer()) {
            GameUI::instance_->mIsLeverShown = 1;
            if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE) != 0) {
                mRestSwingCount--;
            }
        }
    }
    return mRestSwingCount <= 0;
}

boost::function<void()> ControlAbsorbedHP::GetNextFunc() const {
    if (mRestSwingCount > 0) {
        atn::Vector3 direction(0.0f, 0.0f, -1.0f);
        direction.Transform(atn::RotMatrix('y', mOwner->GetRotation().y));
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_0, "", "", 0) ControlKnockdown(mOwner, direction, -1, 0));
    }
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlAbsorbedHPReleased(mOwner));
}

inline ControlAbsorbedHPReleased::ControlAbsorbedHPReleased(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ABSORBED_HP_RELEASED);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA10C, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlAbsorbedHPReleased::Execute() {
    atn::Model& model = *mOwner->GetModel();
    return model.GetMotionFrame(0) >= model.GetMotionEndFrame(0);
}

ControlCliffhangZanGurg::ControlCliffhangZanGurg(CharaTask* owner, const atn::Vector3 start, const atn::Vector3 end,
                                                 const atn::Vector3 endDirection)
    : ControlBase(owner), mStep(STEP_JUMPS), mPressCount(0), mStartPosition(start), mGoalPosition(end),
      mGoalDirection(endDirection) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CLIFFHANG_ZAN_GURG);
    mOwner->ClearChant();
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetGuard()) {
        mOwner->SetGuard(0);
    }
    mStartDirection = (mGoalPosition - mStartPosition).GetNormalize();
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_DMA03A02, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlCliffhangZanGurg::Execute() {
    atn::Model& model = *mOwner->GetModel();
    if (mStep == STEP_JUMPS) {
        atn::Vector3 position(atn::Lerp(mStartPosition, mGoalPosition, model.GetMotionFrame(0) / 20.0f));
        mOwner->SetPosition(position);
        atn::Vector3 rotation(mOwner->GetRotation());
        atn::Vector3 direction(atn::Lerp(mStartDirection, mGoalDirection, model.GetMotionFrame(0) / 20.0f));
        rotation.y = atn::GetRotationFromDirection(direction).y;
        mOwner->SetRotation(rotation);
        if (model.GetMotionFrame(0) >= 20.0f) {
            mStep = STEP_CATCHES;
            model.SetActiveSetNum(1);
            model.SetMotionWeight(0, 1.0f);
            model.SetMotion(0, MOTION_ID::CH_IOA11A, 0.0f, 0, 0, 0.1f, 1);
            model.SetMotionSpeed(0, 1.0f);
        }
    } else if (mStep == STEP_CATCHES) {
        GameUI::instance_->mIsEventButtonShown = 1;
        if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            mPressCount++;
        }
        mOwner->SetPosition(mGoalPosition);
        if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
            mStep = STEP_HOLDS;
            model.SetActiveSetNum(1);
            model.SetMotionWeight(0, 1.0f);
            model.SetMotion(0, MOTION_ID::CH_IOA11B, 0.0f, 0, 0, 0.1f, 1);
            model.SetMotionSpeed(0, 1.0f);
        }
    } else if (mStep == STEP_HOLDS) {
        GameUI::instance_->mIsEventButtonShown = 1;
        if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            mPressCount++;
        }
    }
    return 0;
}

atn::Vector3 ControlCliffhangZanGurg::GetPosition() const {
    atn::Model& model = *mOwner->GetModel();
    int node = model.GetNodeNoByName("hips", 0);
    const atn::Matrix3x4* matrix = model.GetNodeMatrix(node);
    atn::Vector3 position(matrix->GetTranslation());
    position.y -= 15.0f;
    return position;
}

ControlEndCliffhangZanGurg::ControlEndCliffhangZanGurg(CharaTask* owner, const atn::Vector3 center)
    : ControlBase(owner), mCenter(center) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_END_CLIFFHANG_ZAN_GURG);
    mOwner->ClearChant();
    mStartOffset = mOwner->GetPosition() - mCenter;
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA11C, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlEndCliffhangZanGurg::Execute() {
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    float end = model.GetMotionEndFrame(0);
    atn::Vector3 position(
        mCenter + atn::RotMatrixY(atn::Lerp(0.0f, atn::math::DegreeToRadian(120.0f), frame / end)) * mStartOffset);
    atn::Vector3 rotation(atn::GetRotationFromDirection(mCenter - position));
    mOwner->SetPosition(position);
    mOwner->SetRotation(rotation);
    if (frame >= end) {
        return 1;
    }
    return 0;
}

atn::Vector3 ControlEndCliffhangZanGurg::GetPosition() const {
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    float end = model.GetMotionEndFrame(0);
    atn::Vector3 position(model.GetNodeMatrix("hips")->GetTranslation());
    position.y -= 15.0f;
    position = atn::Lerp(position, mOwner->GetPosition(), frame / end);
    return position;
}

ControlStickZanGurgStand::ControlStickZanGurgStand(CharaTask* owner, const atn::Vector3 position,
                                                   const atn::Vector3 direction)
    : ControlBase(owner), mPosition(position), mDirection(direction) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_STICK_ZAN_GURG_STAND);
    mOwner->ClearChant();
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetGuard()) {
        mOwner->SetGuard(0);
    }
    mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
    mOwner->SetPosition(mPosition);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA12_01, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlStickZanGurgStand::Execute() {
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    if (frame < 45.0f) {
        atn::Vector3 position(mOwner->GetPosition());
        position += mDirection * 0.44444445f;
        mOwner->SetPosition(position);
    } else if (45.0f <= frame && frame < 70.0f) {
        atn::Vector3 rotation(mOwner->GetRotation());
        rotation.y += 0.12566371f;
        mOwner->SetRotation(rotation);
    } else if (70.0f <= frame && frame < 80.0f) {
        atn::Vector3 position(mOwner->GetPosition());
        position += mDirection * 3.0f;
        mOwner->SetPosition(position);
    }
    return frame >= model.GetMotionEndFrame(0);
}

atn::Vector3 ControlStickZanGurgStand::GetPosition() const {
    atn::Model& model = *mOwner->GetModel();
    int node = model.GetNodeNoByName("hips", 0);
    const atn::Matrix3x4* matrix = model.GetNodeMatrix(node);
    atn::Vector3 position(matrix->GetTranslation());
    position.y -= 15.0f;
    return position;
}

boost::function<void()> ControlStickZanGurgStand::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner, new (MEMORY_TAG_0, "", "", 0) ControlGetUp(mOwner));
}

ControlStickZanGurgCliff::ControlStickZanGurgCliff(CharaTask* owner, const atn::Vector3 position,
                                                   const atn::Vector3 direction)
    : ControlBase(owner), mPosition(position), mDirection(direction) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_STICK_ZAN_GURG_CLIFF);
    atn::Model& model = *mOwner->GetModel();
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotion(0, MOTION_ID::CH_IOA12_02, 0.0f, 0, 0, 0.1f, 1);
    model.SetMotionSpeed(0, 1.0f);
}

int ControlStickZanGurgCliff::Execute() {
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    if (atn::Abs(frame - 45.0f) < FLT_EPSILON) {
        model.SetActiveSetNum(1);
        model.SetMotionWeight(0, 1.0f);
        model.SetMotion(0, MOTION_ID::CH_IOA12_01, 1.0f, 0, 0, 0.1f, 1);
        model.SetMotionSpeed(0, 1.0f);
        model.SetMotionFrame(0, 45.0f);
    }
    if (frame < 45.0f) {
        atn::Vector3 position;
        position = mOwner->GetPosition();
        position += mDirection * 0.44444445f;
        mOwner->SetPosition(position);
    } else if (45.0f <= frame && frame < 70.0f) {
        atn::Vector3 rotation;
        rotation = mOwner->GetRotation();
        rotation.y += 0.12566371f;
        mOwner->SetRotation(rotation);
    } else if (70.0f <= frame && frame < 80.0f) {
        atn::Vector3 position;
        position = mOwner->GetPosition();
        position += mDirection * 3.0f;
        mOwner->SetPosition(position);
    } else if (80.0f <= frame && frame < 82.0f) {
        mOwner->SetDead();
    }
    return model.GetMotionFrame(0) >= model.GetMotionEndFrame(0);
}

atn::Vector3 ControlStickZanGurgCliff::GetPosition() const {
    atn::Model& model = *mOwner->GetModel();
    int node = model.GetNodeNoByName("hips", 0);
    const atn::Matrix3x4* matrix = model.GetNodeMatrix(node);
    atn::Vector3 position(matrix->GetTranslation());
    position.y -= 15.0f;
    return position;
}

boost::function<void()> ControlStickZanGurgCliff::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner, new (MEMORY_TAG_0, "", "", 0) ControlGetUp(mOwner));
}

// Removed by the linker. Reconstructed from the 13.0f in front of the constants of Execute (0x8088210C, the 4.0f
// follows), from the members and from the way Execute places the laser; Em316LaserSphere tests for 0x8C before it uses
// this control. The parameters and body are not proven.
ControlReflectLaser::ControlReflectLaser(CharaTask* owner, const atn::Vector3& direction)
    : ControlBase(owner), mDirection(direction), mUnk44(0), mLength(0.0f), mEndRequested(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_REFLECT_LASER);
    atn::Vector3 position(mOwner->GetPosition());
    position.y += 13.0f;
    position += mOwner->GetDirection() * 4.0f;
    mLaserMatrix = atn::TransMatrix(position);
    mLaserMatrix.Rotate(atn::GetRotationFromDirection(mDirection));
    mLaserMatrix.Scale(1.0f, 1.0f, mLength);
}

ControlReflectLaser::~ControlReflectLaser() {
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->GroupClear(this, atn::eff::GROUP_ANY, 0);
    }
}

int ControlReflectLaser::Execute() {
    if (mEndRequested != 0) {
        return 1;
    }
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    float end = model->GetMotionEndFrame(0) - 4.0f;
    if (model->GetMotionFrame(0) > end) {
        model->SetMotionSpeed(0, 0.02f);
    }
    mOwner->SetPushVelocity(mOwner->GetDirection() * -0.05f);
    mOwner->ControlActionSub(0.0f, mOwner->GetRotation(), 1.0f, 0);
    atn::Vector3 position(mOwner->GetPosition());
    position.y += 13.0f;
    position += mOwner->GetDirection() * 4.0f;
    atn::Vector3 rotation(atn::GetRotationFromDirection(mDirection));
    if (mOwner->IsPlayer()) {
        if (mOwner->GetStickLength() > 0.4f) {
            atn::Vector3 stick(mOwner->GetStickRotation());
            atn::Vector3 forward(0.0f, 0.0f, 1.0f);
            forward.Transform(atn::EulerMatrix(stick));
            float nearest = 1.0e16f;
            CharaTask* target = 0;
            for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                if (enemy->IsLiving()) {
                    atn::Vector3 direction(enemy->GetPosition() - position);
                    float length = direction.GetLength();
                    direction.y = 0.0f;
                    direction.Normalize();
                    if (forward.Dot(direction) > 0.5f && length < nearest) {
                        nearest = length;
                        target = enemy;
                    }
                }
            }
            if (target != 0) {
                atn::Vector3 direction(target->GetPosition() - position);
                direction.Normalize();
                atn::Vector3 turn(atn::GetRotationFromDirection(direction) - rotation);
                turn.Apply(atn::NormalizeAngle);
                float maxY = 0.04712389f;
                float maxX = 0.02199115f;
                turn.y = turn.y >= 0.0f ? MIN(turn.y, maxY) : MAX(turn.y, -maxY);
                turn.x = turn.x >= 0.0f ? MIN(turn.x, maxX) : MAX(turn.x, -maxX);
                rotation += turn;
                mDirection.Set(0.0f, 0.0f, 1.0f);
                mDirection.Transform(atn::EulerMatrix(rotation));
            }
        }
        atn::ColliResult entry;
        atn::Vector3 start(position);
        atn::Vector3 goal(position + mDirection * 1000.0f);
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, goal, atn::ColliAttribute::FLAG_PASS_SHOT | 2,
                                                          mOwner->GetColliCapsule(), 0) && entry.mOwner != 0 &&
            entry.mOwner->IsCharaColli()) {
            CharaTask* chara = static_cast<CharaTask*>(entry.mOwner->GetOwner());
            if (chara != 0 && chara->IsEnemy() && chara->IsLiving()) {
                BattleTask::Order()->Explode(mOwner, db::GetSkill(db::SKILL_ID_BIT_BEAM_REFLECTION),
                                             BattleTask::Order()->GetHitId(),
                                                   entry.mContact, atn::constant::VEC3_ZERO, 0.0f, 0, 30, -1, -1, 1.0f);
            }
        }
    }
    if (mOwner->IsPlayer() && !Config::Order()->GetKeyInput().On(CharaPadData::ACTION_GUARD)) {
        result = 1;
    }
    float length = 0.1f + mLength;
    mLength = length < 100.0f ? length : 100.0f;
    mLaserMatrix = atn::TransMatrix(position);
    mLaserMatrix.Rotate(rotation);
    mLaserMatrix.Scale(1.0f, 1.0f, mLength);
    return result;
}

}  // namespace chr
