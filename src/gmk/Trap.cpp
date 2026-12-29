#include "gmk/Trap.h"
#include "Config.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/Csv.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

namespace gmk {

Trap* Trap::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Trap(parent, point);
    }
    return 0;
}

Trap::~Trap() {}

bool Trap::Query() {
    return !CheckCommonState();
}

bool Trap::IsLoadingResource() {
    return mModel.IsLoading() != 0;
}

void Trap::ParseFile() {
    char name[256];
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
                ReadModelAttributes(&mModel, &csv);
            } else if (strcmp(token, "MODEL_LOD") == 0) {
                strcpy(name, csv.GetNextCell());
                float distance = atn::atof(csv.GetNextCell());
                mModel.AddLod(name, 0, distance);
            } else if (strcmp(token, "MOTION") == 0) {
                strcpy(name, csv.GetNextCell());
                int motionNo = db::GetMotionIdFromMotionName(csv.GetNextCell());
                mModel.LoadMotion(motionNo, name);
            } else if (strcmp(token, "PARENT_NODE") == 0) {
                strcpy(mParentNode, csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

void Trap::Start() {
    mPosition = mPoint->mPosition;
    mRotation.Set(0.0f, mPoint->mRotationY, 0.0f);
    mDamageRate = 0.01f * mPoint->mFloatParams[0];
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mState = STATE_WAIT;
}

void Trap::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    if (mState == STATE_INIT || mState == STATE_WAIT || mState == STATE_END) {
        return;
    }
    if (mPlayer != 0) {
        const atn::Matrix3x4* mtx = mPlayer->GetModel()->GetNodeMatrix(mParentNode);
        if (mtx != 0) {
            mPosition = mtx->GetTranslation();
        }
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    switch (mState) {
    case STATE_CATCH:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            ScriptParam param(STATE_CAUGHT);
            ScriptTrigger(&param);
        }
        break;
    case STATE_CAUGHT:
        GameUI::instance_->mIsLeverShown = 1;
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE) != 0) {
            mTimer--;
        }
        if (mPlayer != 0 && mPlayer->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            ScriptParam param(STATE_RELEASE);
            ScriptTrigger(&param);
        } else if (mTimer < 0) {
            ScriptParam param(STATE_RELEASE_REQUEST);
            ScriptTrigger(&param);
        }
        break;
    case STATE_RELEASE_REQUEST:
    case STATE_RELEASE:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            ScriptParam param(STATE_END);
            ScriptTrigger(&param);
        }
        break;
    }
}

void Trap::Draw() {
    if (mState == STATE_INIT || mState == STATE_WAIT || mState == STATE_END) {
        return;
    }
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
}

int Trap::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_CATCH:
        mPlayer = PlayerManager::instance_->GetCharaTop();
        if (mPlayer != 0) {
            mPlayer->StartTrapBat(mDamageRate);
        }
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 0, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        break;
    case STATE_CAUGHT:
        mTimer = 30;
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        break;
    case STATE_RELEASE_REQUEST:
        if (mPlayer != 0) {
            mPlayer->ResetControl(0, 0, 0);
        }
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 0.0f, 0, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        break;
    case STATE_RELEASE:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 0.0f, 0, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        break;
    case STATE_END:
        mPlayer = 0;
        break;
    }
    mState = param->mState;
    return mState;
}

atn::Model* Trap::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
