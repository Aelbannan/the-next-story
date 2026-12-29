#include "chr/ControlUseSkill.h"

#include "ApplySkill.h"
#include "BattleTask.h"
#include "GameTask.h"
#include "atn/MatrixUtil.h"
#include "db/Skill.h"

namespace chr {

ControlUseSkill::ControlUseSkill(CharaTask* owner, const db::Skill* skill, CharaTask* target, int motionNo,
                                 const char* node, float frame)
    : ControlBase(owner), mSkill(skill), mMotionNo(motionNo), mHitFrame(frame), mNodeMatrix(0) {
    owner->SetCtrlModeSub(CharaTask::CTRL_SUB_USE_SKILL);
    atn::Model* model = mOwner->GetModel();
    if (mMotionNo < 0) {
        mMotionNo = MOTION_ID::CH_SKM01;
    }
    if (mHitFrame < 0.0f) {
        mHitFrame = 24.0f;
    }
    if (node != 0) {
        mNodeMatrix = model->GetNodeMatrix(node);
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, mMotionNo, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (skill != 0 && skill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
        mTarget = mOwner;
    } else {
        mTarget = target;
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
}

int ControlUseSkill::Execute() {
    atn::Vector3 rotation;
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    atn::Vector3 direction(mTarget->GetPosition() - mOwner->GetPosition());
    if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
        rotation = atn::GetRotationFromDirection(direction.GetNormalize());
    } else {
        rotation = mOwner->GetRotation();
    }
    float frame = model->GetMotionFrame(0);
    if (atn::Abs(frame - mHitFrame) < FLT_EPSILON) {
        const db::Skill* skill = mSkill;
        if (skill != 0) {
            if (skill->mLaunchKind == db::SkillBase::LAUNCH_STRAIGHT ||
                skill->mLaunchKind == db::SkillBase::LAUNCH_DIFFUSE ||
                skill->mLaunchKind == db::SkillBase::LAUNCH_THROW) {
                atn::Vector3 start(mOwner->GetPosition() + atn::Vector3(0.0f, 10.0f, 0.0f));
                if (mNodeMatrix != 0) {
                    start = atn::GetTranslation(*mNodeMatrix);
                }
                atn::Vector3 dir(direction);
                if (!(atn::Abs(dir.GetSquareLength()) < FLT_EPSILON)) {
                    dir.Normalize();
                }
                BattleTask::instance_->Throw(mOwner, skill, start, dir, 0, 0, 0, 0.0f, 1.0f);
            } else if (skill->mType == db::Skill::TYPE_ATTACK) {
                BattleTask::instance_->Attack(0, 0, mOwner, skill, BattleTask::instance_->GetHitId(), 0.0f, 30, -1);
            } else if ((skill->mFlags & db::Skill::FLAG_AURA) == db::Skill::FLAG_AURA) {
                Battle::ApplyResult damage;
                Battle::ApplySkillChara(&damage, skill, mOwner, mOwner, 0, Battle::gNullFactor, 0, 0);
            } else {
                BattleTask* battle = BattleTask::instance_;
                battle->ApplySkillInRange(mOwner, skill, battle->GetHitId(), mOwner->GetPosition(), 0, 30, -1, 1);
            }
            if (GameTask::instance_ != 0 && GameTask::instance_->IsBattle()) {
                if (skill->mId == mOwner->GetStatus()->mSkillPacks[3].mSkillIds[0]) {
                    if (mOwner->IsEnemy()) {
                        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_SKILL, mOwner, skill->mId, 0);
                    } else {
                        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_FRIEND_SKILL, mOwner, skill->mId, 0);
                    }
                }
            }
            if ((skill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
                mOwner->GetStatus()->mTension = 0.0f;
            } else if (mOwner->IsPlayer()) {
                mOwner->GetStatus()->mMP = 0.0f;
            }
        }
    } else if (frame >= model->GetMotionEndFrame(0)) {
        CharaTask* owner = mOwner;
        if (owner->GetAIData()->mSkillPack != 0 && (owner->IsEnemy() || owner->IsFriend())) {
            owner->GetAIData()->mActEndFlg = 1;
        }
        result = 1;
    }
    mOwner->ControlActionSub(0.0f, rotation, 1.0f, 0);
    return result;
}

}  // namespace chr
