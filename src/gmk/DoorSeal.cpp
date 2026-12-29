#include "gmk/DoorSeal.h"
#include "Config.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "db/MapTable.h"

#include <string.h>

namespace gmk {

DoorSeal* DoorSeal::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) DoorSeal(parent, id, no);
    }
    return 0;
}

DoorSeal::~DoorSeal() {}

bool DoorSeal::Query() {
    if (CheckCommonState() == 0) {
        mState = STATE_SEALED;
        mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_COVERAGE_RECEIVER);
        mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
        mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_CLOUD_MAP);
        mModelAfter.ClearAttribute(atn::ModelBase::ATTRIBUTE_COVERAGE_RECEIVER);
        mModelAfter.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
        mModelAfter.SetAttribute(atn::ModelBase::ATTRIBUTE_CLOUD_MAP);
        ApplyLightMap(&mModel);
        ApplyLightMap(&mModelAfter);
        return true;
    }
    return false;
}

void DoorSeal::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());

    ScriptParam param(STATE_SEALED);
    if (mLocData == 1) {
        param.mState = STATE_OPENED;
    }
    ScriptTrigger(&param);
}

void DoorSeal::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    if (mState == STATE_OPEN_REQUEST) {
        ScriptParam param(STATE_OPENING);
        ScriptTrigger(&param);
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());

    switch (mState) {
    case STATE_OPENING:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModelAfter.GetMotionFrame(0) >= mModelAfter.GetMotionEndFrame(0)) {
            ScriptParam param(STATE_OPENED);
            ScriptTrigger(&param);
        }
        break;
    case STATE_CLOSING:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModelAfter.GetMotionFrame(0) <= 0.0f) {
            ScriptParam param(STATE_SEALED);
            ScriptTrigger(&param);
        }
        break;
    }
}

void DoorSeal::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool DoorSeal::IsLoadingResource() {
    if (mModel.IsLoading() || mModelAfter.IsLoading()) {
        return true;
    }
    if (mColli.IsLoading()) {
        return true;
    }
    return mEfp.IsLoading() != 0;
}

void DoorSeal::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL_BEFORE") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(token, "MODEL_AFTER") == 0) {
            mModelAfter.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModelAfter, &csv);
        } else if (strcmp(token, "MOTION") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            int motionNo = db::GetMotionIdFromMotionName(csv.GetNextCell());
            mModelAfter.LoadMotion(motionNo, name);
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
            mColli.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP") == 0) {
            mEfp.LoadRequest(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

int DoorSeal::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    switch (mState) {
    case STATE_SEALED:
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        Update(mModel, 1);
        Update(mModelAfter, 1);
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mEfp, &mModel, 1.0f);
        break;
    case STATE_OPEN_REQUEST:
    case STATE_OPENING:
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModelAfter.SetMotionSpeed(0, 1.0f);
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        break;
    case STATE_OPENED:
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModelAfter.SetMotionFrame(0, mModelAfter.GetMotionEndFrame(0));
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        break;
    case STATE_CLOSING:
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModelAfter.SetMotionFrame(0, mModelAfter.GetMotionEndFrame(0));
        mModelAfter.SetMotionSpeed(0, -1.0f);
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        break;
    }
    return mState;
}

void DoorSeal::SetGimmickState(int state) {
    switch (state) {
    case 1:
    case 5:
        state = 1;
        break;
    case 2:
    case 3:
    case 4:
        state = 4;
        break;
    }

    ScriptParam param(state);
    ScriptTrigger(&param);
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

atn::Model* DoorSeal::GetCurrentModel() {
    if (mState == STATE_SEALED) {
        return &mModel;
    }
    return &mModelAfter;
}

} // namespace gmk
