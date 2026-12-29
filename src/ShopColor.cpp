#include "ShopColor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CampCommon.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/Csv.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Pad.h"
#include "atn/SoundHandle.h"
#include "atn/StringUtil.h"
#include "db/Item.h"

ShopColor* ShopColor::instance_;

ShopColor* ShopColor::CreateInstance(atn::Task* parent, int shopNo, int town) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) ShopColor(parent, shopNo, town);
    }
    return instance_;
}

ShopColor::ShopColor(atn::Task* parent, int shopNo, int town)
    : ShopBase(parent, SHOP_TYPE_SERVICE, shopNo, town), mIsLoaded(0), mMenuCursor(0), mListCursor(0), mListTop(0) {
    mTopBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_color_top_base.d2a", 0);
    mTopBase->SetTaskPause(1);
    mColorContent = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_color_content.d2a", 0);
    mColorContent->SetTaskPause(1);
    mColorInfo = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info.d2a", 0);
    mColorInfo->SetTaskPause(1);
    mColorListBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_list_base.d2a", 0);
    mColorListBase->SetTaskPause(1);
    for (int i = 0; i < ROW_MAX; i++) {
        mColorList[i] = Layout::SetTask(this, "/data/d2anime/shop_color_list.d2a");
        mColorList[i]->SetTaskPause(1);
    }
    for (int i = 0; i < NEED_MAX; i++) {
        mNeedList[i] = Layout::SetTask(this, "/data/d2anime/shop_color_list.d2a");
        mNeedList[i]->SetTaskPause(1);
    }
}

ShopColor::~ShopColor() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool ShopColor::Query() {
    if (IsChildTaskAllQueried() && !IsLoadingLayouts()) {
        InitShop();
        ParseFile(mShopFile.GetBuffer(), mShopFile.GetSize());

        StartTextLayout(mTopBase, 0.0f, 1, 1.0f, 0);
        mTopBase->FreezeTask();
        mColorContent->SetTaskPause(0);
        mColorContent->SetLoop(0);
        mColorContent->FreezeTask();
        mColorInfo->SetTaskPause(0);
        mColorInfo->SetLoop(0);
        mColorInfo->SetTimerStep(-1.0f);
        StartTextLayout(mColorListBase, 0.0f, 1, 0.0f, 0);
        for (int i = 0; i < ROW_MAX; i++) {
            PlayLayout(mColorList[i], 0.0f, 1, 1.0f, 0);
            mColorList[i]->FreezeTask();
        }
        for (int i = 0; i < NEED_MAX; i++) {
            mNeedList[i]->SetTaskPause(0);
            mNeedList[i]->SetLoop(0);
            mNeedList[i]->FreezeTask();
        }
        mIsLoaded = 1;
        return true;
    }
    return false;
}

void ShopColor::Execute() {
    switch (mState) {
    case STATE_OPEN:
        UpdateOpen();
        break;
    case STATE_CLOSE:
        UpdateClose();
        break;
    case STATE_MESSAGE:
        UpdateMessage();
        break;
    case STATE_QUESTION:
        UpdateQuestion();
        break;
    case STATE_TOP_MENU:
        UpdateTopMenu();
        break;
    case STATE_COLOR_LIST:
        UpdateColorList();
        break;
    case STATE_COLOR_INFO: {
        atn::Pad* pad = atn::Pad::instance_;
        if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) || pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
            PlaySystemSe(2);
            ChangeState(STATE_COLOR_LIST);
        }
        break;
    }
    }
    if (mState == STATE_COLOR_INFO) {
        mColorInfo->SetTimerStep(1.0f);
    } else {
        mColorInfo->SetTimerStep(-1.0f);
    }
    UpdateLayouts();
}

void ShopColor::Draw() {
    HideLayouts();
    mTopBase->FreezeTask();
    HideLayout(mColorContent);
    mColorListBase->FreezeTask();
    for (int i = 0; i < ROW_MAX; i++) {
        HideLayout(mColorList[i]);
    }
    for (int i = 0; i < NEED_MAX; i++) {
        HideLayout(mNeedList[i]);
    }

    switch (mState) {
    case STATE_TOP_MENU: {
        mTopBase->MeltTask();
        char name[64];
        sprintf(name, "lw_list_text_select%02d", mMenuCursor);
        MenuCommonTask::instance_->SetTextCursor(mTopBase, name, 0);
        break;
    }
    case STATE_COLOR_LIST: {
        DrawColorList();
        if (mListCursor < (int)mEntries.size()) {
            DrawMaterials(&mEntries[mListCursor]);
        }
        if (!mEntries.empty()) {
            char name[64];
            sprintf(name, "list_cursor%d", mListCursor - mListTop + 1);
            atn::D2ARect rect = mColorListBase->GetRect(name);
            MenuCommonTask::instance_->SetLayoutCursor(mColorList[mListCursor - mListTop], 0, &rect, 0);
        }
        break;
    }
    case STATE_COLOR_INFO:
        DrawColorList();
        if (mListCursor < (int)mEntries.size()) {
            DrawMaterials(&mEntries[mListCursor]);
        }
        break;
    case STATE_MESSAGE:
        if (mLastState == STATE_TOP_MENU) {
            mTopBase->MeltTask();
        } else {
            DrawColorList();
            if (mListCursor < (int)mEntries.size()) {
                DrawMaterials(&mEntries[mListCursor]);
            }
        }
        break;
    }
}

