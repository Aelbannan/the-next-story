#include "ShopBuySell.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <macros.h>

#include "CampCommon.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Pad.h"
#include "atn/SoundHandle.h"
#include "db/CharaParam.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "db/MemberTable.h"
#include "std/basic_string.h"

ShopBuySell* ShopBuySell::instance_;

static const int sParamTexts[5] = {19, 22, 21, 20, 18};  // 0x80761670, name descriptive: texts of the parameters
static const int sWeaponParams[3] = {0, 4, 2};  // 0x80761684, name descriptive: parameters shown for a weapon
static const int sArmorParams[3] = {1, 3, 2};  // 0x80761690, name descriptive: parameters shown for armor

ShopBuySell* ShopBuySell::CreateInstance(atn::Task* parent, int shopType, int shopNo, int town) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) ShopBuySell(parent, shopType, shopNo, town);
    }
    return instance_;
}

ShopBuySell::ShopBuySell(atn::Task* parent, int shopType, int shopNo, int town)
    : ShopBase(parent, shopType, shopNo, town), mIsLoaded(0), mMenuCursor(0), mListCursor(0), mListTop(0) {
    if (shopType == 4) {
        mTopBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_sell_top_base.d2a", 0);
        mTopBase->SetTaskPause(1);
    } else {
        mTopBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_top_base.d2a", 0);
        mTopBase->SetTaskPause(1);
    }

    mStatusBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_status_base.d2a", 0);
    mStatusBase->SetTaskPause(1);

    for (int i = 0; i < MEMBER_MAX; i++) {
        mStatusList[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_status_list.d2a", 0);
        mStatusList[i]->SetTaskPause(1);
    }

    for (int i = 0; i < MEMBER_MAX; i++) {
        for (int j = 0; j < PARAM_MAX; j++) {
            mStatusUp[i][j] = Layout::SetTask(this, "data/d2anime/shop_status_up_loop.d2a");
            mStatusUp[i][j]->SetTaskPause(1);
            mStatusDown[i][j] = Layout::SetTask(this, "data/d2anime/shop_status_down_loop.d2a");
            mStatusDown[i][j]->SetTaskPause(1);
            mStatusEven[i][j] = Layout::SetTask(this, "data/d2anime/shop_status_even_loop.d2a");
            mStatusEven[i][j]->SetTaskPause(1);
        }
    }

    if (shopType == 4) {
        switch (shopNo) {
        case 1:
            mCategory = 1;
            break;
        case 2:
            mCategory = 2;
            break;
        case 3:
            mCategory = 3;
            break;
        case 4:
            mCategory = 0;
            break;
        case 5:
            mCategory = 4;
            break;
        case 98:
            mCategory = 98;
            break;
        case 99:
            mCategory = 99;
            break;
        default:
            mCategory = 6;
            break;
        }
    }
}

ShopBuySell::~ShopBuySell() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool ShopBuySell::Query() {
    if (IsChildTaskAllQueried() && !IsLoadingLayouts()) {
        InitShop();
        ParseFile(mShopFile.GetBuffer(), mShopFile.GetSize());

        StartTextLayout(mTopBase, 0.0f, 1, 1.0f, 0);
        mTopBase->FreezeTask();
        mStatusBase->SetTaskPause(0);
        mStatusBase->SetLoop(0);
        mStatusBase->FreezeTask();

        for (int i = 0; i < MEMBER_MAX; i++) {
            mStatusList[i]->SetTaskPause(0);
            mStatusList[i]->SetLoop(0);
            mStatusList[i]->FreezeTask();
        }

        for (int i = 0; i < MEMBER_MAX; i++) {
            for (int j = 0; j < PARAM_MAX; j++) {
                mStatusUp[i][j]->SetTaskPause(0);
                mStatusUp[i][j]->SetLoop(1);
                mStatusUp[i][j]->SetStep(0.0f);
                mStatusUp[i][j]->SetTimer(10.0f);
                mStatusUp[i][j]->FreezeTask();

                mStatusDown[i][j]->SetTaskPause(0);
                mStatusDown[i][j]->SetLoop(1);
                mStatusDown[i][j]->SetStep(0.0f);
                mStatusDown[i][j]->SetTimer(10.0f);
                mStatusDown[i][j]->FreezeTask();

                mStatusEven[i][j]->SetTaskPause(0);
                mStatusEven[i][j]->SetLoop(1);
                mStatusEven[i][j]->SetStep(0.0f);
                mStatusEven[i][j]->SetTimer(10.0f);
                mStatusEven[i][j]->FreezeTask();
            }
        }

        mIsLoaded = 1;
        return true;
    }
    return false;
}

void ShopBuySell::Execute() {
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
    case STATE_BUY_LIST:
        UpdateBuyList();
        break;
    case STATE_SELL_LIST:
        UpdateSellList();
        break;
    case STATE_BUY_COUNT:
        UpdateBuyCount();
        break;
    case STATE_SELL_COUNT:
        UpdateSellCount();
        break;
    }
    UpdateLayouts();
}

