#include "chr/ControlCdn.h"

#include <boost/bind.hpp>

#include "BattleTask.h"
#include "Config.h"
#include "GameTextList.h"
#include "MemoryTag.h"
#include "TownTask.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlDamage.h"
#include "db/CharaParam.h"
#include "revolution/mtx.h"

namespace chr {

// Durations of the dizzy state. Set from integers: the compiler then keeps them as variables, as the game does
// (0x80881F68). The names are descriptive.
static const float PIYO_TIME = 150;
static const float PIYO_TIME_LONG = 450;

ControlCdnStone::ControlCdnStone(CharaTask* owner, int noTimer)
    : ControlBase(owner), mOffset(0.0f, 0.0f, 0.0f), mNoTimer(noTimer) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_STONE);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_STONE);
    mOwner->GetStatus()->SetCondition(CharaStatus::COND_STONE, 0);
    mOwner->mStoneTime = 0;
    mOwner->SetGuard(0);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->IsHidingAtSide()) {
        mOwner->EndHideSide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    mOwner->EndAttractHate(1);
    atn::Matrix3x4 matrix = atn::RotMatrix('y', mOwner->GetRotation().y - 1.5707964f);
    atn::Vector3 direction;
    direction = atn::Vector3(0.0f, 0.0f, 0.25f);
    direction.Transform(matrix);
    mShake = direction;
    mShake.y = 0.0f;
    mOwner->GetModel()->SetMotionSpeed(0, 0.0f);
    mTimer = 450;
    if (noTimer == 0) {
        atn::SE::Play("SE_BTCOM_071", mOwner->GetPosition(), 1.0f, 0, -1);
    }
}

int ControlCdnStone::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (mOwner->IsPlayer()) {
        if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE)) {
            mTimer -= 14;
            if (mShake.y <= 0.0f) {
                atn::Matrix3x4 matrix = atn::RotMatrix('y', (float)M_PI);
                mShake.Transform(matrix);
                mShake.y = 6.0f;
                BattleTask::instance_->PlayStoneEfp(model, model);
            }
        }
        if (mShake.y > 0.0f) {
            mShake.y -= 1.0f;
            float rate;
            if (mShake.y > 3.0f) {
                rate = (3.0f - mShake.y) / 3.0f;
            } else {
                rate = mShake.y / 3.0f;
            }
            mOffset.x = mShake.x * rate;
            mOffset.y = 0.0f;
            mOffset.z = mShake.z * rate;
        } else {
            mOffset = atn::Vector3(0.0f, 0.0f, 0.0f);
        }
        mOwner->mStoneOffset = mOffset;
    }
    if (!mOwner->IsEnemy() ||
        !mOwner->IsUntargetable()) {
        mOwner->MoveWithTurn(0.0f, mOwner->GetRotation(), 1.0f, 0);
        if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            return 1;
        }
    }
    if (mNoTimer == 0) {
        mTimer--;
    }
    if (mTimer <= 0) {
        return 1;
    }
    return 0;
}

boost::function<void()> ControlCdnStone::GetNextFunc() const {
    if (mOwner != 0 && mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        mOwner->SetDead();
        atn::Vector3 direction(0.0f, 0.0f, -0.01f);
        atn::Matrix3x4 matrix = atn::RotMatrix('y', mOwner->GetRotation().y);
        direction.Transform(matrix);
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_0, "", "", 0) ControlKnockdown(mOwner, direction, -1, 0));
    }
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlCdnRestoreStone(mOwner));
}

int ControlCdnRestoreStone::Execute() { return 1; }

inline ControlCdnRestoreStone::ControlCdnRestoreStone(CharaTask* owner) : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_RESTORE_STONE);
    mOwner->GetStatus()->ClearCondition(CharaStatus::COND_STONE);
    mOwner->mStoneTime = -1;
    mOwner->GetModel()->SetMotionSpeed(0, 0.0f);
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayConditionEffect(mOwner->GetPosition(), mOwner->GetRotation(),
                                                   CharaStatus::COND_STONE, 0, mOwner);
    }
}

