#include "gmk/TodomeCountUp.h"

#include "EnemyManager.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "atn/Csv.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"

#include <string.h>

namespace gmk {

TodomeCountUp* TodomeCountUp::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) TodomeCountUp(parent, point);
    }
    return 0;
}

TodomeCountUp::TodomeCountUp(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo), mPoint(point) {
    mState = STATE_INIT;
    switch (mPoint->mIntParams[0]) {
    case 0:
        mScriptID = -1;
        mSeFile.LoadRequest("/database/chara/special/db_pc_todome.csv");
        break;
    case 1:
        mScriptID = mPoint->mIntParams[1];
        break;
    case 2:
        mScriptID = mPoint->mIntParams[1];
        break;
    case 3:
        mScriptID = mPoint->mIntParams[1];
        mSeFile.LoadRequest("/database/chara/special/db_fr_todome.csv");
        break;
    }
}

TodomeCountUp::~TodomeCountUp() {}

bool TodomeCountUp::IsLoadingResource() {
    return mSeFile.IsLoading();
}

void TodomeCountUp::ParseFileAfterLoad() {
    if (mSeFile.GetBuffer() == 0) {
        return;
    }
    atn::Csv csv(mSeFile.GetBuffer(), mSeFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';' && token[0] != '\0') {
            SeName name;
            strcpy(name.mName, token);
            mSeNames.push_back(name);
        }
    } while (csv.NextLine());
}

bool TodomeCountUp::Query() {
    if (CheckCommonState() == 0) {
        mState = STATE_INIT;
        return true;
    }
    return false;
}

void TodomeCountUp::Start() {
    mPosition = mPoint->mPosition;
    mRotation.y = mPoint->mRotationY;
    switch (mPoint->mIntParams[0]) {
    case 0:
        mChara = PlayerManager::instance_->GetCharaTop();
        break;
    case 1:
        mScriptID = mPoint->mIntParams[1];
        mChara = NpcManager::instance_->FindByScriptId(mScriptID);
        break;
    case 2:
        mChara = EnemyManager::instance_->FindByScriptId(mScriptID);
        break;
    case 3:
        mChara = PlayerManager::instance_->FindByScriptId(mScriptID);
        break;
    }
    mCountFlag = mPoint->mIntParams[2];
    mCount = 0;
    ScriptParam param(STATE_OFF);
    ScriptTrigger(&param);
}

void TodomeCountUp::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    if (mState == STATE_OFF) {
        return;
    }
}

void TodomeCountUp::Draw() {}

int TodomeCountUp::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_OFF:
        mCount = 0;
        mState = param->mState;
        break;
    case STATE_ON:
        mCount = 0;
        mState = param->mState;
        break;
    case STATE_COUNT:
        if (param->mChara == mChara && mState == STATE_ON) {
            atn::SE::Play(mSeNames[mCount].mName, param->mChara->GetPosition(), 1.0f, 0, -1);
            mCount++;
            if (GameTask::instance_ != 0 && mCountFlag > 0) {
                GameTask::instance_->SetLocalFlag(mCountFlag, mCount);
            }
        }
        break;
    }
    return mState;
}

bool TodomeCountUp::IsActive() {
    return mState >= STATE_ON && mPoint->mEnable != 0;
}

void TodomeCountUp::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* sub = mFolder.CreateFolder(folder, name);
    sub->AddInt("state", &mState, 0, 99, 1, 0, 0);
}

} // namespace gmk
