#include "ShopBase.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "GameCamera.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "Inventory.h"
#include "MarketTask.h"
#include "MenuCommonTask.h"
#include "CampCommon.h"
#include "atn/Csv.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include "atn/StringUtil.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "db/SpText.h"

enum {
    MENU_TEXT_SHOP = 465,  // titles and names of the shops
    MONEY_MAX = 999999,
    ROW_MAX = 10
};

// Texts of the five values: attack, defense, agility (always 0), magic defense and magic attack.
static const int sParamTexts[5] = {401, 402, 405, 404, 403};
static const int sWeaponParams[3] = {0, 4, 2};
static const int sArmorParams[3] = {1, 3, 2};

ShopBase::ShopBase(atn::Task* parent, int shopType, int shopNo, int town)
    : atn::Task(parent), mParentTask(parent), mShopType(shopType), mShopNo(shopNo), mTown(town), mShopTitle(0),
      mShopName(0), mIsScrollBarShown(0), mIsMessageOpen(0), mMessage(-1), mIsQuestionOpen(0), mQuestionCursor(0),
      mSellCursor(0), mSellTop(0), mState(STATE_OPEN), mOpenStep(0), mUnkF0(0), mCursor(0), mItemNum(0), mTop(0),
      mRowNum(0), mIsCountShown(0), mCountRow(0), mCountFrame(0), mCountDirection(0), mCount(0), mCountMax(0),
      mIsTownOpened(0), mIsActive(1), mGameChapter(0), mDisableAppraise(0), mDisableChapter(0), mDisableGlobalFlag(0),
      mUnk25B5C(0), mUnk25B60(0), mUnk25B64(0) {
    mPreload.Load("/preload/shop.pk", 0, 0, 1);
    mCategory = 6;
    mShopItems.clear();
    mSellItems.clear();
    mBoughtItems.clear();
    if (mTown > 0 && GameUI::instance_ != 0 && GameUI::instance_->IsTownClosed()) {
        GameUI::instance_->LoadTownPictures(town);
        mIsTownOpened = 1;
    }

    mScrollBar = atn::D2A_TaskInstance::SetTask(this, "scroll_bar.d2a");
    mScrollBar->SetTaskPause(1);
    mShopLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_logo.d2a", 0);
    mShopLogo->SetTaskPause(1);
    mCampInfo = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info.d2a", 0);
    mCampInfo->SetTaskPause(1);
    mCampInfo2 = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info2.d2a", 0);
    mCampInfo2->SetTaskPause(1);
    mMaterialContent2 = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_content2.d2a", 0);
    mMaterialContent2->SetTaskPause(1);
    mMaterialContent3 = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_content3.d2a", 0);
    mMaterialContent3->SetTaskPause(1);
    for (int i = 0; i < 2; i++) {
        mSkillList[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/shop_upgrade_skill_list.d2a");
        mSkillList[i]->SetTaskPause(1);
    }
    mMaterialListBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_list_base.d2a", 0);
    mMaterialListBase->SetTaskPause(1);
    for (int i = 0; i < ROW_MAX; i++) {
        mMaterialList[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/shop_material_list.d2a");
        mMaterialList[i]->SetTaskPause(1);
    }
    mMaterialContent = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_content.d2a", 0);
    mMaterialContent->SetTaskPause(1);
    mMaterialNoitem = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_noitem.d2a", 0);
    mMaterialNoitem->SetTaskPause(1);
    mMaterialCount = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_count.d2a", 0);
    mMaterialCount->SetTaskPause(1);

    atn::MindowsFolder* folder = mMindowsFolder.CreateFolder("ShopParam");
    folder->AddBool("disableAppraise", &mDisableAppraise, 0, 0);
    folder->AddBool("disableChapter", &mDisableChapter, 0, 0);
    folder->AddBool("disableGlobalFlag", &mDisableGlobalFlag, 0, 0);
    folder->AddInt("gameChapter", &mGameChapter, 0, MONEY_MAX, 1, 0, 0);

    if (mShopType == SHOP_TYPE_SERVICE && shopNo == SERVICE_COLOR) {
        mShopFile.LoadRequest("database/shop/color_shop.csv");
    } else {
        char path[256];
        if (mShopType == 0 && mShopNo == 0) {
            sprintf(path, "database/shop/shop_00_00.csv");
        } else {
            sprintf(path, "database/shop/shop_%02d_%02d.csv", mShopType + 1, mShopNo);
        }
        mShopFile.LoadRequest(path);
    }
}

ShopBase::~ShopBase() {}

int ShopBase::IsLoadingLayouts() {
    if (!IsChildTaskAllQueried()) {
        return 1;
    }
    if (mShopFile.IsLoading()) {
        return 1;
    }
    if (GameUI::instance_ != 0 && GameUI::instance_->IsLoadingTownPictures()) {
        return 1;
    }
    return 0;
}

void ShopBase::InitShop() {
    mPreload.Release();
    if (mTown > 0) {
        ChangeState(STATE_OPEN);
        if (GameUI::instance_ != 0 && mIsTownOpened != 0) {
            GameUI::instance_->StopTownPictures();
        }
    } else {
        ChangeState(STATE_TOP_MENU);
        PlaySystemSe(30);
    }
    StartTextLayout(mCampInfo, 0.0f, 1, -3.0f, 0);
    StartTextLayout(mCampInfo2, 0.0f, 1, -3.0f, 0);
    StartTextLayout(mShopLogo, 0.0f, 1, 1.0f, 0);
    PlayLayout(mScrollBar, 0.0f, 1, 1.0f, 0);
    StartTextLayout(mMaterialContent2, 0.0f, 1, 1.0f, 0);
    StartTextLayout(mMaterialContent3, 0.0f, 1, 1.0f, 0);
    for (int i = 0; i < 2; i++) {
        PlayLayout(mSkillList[i], 0.0f, 1, 1.0f, 0);
    }
    StartTextLayout(mMaterialContent, 0.0f, 1, 1.0f, 0);
    StartTextLayout(mMaterialNoitem, 0.0f, 1, 1.0f, 0);
    StartTextLayout(mMaterialCount, 0.0f, 1, 0.0f, 0);
    StartTextLayout(mMaterialListBase, 0.0f, 1, 0.0f, 0);
    for (int i = 0; i < ROW_MAX; i++) {
        PlayLayout(mMaterialList[i], 0.0f, 1, 1.0f, 0);
        mMaterialList[i]->FreezeTask();
    }
    DrawTitle();
}

void ShopBase::StartClose() {
    mCloseStep = 2;
    if (GameUI::instance_ != 0) {
        mCloseStep = 0;
        mUnkF0 = 0;
        if (GameUI::instance_ != 0 && mIsTownOpened != 0) {
            GameUI::instance_->CloseTownPictures();
        }
    }
}

void ShopBase::UpdateOpen() {
    if (mOpenStep == 0) {
        mOpenStep = 1;
        if (GameUI::instance_ != 0 && mIsTownOpened != 0) {
            GameUI::instance_->OpenTownPictures();
        }
    } else if (mOpenStep == 1) {
        if (GameUI::instance_ == 0 || GameUI::instance_->mTownState == GameUI::TOWN_OPEN || mIsTownOpened == 0) {
            mOpenStep = 2;
            ChangeState(STATE_TOP_MENU);
            PlaySystemSe(30);
        }
    }
}

void ShopBase::UpdateClose() {
    if (mCloseStep == 0) {
        mCloseStep = 1;
        if (GameUI::instance_ != 0 && mIsTownOpened != 0) {
            GameUI::instance_->CloseTownPictures();
        }
    } else if (mCloseStep == 1) {
        if (GameUI::instance_ == 0 || GameUI::instance_->IsTownClosed() || mIsTownOpened == 0) {
            mCloseStep = 2;
        }
    } else {
        mShopFile.Release();
        if (GameUI::instance_ != 0 && mIsTownOpened != 0) {
            GameUI::instance_->ReleaseTownPictures();
        }
        if (GameTask::instance_ != 0) {
            GameTask::instance_->CloseShop();
        }
    }
}

void ShopBase::UpdateMessage() {
    atn::Pad* pad = atn::Pad::instance_;
    bool isOpen = mIsMessageOpen == 0 || mCampInfo->IsFinished();
    if (isOpen && (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) || pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B))) {
        CloseMessage(mMessage);
        ShowMessage(0, 0, 0);
        ChangeState(mLastState);
    }
}

