#include "chr/ControlAttack.h"

#include <math.h>
#include <stdlib.h>

#include "BattleTask.h"
#include "GameBgm.h"
#include "GameVoice.h"
#include "HomingBullet.h"
#include "MP/Manager2.h"
#include "SetConfig.h"
#include "BattleEffSe.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "db/Skill.h"

namespace chr {

static const char* const sSoundNames[] = {
    "SE_BTCOM_001", "SE_BTCOM_001_2", "SE_BTCOM_001_3", "SE_BTCOM_078", "SE_BTCOM_102", "SE_SP011_001", "SE_SP011_002",
};

// First frame and speed of an attack motion for each 100 points of mAgi.
struct MotionRate {
    float mFrame;
    float mSpeed;
};

static const MotionRate sMotionRate[] = {
    {0.0f, 1.0f}, {0.0f, 1.1f}, {0.0f, 1.2f}, {0.0f, 1.3f}, {0.0f, 1.4f}, {0.0f, 1.5f},
};

inline void ControlAttackBase::SetHitTimes() {
    atn::Model& model = *mOwner->GetModel();
    mHitTimes = FindMotionAttack(model.GetMotion(model.GetMotionNo(0))->mHandle.GetName());
}

inline float ControlAttackBase::GetStartFrame() const {
    int level = MIN(5, MAX(0, mOwner->mStatus.mBaseParam.mAgi / 100));
    float frame = sMotionRate[level].mFrame;
    return frame * MIN(1.0f, mOwner->GetModel()->GetMotionSpeed(0));
}

int ControlAttackBase::IsHitFrame() {
    CharaTask* owner = mOwner;
    if (GetHitTimes() != 0) {
        float frame = owner->GetModel()->GetMotionFrame(0);
        for (int i = 0; i < mHitTimes->mCount; i++) {
            if (mHitTimes->mStart[i] <= frame && frame <= mHitTimes->mEnd[i]) {
                return 1;
            }
        }
    } else {
        if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_ATTACK ||
            owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_ATTACK_NEXT) {
            return owner->GetModel()->GetMotionFrame(0) >= 9.0f && owner->GetModel()->GetMotionFrame(0) <= 11.0f;
        } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_SWAP_ATTACK) {
            return owner->GetModel()->GetMotionFrame(0) >= 9.0f && owner->GetModel()->GetMotionFrame(0) <= 11.0f;
        } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_JUMP_ATTACK) {
            return owner->GetModel()->GetMotionFrame(0) >= 27.0f && owner->GetModel()->GetMotionFrame(0) <= 29.0f;
        } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_WALL_SLASH) {
            return owner->GetModel()->GetMotionFrame(0) >= 22.0f && owner->GetModel()->GetMotionFrame(0) <= 28.0f;
        } else {
            return owner->GetModel()->GetMotionFrame(0) >= 16.0f && owner->GetModel()->GetMotionFrame(0) <= 18.0f;
        }
    }
    return 0;
}

float ControlAttackBase::GetHitEndFrame() {
    CharaTask* owner = mOwner;
    if (GetHitTimes() != 0) {
        return mHitTimes->mEnd[mHitTimes->mCount - 1];
    }
    if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_ATTACK ||
        owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_ATTACK_NEXT) {
        return 11.0f;
    } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_SWAP_ATTACK) {
        return 11.0f;
    } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_JUMP_ATTACK) {
        return 29.0f;
    } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_WALL_SLASH) {
        return 28.0f;
    } else {
        return 18.0f;
    }
}

int ControlAttackBase::IsAttackingFrame() const {
    CharaTask* owner = mOwner;
    if (mHitTimes != 0) {
        float frame = owner->GetModel()->GetMotionFrame(0);
        for (int i = 0; i < mHitTimes->mCount; i++) {
            if (mHitTimes->mStart[i] - 10.0f <= frame &&
                frame <= mHitTimes->mStart[i]) {
                return 1;
            }
        }
    } else {
        if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_ATTACK ||
            owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_ATTACK_NEXT) {
            return -1.0f <= owner->GetModel()->GetMotionFrame(0) && owner->GetModel()->GetMotionFrame(0) <= 9.0f;
        } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_SWAP_ATTACK) {
            return -1.0f <= owner->GetModel()->GetMotionFrame(0) && owner->GetModel()->GetMotionFrame(0) <= 9.0f;
        } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_JUMP_ATTACK) {
            return 17.0f <= owner->GetModel()->GetMotionFrame(0) && owner->GetModel()->GetMotionFrame(0) <= 27.0f;
        } else if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_WALL_SLASH) {
            return 12.0f <= owner->GetModel()->GetMotionFrame(0) && owner->GetModel()->GetMotionFrame(0) <= 22.0f;
        } else {
            return 6.0f <= owner->GetModel()->GetMotionFrame(0) && owner->GetModel()->GetMotionFrame(0) <= 16.0f;
        }
    }
    return 0;
}

