#include "ShopIdentify.h"

#include <stdio.h>

#include <macros.h>

#include "Config.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "CampCommon.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include "atn/SoundHandle.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "std/basic_string.h"

ShopIdentify* ShopIdentify::instance_;

ShopIdentify* ShopIdentify::CreateInstance(atn::Task* parent, int shopNo, int town) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) ShopIdentify(parent, shopNo, town);
    }
    return instance_;
}

ShopIdentify::ShopIdentify(atn::Task* parent, int shopNo, int town)
    : ShopBase(parent, SHOP_TYPE_SERVICE, shopNo, town), mIsLoaded(0), mMenuCursor(0), mListCursor(0), mListTop(0) {
    mTopBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_identify_top_base.d2a", 0);
    mTopBase->SetTaskPause(1);
    mIdentifyContent = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_identify_content.d2a", 0);
    mIdentifyContent->SetTaskPause(1);
    mIdentifyListBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_list_base.d2a", 0);
    mIdentifyListBase->SetTaskPause(1);
    for (int i = 0; i < ROW_MAX; i++) {
        mIdentifyList[i] = Layout::SetTask(this, "/data/d2anime/shop_material_list.d2a");
        mIdentifyList[i]->SetTaskPause(1);
    }
    mIdentify = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_identify.d2a", 0);
    mIdentify->SetTaskPause(1);
}

ShopIdentify::~ShopIdentify() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

// Makes the list of the items that are not identified, the last one first.
inline void ShopIdentify::MakeList() {
    mEntries.clear();
    Inventory* inventory = Inventory::instance_;
    int num = inventory->GetAppraiseNum();
    for (int i = 0; i < num; i++) {
        Entry entry;
        entry.mIndex = i;
        entry.mItemId = inventory->GetUnappraisedItemId(i);
        entry.mIsIdentified = 0;
        entry.mPrice = GetUnappraisedWeaponPrice(db::GetItem(entry.mItemId), 1.0f);
        mEntries.insert(mEntries.begin(), entry);
    }
}

bool ShopIdentify::Query() {
    if (IsChildTaskAllQueried() && !IsLoadingLayouts()) {
        InitShop();
        ParseFile(mShopFile.GetBuffer(), mShopFile.GetSize());
        MakeList();

        StartTextLayout(mTopBase, 0.0f, 1, 1.0f, 0);
        mTopBase->FreezeTask();
        mIdentifyContent->SetTaskPause(0);
        mIdentifyContent->SetLoop(0);
        mIdentifyContent->FreezeTask();
        StartTextLayout(mIdentifyListBase, 0.0f, 1, 0.0f, 0);
        for (int i = 0; i < ROW_MAX; i++) {
            PlayLayout(mIdentifyList[i], 0.0f, 1, 1.0f, 0);
            mIdentifyList[i]->FreezeTask();
        }
        mIdentify->SetTaskPause(0);
        mIdentify->SetLoop(0);
        mIdentify->FreezeTask();
        mIsLoaded = 1;
        return true;
    }
    return false;
}

void ShopIdentify::Execute() {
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
    case STATE_ITEM_LIST:
        UpdateItemList();
        break;
    case STATE_RESULT:
        UpdateResult();
        break;
    case STATE_SELL_LIST:
        UpdateSellList();
        break;
    case STATE_SELL_COUNT:
        UpdateSellCount();
        break;
    }
    UpdateLayouts();
}

void ShopIdentify::Draw() {
    HideLayouts();
    mTopBase->FreezeTask();
    HideLayout(mIdentifyContent);
    mIdentifyListBase->FreezeTask();
    for (int i = 0; i < ROW_MAX; i++) {
        HideLayout(mIdentifyList[i]);
    }
    mIdentify->FreezeTask();

    switch (mState) {
    case STATE_TOP_MENU: {
        mTopBase->MeltTask();
        char name[64];
        sprintf(name, "lw_list_text_select%02d", mMenuCursor);
        MenuCommonTask::instance_->SetTextCursor(mTopBase, name, 0);
        break;
    }
    case STATE_ITEM_LIST: {
        DrawItemList();
        if (mListCursor < (int)mEntries.size()) {
            DrawDetails(&mEntries[mListCursor], 1);
        }
        char name[64];
        sprintf(name, "list_cursor%d", mListCursor - mListTop + 1);
        atn::D2ARect rect = mIdentifyListBase->GetRect(name);
        MenuCommonTask::instance_->SetLayoutCursor(mIdentifyList[mListCursor - mListTop], 0, &rect, 0);
        break;
    }
    case STATE_RESULT:
        DrawItemList();
        if (mListCursor < (int)mEntries.size()) {
            Entry* entry = &mEntries[mListCursor];
            DrawDetails(entry, 0);
            DrawResult(entry);
        }
        break;
    case STATE_MESSAGE:
    case STATE_QUESTION:
        DrawLastState();
        break;
    case STATE_SELL_LIST:
        DrawSellSelect();
        break;
    case STATE_SELL_COUNT:
        DrawSellCount();
        break;
    }
}