void ShopBase::CloseMessage(int no) {}

void ShopBase::UpdateQuestion() {
    mItemNum = 2;
    mCursor = mQuestionCursor;
    MoveCursor(1);
    mQuestionCursor = mCursor;
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mQuestionCursor == 0) {
            AcceptQuestion(mQuestion);
        } else {
            PlaySystemSe(2);
            ChangeState(mLastState);
        }
        ShowQuestion(0, 0, 0);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(mLastState);
        ShowQuestion(0, 0, 0);
    }
}

void ShopBase::UpdateSellList() {
    MoveListCursorScroll(1);
    mSellCursor = mCursor;
    mSellTop = mTop;
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mSellItems.size() == 0) {
            PlaySystemSe(11);
        } else {
            Inventory* inventory = Inventory::instance_;
            OwnedItem* item = &mSellItems[mSellCursor];
            int message;
            if (item->mIsKnown != 0 && inventory->GetItemNum(item->mItemId) <= 0) {
                message = 10;
            } else {
                message = item->mCanSell != 0 ? 0 : 3;
            }
            if (message == 0) {
                PlaySystemSe(1);
                ChangeState(STATE_SELL_COUNT);
            } else {
                PlaySystemSe(11);
                ShowMessage(1, message, 0);
                ChangeState(STATE_MESSAGE);
            }
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_TOP_MENU);
    }
}