int ControlAttackBase::GetHitIndex() {
    CharaTask* owner = mOwner;
    if (GetHitTimes() != 0) {
        float frame = owner->GetModel()->GetMotionFrame(0);
        for (int i = 0; i < GetHitTimes()->mCount; i++) {
            if (GetHitTimes()->mStart[i] <= frame && frame <= GetHitTimes()->mEnd[i]) {
                return i;
            }
        }
    }
    return 0;
}

int ControlAttackBase::GetHitNum() {
    if (GetHitTimes() != 0) {
        return mHitTimes->mCount;
    }
    return 1;
}

int ControlAttackBase::GetHitEffectNo() {
    if (GetHitTimes() != 0) {
        return mHitTimes->mHitEffectNos[GetHitIndex()];
    }
    return 0;
}

int ControlAttackBase::GetDamageMotionNo(int isKnockdown) {
    if (isKnockdown != 0) {
        if (GetHitTimes() != 0) {
            return mHitTimes->mKnockdownMotionNos[GetHitIndex()];
        }
        return -1;
    }
    if (GetHitTimes() != 0) {
        return mHitTimes->mDamageMotionNos[GetHitIndex()];
    }
    return -1;
}

float ControlAttackBase::GetMotionSpeed() const {
    const CharaStatus& status = mOwner->mStatus;
    int level = MIN(5, MAX(0, status.mBaseParam.mAgi / 100));
    const MotionRate& rate = sMotionRate[level];
    float speed = rate.mSpeed;
    if (status.CheckCondition(CharaStatus::COND_STONE)) {
        speed *= MAX(0.3f, 1.0f - mOwner->GetStoneTimeRate());
    }
    if (status.CheckCondition(CharaStatus::COND_BETOBETO)) {
        speed *= 0.5f;
    }
    speed *= status.GetMotionSpeedRate();
    if ((mOwner->mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        speed *= BattleTask::instance_->GetSpeedUpMotionRate();
    }
    if (SetConfig::instance_->GetController().mAttackType != SetConfig::ATTACK_TYPE_NORMAL &&
        MP::Manager2::instance_ != 0) {
        speed *= 0.85f;
    }
    return speed;
}

ControlAttack::ControlAttack(CharaTask* owner, const atn::Vector3& direction) : ControlAttackBase(owner, direction) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ATTACK);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, GetMotionSpeed());
    int motion = mOwner->GetBaseMotions(CharaTask::BASE_MOTION_ATTACK);
    if (mOwner->GetHide() != 0) {
        motion = mOwner->GetBaseMotions(CharaTask::BASE_MOTION_HIDE_ATTACK);
        mDirection = mOwner->GetDirection();
    } else {
        atn::Vector3 rotation(mOwner->GetRotation());
        atn::Vector3 ownerFront(mOwner->GetDirection());
        float dot = direction.Dot(ownerFront);
        float front = cosf((float)M_PI / 180.0f * 35.0f);
        float back = cosf((float)M_PI / 180.0f * 70.0f);
        if (model->GetMotion(MOTION_ID::CH_ATS00L) != 0) {
            if (dot > front) {
                int random = rand() % 2;
                int index = CharaTask::BASE_MOTION_ATTACK_2;
                if (random == 0) {
                    index = CharaTask::BASE_MOTION_ATTACK;
                }
                bool isManual = false;
                if (mOwner->IsPlayer() &&
                    SetConfig::instance_->GetController().mAttackType != SetConfig::ATTACK_TYPE_NORMAL) {
                    isManual = true;
                }
                int charaId = mOwner->GetCharaId();
                if (charaId == db::CHARA_ID_MP_ZANGURG || charaId == db::CHARA_ID_MP_BERITH) {
                    isManual = false;
                }
                bool isManualMotion = isManual && mOwner->mSubArms == 0;
                if (isManualMotion) {
                    motion = MOTION_ID::CH_ATS08_00;
                } else {
                    motion = mOwner->GetBaseMotions(index);
                }
            } else if (dot < -back) {
                float angle = atn::GetRotationFromDirection(direction).y;
                if (atn::NormalizeAngle(angle - rotation.y) > 0.0f) {
                    motion = MOTION_ID::CH_ATS00BL;
                } else {
                    motion = MOTION_ID::CH_ATS00BR;
                }
            } else {
                float angle = atn::GetRotationFromDirection(direction).y;
                if (atn::NormalizeAngle(angle - rotation.y) > 0.0f) {
                    motion = MOTION_ID::CH_ATS00L;
                } else {
                    motion = MOTION_ID::CH_ATS00R;
                }
            }
        }
    }
    model->SetMotion(0, motion, 0.0f, 0, 1, 0.2f, 1);
    model->SetMotionFrame(0, GetStartFrame());
    if (mOwner->IsPlayer()) {
        switch (mOwner->GetCharaId()) {
            case db::CHARA_ID_MP_ZANGURG: {
                int motionNo = model->GetMotionNo(0);
                if (motionNo == MOTION_ID::CH_ATS00 || motionNo == MOTION_ID::CH_ATS00_02) {
                    model->SetMotionFrame(0, 15.0f);
                }
                break;
            }
            case db::CHARA_ID_MP_BERITH: {
                int motionNo = model->GetMotionNo(0);
                if (motionNo == MOTION_ID::CH_ATS00 || motionNo == MOTION_ID::CH_ATS00_02) {
                    model->SetMotionFrame(0, 48.0f);
                }
                break;
            }
        }
    }
    BattleTask::instance_->PlayAttackMotionEfp(mOwner);
    SetHitTimes();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