void ShopColor::ParseFile(const char* text, unsigned int size) {
    mEntries.clear();
    atn::Csv csv;
    csv.SetData(text, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strncmp(cell, ";", 1) == 0) {
            continue;
        }
        if (strcmp(cell, "shopTitle") == 0) {
            mShopTitle = ::atoi(csv.GetNextCell());
            continue;
        }
        if (strcmp(cell, "shopName") == 0) {
            mShopName = ::atoi(csv.GetNextCell());
            continue;
        }
        DyeEntry entry;
        entry.mItemId = atn::atoi(cell);
        if (db::GetItem(entry.mItemId) == 0) {
            continue;
        }
        for (int i = 0; i < NEED_MAX; i++) {
            entry.mNeedItem[i] = atn::atoi(csv.GetNextCell());
            entry.mNeedNum[i] = atn::atoi(csv.GetNextCell());
        }
        if (Inventory::instance_->GetItemNum(entry.mItemId) > 0) {
            entry.mIsOwned = 1;
        } else {
            entry.mIsOwned = 0;
        }
        entry.mHasAnyItem = 0;
        if (entry.mIsOwned != 0) {
            entry.mHasAnyItem = 1;
        }
        for (int i = 0; i < NEED_MAX; i++) {
            if (Inventory::instance_->GetItemNum(entry.mNeedItem[i]) > 0) {
                entry.mHasAnyItem = 1;
                break;
            }
        }
        mEntries.push_back(entry);
    } while (csv.NextLine());
}

void ShopColor::ChangeState(int state) {
    mIsActive = 1;
    mLastState = mState;
    mState = state;
    switch (state) {
    case STATE_CLOSE:
        mIsActive = 0;
        StartClose();
        break;
    case STATE_TOP_MENU:
        mCursor = mMenuCursor;
        mItemNum = 2;
        mTop = 0;
        mRowNum = 2;
        break;
    case STATE_COLOR_LIST:
        ParseFile(mShopFile.GetBuffer(), mShopFile.GetSize());
        mCursor = mListCursor;
        mTop = mListTop;
        mItemNum = mEntries.size();
        mRowNum = ROW_MAX;
        break;
    }
}

void ShopColor::AcceptQuestion(int question) {
    if (question == QUESTION_TOO_MUCH_MONEY) {
        SellItem(&mSellItems[mSellCursor], mCount);
        MakeSellList();
        PlaySystemSe(25);
        ChangeState(STATE_SELL_LIST);
    } else {
        PlaySystemSe(2);
        ChangeState(STATE_COLOR_LIST);
    }
}

void ShopColor::UpdateTopMenu() {
    MoveCursor(1);
    mMenuCursor = mCursor;
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        switch (mMenuCursor) {
        case 0:
            PlaySystemSe(1);
            ChangeState(STATE_COLOR_LIST);
            break;
        case 1:
            PlaySystemSe(2);
            ChangeState(STATE_CLOSE);
            break;
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_CLOSE);
    }
}

void ShopColor::UpdateColorList() {
    MoveListCursorScroll(1);
    mListCursor = mCursor;
    mListTop = mTop;
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        DyeEntry* entry = &mEntries[mListCursor];
        int message = MakeColor(entry);
        if (message == 0) {
            const db::Item* item = db::GetItem(entry->mItemId);
            if (item != 0) {
                wchar_t text[64];
                atn::swprintf(text, GameTextList::instance_->GetText(ID_ITEM_CHANGE), item->mName);
                mColorInfo->GetVars().SetVariableString("warning_msg", text);
            }
            PlaySystemSe(25);
            ChangeState(STATE_COLOR_INFO);
        } else {
            PlaySystemSe(11);
            ShowMessage(1, message, 0);
            ChangeState(STATE_MESSAGE);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_TOP_MENU);
    }
}

int ShopColor::MakeColor(DyeEntry* entry) {
    if (entry->mIsOwned != 0) {
        return 2;
    }
    for (int i = 0; i < NEED_MAX; i++) {
        const db::Item* item = db::GetItem(entry->mNeedItem[i]);
        if (item != 0 && entry->mNeedNum[i] > Inventory::instance_->GetItemNum(item->mId)) {
            return 14;
        }
    }
    Inventory::instance_->AddItem(entry->mItemId, 1, 0, 0, 0, 1, 1);
    for (int i = 0; i < NEED_MAX; i++) {
        if (entry->mNeedItem[i] != 0) {
            Inventory::instance_->SubItem(entry->mNeedItem[i], entry->mNeedNum[i]);
        }
    }
    return 0;
}

