#include "gmk/CharaObj.h"
#include "Config.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "gmk/GmkChara.h"
#include <math.h>
#include <string.h>

namespace gmk {

CharaObj* CharaObj::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) CharaObj(parent, id, no);
    }
    return 0;
}

CharaObj::CharaObj(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no), mChara(0), mHasFaceMotion(0), mUnkFC(0.0f) {
    mState = STATE_INIT;
}

CharaObj::~CharaObj() {}

bool CharaObj::Query() {
    if (CheckCommonState() == 0) {
        if (mChara != 0) {
            if (mChara->IsQueriedTask()) {
                mChara->SetTaskPause(0);
                return true;
            }
            return false;
        }
        return true;
    }
    return false;
}

void CharaObj::Start() {
    ClearCommands();

    ScriptParam param(STATE_ACTIVE);
    ScriptTrigger(&param);

    if (mChara != 0) {
        mChara->SetPosition(mPosition);
        mChara->SetRotation(mRotation);
        mChara->GetModel()->SetActiveSetNum(1);
        mChara->GetModel()->SetMotionWeight(0, 1.0f);
        mChara->GetModel()->SetMotionSpeed(0, 1.0f);
        mChara->GetModel()->SetMotion(0, MOTION_ID::CH_SK01A, 1.0f, 1, 0, 0.1f, 1);
        if (mHasFaceMotion != 0) {
            mChara->GetFaceControl().SetMotion(MOTION_ID::CH_SK02A, true, true, true, 1.0f, 0.0f);
        }
    }
}

void CharaObj::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    // The code of CharaObj::Execute shows a last test that reads no member. Its condition is a guess: this is the test
    // of FloatingBox, the file in front of this one with the same functions in the same order.
    if (PlayerManager::instance_ == 0) {
        return;
    }
}

void CharaObj::Draw() {
    if (mVisible != 0) {
        if (Config::instance_->mDrawGimmickName != 0) {
            DrawName();
        }
    }
}

bool CharaObj::IsLoadingResource() {
    return false;
}

void CharaObj::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        char name[256];
        if (strcmp(token, "CHARA") == 0) {
            strcpy(name, csv.GetNextCell());
            if (atn::FileExist(name)) {
                mChara = GmkChara::SetTask(this, name);
                mChara->SetTaskPause(1);
            }
        } else if (strcmp(token, "MOTION") == 0) {
            if (mChara != 0) {
                strcpy(name, csv.GetNextCell());
                mChara->GetModel()->LoadMotion(MOTION_ID::CH_SK01A, name);
            }
        } else if (strcmp(token, "FACE_MOTION") == 0) {
            if (mChara != 0) {
                strcpy(name, csv.GetNextCell());
                mChara->GetModel()->LoadMotion(MOTION_ID::CH_SK02A, name);
                mHasFaceMotion = 1;
            }
        }
    } while (csv.NextLine());
}

int CharaObj::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState < STATE_INIT || mState > STATE_ACTIVE) {
        mState = STATE_INIT;
    }
    return mState;
}

void CharaObj::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

bool CharaObj::IsActive() {
    return mState == STATE_ACTIVE;
}

void CharaObj::SetMindows(atn::MindowsFolder* parent) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* folder = mFolder.CreateFolder(parent, name);
    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    folder->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    folder->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
}

void GmkChara::Draw() {
    DrawRegister();
}

void GmkChara::Execute() {
    Update();
}

bool GmkChara::Query() {
    return !IsLoading();
}

}  // namespace gmk