int ControlAttack::Execute() {
    if (mOwner->mArmsNo < 0) {
        return 1;
    }
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    float speed = model.GetMotionSpeed(0);
    if (frame < 6.0f && 6.0f <= frame + speed) {
        atn::SE::Play(sSoundNames[rand() % 3], mOwner->GetPosition(), 1.0f, 0, -1);
    }
    float move = 0.0f;
    if (mOwner->IsPlayer() && SetConfig::instance_->GetController().mAttackType != SetConfig::ATTACK_TYPE_NORMAL &&
        (model.GetMotionNo(0) == MOTION_ID::CH_ATS08_00 || model.GetMotionNo(0) == MOTION_ID::CH_ATS08_01)) {
        if (model.GetMotionFrame(0) > 4.0f && model.GetMotionFrame(0) <= 16.0f) {
            move = 1.0f;
        } else if (model.GetMotionFrame(0) > model.GetMotionEndFrame(0) - 3.0f) {
            mOwner->mInertia = 0.0f;
        }
    }
    if (mOwner->IsPlayer() && mOwner->GetCharaId() == db::CHARA_ID_MP_ZANGURG &&
        (model.GetMotionNo(0) == MOTION_ID::CH_ATS00 || model.GetMotionNo(0) == MOTION_ID::CH_ATS00_02)) {
        if (model.GetMotionFrame(0) < 72.0f) {
            if (model.GetMotionFrame(0) > 50.0f) {
                move = 1.0f;
            } else {
                move = 0.65f;
            }
        }
    }
    if (IsHitFrame() != 0 && mHitStarted == 0) {
        mHitStarted = 1;
    }
    mOwner->ControlActionSub(move, atn::GetRotationFromDirection(mDirection), 1.0f, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    return 0;
}

ControlAttackNext::ControlAttackNext(CharaTask* owner, const atn::Vector3& direction)
    : ControlAttackBase(owner, direction) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ATTACK_NEXT);
    atn::Model& model = mOwner->mModel;
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    model.SetMotionSpeed(0, GetMotionSpeed());
    int motion = mOwner->mBaseMotions[CharaTask::BASE_MOTION_ATTACK];
    if (mOwner->GetHide() != 0) {
        motion = mOwner->mBaseMotions[CharaTask::BASE_MOTION_HIDE_ATTACK];
    } else {
        atn::Vector3 rotation(mOwner->GetRotation());
        atn::Vector3 ownerFront(mOwner->GetDirection());
        float dot = direction.Dot(ownerFront);
        float front = cosf((float)M_PI / 180.0f * 35.0f);
        float back = cosf((float)M_PI / 180.0f * 70.0f);
        bool isManual = mOwner->IsPlayer() && !SetConfig::instance_->IsAutoAttack();
        if (mOwner->GetCharaId() == db::CHARA_ID_MP_ZANGURG || mOwner->GetCharaId() == db::CHARA_ID_MP_BERITH) {
            isManual = false;
        }
        if (model.GetMotion(MOTION_ID::CH_ATS00L) != 0) {
            if (dot > front) {
                int motionNo = model.GetMotionNo(0);
                if (motionNo == mOwner->mBaseMotions[CharaTask::BASE_MOTION_ATTACK] ||
                    motionNo == MOTION_ID::CH_ATS08_00) {
                    bool isManualMotion = isManual && mOwner->mSubArms == 0;
                    if (isManualMotion) {
                        motion = MOTION_ID::CH_ATS08_01;
                    } else {
                        motion = mOwner->mBaseMotions[CharaTask::BASE_MOTION_ATTACK_2];
                    }
                } else {
                    bool isManualMotion = isManual && mOwner->mSubArms == 0;
                    motion = MOTION_ID::CH_ATS08_00;
                    if (!isManualMotion) {
                        motion = mOwner->mBaseMotions[CharaTask::BASE_MOTION_ATTACK];
                    }
                }
            } else if (dot < -back) {
                float angle = atn::GetRotationFromDirection(direction).y;
                if (atn::NormalizeAngle(angle - rotation.y) > 0.0f) {
                    motion = MOTION_ID::CH_ATS00BL;
                } else {
                    motion = MOTION_ID::CH_ATS00BR;
                }
            } else {
                float angle = atn::GetRotationFromDirection(direction).y;
                if (atn::NormalizeAngle(angle - rotation.y) > 0.0f) {
                    motion = MOTION_ID::CH_ATS00L;
                } else {
                    motion = MOTION_ID::CH_ATS00R;
                }
            }
        }
    }
    model.SetMotion(0, motion, 0.0f, 0, 1, 0.2f, 1);
    model.SetMotionFrame(0, GetStartFrame());
    if (mOwner->IsPlayer()) {
        switch (mOwner->mCharaId) {
            case db::CHARA_ID_MP_ZANGURG:
                if (model.GetMotionNo(0) == MOTION_ID::CH_ATS00 || model.GetMotionNo(0) == MOTION_ID::CH_ATS00_02) {
                    model.SetMotionFrame(0, 15.0f);
                }
                break;
            case db::CHARA_ID_MP_BERITH:
                if (model.GetMotionNo(0) == MOTION_ID::CH_ATS00 || model.GetMotionNo(0) == MOTION_ID::CH_ATS00_02) {
                    model.SetMotionFrame(0, 48.0f);
                }
                break;
        }
    }
    BattleTask::instance_->PlayAttackMotionEfp(mOwner);
    SetHitTimes();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