void ShopColor::DrawColorList() {
    Inventory* inventory = Inventory::instance_;
    mColorListBase->MeltTask();
    mColorListBase->GetVars().SetVariableFloat("ofsOn", 1.0f);
    MoveScrollBar(mColorListBase, mTop, mEntries.size(), ROW_MAX);
    atn::D2ARect rect;
    mColorContent->MeltTask();
    for (int i = 0; i < ROW_MAX; i++) {
        char name[64];
        sprintf(name, "list_point%d", i + 1);
        rect = mColorListBase->GetRect(name);
        mColorList[i]->SetVariableRect("basePos", rect);
        int index = i + mTop;
        if (index < (int)mEntries.size()) {
            const db::Item* item = db::GetItem(mEntries[index].mItemId);
            if (item != 0) {
                mColorList[i]->SetVariableString("itemName", item->mName);
                int num = inventory->GetItemNum(item->mId);
                mColorList[i]->SetVariableFloat("showPrice", 0.0f);
                mColorList[i]->SetVariableFloat("showNum2", 0.0f);
                mColorList[i]->SetVariableNumber("needNum", num, 0);
                mColorList[i]->SetVariableFloat("faceOn", 0.0f);
                atn::Vector4 uv = Inventory::instance_->GetIconUv(Inventory::instance_->GetIconCell(item));
                mColorList[i]->SetVariableUv("iconUv", uv);
                if (num == 0) {
                    mColorList[i]->SetVariableFloat("colorOn", 0.0f);
                    mColorList[i]->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
                    // BUG: G and B were meant in the second and the third line.
                    mColorList[i]->SetVariableFloat("subColorR", 180.0f);
                    mColorList[i]->SetVariableFloat("subColorR", 180.0f);
                    mColorList[i]->SetVariableFloat("subColorR", 180.0f);
                } else {
                    mColorList[i]->SetVariableFloat("colorOn", 0.0f);
                    mColorList[i]->SetVariableColor("itemCol", 128.0f, 128.0f, 128.0f);
                    // BUG: G and B were meant in the second and the third line.
                    mColorList[i]->SetVariableFloat("subColorR", 100.0f);
                    mColorList[i]->SetVariableFloat("subColorR", 100.0f);
                    mColorList[i]->SetVariableFloat("subColorR", 100.0f);
                }
                mColorList[i]->MeltTask();
            }
        }
    }
}

void ShopColor::DrawMaterials(DyeEntry* entry) {
    Inventory* inventory = Inventory::instance_;
    const db::Item* item = db::GetItem(entry->mItemId);
    if (item != 0) {
        MenuCommonTask::instance_->SetHelp(item->mHelp, 0);
    }
    atn::D2ARect rect;
    for (int i = 0; i < NEED_MAX; i++) {
        char name[64];
        sprintf(name, "NeedItem%d", i + 1);
        rect = mColorContent->GetRect(name);
        mNeedList[i]->SetVariableRect("basePos", rect);
        if (entry->mNeedItem[i] != 0) {
            mNeedList[i]->MeltTask();
            const db::Item* needItem = db::GetItem(entry->mNeedItem[i]);
            if (needItem != 0) {
                mNeedList[i]->SetVariableFloat("showNum2", 1.0f);
                mNeedList[i]->SetVariableNumber("needNum", entry->mNeedNum[i], 0);
                mNeedList[i]->SetVariableNumber("num", inventory->GetItemNum(needItem->mId), 0);
                mNeedList[i]->SetVariableFloat("faceOn", 0.0f);
                mNeedList[i]->SetVariableString("itemName", needItem->mName);
                if (entry->mNeedNum[i] <= inventory->GetItemNum(needItem->mId)) {
                    mNeedList[i]->SetVariableFloat("colorOn", 0.0f);
                    mNeedList[i]->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
                    // BUG: G and B were meant in the second and the third line.
                    mNeedList[i]->SetVariableFloat("subColorR", 180.0f);
                    mNeedList[i]->SetVariableFloat("subColorR", 180.0f);
                    mNeedList[i]->SetVariableFloat("subColorR", 180.0f);
                } else {
                    mNeedList[i]->SetVariableFloat("colorOn", 0.0f);
                    mNeedList[i]->SetVariableColor("itemCol", 128.0f, 128.0f, 128.0f);
                    // BUG: G and B were meant in the second and the third line.
                    mNeedList[i]->SetVariableFloat("subColorR", 100.0f);
                    mNeedList[i]->SetVariableFloat("subColorR", 100.0f);
                    mNeedList[i]->SetVariableFloat("subColorR", 100.0f);
                }
            }
        }
    }
}

int ShopColor::GetShopType() {
    return SHOP_ICON_COLOR;
}