void ShopBuySell::Draw() {
    HideLayouts();
    mTopBase->FreezeTask();
    HideLayout(mStatusBase);
    for (int i = 0; i < MEMBER_MAX; i++) {
        HideLayout(mStatusList[i]);
    }
    for (int i = 0; i < MEMBER_MAX; i++) {
        for (int j = 0; j < PARAM_MAX; j++) {
            mStatusUp[i][j]->FreezeTask();
            mStatusDown[i][j]->FreezeTask();
            mStatusEven[i][j]->FreezeTask();
        }
    }

    switch (mState) {
    case STATE_TOP_MENU: {
        mTopBase->MeltTask();
        char name[64];
        sprintf(name, "lw_list_text_select%02d", mMenuCursor);
        MenuCommonTask::instance_->SetTextCursor(mTopBase, name, 0);
        break;
    }
    case STATE_BUY_LIST:
        DrawBuyList();
        if (mShopItems.size() != 0 && mListCursor < (int)mShopItems.size()) {
            ShopItem* item = &mShopItems[mListCursor];
            DrawPartyStatus(item->mItemId);
            DrawMarketPrice(item->mItemId);
            SetHelpText(item->mItemId, item->mIsKnown);
        }
        if (mShopItems.size() == 0) {
            mMaterialNoitem->MeltTask();
        } else {
            SetListCursor(mMaterialListBase, mMaterialList[mListCursor - mListTop], mListCursor, mListTop, 0);
        }
        break;
    case STATE_SELL_LIST:
        DrawSellSelect();
        break;
    case STATE_MESSAGE:
    case STATE_QUESTION:
        DrawLastState();
        break;
    case STATE_BUY_COUNT:
        DrawBuyList();
        if (mShopItems.size() != 0 && mListCursor < (int)mShopItems.size()) {
            ShopItem* item = &mShopItems[mListCursor];
            DrawPartyStatus(item->mItemId);
            SetHelpText(item->mItemId, item->mIsKnown);
        }
        SetListCursor(mMaterialListBase, mMaterialList[mListCursor - mListTop], mListCursor, mListTop, 1);
        SetCountRow(mListCursor - mListTop);
        break;
    case STATE_SELL_COUNT:
        DrawSellCount();
        break;
    }
}