void ShopBase::UpdateSellCount() {
    ChangeCount();
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        OwnedItem* item = &mSellItems[mSellCursor];
        int price = item->mPrice * mCount;
        if (price + Inventory::instance_->mMoney >= MONEY_MAX) {
            ShowQuestion(1, QUESTION_TOO_MUCH_MONEY, 0);
            ChangeState(STATE_QUESTION);
        } else {
            SellItem(item, mCount);
            MakeSellList();
            PlaySystemSe(25);
            ChangeState(STATE_SELL_LIST);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_SELL_LIST);
    }
}

void ShopBase::UpdateLayouts() {
    char name[64];

    DrawTitle();
    if (mCampInfo != 0) {
        if (mIsMessageOpen != 0) {
            mCampInfo->SetTimerStep(3.0f);
        } else {
            mCampInfo->SetTimerStep(-3.0f);
        }
    }
    if (mCampInfo2 != 0) {
        if (mIsQuestionOpen != 0) {
            mCampInfo2->SetTimerStep(3.0f);
            if (mCampInfo2->IsFinished()) {
                sprintf(name, "cursor_point%d", mQuestionCursor + 1);
                atn::D2ARect rect = mCampInfo2->GetRect(name);
                MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
            }
        } else {
            mCampInfo2->SetTimerStep(-3.0f);
        }
    }
    DrawCount();
}

void ShopBase::DrawTitle() {
    mShopLogo->FreezeTask();
    if (mState != STATE_OPEN && mState != STATE_CLOSE) {
        mShopLogo->MeltTask();
    }
    mScrollBar->FreezeTask();
    if (mIsScrollBarShown != 0) {
        mScrollBar->MeltTask();
        mIsScrollBarShown = 0;
    }
    mShopLogo->GetVars().SetVariableString("title", GameTextList::instance_->GetText(mShopTitle + MENU_TEXT_SHOP));
    mShopLogo->GetVars().SetVariableString("shopName", GameTextList::instance_->GetText(mShopName + MENU_TEXT_SHOP));
    switch (GetShopType()) {
    case SHOP_ICON_BUY_SELL:
        mShopLogo->GetVars().SetVariableFloat("iconType", 0.0f);
        break;
    case SHOP_ICON_COLOR:
        mShopLogo->GetVars().SetVariableFloat("iconType", 1.0f);
        break;
    case SHOP_ICON_UPGRADE:
        mShopLogo->GetVars().SetVariableFloat("iconType", 2.0f);
        break;
    case SHOP_ICON_IDENTIFY:
        mShopLogo->GetVars().SetVariableFloat("iconType", 3.0f);
        break;
    }
}

int ShopBase::GetShopType() { return SHOP_ICON_BUY_SELL; }

void ShopBase::DrawSellSelect() {
    DrawSellItems();
    if (mSellItems.size() != 0 && mSellCursor < (int)mSellItems.size()) {
        OwnedItem* item = &mSellItems[mSellCursor];
        DrawMarketPrice(item->mItemId);
        if (item->mIsKnown != 0) {
            DrawEquipDetails(item->mItemId);
        }
        SetHelpText(item->mItemId, item->mIsKnown);
    }
    if (mSellItems.size() == 0) {
        mMaterialNoitem->MeltTask();
    } else {
        SetListCursor(mMaterialListBase, mMaterialList[mSellCursor - mSellTop], mSellCursor, mSellTop, 0);
    }
}

void ShopBase::DrawSellCount() {
    DrawSellItems();
    if (mSellItems.size() != 0 && mSellCursor < (int)mSellItems.size()) {
        OwnedItem* item = &mSellItems[mSellCursor];
        DrawMarketPrice(item->mItemId);
        if (item->mIsKnown != 0) {
            DrawEquipDetails(item->mItemId);
        }
        SetHelpText(item->mItemId, item->mIsKnown);
    }
    SetListCursor(mMaterialListBase, mMaterialList[mSellCursor - mSellTop], mSellCursor, mSellTop, 1);
    SetCountRow(mSellCursor - mSellTop);
}