void ShopIdentify::ChangeState(int state) {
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
        mItemNum = 3;
        mTop = 0;
        mRowNum = 3;
        break;
    case STATE_ITEM_LIST:
        if (mLastState == STATE_TOP_MENU) {
            MakeList();
            mListCursor = 0;
            mListTop = 0;
            mTop = 0;
        }
        if (mEntries.empty()) {
            PlaySystemSe(11);
            ShowMessage(1, 11, 0);
            mState = STATE_TOP_MENU;
            ChangeState(STATE_MESSAGE);
        } else {
            mCursor = mListCursor;
            mTop = mListTop;
            mItemNum = mEntries.size();
            mRowNum = ROW_MAX;
        }
        break;
    case STATE_SELL_LIST:
        mCursor = mSellCursor;
        mTop = mSellTop;
        mRowNum = ROW_MAX;
        MakeSellList();
        if (mLastState == STATE_TOP_MENU) {
            mCursor = 0;
            mTop = 0;
            mSellCursor = 0;
            mSellTop = 0;
        }
        if (mSellItems.size() == 0) {
            PlaySystemSe(11);
            ShowMessage(1, 10, 0);
            mState = STATE_TOP_MENU;
            ChangeState(STATE_MESSAGE);
        }
        break;
    case STATE_SELL_COUNT:
        mIsActive = 0;
        mCount = 1;
        if (mSellItems[mSellCursor].mIsKnown != 0) {
            mCountMax = Inventory::instance_->GetItemNum(mSellItems[mSellCursor].mItemId);
        } else {
            mCountMax = 1;
        }
        mMaterialCount->SetTimer(0.0f);
        break;
    case STATE_RESULT:
        mIsActive = 0;
        mIdentify->SetTimer(0.0f);
        break;
    case STATE_QUESTION:
        mIsActive = 0;
        break;
    }
}

void ShopIdentify::AcceptQuestion(int question) {
    Entry* entry = &mEntries[mListCursor];
    if (question == QUESTION_IDENTIFY) {
        PlaySystemSe(28);
        ChangeState(STATE_RESULT);
        Inventory::instance_->SubMoney(entry->mPrice);
    } else if (question == QUESTION_TOO_MUCH_MONEY) {
        SellItem(&mSellItems[mSellCursor], mCount);
        MakeSellList();
        PlaySystemSe(25);
        ChangeState(STATE_SELL_LIST);
    } else if (question == QUESTION_SELL) {
        int next = SellIdentifiedItem(mListCursor, 1);
        PlaySystemSe(25);
        ChangeState(next);
    } else {
        PlaySystemSe(1);
        ChangeState(STATE_ITEM_LIST);
    }
}

void ShopIdentify::CloseMessage(int no) {
    if (no == 17) {
        mLastState = SellIdentifiedItem(mListCursor, 0);
        PlaySystemSe(25);
    }
}

int ShopIdentify::SellIdentifiedItem(int& index, int takeItem) {
    Entry* entry = &mEntries[index];
    int price = GetSellPrice(db::GetItem(entry->mItemId), 1, 1.0f, 1.0f, 1.0f);
    if (takeItem) {
        Inventory::instance_->SubItem(entry->mItemId, 1);
    }
    Inventory::instance_->AddMoney(price);
    mEntries.erase(mEntries.begin() + index);
    if (!mEntries.empty()) {
        if (mEntries.size() <= ROW_MAX) {
            index = MIN(index, ROW_MAX - 1);
            mListTop = 0;
            if ((int)mEntries.size() <= index) {
                index = mEntries.size() - 1;
            }
        } else {
            if ((int)mEntries.size() < index + ROW_MAX) {
                index = mEntries.size() - ROW_MAX;
            }
            if ((int)mEntries.size() <= index) {
                index = mEntries.size() - 1;
            }
        }
        return STATE_ITEM_LIST;
    }
    return STATE_TOP_MENU;
}

void ShopIdentify::UpdateTopMenu() {
    MoveCursor(1);
    mMenuCursor = mCursor;
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        switch (mMenuCursor) {
        case 0:
            PlaySystemSe(1);
            ChangeState(STATE_ITEM_LIST);
            break;
        case 1:
            PlaySystemSe(1);
            ChangeState(STATE_SELL_LIST);
            break;
        case 2:
            PlaySystemSe(2);
            ChangeState(STATE_CLOSE);
            break;
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_CLOSE);
    }
}

