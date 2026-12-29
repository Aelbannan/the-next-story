#include "gmk/Cannon.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "db/MapTable.h"

namespace gmk {

Cannon* Cannon::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Cannon(parent, id, no);
    }
    return 0;
}

Cannon::Cannon(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(8, 0x20),
      mModelCrush(8, 0x20),
      mShootWait(-1),
      mShootWaitRand(0),
      mShootTimer(0),
      mUnk918(30),
      mUnk91C(0.5f),
      mUnk920(100.0f),
      mWindDirection(0.3f, 0.0f, 0.0f) {
    mState = STATE_INIT;
}

Cannon::~Cannon() {}

bool Cannon::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        ApplyLightMap(&mModelCrush);
        return true;
    }
    return false;
}

void Cannon::Execute() {
    Update(mModel, 1);
    Update(mModelCrush, 1);
    if (mState == STATE_INIT) {
        atn::EffectManager::instance_->GroupClear(this, 1, 1);
        Start();
    } else if (mState == STATE_START_REQUEST) {
        atn::EffectManager::instance_->GroupClear(this, 1, 1);
        ScriptParam param(STATE_START);
        if (mId % 1000 != 0) {
            param.mState = STATE_SHOOT_WAIT;
        }
        ScriptTrigger(&param);
        Update(mModel, 1);
        Update(mModelCrush, 1);
    }
    switch (mState) {
    case STATE_START:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            ScriptParam param(STATE_SHOOT_WAIT);
            ScriptTrigger(&param);
        }
        break;
    case STATE_SHOOT_WAIT:
        if (mShootTimer > 0) {
            mShootTimer--;
            if (mShootTimer <= 0) {
                ScriptParam param(STATE_SHOOT);
                ScriptTrigger(&param);
            }
        }
        break;
    case STATE_SHOOT:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            ScriptParam param(STATE_SHOOT_WAIT);
            ScriptTrigger(&param);
        }
        break;
    case STATE_CRUSH: {
        ScriptParam param(STATE_CRUSHED);
        ScriptTrigger(&param);
        break;
    }
    }
}

void Cannon::Draw() {
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
}

bool Cannon::IsLoadingResource() {
    bool isLoading = false;
    if (mModel.IsLoading() || mModelCrush.IsLoading()) {
        isLoading = true;
    }
    if (mEfpShoot.IsLoading() || mEfpCrush.IsLoading()) {
        isLoading = true;
    }
    return isLoading;
}

void Cannon::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        char name[256];
        if (strcmp(token, "MODEL") == 0) {
            if (mLocData != 0) {
                csv.GetNextCell();
            }
            mModel.LoadRequest(csv.GetNextCell(), 0);
        } else if (strcmp(token, "MODEL_CRUSH") == 0) {
            mModelCrush.LoadRequest(csv.GetNextCell(), 0);
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(name, csv.GetNextCell());
            mModel.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
        } else if (strcmp(token, "EFP_SHOOT") == 0) {
            if (mLocData != 0) {
                csv.GetNextCell();
            }
            mEfpShoot.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP_CRUSH") == 0) {
            mEfpCrush.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "PARAM") == 0) {
            mShootWait = atoi(csv.GetNextCell());
            mShootWaitRand = atoi(csv.GetNextCell());
        } else if (strcmp(token, "SE_PARAM") == 0) {
            mSeStart = csv.GetNextCell();
            mSeShoot = csv.GetNextCell();
            mSeCrush = csv.GetNextCell();
        }
    } while (csv.NextLine());
}

void Cannon::Start() {
    ClearCommands();
    Update(mModel, 1);
    Update(mModelCrush, 1);
    ScriptParam param(STATE_CLOSED);
    if (mLocData == 1) {
        param.mState = STATE_SHOOT_WAIT;
    } else if (mLocData == 2) {
        param.mState = STATE_CRUSHED;
    }
    ScriptTrigger(&param);
}

int Cannon::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_CLOSED:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        UpdateMotion(&mModel);
        mModel.SetMotionFrame(0, 0.0f);
        break;
    case STATE_START:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 0, 1, 0.1f, 1);
        atn::SE::Play(mSeStart.c_str(), mPosition, 1.0f, 0, -1);
        break;
    case STATE_SHOOT_WAIT:
        mShootTimer = mShootWait;
        if (mShootWaitRand > 0) {
            mShootTimer += rand() % mShootWaitRand - mShootWaitRand / 2;
        }
        break;
    case STATE_SHOOT:
        if (mLocData != 0) {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 0.0f, 0, 1, 0.1f, 1);
        } else {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 0, 1, 0.1f, 1);
        }
        atn::EffectManager::instance_->GroupClear(this, 1, 1);
        atn::eff::nbEffGroup(this, 1);
        atn::EffectManager::instance_->PlayEfp(mEfpShoot, &mModel, 1.0f);
        atn::EffectManager::instance_->GroupSetSpeed(this, 1, &mWindDirection);
        atn::SE::Play(mSeShoot.c_str(), mPosition, 1.0f, 0, -1);
        break;
    case STATE_CRUSH:
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        atn::EffectManager::instance_->GroupClear(this, 1, 1);
        atn::eff::nbEffGroup(this, 1);
        atn::EffectManager::instance_->PlayEfp(mEfpCrush, &mModelCrush, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        atn::SE::Play(mSeCrush.c_str(), mPosition, 1.0f, 0, -1);
        break;
    case STATE_CRUSHED:
        if (mState != STATE_CRUSH) {
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            atn::EffectManager::instance_->GroupClear(this, 1, 1);
            atn::eff::nbEffGroup(this, 1);
            atn::EffectManager::instance_->PlayEfp(mEfpCrush, &mModelCrush, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        break;
    }
    mState = param->mState;
    return 1;
}

void Cannon::SetGimmickState(int state) {
    ScriptParam param(STATE_SHOOT_WAIT);
    switch (state) {
    case 0:
    case 1:
    case 2:
        param.mState = STATE_CLOSED;
        break;
    case 3:
    case 4:
    case 5:
        param.mState = STATE_SHOOT_WAIT;
        break;
    case 6:
    case 7:
        param.mState = STATE_CRUSHED;
        break;
    }
    ScriptTrigger(&param);
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

void Cannon::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* child = mFolder.CreateFolder(folder, name);
    child->AddInt("state", &mState, 0, 99, 1, 0, 0);
    child->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddVector3Radian("rot", &mRotation, -M_PI, M_PI, M_PI / 60.0f, 0, 0);
    child->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddBool("isShow", &mVisible, 0, 0);
    child->AddInt("shootWait", &mShootWait, -1, 9999, 1, 0, 0);
    child->AddInt("shootWaitRand", &mShootWaitRand, 0, 9999, 1, 0, 0);
    child->AddVector3("windDirection", &mWindDirection, -9999.0f, 9999.0f, 1.0f, 0, 0);
}

atn::Model* Cannon::GetCurrentModel() {
    if (mState < STATE_CRUSH) {
        return &mModel;
    }
    return &mModelCrush;
}

}  // namespace gmk
