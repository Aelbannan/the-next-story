#include "gmk/TreasureBox.h"

#include <stdlib.h>
#include <string.h>

#include "GameTask.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/SE.h"
#include "db/Item.h"
#include "db/MapTable.h"
#include "db/TreasureBoxParam.h"
#include "db/TreasureTable.h"


namespace gmk {

static const char* const sOpenSe = "SE_DGCOM_006";  // 0x80886388, name descriptive: sound of the box

TreasureBox* TreasureBox::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) TreasureBox(parent, id, no);
    }
    return 0;
}

TreasureBox::~TreasureBox() {}

bool TreasureBox::Query() {
    if (CheckCommonState() == 0 && IsChildTaskAllQueried() && !mItemSlot.IsLoading()) {
        mState = STATE_CLOSED;
        return true;
    }
    return false;
}

void TreasureBox::Execute() {
    if (mState == STATE_INIT) {
        Start();
    } else if (mState == STATE_OPEN_REQUEST) {
        ScriptParam param(STATE_OPENING);
        if (mLocData != 0) {
            param.mState = STATE_CLOSING;
        }
        ScriptTrigger(&param);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
    }
    switch (mState) {
    case STATE_CLOSED:
    case STATE_OPENED:
        mItemSlot.Update();
        break;
    case STATE_OPENING:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            if (mItemSlot.HasItem()) {
                if (mUseSlot != 0) {
                    mItemSlot.StartSlot();
                } else {
                    mItemSlot.ShowTakenItem();
                }
            } else if (!mItemSlot.IsRollingOrPop()) {
                ScriptParam param(STATE_OPENED);
                ScriptTrigger(&param);
            }
        }
        break;
    case STATE_CLOSING:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mModel.GetMotion(GIMMICK_MOTION_ID::GM_ACT02) != 0) {
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                ScriptParam param(STATE_CLOSED);
                ScriptTrigger(&param);
            }
        } else {
            if (mModel.GetMotionFrame(0) <= 0.0f) {
                ScriptParam param(STATE_CLOSED);
                ScriptTrigger(&param);
            }
        }
        break;
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());
    if (mState != STATE_REMOVED) {
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    } else {
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }
    if (mState == STATE_OPENING || mState == STATE_OPENED) {
        mItemSlot.Update();
    }
}

void TreasureBox::Draw() {
    if (mState != STATE_REMOVED) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool TreasureBox::IsLoadingResource() {
    bool isLoading = false;
    if (mModel.IsLoading() || mColli.IsLoading() || mEfp.IsLoading()) {
        isLoading = true;
    }
    return isLoading;
}

void TreasureBox::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        char name[256];
        if (strcmp(token, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(name, csv.GetNextCell());
            mModel.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
            mColli.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP") == 0) {
            mEfp.LoadRequest(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void TreasureBox::Start() {
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());
    if (mState != STATE_REMOVED) {
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    } else {
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }
    ScriptParam param(STATE_CLOSED);
    if (GameTask::instance_ != 0 && mTreasure != 0 && GameTask::instance_->GetGlobalFlag(mTreasure->mFlagNo) > 0) {
        param.mState = STATE_OPENED;
    }
    ScriptTrigger(&param);
}

int TreasureBox::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_INIT:
        Start();
        break;
    case STATE_CLOSED:
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mEfp, &mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        if (mModel.GetMotion(GIMMICK_MOTION_ID::GM_ACT03) != 0) {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 1.0f, 1, 1, 0.1f, 1);
        } else {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        }
        mModel.SetMotionSpeed(0, 1.0f);
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        break;
    case STATE_OPENING: {
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        atn::SE::Play(sOpenSe, mPosition, 1.0f, 0, -1);
        const db::TreasureBoxParam* boxParam = 0;
        const db::Item* item = 0;
        int itemId = 0;
        int num = 0;
        if (mTreasure != 0) {
            boxParam = db::GetTreasureBoxParam(mTreasure->mTreasureBoxId);
        }
        if (boxParam != 0) {
            mItemIndex = boxParam->CalcPatternIndex(
                (Inventory::instance_ != 0 ? Inventory::instance_->GetTreasureBoxItemPatternFlag() : 0) |
                db::TreasureBoxParam::FLAG_ALWAYS);
            if (mItemIndex >= 0) {
                const db::TBItem& entry = boxParam->mItems[mItemIndex].mItem;
                itemId = entry.mItemId;
                num = entry.mNum;
                mUseSlot = ItemSlot::HasSeveralItems(mTreasure->mTreasureBoxId, 0, 1);
                if (Inventory::instance_ != 0) {
                    Inventory::instance_->CheckRandomDropItem(itemId, num, 1);
                }
                item = db::GetItem(itemId);
            }
        }
        if (item != 0 && num > 0) {
            int showName = 1;
            if (db::IsWeaponItemId(itemId)) {
                showName = 0;
                int rate = Inventory::instance_->GetWeaponRate(itemId);
                if (rate > rand() % 100) {
                    showName = 1;
                }
            }
            mItemSlot.SetItem(mPosition + atn::Vector3(0.0f, 12.0f, 0.0f), 30, 15, item, num, showName,
                            mTreasure != 0 ? mTreasure->mTreasureBoxId : 0);
        }
        break;
    }
    case STATE_OPENED:
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
        mModel.SetMotionSpeed(0, 1.0f);
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        break;
    case STATE_CLOSING:
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        if (mModel.GetMotion(GIMMICK_MOTION_ID::GM_ACT02) != 0) {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 1.0f, 0, 1, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
            mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
            mModel.SetMotionSpeed(0, -1.0f);
        }
        break;
    default:
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        break;
    }
    mState = param->mState;
    return mState;
}

void TreasureBox::SetGimmickState(int state) {
    ScriptParam param(STATE_CLOSED);
    switch (state) {
    case 2:
    case 3:
    case 4:
        param.mState = STATE_OPENED;
        break;
    case 6:
        param.mState = STATE_REMOVED;
        break;
    }
    ScriptTrigger(&param);
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

int TreasureBox::GetInfo(int kind) {
    return mItemIndex;
}

void TreasureBox::Slot24(int giveItem, int treasureNo) {
    if (giveItem == 0) {
        mTreasure = db::GetTreasureTable(treasureNo);
    } else {
        mItemSlot.GiveItem();
    }
}

atn::Model* TreasureBox::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