ControlCdnParalyzed::ControlCdnParalyzed(CharaTask* owner) : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_PARALYZED);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_PARALYZED);
    mOwner->GetStatus()->SetCondition(CharaStatus::COND_PARALYSIS, 0);
    mOwner->SetGuard(0);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->IsHidingAtSide()) {
        mOwner->EndHideSide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_DMA09, 0.0f, 1, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    BattleTask::instance_->PlayParalyzedEfp(model, model);
}

int ControlCdnParalyzed::Execute() { return 0; }

void ControlCdnParalyzed::Cancel() {
    if (mOwner != 0 && BattleTask::instance_ != 0) {
        mOwner->GetStatus()->ClearCondition(CharaStatus::COND_PARALYSIS);
        BattleTask::instance_->StopParalyzedEfp(mOwner->GetModel(), 1);
    }
}

boost::function<void()> ControlCdnParalyzed::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlCdnRestoreParalyzed(mOwner));
}

ControlCdnRestoreParalyzed::ControlCdnRestoreParalyzed(CharaTask* owner) : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_RESTORE_PARALYZED);
    mOwner->GetStatus()->ClearCondition(CharaStatus::COND_PARALYSIS);
    BattleTask::instance_->StopParalyzedEfp(mOwner->GetModel(), 1);
    atn::SE::Play("SE_BTCOM_074", mOwner->GetPosition(), 1.0f, 0, -1);
}

int ControlCdnRestoreParalyzed::Execute() { return 1; }

ControlCdnBetray::ControlCdnBetray(CharaTask* owner, int team, int betrayKind)
    : ControlBase(owner), mTeam(team), mBetrayKind(betrayKind) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    if (mBetrayKind != 0) {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_BETRAY_CHARM);
        if (mOwner->IsEnemy() && TownTask::instance_ == 0) {
            mOwner->GetStatus()->SetConditionWithTime(CharaStatus::COND_CHARM, 450, 0);
        } else {
            mOwner->GetStatus()->SetCondition(CharaStatus::COND_CHARM, 0);
        }
    } else {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_BETRAY_SHADE);
        mOwner->GetStatus()->SetCondition(CharaStatus::COND_SHADE, 0);
    }
    mOwner->ClearChant();
    wchar_t buffer[64];
    atn::swprintf(buffer, GameTextList::instance_->GetText(ID_LOG_BETRAY01), mOwner->GetCharaIdTable()->mName);
    BattleTask::instance_->AddLogMessage(buffer);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, mBetrayKind != 0 ? MOTION_ID::CH_PSN_RAND01 : MOTION_ID::CH_DMA04D, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (mBetrayKind != 0) {
        BattleTask::instance_->PlayBetrayEfp2(model, model);
    } else {
        BattleTask::instance_->PlayBetrayEfp(model, model);
    }
    atn::SE::Play("SE_BTCOM_075", mOwner->GetPosition(), 1.0f, 0, -1);
    BattleTask::instance_->SetHate(0, mOwner, 0);
}

int ControlCdnBetray::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (mBetrayKind != 0) {
        if (!mOwner->GetStatus()->CheckCondition(CharaStatus::COND_CHARM)) {
            return 1;
        }
    } else {
        if (!mOwner->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)) {
            BattleTask::instance_->StopBetrayEfp(model);
            return 1;
        }
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        if (mOwner->GetCharaId() == db::CHARA_ID_ELZA) {
            mOwner->SetAITable(mOwner->mAiType, 0x238D);
        }
        mOwner->ClearAiAction(0, 1, 1, 1);
        mOwner->GetAIData()->mTarget = 0;
        if (mOwner->IsPlayer()) {
            mOwner->mBetrayTime = Config::instance_->mBetrayTime;
        }
        mOwner->SetTeam(mTeam);
        return 1;
    }
    return 0;
}

