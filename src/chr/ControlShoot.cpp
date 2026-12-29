#include "chr/ControlShoot.h"

#include "CrossbowMenuTask.h"
#include "GameTask.h"
#include "MP/Manager2.h"
#include "atn/MatrixUtil.h"
#include "chr/ControlExtern.h"
#include "revolution/mtx.h"

namespace chr {

ControlShoot::ControlShoot(CharaTask* owner, int skillId, const atn::Vector3& position, const atn::Vector3& direction)
    : ControlBase(owner), mSkill(db::GetSkill(skillId)), mPosition(position), mDirection(direction), mUnk28(1) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_SHOOT);
    atn::Model* model = mOwner->GetModel();
    int pushBack = mSkill != 0 ? (mSkill->mFlags & db::Skill::FLAG_POWERFUL) != 0 : 0;
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    mPrevMotionNo = model->GetMotionNo(0);
    switch (mPrevMotionNo) {
    case 0x25:
    case 0x26:
        model->SetMotion(0, mPrevMotionNo == MOTION_ID::CH_CRG00 ? MOTION_ID::CH_ATG00_C : MOTION_ID::CH_ATG01_C,
                         1.0f, 0, 1, 0.1f, 1);
        if (pushBack) {
            atn::Vector3 push(0.0f, 0.0f, -2.0f);
            atn::Matrix3x4 matrix = atn::RotMatrix('y', mOwner->GetRotation().y);
            push.Transform(matrix);
            mOwner->SetPushVelocity(push);
        }
        break;
    case 0x1A9:
        model->SetMotion(0, MOTION_ID::CH_ATG00_HL, 1.0f, 0, 1, 0.1f, 1);
        break;
    case 0x1AA:
        model->SetMotion(0, MOTION_ID::CH_ATG00_HR, 1.0f, 0, 1, 0.1f, 1);
        break;
    case 0x189:
        model->SetMotion(0, MOTION_ID::CH_ATG00_HCL, 1.0f, 0, 1, 0.1f, 1);
        break;
    case 0x18A:
        model->SetMotion(0, MOTION_ID::CH_ATG00_HCR, 1.0f, 0, 1, 0.1f, 1);
        break;
    case 0x18B:
        model->SetMotion(0, MOTION_ID::CH_ATG00_HCUL, 1.0f, 0, 1, 0.1f, 1);
        break;
    case 0x18C:
        model->SetMotion(0, MOTION_ID::CH_ATG00_HCUR, 1.0f, 0, 1, 0.1f, 1);
        break;
    default:
        model->SetMotion(0, MOTION_ID::CH_ATG00_C, 1.0f, 0, 1, 0.1f, 1);
        break;
    }
    int scaleSpeed = 1;
    if (mOwner->GetCrouch() != 0) {
        switch (mOwner->mCharaId) {
        case db::CHARA_ID_MP_ZANGURG:
            model->SetMotion(0, MOTION_ID::CH_CRG00, 1.0f, 0, 1, 0.1f, 1);
            scaleSpeed = 0;
            model->SetMotionFrame(0, 50.0f);
            model->SetMotionSpeed(0, 1.0f);
            break;
        case db::CHARA_ID_MP_BERITH:
            model->SetMotion(0, MOTION_ID::CH_CRG00, 1.0f, 0, 1, 0.1f, 1);
            scaleSpeed = 0;
            model->SetMotionFrame(0, 34.0f);
            model->SetMotionSpeed(0, 1.0f);
            break;
        }
    }
    if (mSkill->mId >= db::SKILL_ID_FIREWORK_ARROW_1 && mSkill->mId <= db::SKILL_ID_FIREWORK_ARROW_3) {
        BattleTask::instance_->Throw(mOwner, mSkill, mPosition, mDirection, 0, Bullet::FLAG_BOUNCED | Bullet::FLAG_RISE,
                                     0, 0.0f, 1.0f);
        GameTask* game = GameTask::instance_;
        game->SetGlobalFlag(GLOBAL_FLAG_FIREWORK_NUM, game->GetGlobalFlag(GLOBAL_FLAG_FIREWORK_NUM) + 1, 0);
    } else if (mSkill->mId == db::SKILL_ID_CHARM_ARROW) {
        BattleTask::instance_->Throw(mOwner, mSkill, mPosition, mDirection, 0, Bullet::FLAG_CLEAR_EFFECT, 0, 0.0f,
                                     1.0f);
    } else if (mOwner->mCharaId == db::CHARA_ID_MP_BERITH) {
        BattleTask::instance_->Throw(mOwner, mSkill, mPosition, mDirection, 0, 0, 0, 0.0f, 1.0f);
        {
            atn::Matrix3x4 matrix = atn::RotMatrix('y', 0.15f * M_PI);
            atn::Vector3 direction(mDirection);
            direction.Transform(matrix);
            BattleTask::instance_->Throw(mOwner, mSkill, mPosition, direction, 0, 0, 0, 0.0f, 1.0f);
        }
        {
            atn::Matrix3x4 matrix = atn::RotMatrix('y', -0.15f * M_PI);
            atn::Vector3 direction(mDirection);
            direction.Transform(matrix);
            BattleTask::instance_->Throw(mOwner, mSkill, mPosition, direction, 0, 0, 0, 0.0f, 1.0f);
        }
    } else {
        BattleTask::instance_->Throw(mOwner, mSkill, mPosition, mDirection, 0, 0, 0, 0.0f, 1.0f);
    }
    CharaStatus* status = mOwner->GetStatus();
    int agility = status->mBaseParam.mAgi;
    if (MP::Manager2::instance_ != 0) {
        agility -= 100;
    }
    float rate = MAX(0.0f, MIN(1.0f, 1.0f - 0.001f * agility));
    float speed = 1.0f;
    if (scaleSpeed) {
        if (MP::Manager2::instance_ != 0) {
            speed = atn::Lerp(1.0f, 1.3f, 1.0f - rate);
        } else {
            speed = atn::Lerp(1.0f, 1.5f, 1.0f - rate);
        }
    }
    if (status->CalcBuffSPTotal(db::wp::SP_TYPE_SPEEDSHOT, -1) > 0) {
        speed *= mOwner->GetStatus()->CalcBuffSPTotal(db::wp::SP_TYPE_SPEEDSHOT, -1) / 10.0f;
    }
    model->SetMotionSpeed(0, speed);
    int wait = MAX(0, (int)(mSkill->mEffect.mInterval * rate));
    if (mOwner->IsPlayer()) {
        wait = MIN(40, wait);
    }
    if (mOwner->GetStatus()->CalcBuffSPTotal(db::wp::SP_TYPE_SPEEDSHOT, -1) > 0) {
        wait = wait / (mOwner->GetStatus()->CalcBuffSPTotal(db::wp::SP_TYPE_SPEEDSHOT, -1) / 10.0f);
    }
    CharaTask* chara = mOwner;
    chara->mShootWait = chara->mShootWaitMax = wait;
    mOwner->mHasChanted = 0;
    if (mOwner->IsPlayer()) {
        CrossbowMenuTask::instance_->UseSelectedArrow();
    }
    mOwner->mReloadTime = 0;
    mOwner->mShootCount = mSkill->mEffect.mBulletNum + mOwner->GetShootCount();
    if (mOwner->mShootCount >= mOwner->GetStatus()->mBaseParam.mShotMax) {
        mOwner->mReloadTime = rate * mOwner->GetStatus()->mBaseParam.mReloadTime;
        mOwner->mShootCount = 0;
    }
    if (pushBack && mOwner->IsPlayer() && GameTask::instance_ != 0) {
        GameTask::instance_->SetShake(2, 0.0f, 1.0f);
    }
}