int ControlAttackNext::Execute() {
    if (mOwner->mArmsNo < 0) {
        return 1;
    }
    atn::Model& model = *mOwner->GetModel();
    float frame = model.GetMotionFrame(0);
    float speed = model.GetMotionSpeed(0);
    if (frame < 6.0f && 6.0f <= frame + speed) {
        atn::SE::Play(sSoundNames[rand() % 3], mOwner->GetPosition(), 1.0f, 0, -1);
    }
    float move = 0.0f;
    if (mOwner->IsPlayer() && SetConfig::instance_->GetController().mAttackType != SetConfig::ATTACK_TYPE_NORMAL &&
        (model.GetMotionNo(0) == MOTION_ID::CH_ATS08_00 || model.GetMotionNo(0) == MOTION_ID::CH_ATS08_01)) {
        if (model.GetMotionFrame(0) > 4.0f && model.GetMotionFrame(0) <= 16.0f) {
            move = 1.0f;
        } else if (model.GetMotionFrame(0) > model.GetMotionEndFrame(0) - 3.0f) {
            mOwner->mInertia = 0.0f;
        }
    }
    if (mOwner->IsPlayer() && mOwner->GetCharaId() == db::CHARA_ID_MP_ZANGURG &&
        (model.GetMotionNo(0) == MOTION_ID::CH_ATS00 || model.GetMotionNo(0) == MOTION_ID::CH_ATS00_02)) {
        if (model.GetMotionFrame(0) < 72.0f) {
            if (model.GetMotionFrame(0) > 50.0f) {
                move = 1.0f;
            } else {
                move = 0.65f;
            }
        }
    }
    if (IsHitFrame() != 0 && mHitStarted == 0) {
        mHitStarted = 1;
    }
    mOwner->ControlActionSub(move, atn::GetRotationFromDirection(mDirection), 1.0f, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    return 0;
}

ControlAttackSetup::ControlAttackSetup(CharaTask* owner, int time) : ControlBase(owner), mTimer((float)time) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ATTACK_SETUP);
    atn::Model* model = mOwner->GetModel();
    const CharaStatus* status = mOwner->GetStatus();
    float speed = 1.0f;
    if (status->CheckCondition(CharaStatus::COND_STONE)) {
        speed *= MAX(0.3f, 1.0f - mOwner->GetStoneTimeRate());
    }
    if (status->CheckCondition(CharaStatus::COND_BETOBETO)) {
        speed *= 0.5f;
    }
    speed *= status->GetMotionSpeedRate();
    if ((mOwner->GetStatus()->mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        speed *= BattleTask::instance_->GetSpeedUpMotionRate();
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, speed);
    model->SetMotion(0, MOTION_ID::CH_SKS01A, 0.0f, 0, 0, 0.1f, 1);
}