void ShopBase::DrawSellItems() {
    char name[64];

    Inventory* inventory = Inventory::instance_;
    mMaterialListBase->MeltTask();
    mMaterialContent->MeltTask();
    mMaterialContent->SetVInt("myMoney", Inventory::instance_->mMoney, 0);
    if (mSellCursor < (int)mSellItems.size()) {
        OwnedItem* item = &mSellItems[mSellCursor];
        if (item->mIsKnown != 0) {
            mMaterialContent->SetVInt("itemNum", inventory->GetItemNum(item->mItemId), 0);
        } else {
            mMaterialContent->SetVInt("itemNum", 1, 0);
        }
    }
    MoveScrollBar(mMaterialListBase, mTop, mSellItems.size(), ROW_MAX);

    atn::D2ARect rect;
    for (int i = 0; i < ROW_MAX; i++) {
        sprintf(name, "list_point%d", i + 1);
        rect = mMaterialListBase->GetRect(name);
        mMaterialList[i]->SetVariableRect("basePos", rect);
        int index = i + mTop;
        if (index < (int)mSellItems.size()) {
            const OwnedItem* entry = &mSellItems[index];
            const db::Item* item = db::GetItem(entry->mItemId);
            int cell;
            if (entry->mIsKnown != 0) {
                mMaterialList[i]->SetVariableString("itemName", item->mName);
                mMaterialList[i]->SetVariableNumber("num", inventory->GetItemNum(entry->mItemId), 0);
                cell = Inventory::instance_->GetIconCell(item);
            } else {
                const ArmsParam* weapon = db::GetWeaponByItemId(entry->mItemId);
                if (weapon != 0) {
                    mMaterialList[i]->SetVariableString("itemName",
                                                        GameTextList::instance_->GetText(
                                                            weapon->mKind + ID_WEAPON_UNKNOWN_NAME_NONE));
                } else {
                    mMaterialList[i]->SetVariableString("itemName", L"WEAPON");
                }
                mMaterialList[i]->SetVariableString("num", L"1");
                cell = Inventory::instance_->GetUnknownIconCell();
            }
            if (entry->mCanSell != 0) {
                mMaterialList[i]->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
                mMaterialList[i]->SetVariableFloat("nonePrice", 0.0f);
                mMaterialList[i]->SetVariableFloat("showPrice", 1.0f);
            } else {
                mMaterialList[i]->SetVariableColor("itemCol", 100.0f, 100.0f, 100.0f);
                mMaterialList[i]->SetVariableFloat("nonePrice", 1.0f);
                mMaterialList[i]->SetVariableFloat("showPrice", 0.0f);
            }
            mMaterialList[i]->SetVariableNumber("price", entry->mPrice, 0);
            atn::Vector4 uv = Inventory::instance_->GetIconUv(cell);
            mMaterialList[i]->SetVariableUv("iconUv", uv);
            mMaterialList[i]->MeltTask();
        }
    }
}

void ShopBase::ChangeCount() {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
        mCount = MIN(mCount + 1, mCountMax);
        mCountFrame = 5;
        mCountDirection = 1;
        PlaySystemSe(3);
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
        mCount = MAX(mCount - 1, 1);
        mCountFrame = 5;
        mCountDirection = 2;
        PlaySystemSe(3);
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT)) {
        mCount = MIN(mCount + 10, mCountMax);
        mCountFrame = 5;
        mCountDirection = 1;
        PlaySystemSe(3);
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT)) {
        mCount = MAX(mCount - 10, 1);
        mCountFrame = 5;
        mCountDirection = 2;
        PlaySystemSe(3);
    }
}

void HideLayout(atn::D2A_Task* task) {
    if (task != 0) {
        if (task->IsFreezeTask()) {
            task->SetTimer(0.0f);
        }
        task->FreezeTask();
    }
}

void HideLayout(MenuCommonTask::Layout* layout) {
    if (layout != 0) {
        if (layout->IsFreezeTask()) {
            layout->SetTimer(0.0f);
        }
        layout->FreezeTask();
    }
}

void ShopBase::HideLayouts() {
    HideLayout(mMaterialContent);
    HideLayout(mMaterialNoitem);
    HideLayout(mMaterialContent2);
    HideLayout(mMaterialContent3);
    for (int i = 0; i < 2; i++) {
        HideLayout(mSkillList[i]);
    }
    mMaterialListBase->FreezeTask();
    for (int i = 0; i < ROW_MAX; i++) {
        HideLayout(mMaterialList[i]);
    }
}

void ShopBase::DrawMarketPrice(int id) {
    char text[32];

    if (!MarketTask::instance_->IsMarketItem(id)) {
        return;
    }
    mMaterialContent2->MeltTask();
    int num = Inventory::instance_->GetItemNum(id);
    int average = MarketTask::instance_->GetAveragePrice(id);
    int price = MarketTask::instance_->GetPrice(id);
    if (mShopType == SHOP_TYPE_ONLY_SELL) {
        price = 1.2f * price;
    }
    int profit = 0;
    if (num > 0 && average > 0) {
        profit = price - average;
    }
    if (profit < 0) {
        profit -= profit * 2;
        sprintf(text, "%d\0", profit);  // the literal has two zeros at its end, 0x807615E3
        mMaterialContent2->GetVars().SetVariableFloat("priceUnit", strlen(text));
        mMaterialContent2->GetVars().SetVariableFloat("minus", 1.0f);
    } else {
        mMaterialContent2->GetVars().SetVariableFloat("minus", 0.0f);
    }
    mMaterialContent2->SetVInt("average", average, 0);
    mMaterialContent2->SetVInt("profit", profit, 0);
}