void ShopBuySell::ChangeState(int state) {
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
        mTop = 0;
        if (mShopType == SHOP_TYPE_ONLY_SELL) {
            mItemNum = 2;
            mRowNum = 2;
        } else {
            mItemNum = 3;
            mRowNum = 3;
        }
        break;
    case STATE_BUY_LIST:
        mCursor = mListCursor;
        mTop = mListTop;
        mRowNum = 10;
        ParseFile(mShopFile.GetBuffer(), mShopFile.GetSize());
        mItemNum = mShopItems.size();
        if (mCursor >= (int)mShopItems.size()) {
            mCursor = MAX(0, (int)mShopItems.size() - 1);
        }
        if (mLastState == STATE_TOP_MENU) {
            mCursor = 0;
            mTop = 0;
            mListCursor = 0;
            mListTop = 0;
        }
        if (mShopItems.size() == 0) {
            PlaySystemSe(11);
            ShowMessage(1, 9, 0);
            mState = STATE_TOP_MENU;
            ChangeState(STATE_MESSAGE);
        }
        break;
    case STATE_SELL_LIST:
        mCursor = mSellCursor;
        mTop = mSellTop;
        mRowNum = 10;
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
    case STATE_BUY_COUNT:
        mIsActive = 0;
        mCount = 1;
        mCountMax = GetBuyNumMax(&mShopItems[mListCursor]);
        mMaterialCount->SetTimer(0.0f);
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
    }
}

void ShopBuySell::AcceptQuestion(int question) {
    if (question == QUESTION_TOO_MUCH_MONEY) {
        SellItem(&mSellItems[mSellCursor], mCount);
        MakeSellList();
        PlaySystemSe(25);
        ChangeState(STATE_SELL_LIST);
    } else {
        ChangeState(STATE_TOP_MENU);
    }
}

