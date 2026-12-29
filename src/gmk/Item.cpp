#include "gmk/Item.h"
#include "EventHookList.h"
#include "GameUI.h"
#include "MP/ManagerMP.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/Vector3.h"

namespace gmk {

Item* Item::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Item(parent, point);
    }
    return 0;
}

bool Item::Query() {
    if (IsChildTaskAllQueried()) {
        mState = 2;
        mDropItem->SetTaskPause(0);
        return true;
    }
    return false;
}

void Item::Execute() {
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }

    int isHost = 1;
    if (gNetManager != 0 && gNetManager->GetMyId() != gNetManager->GetHostId()) {
        isHost = 0;
    }
    if (mState == 2) {
        if (mPoint->mEnable != 0) {
            if (mDropItem->mIsMpWeapon != 0 && mDropItem->IsActive()) {
                mHelpAction = GameUI::IconInfo::ICON_TALK;
                mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_NONE;
            }
            if (isHost) {
                if (!mDropItem->IsActive()) {
                    if (mDropItem->IsFreezeTask()) {
                        mDropItem->MeltTask();
                    }
                    ScriptParam param(3);
                    mDropItem->ScriptTrigger(&param);
                }
                if (mDropItem->GetState() == 5) {
                    ScriptParam param(3);
                    ScriptTrigger(&param);
                }
            }
        } else if (isHost) {
            if (mDropItem->IsActive()) {
                ScriptParam param(6);
                mDropItem->ScriptTrigger(&param);
            }
        }
    } else if (isHost) {
        if (mDropItem->IsActive() && mDropItem->GetState() < 5) {
            ScriptParam param(6);
            mDropItem->ScriptTrigger(&param);
        }
        if (mTimer > 0 && --mTimer <= 0) {
            ScriptParam param(2);
            ScriptTrigger(&param);
        }
    }
}

void Item::Draw() {
    if (IsActive()) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

void Item::ParseFile() {}

int Item::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case 1:
    case 2:
        mState = param->mState;
        break;
    case 3:
        mState = param->mState;
        mTimer = mPoint->mIntParams[2];
        break;
    }
    EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, this, param);
    return param->mState;
}

void Item::SetupDropItem() {
    if (mDropItem != 0) {
        mDropItem->Slot24(mPoint->mIntParams[0], 0);
    }
    mTimer = mPoint->mIntParams[2];
}

bool Item::IsActive() {
    bool result = false;
    if (mState == 2 && mPoint->mEnable != 0) {
        result = true;
    }
    return result;
}

bool Item::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    if (IsActive() && isDisabled == 0 && PlayerManager::instance_->GetCharaTop()->mCharaId != db::CHARA_ID_MP_BERITH) {
        atn::Vector3 diff = mDropItem->GetPosition() - position;
        float squareLength = diff.GetSquareLength();
        if (squareLength > 0.0001f && squareLength < 225.0f) {
            diff.Normalize();
            return direction.Dot(diff) >= 0.5f || squareLength < 4.0f;
        }
    }
    return false;
}

void Item::Operate(CharaTask* chara) {
    if (IsActive()) {
        mDropItem->mTakeRequest = 1;
    }
}

void Item::SetTargeted() {
    mDropItem->mIsTargeted = 1;
}

}  // namespace gmk