inline int ShopIdentify::GetMessage(Entry* entry) {
    Inventory* inventory = Inventory::instance_;
    if (entry->mIsIdentified) {
        const db::Item* item = db::GetItem(entry->mItemId);
        if (item != 0 && !CanSell(item)) {
            return 3;
        }
        if (Inventory::instance_->GetItemNum(entry->mItemId) <= 0) {
            return 16;
        }
        return 6;
    }
    return inventory->mMoney < entry->mPrice;
}

void ShopIdentify::UpdateItemList() {
    MoveListCursorScroll(1);
    mListCursor = mCursor;
    mListTop = mTop;
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        int message = GetMessage(&mEntries[mListCursor]);
        if (message == 0) {
            PlaySystemSe(1);
            ShowQuestion(1, QUESTION_IDENTIFY, 0);
            ChangeState(STATE_QUESTION);
        } else if (message == 6) {
            PlaySystemSe(1);
            ShowQuestion(1, QUESTION_SELL, 0);
            ChangeState(STATE_QUESTION);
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

inline void ShopIdentify::RemoveUnidentified(const Entry& entry) {
    for (unsigned int i = 0; i < mEntries.size(); i++) {
        if (mEntries[i].mIndex > entry.mIndex) {
            mEntries[i].mIndex--;
        }
    }
    Inventory::instance_->FinishAppraise(entry.mIndex);
}

void ShopIdentify::UpdateResult() {
    if (mIdentify->IsFinished()) {
        atn::Pad* pad = atn::Pad::instance_;
        if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) || pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
            mEntries[mListCursor].mIsIdentified = 1;
            int num = Inventory::instance_->GetTotalItemNum(mEntries[mListCursor].mItemId);
            RemoveUnidentified(mEntries[mListCursor]);
            PlaySystemSe(1);
            if (num >= 10) {
                ShowMessage(1, 17, 0);
                ChangeState(STATE_MESSAGE);
            } else {
                ChangeState(STATE_ITEM_LIST);
            }
        }
    }
}

void ShopIdentify::DrawLastState() {
    if (mLastState == STATE_TOP_MENU) {
        mTopBase->MeltTask();
    } else if (mLastState == STATE_SELL_LIST) {
        DrawSellItems();
    } else if (mLastState == STATE_SELL_COUNT) {
        DrawSellItems();
        if (mSellItems.size() != 0 && mSellCursor < (int)mSellItems.size()) {
            OwnedItem* item = &mSellItems[mSellCursor];
            DrawMarketPrice(item->mItemId);
            DrawEquipDetails(item->mItemId);
            SetHelpText(item->mItemId, item->mIsKnown);
        }
        SetListCursor(mMaterialListBase, mMaterialList[mSellCursor - mSellTop], mSellCursor, mSellTop, 1);
    } else if (mLastState == STATE_ITEM_LIST || mLastState == STATE_RESULT) {
        DrawItemList();
        if (mListCursor < (int)mEntries.size()) {
            DrawDetails(&mEntries[mListCursor], 1);
        }
        char name[64];
        sprintf(name, "list_cursor%d", mListCursor - mListTop + 1);
        atn::D2ARect rect = mIdentifyListBase->GetRect(name);
        MenuCommonTask::instance_->SetLayoutCursor(mIdentifyList[mListCursor - mListTop], 0, &rect, 1);
    }
}