void ShopBuySell::UpdateTopMenu() {
    MoveCursor(1);
    mMenuCursor = mCursor;
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        int cursor = mMenuCursor;
        if (mShopType == SHOP_TYPE_ONLY_SELL) {
            cursor++;
        }
        switch (cursor) {
        case 0:
            PlaySystemSe(1);
            ChangeState(STATE_BUY_LIST);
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

void ShopBuySell::UpdateBuyList() {
    MoveListCursorScroll(1);
    mListCursor = mCursor;
    mListTop = mTop;
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        int message = CheckBuy(&mShopItems[mListCursor]);
        if (message == 0) {
            PlaySystemSe(1);
            ChangeState(STATE_BUY_COUNT);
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

void ShopBuySell::UpdateBuyCount() {
    ChangeCount();
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        BuyItem(&mShopItems[mListCursor], mCount);
        ParseFile(mShopFile.GetBuffer(), mShopFile.GetSize());
        PlaySystemSe(25);
        ChangeState(STATE_BUY_LIST);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_BUY_LIST);
    }
}

void ShopBuySell::DrawLastState() {
    if (mLastState == STATE_TOP_MENU) {
        mTopBase->MeltTask();
    } else if (mLastState == STATE_BUY_LIST) {
        DrawBuyList();
        if (mShopItems.size() != 0 && mListCursor < (int)mShopItems.size()) {
            ShopItem* item = &mShopItems[mListCursor];
            DrawPartyStatus(item->mItemId);
            DrawMarketPrice(item->mItemId);
        }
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
    }
}

void ShopBuySell::DrawBuyList() {
    char name[64];

    Inventory* inventory = Inventory::instance_;
    mMaterialListBase->MeltTask();
    mMaterialContent->MeltTask();
    mMaterialContent->SetVInt("myMoney", Inventory::instance_->mMoney, 0);
    if (mListCursor < (int)mShopItems.size()) {
        mMaterialContent->SetVInt("itemNum", inventory->GetTotalItemNum(mShopItems[mListCursor].mItemId), 0);
    }
    MoveScrollBar(mMaterialListBase, mTop, mShopItems.size(), 10);

    atn::D2ARect rect;
    for (int i = 0; i < 10; i++) {
        sprintf(name, "list_point%d", i + 1);
        rect = mMaterialListBase->GetRect(name);
        mMaterialList[i]->SetVariableRect("basePos", rect);
        int index = i + mTop;
        if (index < (int)mShopItems.size()) {
            int icon;
            const ShopItem* shopItem = &mShopItems[index];
            const db::Item* item = db::GetItem(shopItem->mItemId);
            if (shopItem->mIsKnown != 0) {
                std::wstring itemName(item->mName);
                if (shopItem->mName[0] != 0) {
                    itemName += shopItem->mName;
                }
                mMaterialList[i]->SetVariableString("itemName", itemName.c_str());
                mMaterialList[i]->SetVariableNumber("num", inventory->GetTotalItemNum(shopItem->mItemId), 0);
                icon = Inventory::instance_->GetIconCell(item);
            } else {
                const ArmsParam* weapon = db::GetWeaponByItemId(shopItem->mItemId);
                if (weapon != 0) {
                    mMaterialList[i]->SetVariableString("itemName",
                                                        GameTextList::instance_->GetText(
                                                            weapon->mKind + ID_WEAPON_UNKNOWN_NAME_NONE));
                } else {
                    mMaterialList[i]->SetVariableString("itemName", L"WEAPON");
                }
                mMaterialList[i]->SetVariableString("num", L"--");
                icon = Inventory::instance_->GetUnknownIconCell();
            }
            if (shopItem->mCanBuy != 0) {
                mMaterialList[i]->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
            } else {
                mMaterialList[i]->SetVariableColor("itemCol", 100.0f, 100.0f, 100.0f);
            }
            mMaterialList[i]->SetVariableFloat("nonePrice", 0.0f);
            mMaterialList[i]->SetVariableFloat("showPrice", 1.0f);
            mMaterialList[i]->SetVariableNumber("price", shopItem->mPrice, 0);
            atn::Vector4 uv = Inventory::instance_->GetIconUv(icon);
            mMaterialList[i]->SetVariableUv("iconUv", uv);
            mMaterialList[i]->MeltTask();
        }
    }
}

void ShopBuySell::DrawPartyStatus(int itemId) {
    const db::Item* item = db::GetItem(itemId);
    if (item != 0 &&
        (item->mMenuCategory == db::Item::CATEGORY_WEAPON || item->mMenuCategory == db::Item::CATEGORY_ARMOR ||
         item->mMenuCategory == db::Item::CATEGORY_GROWTH)) {
        mStatusBase->MeltTask();
        int row = 0;
        DrawMemberStatus(itemId, 0, row++);
        const db::MemberTable* member = db::GetMember(GameTask::instance_->GetChapterNo());
        if (member != 0) {
            for (unsigned int i = 1; i < db::NUM_MEMBERS; i++) {
                if (member->mCampMembers[i] != 0) {
                    DrawMemberStatus(itemId, i, row++);
                }
            }
        }
    }
}

void ShopBuySell::DrawMemberStatus(int itemId, int playerType, int row) {
    char name[64];
    atn::D2ARect rect;
    const db::CharaIdTable* chara = db::GetCharaIdTableFromCharaId(db::GetCharaIdFromPlayerType(playerType));
    atn::D2A_Task* base = mStatusBase;
    atn::D2A_Task* list = mStatusList[row];
    PlayerEquipInfo& equip = Inventory::Order()->GetEquipInfo(playerType);

    list->MeltTask();
    sprintf(name, "list_point%d", row + 1);
    rect = base->GetRect(name);
    list->SetVRect("basePos", rect);
    list->GetVars().SetVariableString("name", chara->mShortName);

    if (chara->mFaceNo > 0) {
        int col = (chara->mFaceNo - 1) % 4;
        int rowIdx = (chara->mFaceNo - 1) / 4;
        atn::Vector4 uv(0.25f * col, 0.5f * rowIdx, 0.25f * (col + 1), 0.5f * (rowIdx + 1));
        list->SetVariableUv("uv0001", uv);
        list->SetVariableUv("mask_uv0001", uv);
    }

    int diff[PARAM_MAX];
    const BattleParam* current = 0;
    const BattleParam* target = 0;
    int showDiff = 0;
    memset(diff, 0, sizeof(diff));

    if (db::IsWeaponItemId(itemId)) {
        const ArmsParam* weapon = db::GetWeaponByItemId(itemId);
        if (weapon != 0 && CanEquipWeapon(weapon, playerType, weapon->mCategory == ArmsParam::CATEGORY_CROSSBOW)) {
            list->GetVars().SetVariableFloat("cantEquip", 0.0f);
            current = GetArmsParam(weapon->mCategory,
                                   equip.mWeapon[weapon->mCategory == ArmsParam::CATEGORY_CROSSBOW].mNumber);
            target = weapon;
            showDiff = 1;
        } else {
            list->GetVars().SetVariableFloat("cantEquip", 1.0f);
        }
        if (current != 0 && target != 0) {
            diff[0] = (int)target->mAtk - (int)current->mAtk;
            diff[1] = (int)target->mMAtk - (int)current->mMAtk;
            diff[2] = 0;
        }
        for (int i = 0; i < PARAM_MAX; i++) {
            sprintf(name, "param%02d", i);
            base->GetVars().SetVariableString(name, GetMenuText(0, sParamTexts[sWeaponParams[i]]));
        }
    } else if (db::IsArmorItemId(itemId)) {
        list->GetVars().SetVariableFloat("cantEquip", 0.0f);
        const EquipParam* armor = db::GetArmorByItemId(itemId);
        float bonusDef = 0.0f;
        float bonusMdef = 0.0f;
        if (armor != 0) {
            int category = armor->mCategory;
            int number = equip.mArmor[category].mNumber;
            target = armor;
            showDiff = 1;
            const EquipParam* equipParam = db::GetEquipParam(category, number);
            current = equipParam;
            if (db::IsArmorDress(equipParam) && number >= 1000) {
                const EquipParam* dress = db::GetEquipParam(EquipParam::CATEGORY_UPPER, number);
                const EquipParam* baseArmor = db::GetEquipParam(EquipParam::CATEGORY_UPPER, number % 1000);
                if (dress != 0 && baseArmor != 0) {
                    bonusDef = dress->mDef - baseArmor->mDef;
                    bonusMdef = dress->mMDef - baseArmor->mMDef;
                }
                if (category == EquipParam::CATEGORY_UPPER) {
                    bonusDef *= -0.5f;
                    bonusMdef *= -0.5f;
                } else {
                    bonusDef *= 0.5f;
                    bonusMdef *= 0.5f;
                }
            }
        }
        if (current != 0 && target != 0) {
            diff[0] = (int)target->mDef - (int)(current->mDef + bonusDef);
            diff[1] = (int)target->mMDef - (int)(current->mMDef + bonusMdef);
            diff[2] = 0;
        }
        for (int i = 0; i < PARAM_MAX; i++) {
            sprintf(name, "param%02d", i);
            base->GetVars().SetVariableString(name, GetMenuText(0, sParamTexts[sArmorParams[i]]));
        }
    } else {
        list->GetVars().SetVariableFloat("cantEquip", 0.0f);
    }

    if (showDiff) {
        for (int i = 0; i < PARAM_MAX; i++) {
            Layout* icon;
            if (diff[i] > 0) {
                icon = mStatusUp[row][i];
            } else if (diff[i] < 0) {
                icon = mStatusDown[row][i];
            } else {
                icon = mStatusEven[row][i];
            }
            if (icon != 0) {
                int difference = abs(diff[i]);
                sprintf(name, "param%02d_updw", i);
                atn::D2ARect pos = list->GetRect(name);
                icon->MeltTask();
                icon->SetVariableRect("basePos", pos);
                icon->SetVariableNumber("paramDif", difference, 0);
            }
        }
    }
}

int ShopBuySell::GetShopType() {
    return SHOP_ICON_BUY_SELL;
}