void ShopBase::DrawEquipDetails(int id) {
    char name[64];
    wchar_t text[256];

    if (db::GetItem(id) == 0) {
        return;
    }
    if (db::GetArmorByItemId(id) == 0 && db::GetWeaponByItemId(id) == 0) {
        return;
    }
    mMaterialContent3->MeltTask();

    atn::D2ARect rect;
    for (int i = 0; i < 2; i++) {
        sprintf(name, "skill_point%d", i + 1);
        rect = mMaterialContent3->GetRect(name);
        mSkillList[i]->SetVariableRect("basePos", rect);
    }

    int isWeapon;
    const EquipParam* armor = db::GetArmorByItemId(id);
    const ArmsParam* weapon = db::GetWeaponByItemId(id);
    for (int i = 0; i < 2; i++) {
        const db::wp::SP* skill = 0;
        if (armor != 0) {
            skill = &armor->mSPs[i];
        } else if (weapon != 0) {
            skill = &weapon->mSPs[i];
        }
        if (skill != 0 && MakeSpText(text, skill)) {
            mSkillList[i]->MeltTask();
            mSkillList[i]->SetVariableString("skillName", text);
        }
    }

    const BattleParam* param;
    const EquipParam* lower = 0;
    if (armor != 0) {
        if (db::IsArmorDress(armor)) {
            lower = db::GetEquipParam(EquipParam::CATEGORY_LOWER, armor->mNumber);
        }
        param = armor;
        isWeapon = 0;
    } else {
        param = weapon;
        isWeapon = 1;
    }
    int values[5];
    memset(values, 0, sizeof(values));
    if (param != 0) {
        values[0] = param->mAtk;
        values[1] = param->mDef;
        values[2] = 0;
        values[3] = param->mMDef;
        values[4] = param->mMAtk;
    }
    if (lower != 0) {
        values[0] += (int)lower->mAtk;
        values[1] += (int)lower->mDef;
        values[3] += (int)lower->mMDef;
        values[4] += (int)lower->mMAtk;
    }
    for (int i = 0; i < 3; i++) {
        int line = isWeapon != 0 ? sWeaponParams[i] : sArmorParams[i];
        sprintf(name, "param%02d", i);
        mMaterialContent3->GetVars().SetVariableString(name, GetMenuText(0, sParamTexts[line]));
        sprintf(name, "param%02d_before", i);
        mMaterialContent3->SetVInt(name, values[line], 0);
    }
}

void ShopBase::SetHelpText(int id, int isKnown) {
    const db::Item* item = db::GetItem(id);
    if (item == 0) {
        return;
    }
    if (db::IsWeaponItemId(item->mId)) {
        if (isKnown != 0) {
            const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
            if (weapon != 0) {
                MenuCommonTask::instance_->SetHelp(weapon->mHelp, 0);
            }
        } else {
            MenuCommonTask::GetInstance()->SetHelp(GetMenuText(1, ID_SHOP_UNAPPRAISED_DESC), 0);
        }
    } else if (db::IsArmorItemId(item->mId)) {
        const EquipParam* armor = db::GetArmorByItemId(item->mId);
        if (armor != 0) {
            MenuCommonTask::instance_->SetHelp(armor->mHelp, 0);
        }
    } else {
        MenuCommonTask::instance_->SetHelp(item->mHelp, 0);
    }
}

void ShopBase::SetCountRow(int row) {
    mIsCountShown = 1;
    mCountRow = row;
}

void ShopBase::DrawCount() {
    char name[64];

    mMaterialCount->FreezeTask();
    if (mIsCountShown != 0) {
        mMaterialCount->MeltTask();
        sprintf(name, "list_cursor%d", mCountRow + 1);
        atn::D2ARect rect = mMaterialListBase->GetRect(name);
        mMaterialCount->GetVars().SetVariablePos("basePos", rect.mX, 0);
        mMaterialCount->GetVars().SetVariablePos("basePos", rect.mY, 1);
        mMaterialCount->SetVInt("num", mCount, 0);
        if (mCountFrame > 0) {
            mCountFrame--;
            mMaterialCount->SetTimer(mCountDirection + 5);
        } else if (mMaterialCount->GetTimer() >= 5.0f) {
            mMaterialCount->SetTimer(5.0f);
        } else {
            mMaterialCount->SetTimer(mMaterialCount->GetTimer() + 1.0f);
        }
    }
    mIsCountShown = 0;
}

static const int sMessages[18] = {
    0, ID_SHOP_ERROR_LACK_OF_MONEY, ID_SHOP_ERROR_HAVE_TOO_MUCH, ID_SHOP_ERROR_SELL_PRICELESS, ID_SHOP_ERROR_NOT_SELECT,
    ID_SHOP_ERROR_SOLD_OUT, ID_SHOP_ERROR_APPRAISED, ID_SHOP_ERROR_CANT_UPGRADE, ID_SHOP_ERROR_CANT_UPGRADE_APPRAISE,
    ID_SHOP_ERROR_NOT_BUY_ITEM, ID_SHOP_ERROR_NOT_SELL_ITEM, ID_SHOP_ERROR_NOT_IDENTIRY_ITEM,
    ID_SHOP_ERROR_NOT_UPGRADE_ITEM, ID_SHOP_ERROR_NOT_DISPEL_ITEM, ID_SHOP_ERROR_NOT_HAVE_NEED_ITEM,
    ID_SHOP_ERROR_UPGRADE_CURSE, ID_SHOP_ERROR_EQUIPMENT_ITEM, ID_SHOP_ERROR_SELL_APPRAISED_ITEM
};
static const int sQuestions[6] = {
    ID_SHOP_CHECK_UPGRADE, ID_SHOP_CHECK_UPGRADE_CURSE, ID_SHOP_CHECK_STILL_FREE_UPGRADE, ID_SHOP_CHECK_IDENTIFY,
    ID_SHOP_CHECK_SELL, ID_SHOP_CHECK_TOO_MUCH_MONEY
};