int ControlShoot::Execute() {
    atn::Model* model = mOwner->GetModel();
    int motionNo = model->GetMotionNo(0);
    if (motionNo == MOTION_ID::CH_ATG00_C || motionNo == MOTION_ID::CH_ATG01_C) {
        mOwner->ControlActionSub(0.0f, mOwner->GetRotation(), 1.0f, 0);
    }
    int finished = model->GetMotionFrame(0) >= model->GetMotionEndFrame(0);
    if (mOwner->GetCharaId() == db::CHARA_ID_MP_ZANGURG && mOwner->GetCrouch() != 0) {
        finished = model->GetMotionFrame(0) >= 60.0f;
    }
    if (finished) {
        model->SetMotion(0, mPrevMotionNo, 0.0f, 0, 0, 0.1f, 1);
        if (mOwner->GetCrouch() != 0) {
            switch (mOwner->GetCharaId()) {
            case db::CHARA_ID_MP_ZANGURG:
                model->SetMotionFrame(0, 50.0f);
                model->SetMotionSpeed(0, 0.0f);
                break;
            case db::CHARA_ID_MP_BERITH:
                model->SetMotionFrame(0, 34.0f);
                model->SetMotionSpeed(0, 0.0f);
                break;
            }
        }
        return 1;
    }
    return 0;
}

}  // namespace chr