boost::function<void()> ControlCdnBetray::GetNextFunc() const {
    if (mOwner->IsPlayer()) {
        return boost::bind(&CharaTask::SetControlMode, mOwner, CharaTask::CONTROL_MODE_AI);
    }
    return boost::bind(&CharaTask::SetControlMode, mOwner, mOwner->GetPrevCtrlMode());
}

void ControlCdnBetray::Cancel() {
    if (mOwner != 0) {
        mOwner->ClearAiAction(0, 1, 1, 1);
        if (!mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) &&
            ((mBetrayKind != 0 && mOwner->GetStatus()->CheckCondition(CharaStatus::COND_CHARM)) ||
             (mBetrayKind == 0 && mOwner->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)))) {
            mOwner->GetAIData()->mTarget = 0;
            mOwner->SetTeam(mTeam);
        }
    }
}

ControlCdnSleep::ControlCdnSleep(CharaTask* owner) : ControlBase(owner), mUnk08(0), mUnk0C(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_SLEEP);
    mOwner->GetStatus()->SetCondition(CharaStatus::COND_SLEEP, 0);
    mOwner->SetGuard(0);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->IsHidingAtSide()) {
        mOwner->EndHideSide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_WTA00A, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlaySleepEfp(model, model);
    }
}

ControlCdnSleep::~ControlCdnSleep() {
    mOwner->GetStatus()->ClearCondition(CharaStatus::COND_SLEEP);
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopSleepEfp(mOwner->GetModel());
    }
}

int ControlCdnSleep::Execute() { return 0; }

boost::function<void()> ControlCdnSleep::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlCdnRestoreSleep(mOwner));
}

ControlCdnRestoreSleep::ControlCdnRestoreSleep(CharaTask* owner) : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_RESTORE_SLEEP);
    mOwner->GetStatus()->ClearCondition(CharaStatus::COND_SLEEP);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_WTA00B, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (BattleTask::Order() != 0) {
        BattleTask::Order()->StopSleepEfp(model);
    }
}

int ControlCdnRestoreSleep::Execute() {
    atn::Model* model = mOwner->GetModel();
    return model->GetMotionFrame(0) >= model->GetMotionEndFrame(0);
}

boost::function<void()> ControlCdnRestoreSleep::GetNextFunc() const {
    if (mOwner->GetPrevCtrlMode() == CharaTask::CONTROL_MODE_POINT_MOVE) {
        return ControlBase::GetNextFunc();
    }
    return boost::bind(&CharaTask::ResetControl, mOwner, false, false, false);
}

ControlCdnPiyo::ControlCdnPiyo(CharaTask* owner, const atn::Vector3& direction, int time, int isLong)
    : ControlBase(owner), mTimer(time), mLong(isLong) {
    mStep = 0;
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_PIYO);
    mOwner->GetStatus()->SetCondition(CharaStatus::COND_DIZZY, 0);
    mOwner->SetGuard(0);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, isLong != 0 ? MOTION_ID::CH_DMA09A : MOTION_ID::CH_DMA01, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mPushDirection = direction;
    if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
        mRotation = atn::GetRotationFromDirection(-direction);
        mPushDirection.Normalize();
    } else {
        mRotation = mOwner->GetRotation();
        mPushDirection = -mOwner->GetDirection();
    }
    if (mTimer <= 0.0f) {
        mTimer = mLong != 0 ? PIYO_TIME_LONG : PIYO_TIME;
    }
    mOwner->StopMove();
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayPiyoEfp(model, model);
    }
}

ControlCdnPiyo::~ControlCdnPiyo() {
    mOwner->GetStatus()->ClearCondition(CharaStatus::COND_DIZZY);
    BattleTask* effect = BattleTask::instance_;
    atn::Model* model = mOwner->GetModel();
    if (effect != 0) {
        effect->StopPiyoEfp(model);
    }
}

