#include "gmk/Banana.h"
#include "Config.h"
#include "EventHookList.h"
#include "MemoryTag.h"
#include "Random.h"
#include "atn/Csv.h"
#include "atn/IRender.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"

#include <string.h>


namespace gmk {

Banana* Banana::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Banana(parent, point);
    }
    return 0;
}

Banana::~Banana() {}

bool Banana::IsLoadingResource() {
    return mModel.IsLoading() != 0;
}

void Banana::ParseFile() {
    char name[256];
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
            } else if (strcmp(token, "MODEL_LOD") == 0) {
                strcpy(name, csv.GetNextCell());
                float distance = atn::atof(csv.GetNextCell());
                mModel.AddLod(name, 0, distance);
            }
        }
    } while (csv.NextLine());
}

void Banana::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        csv.GetNextCell();
    } while (csv.NextLine());
}

bool Banana::Query() {
    if (CheckCommonState() == 0) {
        mState = STATE_ON_GROUND;
        return true;
    }
    return false;
}

void Banana::Start() {
    mPosition = mPoint->mPosition;
    mRotation.Set(0.0f, mPoint->mRotationY, 0.0f);
}

void Banana::Execute() {
    if (mState == STATE_OFF || mPoint->mEnable == 0) {
        return;
    }
    atn::Vector3 diff = atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition;
    if (diff.GetSquareLength() > 250000.0f && mState == STATE_ON_GROUND) {
        return;
    }
    switch (mState) {
    case STATE_FLY:
        mPosition += mVelocity;
        mRotation += mRotVelocity;
        mVelocity.y += -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
        mTimer++;
        if (mTimer > 45) {
            mState = STATE_WAIT;
            mTimer = 0;
        }
        break;
    case STATE_WAIT:
        mTimer++;
        if (mTimer > mPoint->mIntParams[0]) {
            mState = STATE_ON_GROUND;
            mTimer = 0;
            Banana::Start();
        }
        break;
    }
    Update(mModel, 1);
}

void Banana::Draw() {
    if (mState == STATE_OFF || mState == STATE_WAIT || mPoint->mEnable == 0) {
        return;
    }
    mModel.DrawRegister();
}

int Banana::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState == STATE_FLY) {
        mVelocity.x = 2.0f * RANDOM_RATE() - 1.0f;
        mVelocity.z = 2.0f * RANDOM_RATE() - 1.0f;
        mVelocity.y = 1.0f;
        mRotVelocity.x = 0.62831855f * RANDOM_RATE();
        mRotVelocity.y = 0.62831855f * RANDOM_RATE();
        mRotVelocity.z = 0.62831855f * RANDOM_RATE();
    }
    EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, this, param);
    return mState;
}

bool Banana::IsActive() {
    bool result = false;
    if (mState == STATE_ON_GROUND && mPoint->mEnable != 0) {
        result = true;
    }
    return result;
}

atn::Model* Banana::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