void ShopBase::ShowMessage(int show, int no, const wchar_t* name) {
    if (mCampInfo == 0) {
        return;
    }
    if (show != 0) {
        mMessage = no;
        mIsMessageOpen = 1;
        mCampInfo->SetTimerStep(3.0f);
        if (name != 0) {
            wchar_t text[256];
            atn::swprintf(text, GameTextList::instance_->GetText(sMessages[no]), name);
            mCampInfo->GetVars().SetVariableString("warning_msg", text);
        } else {
            const wchar_t* text = GameTextList::instance_->GetText(sMessages[no]);
            if (text != 0) {
                mCampInfo->GetVars().SetVariableString("warning_msg", text);
            }
        }
    } else {
        mMessage = -1;
        mIsMessageOpen = 0;
        mCampInfo->SetTimerStep(-3.0f);
    }
}

void ShopBase::ShowQuestion(int show, int no, int cancel) {
    if (mCampInfo2 == 0) {
        return;
    }
    if (show != 0) {
        mQuestionCursor = 0;
        if (cancel != 0) {
            mQuestionCursor = 1;
        }
        mIsQuestionOpen = 1;
        mQuestion = no;
        mCampInfo2->SetTimerStep(3.0f);
        const wchar_t* text = GameTextList::instance_->GetText(sQuestions[no]);
        if (text != 0) {
            mCampInfo2->GetVars().SetVariableString("check_msg", text);
        }
    } else {
        mQuestionCursor = 0;
        mQuestion = -1;
        mIsQuestionOpen = 0;
        mCampInfo2->SetTimerStep(-3.0f);
    }
}

// Price at which the shop sells an item.
static int GetBuyPrice(const db::Item* item, int num, float rate) {
    if (item == 0) {
        return 0;
    }
    if (item->mMenuCategory == db::Item::CATEGORY_TRADE && MarketTask::instance_ != 0) {
        return rate * (num * MarketTask::instance_->GetPrice(item->mId));
    }
    return rate * (item->mPrice * num);
}

void ShopBase::ParseFile(const char* text, unsigned int size) {
    atn::Csv csv;
    ShopItem entry;

    if (MarketTask::instance_ != 0) {
        MarketTask::instance_->fn_804A26DC();
    }
    mShopItems.clear();
    int gameChapter = 0;
    if (GameTask::instance_ != 0) {
        gameChapter = GameTask::instance_->GetChapterNo();
    }
    if (mGameChapter == 0) {
        mGameChapter = gameChapter;
    }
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
        if (cell[0] != 0) {
            continue;
        }
        entry.mPriceRate = 1.0f;
        entry.mUnk4C = 0;
        entry.mUnk50 = 100;
        entry.mIsKnown = 1;
        entry.mNewMarkNo = 0;
        entry.mCanBuy = 1;
        entry.mItemId = atn::atoi(csv.GetNextCell());
        const db::Item* item = db::GetItem(entry.mItemId);
        if (item == 0) {
            continue;
        }
        if (!IsItemInCategory(mCategory, item)) {
            continue;
        }
        entry.mPriceRate = atn::atof(csv.GetNextCell());
        if (entry.mPriceRate <= 0.0f) {
            entry.mPriceRate = 1.0f;
        }
        int chapter = atn::atoi(csv.GetNextCell());
        int flag = atn::atoi(csv.GetNextCell());
        if (chapter != 0 && mGameChapter < chapter && mDisableChapter == 0) {
            continue;
        }
        if (flag != 0 && GameTask::instance_->GetGlobalFlag(flag) == 0 && mDisableGlobalFlag == 0) {
            continue;
        }
        chapter = atn::atoi(csv.GetNextCell());
        flag = atn::atoi(csv.GetNextCell());
        if (chapter != 0 && mGameChapter >= chapter && mDisableChapter == 0) {
            if ((flag == 0 || GameTask::instance_->GetGlobalFlag(flag) != 0) && mDisableGlobalFlag == 0) {
                continue;
            }
        }
        entry.mIsKnown = atn::atoi(csv.GetNextCell()) == 0;
        entry.mNum = atn::atoi(csv.GetNextCell());
        if (entry.mNum <= 0) {
            entry.mNum = 1;
        }
        atn::Font::Order()->ConvertUnicode(entry.mName, csv.GetNextCell(), 32);
        int price = atn::atoi(csv.GetNextCell());
        if (price > 0) {
            entry.mPrice = entry.mPriceRate * (price * entry.mNum);
        } else {
            entry.mPrice = GetBuyPrice(item, entry.mNum, entry.mPriceRate);
        }
        mShopItems.push_back(entry);
    } while (csv.NextLine());
}