int ControlAttackSetup::Execute() {
    float step = atn::RenderConfig::instance_->GetFrameStep();
    mTimer = mTimer - step;
    CharaTask* owner = mOwner;
    atn::Model* model = owner->GetModel();
    if (owner->GetModel()->GetMotionFrame(0) > model->GetMotionEndFrame(0)) {
        model->SetMotion(0, MOTION_ID::CH_SKS01B, 0.0f, 1, 0, 0.1f, 1);
    }
    return 0;
}

ControlDashAttack::ControlDashAttack(CharaTask* owner, const atn::Vector3& target)
    : ControlAttackBase(owner, owner->GetDirection()), mTargetPosition(target) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_DASH_ATTACK);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, mOwner->GetBaseMotions(CharaTask::BASE_MOTION_DASH_ATTACK), 0.0f, 0, 0, 0.1f, 1);
    mStartPosition = mOwner->GetPosition();
    mDirection = (mTargetPosition - mStartPosition).GetNormalize();
    SetHitTimes();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

int ControlDashAttack::Execute() {
    atn::Model* model = mOwner->GetModel();
    float move = 0.0f;
    float speed = 1.0f;
    if ((mOwner->GetPosition() - mTargetPosition).GetLength() >= mOwner->GetStatus()->mBaseParam.mRange - 5.0f &&
        model->GetMotionFrame(0) < 23.0f) {
        move = 1.0f;
        speed *= 1.5f;
    }
    if (IsHitFrame() != 0 && mHitStarted == 0) {
        mHitStarted = 1;
    }
    mOwner->ControlActionSub(move, atn::GetRotationFromDirection(mDirection), speed, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    return 0;
}

ControlJumpAttack::ControlJumpAttack(CharaTask* owner, const atn::Vector3& target, const atn::Vector3& move)
    : ControlAttackBase(owner, owner->GetDirection()), mTargetPosition(target), mJumpMove(move) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_JUMP_ATTACK);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, mOwner->GetBaseMotions(CharaTask::BASE_MOTION_VAULT_ATTACK), 0.0f, 0, 0, 0.1f, 1);
    mStartPosition = mOwner->GetPosition();
    mDirection = (target - mStartPosition).GetNormalize();
    SetHitTimes();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

int ControlJumpAttack::Execute() {
    atn::Model* model = mOwner->GetModel();
    float move = 0.0f;
    float speed = 1.0f;
    if (model->GetMotionFrame(0) <= 9.0f) {
        atn::Vector3 position(mOwner->GetPosition());
        position.y += 1.0f;
        position.x += mJumpMove.x / 9.0f;
        position.z += mJumpMove.z / 9.0f;
        mOwner->SetPosition(position);
        return 0;
    }
    if (model->GetMotionFrame(0) < 25.0f) {
        move = 1.0f;
        speed *= 1.5f;
    }
    if (IsHitFrame() != 0 && mHitStarted == 0) {
        mHitStarted = 1;
    }
    mOwner->ControlActionSub(move, atn::GetRotationFromDirection(mDirection), speed, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    return 0;
}

atn::Vector3 ControlJumpAttack::GetPosition() const {
    CharaTask* owner = mOwner;
    atn::Vector3 position(owner->GetPosition());
    float frame = owner->GetModel()->GetMotionFrame(0);
    if (frame <= 20.0f) {
        position.y = mStartPosition.y;
    } else if (frame <= 30.0f) {
        position.y = owner->GetPosition().y + (30.0f - frame) / 10.0f * (mStartPosition.y - owner->GetPosition().y);
    }
    return position;
}

ControlJumpAttack2::ControlJumpAttack2(CharaTask* owner, const atn::Vector3& target, const atn::Vector3& move)
    : ControlAttackBase(owner, owner->GetDirection()), mTargetPosition(target), mJumpMove(move) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_JUMP_ATTACK);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_ATS01, 0.0f, 0, 0, 0.1f, 1);
    mStartPosition = mOwner->GetPosition();
    mDirection = (target - mStartPosition).GetNormalize();
    SetHitTimes();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

