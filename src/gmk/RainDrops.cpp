#include "gmk/RainDrops.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"

#include <string.h>

namespace gmk {

RainDrops* RainDrops::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) RainDrops(parent, id, no);
    }
    return 0;
}

RainDrops::~RainDrops() {
}

bool RainDrops::Query() {
    int i;

    if (CheckCommonState() == 0 && IsChildTaskAllQueried()) {
        for (i = 0; i < 9; i++) {
            if (mTasks[i] != 0) {
                mTasks[i]->SetTaskPause(0);
                mTasks[i]->FreezeTask();
            }
        }
        return true;
    }
    return false;
}

void RainDrops::Start() {
    if (mLocData > 0) {
        ScriptParam param(mLocData);
        ScriptTrigger(&param);
    }
}

void RainDrops::Execute() {
    if (mState == mPrevState) {
        return;
    }

    atn::EffectManager::instance_->GroupClear(this, mPrevState, 1);
    if (mEfps[mState].mCore != 0) {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        atn::eff::nbEffGroup(this, mState);
        atn::EffectManager::instance_->PlayEfp(mEfps[mState], mPosition, mRotation, mScale.x);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    }

    if (mTasks[mState] != 0) {
        mTasks[mState]->MeltTask();
    }
    if (mTasks[mPrevState] != 0) {
        mTasks[mPrevState]->FreezeTask();
    }
    mPrevState = mState;
}

void RainDrops::Draw() {
}

bool RainDrops::IsLoadingResource() {
    int i;

    for (i = 0; i < 9; i++) {
        if (mEfps[i].IsLoading()) {
            return true;
        }
    }
    return false;
}

void RainDrops::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int index = 0;
    char* token;

    do {
        token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "EFP") == 0) {
                index++;
                if (index >= 9) {
                    index = 8;
                }
                mEfps[index].LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "RAINDROPS") == 0) {
                mTasks[index] = MapPartsRain::SetTask(this, 8, csv);
                mTasks[index]->SetTaskPause(1);
                mTasks[index]->CreateDrops();
            }
        }
    } while (csv.NextLine());
}

int RainDrops::ScriptTrigger(ScriptParam* param) {
    int state;

    if (param == 0) {
        return 0;
    }
    state = param->mState;
    mState = state;
    return state;
}

} // namespace gmk