namespace {

// Order of the items that the player can sell. The name is descriptive.
struct SellItemLess {
    bool operator()(const ShopBase::OwnedItem& a, const ShopBase::OwnedItem& b) const {
        const db::Item* itemA = a.mItem;
        const db::Item* itemB = b.mItem;
        int categoryA = GetItemCategoryOrder(itemA);
        int categoryB = GetItemCategoryOrder(itemB);
        if (categoryA != categoryB) {
            return categoryA < categoryB;
        }
        if (itemA->mMenuCategory != itemB->mMenuCategory) {
            return itemA->mMenuCategory < itemB->mMenuCategory;
        }
        if (itemA->mMenuCategory != db::Item::CATEGORY_WEAPON && itemB->mMenuCategory != db::Item::CATEGORY_WEAPON &&
            itemA->mMenuCategory != db::Item::CATEGORY_ARMOR && itemB->mMenuCategory != db::Item::CATEGORY_ARMOR) {
            return a.mItemIndex < b.mItemIndex;
        }
        if (a.mIsKnown != 0 && b.mIsKnown == 0) {
            return true;
        }
        if (a.mIsKnown == 0 && b.mIsKnown != 0) {
            return false;
        }
        const ArmsParam* weaponA = 0;
        const ArmsParam* weaponB = 0;
        if (db::IsWeaponItemId(a.mItemId)) {
            weaponA = db::GetWeaponByItemId(a.mItemId);
        }
        if (db::IsWeaponItemId(b.mItemId)) {
            weaponB = db::GetWeaponByItemId(b.mItemId);
        }
        if (weaponA != 0 && weaponB != 0 && weaponA->mCategory != weaponB->mCategory) {
            return weaponA->mCategory < weaponB->mCategory;
        }
        const wchar_t* nameA = itemA->mName;
        if (a.mIsKnown == 0 && weaponA != 0) {
            nameA = GameTextList::instance_->GetText(weaponA->mKind + ID_WEAPON_UNKNOWN_NAME_NONE);
        }
        const wchar_t* nameB = itemB->mName;
        if (b.mIsKnown == 0 && weaponB != 0) {
            nameB = GameTextList::instance_->GetText(weaponB->mKind + ID_WEAPON_UNKNOWN_NAME_NONE);
        }
        // The names without the number of upgrades
        wchar_t textA[64];
        wchar_t textB[64];
        atn::swprintf(textA, L"%s\0", nameA);
        wchar_t* plusA = wcschr(textA, L'+');
        if (plusA != 0) {
            *plusA = 0;
        }
        atn::swprintf(textB, L"%s\0", nameB);
        wchar_t* plusB = wcschr(textB, L'+');
        if (plusB != 0) {
            *plusB = 0;
        }
        if (wcscmp(textA, textB) == 0) {
            if (a.mIsKnown == 0 && b.mIsKnown == 0) {
                if (wcscmp(itemA->mName, itemB->mName) == 0) {
                    return a.mUnappraisedIndex > b.mUnappraisedIndex;
                }
                return wcscmp(itemA->mName, itemB->mName) < 0;
            }
            int lengthA = wcslen(nameA);
            int lengthB = wcslen(nameB);
            if (lengthA != lengthB) {
                return lengthA < lengthB;
            }
        }
        return wcscmp(nameA, nameB) < 0;
    }
};

}  // namespace

void ShopBase::MakeSellList() {
    OwnedItem entry;
    float itemRate = mShopType == SHOP_TYPE_ONLY_SELL ? 2.0f : 1.0f;
    float marketRate = mShopType == SHOP_TYPE_ONLY_SELL ? 1.2f : 1.0f;

    mSellItems.clear();
    for (int i = 0; i < Inventory::ITEM_MAX; i++) {
        const Inventory::ItemStruct* owned = Inventory::instance_->GetItemStructForIndex(i);
        if (owned == 0) {
            continue;
        }
        const db::Item* item;
        int id = owned->mId;
        item = db::GetItem(id);
        if (item == 0) {
            continue;
        }
        if (!IsItemInCategory(mCategory, item)) {
            continue;
        }
        if (owned->mNum <= 0) {
            continue;
        }
        entry.mItemId = id;
        entry.mIsKnown = 1;
        entry.mUnappraisedIndex = -1;
        entry.mPrice = GetSellPrice(db::GetItem(id), 1, 1.0f, itemRate, marketRate);
        entry.mCanSell = CanSell(item);
        entry.mItem = item;
        entry.mItemIndex = GetItemIndex(entry.mItemId);
        mSellItems.push_back(entry);
    }
    int num = Inventory::instance_->GetAppraiseNum();
    for (int i = 0; i < num; i++) {
        const db::Item* item;
        int id = Inventory::instance_->GetUnappraisedItemId(i);
        item = db::GetItem(id);
        if (item == 0) {
            continue;
        }
        if (!IsItemInCategory(mCategory, item)) {
            continue;
        }
        entry.mItemId = id;
        entry.mIsKnown = 0;
        entry.mUnappraisedIndex = i;
        entry.mPrice = GetSellPrice(db::GetItem(id), 0, 1.0f, 1.0f, 1.0f);
        entry.mCanSell = 1;
        entry.mItem = item;
        entry.mItemIndex = GetItemIndex(entry.mItemId);
        mSellItems.push_back(entry);
    }
    std::sort(mSellItems.begin(), mSellItems.end(), SellItemLess());

    mItemNum = mSellItems.size();
    if (mCursor >= mItemNum) {
        mCursor = mItemNum - 1 < 0 ? 0 : mItemNum - 1;
    }
    if (mTop >= mItemNum - mRowNum) {
        mTop = mItemNum - mRowNum < 0 ? 0 : mItemNum - mRowNum;
    }
}