int ControlJumpAttack2::Execute() {
    atn::Model* model = mOwner->GetModel();
    float move = 0.0f;
    float speed = 1.0f;
    if (model->GetMotionFrame(0) <= 9.0f) {
        atn::Vector3 position(mOwner->GetPosition());
        position.y += 1.0f;
        position.x += mJumpMove.x / 5.0f;
        position.z += mJumpMove.z / 5.0f;
        mOwner->SetPosition(position);
        return 0;
    }
    if (model->GetMotionFrame(0) <= 15.0f) {
        atn::Vector3 position(mOwner->GetPosition());
        position.x += mJumpMove.x / 5.0f;
        position.z += mJumpMove.z / 5.0f;
        mOwner->SetPosition(position);
        return 0;
    }
    if (model->GetMotionFrame(0) < 31.0f) {
        move = 1.0f;
        speed *= 1.7f;
    }
    if (IsHitFrame() != 0 && mHitStarted == 0) {
        mHitStarted = 1;
    }
    mOwner->ControlActionSub(move, atn::GetRotationFromDirection(mDirection), speed, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    return 0;
}

atn::Vector3 ControlJumpAttack2::GetPosition() const {
    CharaTask* owner = mOwner;
    atn::Vector3 position(owner->GetPosition());
    float frame = owner->GetModel()->GetMotionFrame(0);
    if (frame <= 20.0f) {
        position.y = mStartPosition.y;
    } else if (frame <= 30.0f) {
        position.y = owner->GetPosition().y + (30.0f - frame) / 10.0f * (mStartPosition.y - owner->GetPosition().y);
    }
    return position;
}

ControlMultiAttack::ControlMultiAttack(CharaTask* owner, const atn::Vector3& direction)
    : ControlAttackBase(owner, direction) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MULTI_ATTACK);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_ATS07, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, GetMotionSpeed());
    model->SetMotionFrame(0, GetStartFrame());
    BattleTask::instance_->PlayAttackMotionEfp(mOwner);
    SetHitTimes();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

int ControlMultiAttack::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (MP::Manager2::instance_ == 0 && mOwner->IsPlayer()) {
        if (model->GetMotionFrame(0) >= 11.0f && model->GetMotionFrame(0) <= 16.0f) {
            atn::RenderConfig::instance_->SetFrameStep(0.5f);
        } else {
            atn::RenderConfig::instance_->SetFrameStep(1.0f);
        }
    }
    mOwner->ControlActionSub(0.0f, atn::GetRotationFromDirection(mDirection), 1.0f, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    return 0;
}

void ControlMultiAttack::Cancel() { atn::RenderConfig::instance_->SetFrameStep(1.0f); }

ControlSideWallAttack::ControlSideWallAttack(CharaTask* owner, const atn::Vector3& direction)
    : ControlAttackBase(owner, direction) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MULTI_ATTACK);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_ATA07, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, GetMotionSpeed());
    model->SetMotionFrame(0, GetStartFrame());
    SetHitTimes();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

int ControlSideWallAttack::Execute() {
    atn::Model* model = mOwner->GetModel();
    bool isMoving = 4.0f <= model->GetMotionFrame(0) && model->GetMotionFrame(0) < 13.0f;
    float move = isMoving ? 1.0f : 0.0f;
    mOwner->ControlActionSub(move, atn::GetRotationFromDirection(mDirection), 0.6f, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    return 0;
}

ControlGuardCounter::ControlGuardCounter(CharaTask* owner, const atn::Vector3& direction)
    : ControlAttackBase(owner, owner->GetDirection()), mGuarded(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_GUARD_COUNTER);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SKA06, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, GetMotionSpeed());
    mOwner->StopMove();
    if (direction.GetSquareLength() > 0.0001f) {
        mDirection = (-direction).GetNormalize();
    } else {
        mDirection = mOwner->GetDirection();
    }
    SetHitTimes();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_ATTACK_1, 0, 1.0f, 10.0f);
    }
    atn::SE::Play(sSoundNames[3], mOwner->GetPosition(), 1.0f, 0, -1);
}

int ControlGuardCounter::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    bool isMoving = model->GetMotionFrame(0) >= 15.0f && model->GetMotionFrame(0) <= 30.0f;
    float speed = isMoving ? 0.2f : 0.0f;
    mOwner->ControlActionSub(1.0f, atn::GetRotationFromDirection(mDirection), speed, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    if (model->GetMotionFrame(0) >= 12.0f) {
        if (mGuarded == 0) {
            result = 1;
        } else if (MP::Manager2::instance_ == 0 && mOwner->IsPlayer()) {
            if (model->GetMotionFrame(0) >= 18.0f) {
                atn::RenderConfig::instance_->SetFrameStep(1.0f);
            } else {
                atn::RenderConfig::instance_->SetFrameStep(0.5f);
            }
        }
    }
    if (IsHitFrame() != 0 && mHitStarted == 0) {
        mHitStarted = 1;
    }
    return result;
}

void ControlGuardCounter::Cancel() { atn::RenderConfig::instance_->SetFrameStep(1.0f); }

