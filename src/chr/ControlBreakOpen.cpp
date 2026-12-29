#include "chr/ControlBreakOpen.h"

#include <math.h>

#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "chr/ControlExtern.h"

namespace chr {

ControlBreakOpen::ControlBreakOpen(CharaTask* owner, GimmickCommon* gimmick)
    : ControlBase(owner), mStep(STEP_START), mGimmick(gimmick), mRestPressCount(20) {
    owner->SetCtrlModeSub(CharaTask::CTRL_SUB_BREAK_OPEN);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_AES02A, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    GameCamera::FixProgramParam param;
    param.mPosition.Set(-20.0f, 3.0f, -15.0f);
    param.mTarget.Set(0.0f, 10.0f, 5.0f);
    param.mAngleOfView = (float)M_PI / 4.0f;
    param.mPlayerOffset = 1;
    GameTask::Order()->GetCamera().mFixProgramParam = param;
    GameTask::Order()->GetCamera().SetMode(GameCamera::MODE_18);
}

int ControlBreakOpen::Execute() {
    atn::Model* model = mOwner->GetModel();
    switch (mStep) {
    case STEP_START:
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            model->SetMotion(0, MOTION_ID::CH_AES02B, 0.0f, 1, 0, 0.1f, 1);
            gmk::ScriptParam param;
            param.mState = 2;
            mGimmick->ScriptTrigger(&param);
            mStep = STEP_PRESS;
        }
        break;
    case STEP_PRESS:
        GameUI::instance_->mIsEventButtonShown = 1;
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) != 0) {
            mRestPressCount--;
            if (mRestPressCount <= 0) {
                model->SetMotion(0, MOTION_ID::CH_AES02C, 0.0f, 0, 0, 0.1f, 1);
                gmk::ScriptParam param;
                param.mState = 3;
                mGimmick->ScriptTrigger(&param);
                mStep = STEP_END;
            }
        }
        break;
    case STEP_END:
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            return 1;
        }
        break;
    }
    return 0;
}

void ControlBreakOpen::Cancel() {
    if (mStep < STEP_END) {
        gmk::ScriptParam param;
        param.mState = 1;
        mGimmick->ScriptTrigger(&param);
    }
}

}  // namespace chr