void ShopBase::SetListCursor(atn::D2A_Task* base, atn::D2A_TaskInstanceBase<32, 8>* list, int cursor, int scroll,
                             int isDecided) {
    char name[64];

    sprintf(name, "list_cursor%d", cursor - scroll + 1);
    atn::D2ARect rect = base->GetRect(name);
    MenuCommonTask::instance_->SetLayoutCursor(list, 0, &rect, isDecided);
}

void ShopBase::MoveScrollBar(atn::D2A_Task* base, int scroll, int num, int rowNum) {
    mIsScrollBarShown = 1;
    atn::D2ARect rect = base->GetRect("scroll_point");
    mScrollBar->SetVariableRect("basePos", rect);
    mScrollBar->SetVariableFloat("s_hightMax", 250.0f);
    SetScrollBar(mScrollBar, scroll, num, rowNum);
}

void ShopBase::MoveCursor(int loop) { MoveListCursor(&mCursor, mItemNum, mRowNum, loop, 3); }

void ShopBase::MoveListCursorScroll(int loop) { MoveListCursor(&mCursor, &mTop, mItemNum, mRowNum, loop, 3); }

int ShopBase::CheckBuy(ShopItem* item) {
    if (Inventory::instance_->mMoney < item->mPrice) {
        return 1;
    }
    if (db::IsWeaponItemId(item->mItemId) || db::IsArmorItemId(item->mItemId)) {
        if (Inventory::instance_->GetTotalItemNum(item->mItemId) >= 10) {
            return 2;
        }
    } else if (Inventory::instance_->GetItemNum(item->mItemId) >= 99) {
        return 2;
    }
    if (item->mCanBuy == 0) {
        return 5;
    }
    return 0;
}

int ShopBase::GetBuyNumMax(ShopItem* item) {
    Inventory* inventory = Inventory::instance_;
    bool isEquip = db::IsWeaponItemId(item->mItemId) || db::IsArmorItemId(item->mItemId);
    int max = isEquip ? 10 : 99;
    int num = isEquip ? inventory->GetTotalItemNum(item->mItemId) : inventory->GetItemNum(item->mItemId);
    int room = max - num;
    if (item->mNum > 1) {
        if (room % item->mNum != 0) {
            room /= item->mNum;
            room++;
        } else {
            room /= item->mNum;
        }
    }
    int payable = inventory->mMoney / item->mPrice;
    return MAX(1, MIN(room, payable));
}

void ShopBase::BuyItem(ShopItem* item, int num) {
    int price = item->mPrice * num;
    Inventory::instance_->mReplaceItems = 0;
    Inventory::instance_->AddItem(item->mItemId, item->mNum * num, item->mIsKnown, 0, 0, 1, 1);
    Inventory::instance_->mReplaceItems = 1;
    if (item->mNewMarkNo != 0) {
        BoughtItem entry;
        entry.mItemId = item->mItemId;
        entry.mNewMarkNo = item->mNewMarkNo;
        mBoughtItems.push_back(entry);
    }
    Inventory::instance_->SubMoney(price);
    if (MarketTask::instance_->IsMarketItem(item->mItemId)) {
        MarketTask::instance_->AddBoughtItem(item->mItemId, num);
    }
}

void ShopBase::SellItem(OwnedItem* item, int num) {
    int price = item->mPrice * num;
    if (item->mIsKnown != 0) {
        Inventory::instance_->SubItem(item->mItemId, num);
    } else {
        Inventory::instance_->RemoveUnappraisedItem(item->mUnappraisedIndex);
    }
    Inventory::instance_->AddMoney(price);
}

int ShopBase::GetSellPrice(const db::Item* item, int isKnown, float rate, float itemRate, float marketRate) {
    if (item == 0) {
        return 0;
    }
    if (item->mMenuCategory == db::Item::CATEGORY_TRADE) {
        if (MarketTask::instance_ != 0) {
            return marketRate * (rate * MarketTask::instance_->GetPrice(item->mId));
        }
        return marketRate * (item->mPrice * rate);
    }
    if (isKnown == 0) {
        const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
        if (weapon != 0) {
            return weapon->mIdentifyPrice * rate;
        }
        return 10;
    }
    return itemRate * (0.5f * item->mPrice * rate);
}

int ShopBase::GetUnappraisedWeaponPrice(const db::Item* item, float rate) {
    if (item == 0) {
        return 0;
    }
    const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
    if (weapon != 0) {
        return weapon->mIdentifyPrice * rate;
    }
    return 0;
}

void ShopBase::RefreshList() {
    if (mState == STATE_SELL_LIST) {
        MakeSellList();
    }
}