ControlHitBackBullet::ControlHitBackBullet(CharaTask* owner, const atn::Vector3& direction, HomingBullet* bullet)
    : ControlAttackBase(owner, direction) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_HIT_BACK_BULLET);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SKA06, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, GetMotionSpeed());
    model->SetMotionFrame(0, 5.0f);
    mOwner->StopMove();
    mOwner->SetRotation(atn::Vector3(0.0f, atn::GetRotationFromDirection(direction).y, 0.0f));
    SetHitTimes();
    if (!mBullets.full()) {
        mBullets.push_back(bullet);
    }
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_ATTACK_1, 0, 1.0f, 10.0f);
    }
    atn::SE::Play(sSoundNames[4], mOwner->GetPosition(), 1.0f, 0, -1);
}

int ControlHitBackBullet::Execute() {
    int result = 0;
    atn::Model& model = *mOwner->GetModel();
    if (IsHitFrame() != 0) {
        atn::Vector3 forward(mOwner->GetDirection());
        for (unsigned int i = 0; i < mBullets.size(); i++) {
            CharaTask* target = mBullets[i]->GetOwner();
            atn::Vector3 center((target->GetColliCapsule()->GetStart() + target->GetColliCapsule()->GetEnd()) * 0.5f);
            atn::Vector3 direction(center - mBullets[i]->GetPosition());
            direction.Normalize();
            mBullets[i]->HitBack(direction, mOwner, target);
            if (mBullets[i]->GetParam().mSkill != 0) {
                const char* name = GetShotSe(mBullets[i]->GetParam().mSkill->mEffectId);
                if (name != 0) {
                    atn::SE::Play(name, mBullets[i]->GetPosition(), 1.0f, 0, -1);
                }
            }
        }
        mBullets.clear();
        if (mHitStarted == 0) {
            mHitStarted = 1;
        }
    }
    if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
        result = 1;
    }
    return result;
}

void ControlHitBackBullet::Cancel() {
    for (unsigned int i = 0; i < mBullets.size(); i++) {
        mBullets[i]->End(1, 0);
    }
}

ControlSwapAttack::ControlSwapAttack(CharaTask* owner, CharaTask* target)
    : ControlAttackBase(owner, owner->GetDirection()), mTarget(target) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_SWAP_ATTACK);
    atn::Model* model = mOwner->GetModel();
    model->SetMotion(0, MOTION_ID::CH_SKA06, 0.0f, 0, 0, 0.1f, 1);
    SetHitTimes();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_IOS03, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mOwner->StopMove();
    mDirection = mTarget->GetPosition() - mOwner->GetPosition();
    mDirection.y = 0.0f;
    mDirection.Normalize();
    mTime = 0.0f;
    mStartPosition = mOwner->GetPosition();
    mTurnStartRotation = mOwner->GetRotation();
    mOwner->mVelocity = mDirection * 2.0f;
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

int ControlSwapAttack::Execute() {
    atn::Model* model = mOwner->GetModel();
    mTime += atn::RenderConfig::instance_->GetFrameStep();
    float speed = 1.0f;
    float move = mTime < 20.0f ? 1.0f : 0.0f;
    atn::Vector3 goalRotation(atn::GetRotationFromDirection(mDirection));
    if (mTime >= 23.0f && model->GetMotionNo(0) != MOTION_ID::CH_SKA06) {
        model->SetMotion(0, MOTION_ID::CH_SKA06, 0.0f, 0, 1, 0.05f, 1);
        model->SetMotionFrame(0, 14.0f);
    }
    if (!(model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 1.0f)) {
        atn::Vector3 position(mOwner->GetPosition());
        atn::Vector3 rotation(mOwner->GetRotation());
        atn::Vector3 velocity(mOwner->mVelocity);
        atn::Vector3 oldRotation(rotation);
        if (mTime <= 19.0f) {
            position.y += 0.47368422f;
            velocity.y = 0.0f;
        } else {
            rotation = goalRotation;
        }
        atn::Vector3 way(mTarget->GetPosition() - mStartPosition);
        way.y = 0.0f;
        if (mTime < 15.0f) {
            mOwner->SetPosition(position + way / 15.0f);
        } else {
            mOwner->SetPosition(position);
            mOwner->SetRotation(rotation);
            mOwner->mVelocity = velocity;
            mOwner->MoveWithTurn(speed, goalRotation, move * mOwner->mMoveSpeed, 1);
        }
        if (mTime > 15.0f) {
            rotation = mTurnStartRotation;
            float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(-mDirection).y - mTurnStartRotation.y);
            rotation.y += angle * MIN(1.0f, (mTime - 15.0f) / 15.0f);
            mOwner->SetRotation(rotation);
        } else {
            mTurnStartRotation = mOwner->GetRotation();
        }
        return 0;
    }
    return 1;
}