int ControlCdnPiyo::Execute() {
    int result = 0;
    mTimer -= atn::RenderConfig::instance_->GetFrameStep();
    atn::Model* model = mOwner->GetModel();
    if (mOwner->IsPlayer()) {
        if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE)) {
            mTimer -= 14.0f * atn::RenderConfig::instance_->GetFrameStep();
        }
    }
    switch (mStep) {
    case 0:
        if (mLong != 0) {
            mOwner->SetPushVelocity(mPushDirection * (13.0f / 45.0f));
        } else {
            mOwner->SetPushVelocity(mPushDirection);
        }
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            mStep = 1;
            model->SetActiveSetNum(1);
            model->SetMotionWeight(0, 1.0f);
            model->SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
            model->SetMotionSpeed(0, 1.0f);
        }
        break;
    case 1:
        mOwner->SetPushVelocity(atn::Vector3(0.0f, 0.0f, 0.0f));
        if (mTimer < 0.0f || !mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DIZZY)) {
            result = 1;
        }
        break;
    }
    mOwner->ControlActionSub(0.0f, mRotation, 1.0f, 0);
    return result;
}

boost::function<void()> ControlCdnPiyo::GetNextFunc() const { return boost::bind(&CharaTask::StartRestorePiyo,
                                                                                 mOwner); }

ControlCdnRestorePiyo::ControlCdnRestorePiyo(CharaTask* owner) : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_RESTORE_PIYO);
    mOwner->GetStatus()->ClearCondition(CharaStatus::COND_DIZZY);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_DMA09C, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlCdnRestorePiyo::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    return result;
}

boost::function<void()> ControlCdnRestorePiyo::GetNextFunc() const {
    if (mOwner->GetPrevCtrlMode() == CharaTask::CONTROL_MODE_POINT_MOVE) {
        return ControlBase::GetNextFunc();
    }
    return boost::bind(&CharaTask::ResetControl, mOwner, false, false, false);
}

ControlCdnPsycho::ControlCdnPsycho(CharaTask* owner, int isLong)
    : ControlBase(owner), mStep(0), mTimer(210.0f), mIsLong(isLong) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_PSYCHO);
    mOwner->GetStatus()->SetCondition(CharaStatus::COND_PSYCHO, 0);
    mOwner->SetGuard(0);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    mStep = 1;
    model->SetMotion(0, MOTION_ID::CH_DMA09_03, 0.0f, 1, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mOwner->StopMove();
}

ControlCdnPsycho::~ControlCdnPsycho() { mOwner->GetStatus()->ClearCondition(CharaStatus::COND_PSYCHO); }

int ControlCdnPsycho::Execute() {
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    mTimer -= atn::RenderConfig::instance_->GetFrameStep();
    if (mOwner->IsPlayer()) {
        if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE)) {
            mTimer -= 9.0f * atn::RenderConfig::instance_->GetFrameStep();
        }
    }
    switch (mStep) {
    case 0:
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            mStep = 1;
            model->SetActiveSetNum(1);
            model->SetMotionWeight(0, 1.0f);
            model->SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
            model->SetMotionSpeed(0, 1.0f);
        }
        break;
    case 1:
        mOwner->SetPushVelocity(atn::Vector3(0.0f, 0.0f, 0.0f));
        if (mTimer < 0.0f) {
            result = 1;
        }
        break;
    }
    return result;
}

boost::function<void()> ControlCdnPsycho::GetNextFunc() const { return boost::bind(&CharaTask::StartRestorePsycho,
                                                                               mOwner); }

ControlCdnRestorePsycho::ControlCdnRestorePsycho(CharaTask* owner) : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_RESTORE_PSYCHO);
    mOwner->GetStatus()->ClearCondition(CharaStatus::COND_PSYCHO);
}

int ControlCdnRestorePsycho::Execute() { return 1; }

boost::function<void()> ControlCdnRestorePsycho::GetNextFunc() const {
    if (mOwner->GetPrevCtrlMode() == CharaTask::CONTROL_MODE_POINT_MOVE) {
        return ControlBase::GetNextFunc();
    }
    return boost::bind(&CharaTask::ResetControl, mOwner, false, false, false);
}

}  // namespace chr
