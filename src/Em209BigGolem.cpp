#include "Em209BigGolem.h"

#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"

Em209BigGolem::Em209BigGolem(atn::Task* parent, const gs::NpcSetPoint* point) : Em209SmallGolem(parent, point) {
    mAttackSkill = db::SKILL_ID_BIG_GOLEM_SWEEP;
    mNeedleSkill = db::SKILL_ID_BIG_GOLEM_SPEAR_THROW;
    mAttackDistance = 40.0f;
    mCanRevive = true;
}

Em209BigGolem::~Em209BigGolem() {}

void Em209BigGolem::Damaged(AttackInfo& info, int unused) {
    ApplyDamage(info);
    DamagedSub(info);
}

void Em209BigGolem::DamagedSub(AttackInfo& info) {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
        mActionMode = ACTION_MODE_NORMAL;
    }
    if (IsDead()) {
        StartDead();
    }
}

void Em209BigGolem::UpdateCollision() {
    float radius = mCollisionRadius;
    mColliSphere.mRadius = radius / 2.0f;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start;
    atn::Vector3 end;
    start = mPosition + mColliOffset;
    start.y += 0.8f * radius;
    end = mModel.GetNodeMatrix("spine1")->GetTranslation();
    mColliCapsule.Set(start, end, radius);
}

void Em209BigGolem::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (!mCanRevive) {
            if (mDeadTime > 0) {
                if (mDeadTime == 30) {
                    AddDefeatExp();
                } else if (mDeadTime == 15) {
                    atn::EffectManager::instance_->PlayEfp(mUc058Efp, &mModel, 1.0f);
                    StopModelEfp(1);
                }
                mDeadTime--;
            } else {
                mDeadDone = 1;
                Deactivate();
                NotifyDefeat();
            }
        }
    } else {
        mReviveTime = 60;
    }
}

