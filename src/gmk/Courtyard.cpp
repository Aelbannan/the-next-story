#include "gmk/Courtyard.h"
#include "Config.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

#include <stdlib.h>
#include <string.h>


namespace gmk {

Courtyard* Courtyard::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Courtyard(parent, id, no);
    }
    return 0;
}

Courtyard::~Courtyard() {}

bool Courtyard::Query() {
    if (CheckCommonState() == 0) {
        mState = STATE_BEFORE;
        ApplyLightMap(&mModel);
        return true;
    }
    return false;
}

// Inlined twice; the name is descriptive.
inline void Courtyard::SetColliMatrix() {
    atn::ColliObject* colli = &mColli;
    colli->SetMatrix(mModel.GetMatrix());
    colli = &mColli2;
    colli->SetMatrix(mModel.GetMatrix());
}

void Courtyard::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    SetColliMatrix();

    ScriptParam param(STATE_BEFORE);
    if (mLocData == 1) {
        param.mState = STATE_AFTER;
    }
    ScriptTrigger(&param);
}

void Courtyard::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    if (mState == STATE_MOVE_REQUEST) {
        ScriptParam param(STATE_MOVE);
        ScriptTrigger(&param);
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    SetColliMatrix();

    switch (mState) {
    case STATE_BEFORE:
        if (mModel.GetMotion(GIMMICK_MOTION_ID::GM_ACT02) != 0) {
            if (GetCurrentModel() != 0) {
                UpdateMotion(GetCurrentModel());
            }
        }
        break;
    case STATE_MOVE:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            ScriptParam param(STATE_AFTER);
            ScriptTrigger(&param);
        }
        break;
    case STATE_MOVE_BACK:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModel.GetMotionFrame(0) <= 0.0f) {
            ScriptParam param(STATE_BEFORE);
            ScriptTrigger(&param);
        }
        break;
    }
}

void Courtyard::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool Courtyard::IsLoadingResource() {
    if (mModel.IsLoading()) {
        return true;
    }
    if (mColli.IsLoading() || mColli2.IsLoading()) {
        return true;
    }
    return false;
}

void Courtyard::ParseFile() {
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
            }
            if (strcmp(token, "COLLI_OBJECT") == 0) {
                strncpy(name, csv.GetNextCell(), sizeof(name));
                if (atoi(csv.GetNextCell()) == 0) {
                    mColli.LoadRequest(name);
                } else {
                    mColli2.LoadRequest(name);
                }
            }
        }
    } while (csv.NextLine());
}

int Courtyard::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    switch (mState) {
    case STATE_BEFORE:
        if (mModel.GetMotion(GIMMICK_MOTION_ID::GM_ACT02) != 0) {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 1.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
            mModel.SetMotionSpeed(0, 0.0f);
        }
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mColli2.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        break;
    case STATE_MOVE_REQUEST:
    case STATE_MOVE:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mColli2.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    case STATE_AFTER:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mColli2.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        break;
    case STATE_MOVE_BACK:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
        mModel.SetMotionSpeed(0, -1.0f);
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mColli2.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    }
    return mState;
}

void Courtyard::SetGimmickState(int state) {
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

atn::Model* Courtyard::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