void ControlSwapAttack::Cancel() {}

ControlAttackLastOne::ControlAttackLastOne(CharaTask* owner, const atn::Vector3& direction, CharaTask* target, int kind,
                                           const db::Skill* skill)
    : ControlAttackBase(owner, direction),
      mBgmLowered(false),
      mBgmRestored(false),
      mHitCount(0),
      mKind(kind),
      mNextSkill(skill),
      mTarget(target) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ATTACK_LAST_ONE);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    switch (mKind) {
        case 9:
            model->SetMotion(0, MOTION_ID::CH_ATS09_00, 0.0f, 0, 1, 0.1f, 1);
            break;
        case 10:
        case 12:
            model->SetMotion(0, MOTION_ID::CH_ATS09_01, 0.0f, 0, 1, 0.1f, 1);
            break;
        case CharaTask::ATTACKED_SPECIAL_THROWN_AWAY:
            model->SetMotion(0, MOTION_ID::CH_ATS09_02, 0.0f, 0, 1, 0.1f, 1);
            break;
    }
    BattleTask::instance_->PlayAttackMotionEfp(mOwner);
    SetHitTimes();
    mHitId = BattleTask::instance_->GetHitId();
    mHitNo = 0;
    mOwner->SetSkill(db::GetSkill(db::SKILL_ID_FINISHING_LAUNCH));
}

int ControlAttackLastOne::Execute() {
    atn::Model* model = mOwner->GetModel();
    float move = 0.0f;
    float speed = 1.0f;
    int result = 0;
    float frame = model->GetMotionFrame(0);
    if (frame >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    if (frame >= 28.0f) {
        if (mOwner->IsPlayer() && MP::Manager2::instance_ == 0) {
            float step = MIN(1.0f, 0.2f + atn::RenderConfig::instance_->GetFrameStep());
            atn::RenderConfig::instance_->SetFrameStep(step);
        }
        if (mBgmLowered && !mBgmRestored) {
            mBgmRestored = true;
            if (mOwner->IsPlayer() && GameBgm::instance_ != 0) {
                GameBgm::instance_->SetVolume(GameBgm::instance_->mPreviousVolume, 30);
            }
        }
    } else if (frame >= 23.0f) {
        if (mOwner->IsPlayer() && MP::Manager2::instance_ == 0) {
            float step = MAX(0.2f, atn::RenderConfig::instance_->GetFrameStep() - 0.2f);
            atn::RenderConfig::instance_->SetFrameStep(step);
        }
        if (!mBgmLowered) {
            mBgmLowered = true;
            if (mOwner->IsPlayer() && GameBgm::instance_ != 0) {
                GameBgm::instance_->SetVolume(0.4f, 10);
            }
        }
    } else if (frame >= 9.0f) {
        move = 0.7f;
    }
    if (IsHitFrame() != 0) {
        if (mHitNo < GetHitIndex()) {
            mHitId = BattleTask::instance_->GetHitId();
            mHitNo = GetHitIndex();
        }
        if (mHitStarted == 0) {
            mHitStarted = 1;
            if (mHitCount == 0) {
                atn::SE::Play(sSoundNames[5], 1.0f, 0, -1);
            } else {
                atn::SE::Play(sSoundNames[6], 1.0f, 0, -1);
            }
            mHitCount++;
        }
    } else if (mHitStarted != 0) {
        mOwner->SetSkill(mNextSkill);
        mHitStarted = 0;
        if (mHitCount == 1 && GameVoice::instance_ != 0) {
            GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_ATTACK_1, 0, 1.0f, 10.0f);
        }
    }
    if (mKind == CharaTask::ATTACKED_SPECIAL_THROWN_AWAY && model->GetMotionFrame(0) < 100.0f) {
        move = 0.7f;
        speed = 0.15f;
    }
    atn::Vector3 direction(mDirection);
    if (mTarget != 0) {
        direction = mTarget->GetPosition() - mOwner->GetPosition();
        direction.Normalize();
    }
    mOwner->ControlActionSub(move, atn::GetRotationFromDirection(direction), speed, 0);
    mOwner->SetTwist(0.0f, 0.0f);
    return result;
}

void ControlAttackLastOne::Cancel() {
    atn::RenderConfig::instance_->SetFrameStep(1.0f);
    if (mBgmLowered && !mBgmRestored && GameBgm::instance_ != 0) {
        GameBgm::instance_->SetVolume(GameBgm::instance_->mPreviousVolume, 30);
    }
}

}  // namespace chr