void ShopIdentify::DrawItemList() {
    mIdentifyListBase->MeltTask();
    MoveScrollBar(mIdentifyListBase, mTop, mEntries.size(), ROW_MAX);
    char name[64];
    atn::D2ARect rect;
    for (int i = 0; i < ROW_MAX; i++) {
        sprintf(name, "list_point%d", i + 1);
        rect = mIdentifyListBase->GetRect(name);
        mIdentifyList[i]->SetVariableRect("basePos", rect);
        mIdentifyList[i]->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
        int index = i + mTop;
        if (index < (int)mEntries.size()) {
            int icon;
            Entry* entry = &mEntries[index];
            const db::Item* item = db::GetItem(entry->mItemId);
            if (entry->mIsIdentified) {
                mIdentifyList[i]->SetVariableString("itemName", item->mName);
                mIdentifyList[i]->SetVariableFloat("showPrice", 0.0f);
                mIdentifyList[i]->SetVariableFloat("nonePrice", 1.0f);
                mIdentifyList[i]->SetVariableString("price", L"");
                mIdentifyList[i]->SetVariableString("num", L"1");
                icon = Inventory::instance_->GetIconCell(item);
                if (!CanSell(item) || Inventory::instance_->GetItemNum(entry->mItemId) <= 0) {
                    mIdentifyList[i]->SetVariableColor("itemCol", 128.0f, 128.0f, 128.0f);
                }
            } else {
                const ArmsParam* weapon = db::GetWeaponByItemId(entry->mItemId);
                if (weapon != 0) {
                    mIdentifyList[i]->SetVariableString("itemName",
                                                        GameTextList::instance_->GetText(
                                                            weapon->mKind + ID_WEAPON_UNKNOWN_NAME_NONE));
                } else {
                    mIdentifyList[i]->SetVariableString("itemName", L"WEAPON");
                }
                mIdentifyList[i]->SetVariableFloat("showPrice", 1.0f);
                mIdentifyList[i]->SetVariableFloat("nonePrice", 0.0f);
                mIdentifyList[i]->SetVariableNumber("price", entry->mPrice, 0);
                mIdentifyList[i]->SetVariableString("num", L"1");
                icon = Inventory::instance_->GetUnknownIconCell();
            }
            atn::Vector4 uv = Inventory::instance_->GetIconUv(icon);
            mIdentifyList[i]->SetVariableUv("iconUv", uv);
            mIdentifyList[i]->MeltTask();
        }
    }
}

void ShopIdentify::DrawDetails(Entry* entry, int showHelp) {
    mIdentifyContent->MeltTask();
    mIdentifyContent->SetVInt("myMoney", Inventory::instance_->mMoney, 0);
    const db::Item* item = db::GetItem(entry->mItemId);
    if (entry->mIsIdentified == 0 || (item != 0 && !CanSell(item))) {
        mIdentifyContent->GetVars().SetVariableFloat("showSell", 0.0f);
    } else {
        mIdentifyContent->GetVars().SetVariableFloat("showSell", 1.0f);
        mIdentifyContent->SetVInt("price", GetSellPrice(item, 1, 1.0f, 1.0f, 1.0f), 0);
    }
    float width = atn::Font::instance_->GetFontSizeUnicode(
        14.0f, mIdentifyContent->GetVariableString("string0012(1)")->GetValue(0, 0).c_str(), true, 1, 0.0f);
    mIdentifyContent->GetVars().SetVariablePos("pos0011", 175.0f - width - 16.0f, 0);
    width = atn::Font::instance_->GetFontSizeUnicode(
        14.0f, mIdentifyContent->GetVariableString("string0010(1)")->GetValue(0, 0).c_str(), true, 1, 0.0f);
    mIdentifyContent->GetVars().SetVariablePos("pos0009", 175.0f - width - 16.0f, 0);
    if (showHelp) {
        if (entry->mIsIdentified) {
            const db::Item* help = db::GetItem(entry->mItemId);
            if (help != 0) {
                MenuCommonTask::instance_->SetHelp(help->mHelp, 0);
            }
        } else {
            MenuCommonTask::GetInstance()->SetHelp(GetMenuText(1, ID_SHOP_UNAPPRAISED_DESC), 0);
        }
        if (Config::instance_->GetUI().mShowItemName != 0) {
            MenuCommonTask::instance_->DrawItemName(entry->mItemId);
        }
    }
}

void ShopIdentify::DrawResult(Entry* entry) {
    mIdentify->MeltTask();
    const db::Item* item = db::GetItem(entry->mItemId);
    const ArmsParam* weapon = db::GetWeaponByItemId(entry->mItemId);
    std::wstring name;
    if (weapon != 0) {
        name = GameTextList::instance_->GetText(weapon->mKind + ID_WEAPON_UNKNOWN_NAME_NONE);
    }
    mIdentify->GetVars().SetVariableString("before", GetMenuTextFormat(0, 10080, name.c_str()));
    mIdentify->GetVars().SetVariableString("after", item->mName);
    atn::Vector4 uv = Inventory::instance_->GetIconUv(Inventory::instance_->GetIconCell(item));
    mIdentify->SetVariableUv("iconUv01", uv);
    float width = atn::Font::instance_->GetFontSizeUnicode(
        14.0f, mIdentify->GetVars().GetVariableString("string0012(1)(1)")->GetValue(0, 0).c_str(), true, 1, 0.0f);
    mIdentify->GetVars().SetVariablePos("pos0011", 155.0f - width - 16.0f, 0);
}

void ShopIdentify::RefreshList() {
    if (mState == STATE_SELL_LIST) {
        MakeSellList();
    }
}

int ShopIdentify::GetShopType() {
    return SHOP_ICON_IDENTIFY;
}
