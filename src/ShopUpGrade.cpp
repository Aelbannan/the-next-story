#include "ShopUpGrade.h"

#include <algorithm>
#include <float.h>
#include <macros.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "Protector.h"
#include "BattleTask.h"
#include "Config.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "CampCommon.h"
#include "atn/Color.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Loader.h"
#include "atn/Pad.h"
#include "atn/SoundHandle.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "db/MemberTable.h"
#include "db/SpText.h"

enum {
    // In the second playthrough items can be upgraded beyond their last record; that costs ITEM_OUTSIDER_PARTICLE.
    EXTRA_ITEM_ID = 1000000
};

// Texts of the five values: attack, defense, agility (always 0), magic defense and magic attack.
static const int sParamTexts[5] = {401, 402, 405, 404, 403};
static const int sWeaponParams[ShopUpGrade::PARAM_MAX] = {0, 4, 2};
static const int sArmorParams[ShopUpGrade::PARAM_MAX] = {1, 3, 2};

// Is the item one of the six that have an animation of their own?
static bool IsSpecialItem(int id) {
    const int ids[] = {100399, 100400, 100401, 100402, 100403, 100404, -1};
    for (const int* p = ids; *p >= 0; p++) {
        if (id == *p) {
            return true;
        }
    }
    return false;
}

static const int sMenuNormal[4] = {0, 1, 3, 4};
static const int sMenuCrossbow[5] = {0, 1, 2, 3, 4};
static const int sMenuArmor[3] = {1, 3, 4};

static const struct {
    const int* mLines;
    int mNum;
} sMenus[4] = {{sMenuNormal, 4}, {sMenuCrossbow, 5}, {sMenuArmor, 3}, {sMenuArmor, 3}};

ShopUpGrade* ShopUpGrade::instance_;

// Deletes the records of upgraded items that nobody has.
static void DeleteUnusedUpgradeItems() {  // 0x8058AAC0, name descriptive
    for (unsigned int i = 0; i < Inventory::ITEM_MAX; i++) {
        Inventory::ItemStruct* item = Inventory::instance_->GetItemStructForIndex(i);
        if (item != 0 && item->mId >= EXTRA_ITEM_ID && item->mNum <= 0) {
            int found = 0;
            for (unsigned int j = 0; j < Inventory::PARTY_MAX; j++) {
                PlayerEquipInfo& equipment = Inventory::instance_->GetEquipInfo(j);
                if (db::IsArmorItemId(item->mId)) {
                    const EquipParam* armor = db::GetArmorByItemId(item->mId);
                    if (armor != 0 && (equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber == armor->mNumber ||
                                       equipment.mArmor[EquipParam::CATEGORY_LOWER].mNumber == armor->mNumber)) {
                        found = 1;
                        break;
                    }
                } else if (db::IsWeaponItemId(item->mId)) {
                    const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
                    if (weapon != 0 && (equipment.mWeapon[0].mNumber == weapon->mNumber ||
                                        equipment.mWeapon[1].mNumber == weapon->mNumber)) {
                        found = 1;
                        break;
                    }
                }
            }
            if (!found) {
                ReleaseUpgradeItem(db::GetItem(item->mId));
                item->mId = -1;
            }
        }
    }
}

ShopUpGrade* ShopUpGrade::CreateInstance(atn::Task* parent, int shopNo, int town, int kind) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) ShopUpGrade(parent, shopNo, town, kind);
    }
    return instance_;
}

ShopUpGrade::ShopUpGrade(atn::Task* parent, int shopNo, int town, int kind)
    : ShopBase(parent, SHOP_TYPE_SERVICE, shopNo, town), mKind(kind), mIsLoaded(0), mMenuCursor(0), mMenuLine(0),
      mUnk2607C(0),
      mUpgradeEffectIndex(-1), mSortType(SORT_VALUE), mTab(0), mNewItemId(-1), mNewPlayerType(-1), mOldItemId(-1) {
    if (mKind == KIND_ROTTA && !GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SHOP_B)) {
        mKind = KIND_NORMAL;
    }
    memset(mListCursors, 0, sizeof(mListCursors));
    memset(mListTops, 0, sizeof(mListTops));

    switch (mKind) {
    case KIND_NORMAL:
        mTopBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_upgrade_top_base.d2a", 0);
        mTopBase->SetTaskPause(1);
        break;
    case KIND_ROTTA:
        mTopBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_rotta_top_base.d2a", 0);
        mTopBase->SetTaskPause(1);
        break;
    case KIND_WOMEN_DRESS:
    case KIND_MEN_DRESS:
        mTopBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_upgrade_extra_top_base.d2a", 0);
        mTopBase->SetTaskPause(1);
        break;
    }
    mUpgradeContent = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_upgrade_content.d2a", 0);
    mUpgradeContent->SetTaskPause(1);
    mUpgradeNoitem = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_noitem.d2a", 0);
    mUpgradeNoitem->SetTaskPause(1);
    mUpgradeListBase = atn::D2A_Task::SetTask(this, "/data/d2anime/shop_material_list_base.d2a", 0);
    mUpgradeListBase->SetTaskPause(1);
    for (int i = 0; i < ROW_MAX; i++) {
        mUpgradeList[i] = Layout::SetTask(this, "/data/d2anime/shop_color_list.d2a");
        mUpgradeList[i]->SetTaskPause(1);
    }
    mUpgradedItem = Layout::SetTask(this, "/data/d2anime/shop_color_list.d2a");
    mUpgradedItem->SetTaskPause(1);
    mColorListNoitem = Layout::SetTask(this, "/data/d2anime/shop_color_list_noitem.d2a");
    mColorListNoitem->SetTaskPause(1);
    for (int i = 0; i < SKILL_MAX; i++) {
        mUpgradeSkillList[i] = Layout::SetTask(this, "/data/d2anime/shop_upgrade_skill_list.d2a");
        mUpgradeSkillList[i]->SetTaskPause(1);
        mSkillBlue[i] = Layout::SetTask(this, "/data/d2anime/shop_upgrade_skill_blue.d2a");
        mSkillBlue[i]->SetTaskPause(1);
    }
    for (int i = 0; i < MATERIAL_MAX; i++) {
        mMaterials[i] = Layout::SetTask(this, "/data/d2anime/shop_color_list.d2a");
        mMaterials[i]->SetTaskPause(1);
    }
    for (int i = 0; i < PARAM_MAX; i++) {
        mWeaponStatusUp[i] = Layout::SetTask(this, "data/d2anime/weapon_status_up_loop.d2a");
        mWeaponStatusUp[i]->SetTaskPause(1);
        mWeaponStatusDown[i] = Layout::SetTask(this, "data/d2anime/weapon_status_down_loop.d2a");
        mWeaponStatusDown[i]->SetTaskPause(1);
    }
    mUpgradeEffects[0] = 0;
    mUpgradeEffects[1] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_upgrade00.d2a", 0);
    mUpgradeEffects[1]->SetTaskPause(1);
    mCursorUpgrade = atn::D2A_Task::SetTask(this, "data/d2anime/camp_cursor_upgrade.d2a", 0);
    mCursorUpgrade->SetTaskPause(1);
    mCampSort = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_sort.d2a", 0);
    mCampSort->SetTaskPause(1);
}

ShopUpGrade::~ShopUpGrade() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool ShopUpGrade::Query() {
    if (IsChildTaskAllQueried() && !IsLoadingLayouts()) {
        InitShop();
        ParseFile(mShopFile.GetBuffer(), mShopFile.GetSize());
        MakeList();

        StartTextLayout(mTopBase, 0.0f, 1, 1.0f, 0);
        mTopBase->FreezeTask();
        mUpgradeContent->SetTaskPause(0);
        mUpgradeContent->SetLoop(0);
        mUpgradeContent->FreezeTask();
        mUpgradeNoitem->SetTaskPause(0);
        mUpgradeNoitem->SetLoop(0);
        mUpgradeNoitem->FreezeTask();
        StartTextLayout(mUpgradeListBase, 0.0f, 1, 0.0f, 0);
        for (int i = 0; i < ROW_MAX; i++) {
            PlayLayout(mUpgradeList[i], 0.0f, 1, 1.0f, 0);
            mUpgradeList[i]->FreezeTask();
        }
        mUpgradedItem->SetTaskPause(0);
        mUpgradedItem->SetLoop(false);
        mUpgradedItem->FreezeTask();
        mColorListNoitem->SetTaskPause(0);
        mColorListNoitem->SetLoop(false);
        mColorListNoitem->FreezeTask();
        for (int i = 0; i < SKILL_MAX; i++) {
            mUpgradeSkillList[i]->SetTaskPause(0);
            mUpgradeSkillList[i]->SetLoop(false);
            mUpgradeSkillList[i]->FreezeTask();
            mSkillBlue[i]->SetTaskPause(0);
            mSkillBlue[i]->SetLoop(true);
            mSkillBlue[i]->FreezeTask();
        }
        for (int i = 0; i < MATERIAL_MAX; i++) {
            mMaterials[i]->SetTaskPause(0);
            mMaterials[i]->SetLoop(false);
            mMaterials[i]->FreezeTask();
        }
        for (int i = 0; i < PARAM_MAX; i++) {
            mWeaponStatusUp[i]->SetTaskPause(0);
            mWeaponStatusUp[i]->FreezeTask();
            mWeaponStatusDown[i]->SetTaskPause(0);
            mWeaponStatusDown[i]->FreezeTask();
        }
        for (int i = 0; i < 2; i++) {
            if (mUpgradeEffects[i] != 0) {
                mUpgradeEffects[i]->SetTaskPause(0);
                mUpgradeEffects[i]->SetLoop(0);
                mUpgradeEffects[i]->SetTimer(mUpgradeEffects[i]->GetLastFrame());
                mUpgradeEffects[i]->FreezeTask();
            }
        }
        mCursorUpgrade->SetTaskPause(0);
        mCursorUpgrade->SetLoop(0);
        mCursorUpgrade->FreezeTask();
        mCampSort->SetTaskPause(0);
        mCampSort->SetLoop(0);
        mCampSort->FreezeTask();
        mIsLoaded = 1;
        return true;
    }
    return false;
}

void ShopUpGrade::Execute() {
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
    case STATE_LOADING:
        UpdateLoading();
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

void ShopUpGrade::Draw() {
    char name[64];

    HideLayouts();
    mTopBase->FreezeTask();
    HideLayout(mUpgradeContent);
    mUpgradeNoitem->FreezeTask();
    mUpgradeListBase->FreezeTask();
    for (int i = 0; i < ROW_MAX; i++) {
        HideLayout(mUpgradeList[i]);
    }
    HideLayout(mUpgradedItem);
    HideLayout(mColorListNoitem);
    for (int i = 0; i < SKILL_MAX; i++) {
        HideLayout(mUpgradeSkillList[i]);
        HideLayout(mSkillBlue[i]);
    }
    for (int i = 0; i < MATERIAL_MAX; i++) {
        HideLayout(mMaterials[i]);
    }
    for (int i = 0; i < PARAM_MAX; i++) {
        mWeaponStatusUp[i]->FreezeTask();
        mWeaponStatusDown[i]->FreezeTask();
    }
    for (int i = 0; i < 2; i++) {
        if (mUpgradeEffects[i] != 0) {
            mUpgradeEffects[i]->FreezeTask();
        }
    }
    HideLayout(mCursorUpgrade);
    mCampSort->FreezeTask();

    switch (mState) {
    case STATE_MESSAGE:
    case STATE_QUESTION:
        DrawLastState();
        break;
    case STATE_TOP_MENU:
        mTopBase->MeltTask();
        sprintf(name, "lw_list_text_select%02d", mMenuCursor);
        MenuCommonTask::instance_->SetTextCursor(mTopBase, name, 0);
        break;
    case STATE_ITEM_LIST:
        DrawItemPage();
        break;
    case STATE_LOADING:
        DrawUpgradePage();
        break;
    case STATE_SELL_LIST:
        DrawSellSelect();
        break;
    case STATE_SELL_COUNT:
        DrawSellCount();
        break;
    }
}

void ShopUpGrade::ChangeState(int state) {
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
        mItemNum = sMenus[mKind].mNum;
        mTop = 0;
        mRowNum = sMenus[mKind].mNum;
        break;
    case STATE_ITEM_LIST:
        MakeList();
        mItemNum = mEntries.size();
        mRowNum = ROW_MAX;
        SetCursorToItem(mNewItemId, mNewPlayerType, mTab);
        if (mListCursors[mTab] >= mItemNum) {
            mListCursors[mTab] = mItemNum - 1 < 0 ? 0 : mItemNum - 1;
        }
        if (mItemNum >= mRowNum && mItemNum - 1 <= mRowNum + mListTops[mTab] - 1) {
            mListTops[mTab] = mItemNum - mRowNum;
        }
        mCursor = mListCursors[mTab];
        mTop = mListTops[mTab];
        mNewItemId = -1;
        mNewPlayerType = -1;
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
    case STATE_LOADING:
        mIsActive = 0;
        if (mUpgradeEffectIndex >= 0 && mUpgradeEffects[mUpgradeEffectIndex] != 0) {
            mUpgradeEffects[mUpgradeEffectIndex]->SetTimer(0.0f);
        }
        mCursorUpgrade->SetTimer(0.0f);
        break;
    case STATE_QUESTION:
        mIsActive = 0;
        break;
    }
}

void ShopUpGrade::ChangeProtector(int playerType, const EquipParam* armor, int number) {
    int charaId = db::GetCharaIdFromPlayerType(playerType);
    int colorNo = armor->mCategory + playerType * 4;
    PlayerTask* player = PlayerManager::instance_->GetPlayerByType(playerType);
    if (player != 0) {
        CostumeEditParam* color = Inventory::instance_->GetProtectorEditParam(colorNo);
        bool hidden = Inventory::instance_->GetPlayerStatusInfo(playerType).IsHiddenArmor(armor->mCategory);
        Protector* protector = new (MEMORY_TAG_6, "", "", 0)
            Protector(armor->mCategory, number, colorNo, player, color, 0, hidden, 1, 1);
        Loading loading;
        loading.mType = Loading::TYPE_ARMOR;
        loading.mProtector = protector;
        loading.mChara = player;
        mLoadings.push_back(loading);
    }
    Inventory::instance_->EquipProtector(armor->mCategory, number, colorNo, charaId);
}

void ShopUpGrade::ChangeWeapon(int playerType, int slot, const ArmsParam* weapon) {
    int charaId = db::GetCharaIdFromPlayerType(playerType);
    PlayerTask* player = PlayerManager::instance_->GetPlayerByType(playerType);
    Inventory::instance_->EquipWeapon(slot, weapon->mNumber, -1, charaId);
    if (player != 0) {
        int arms = player->GetArms();
        player->RemoveArms(1);
        player->ReplaceArms(slot, weapon->mCategory, weapon->mNumber);
        if (arms >= 0) {
            player->ChangeArms(arms, 0, 1);
        }
        Loading loading;
        loading.mType = Loading::TYPE_WEAPON;
        loading.mProtector = 0;
        loading.mChara = player;
        mLoadings.push_back(loading);
    }
}

void ShopUpGrade::AcceptQuestion(int question) {
    if (question == QUESTION_UPGRADE || question == QUESTION_UPGRADE_CURSE) {
        Entry* entry = &mEntries[mListCursors[mTab]];
        const db::Item* item = db::GetItem(entry->mItemId);
        if (item != 0) {
            int newId = item->mUpgradeId;
            if (entry->mPlayerType < 0) {
                newId = UpGradeItem(entry, 1);
            } else {
                if (newId == 0) {
                    DeleteUnusedUpgradeItems();
                    newId = db::CreateUpgradeItem(item, 1);
                }
                if (db::IsArmorItemId(newId)) {
                    const EquipParam* armor = db::GetArmorByItemId(newId);
                    int number = armor != 0 ? armor->mNumber : 0;
                    const EquipParam* other = 0;
                    if (armor->mCategory == EquipParam::CATEGORY_UPPER) {
                        other = db::GetEquipParam(EquipParam::CATEGORY_UPPER_2, armor->mNumber);
                    } else if (armor->mCategory == EquipParam::CATEGORY_LOWER) {
                        other = db::GetEquipParam(EquipParam::CATEGORY_LOWER_2, armor->mNumber);
                    }
                    ChangeProtector(entry->mPlayerType, armor, number);
                    ChangeProtector(entry->mPlayerType, other, number);
                    if (armor->mCategory == EquipParam::CATEGORY_UPPER && db::IsArmorDress(armor)) {
                        const EquipParam* lower = db::GetEquipParam(EquipParam::CATEGORY_LOWER, armor->mNumber);
                        const EquipParam* lowerOther = db::GetEquipParam(EquipParam::CATEGORY_LOWER_2, armor->mNumber);
                        ChangeProtector(entry->mPlayerType, lower, number);
                        ChangeProtector(entry->mPlayerType, lowerOther, number);
                    }
                    UpGradeItem(entry, 0);
                } else if (db::IsWeaponItemId(newId)) {
                    const ArmsParam* weapon = db::GetWeaponByItemId(newId);
                    int playerType = entry->mPlayerType;
                    ChangeWeapon(playerType, entry->mSlot, weapon);
                    UpGradeItem(entry, 0);
                }
            }
            mOldItemId = entry->mItemId;
            mNewItemId = newId;
            mNewPlayerType = entry->mPlayerType;
        }
        if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_UPGRADE_TUTORIAL)) {
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_UPGRADE_TUTORIAL, 0, 0);
        }
        mUpgradeEffectIndex = -1;
        if (question == QUESTION_UPGRADE_CURSE) {
            PlaySystemSe(27);
        } else {
            PlaySystemSe(28);
            if (IsSpecialItem(mNewItemId)) {
                mUpgradeEffectIndex = 1;
                PlaySystemSe(29);
            } else {
                mUpgradeEffectIndex = 0;
            }
        }
        ChangeState(STATE_LOADING);
    } else if (question == QUESTION_FREE_UPGRADE) {
        if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_UPGRADE_TUTORIAL)) {
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_UPGRADE_TUTORIAL, 0, 0);
        }
        PlaySystemSe(1);
        ChangeState(STATE_CLOSE);
    } else if (question == QUESTION_TOO_MUCH_MONEY) {
        SellItem(&mSellItems[mSellCursor], mCount);
        MakeSellList();
        PlaySystemSe(25);
        ChangeState(STATE_SELL_LIST);
    } else {
        PlaySystemSe(2);
        ChangeState(STATE_TOP_MENU);
    }
}

void ShopUpGrade::UpdateTopMenu() {
    MoveCursor(1);
    mMenuCursor = mCursor;
    mMenuLine = sMenus[mKind].mLines[mCursor];

    const atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        switch (mMenuLine) {
        case 0:
        case 1:
        case 2:
            if (mMenuLine == 0) {
                mTab = CATEGORY_WEAPON;
            } else if (mMenuLine == 2) {
                mTab = CATEGORY_CURSED_WEAPON;
            } else {
                mTab = CATEGORY_ARMOR;
            }
            MakeList();
            if (mEntries.size() == 0) {
                PlaySystemSe(11);
                if (mMenuLine == 2) {
                    ShowMessage(1, 13, 0);
                } else {
                    ShowMessage(1, 12, 0);
                }
                ChangeState(STATE_MESSAGE);
            } else {
                PlaySystemSe(1);
                ChangeState(STATE_ITEM_LIST);
            }
            break;
        case 3:
            PlaySystemSe(1);
            ChangeState(STATE_SELL_LIST);
            break;
        case 4:
            if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_UPGRADE_TUTORIAL)) {
                PlaySystemSe(2);
                ShowQuestion(1, QUESTION_FREE_UPGRADE, 0);
                ChangeState(STATE_QUESTION);
            } else {
                PlaySystemSe(2);
                ChangeState(STATE_CLOSE);
            }
            break;
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_UPGRADE_TUTORIAL)) {
            PlaySystemSe(2);
            ShowQuestion(1, QUESTION_FREE_UPGRADE, 1);
            ChangeState(STATE_QUESTION);
        } else {
            PlaySystemSe(2);
            ChangeState(STATE_CLOSE);
        }
    }
}

void ShopUpGrade::UpdateItemList() {
    if (mEntries.size() == 0) {
        ChangeState(STATE_TOP_MENU);
        PlaySystemSe(11);
        ShowMessage(1, 13, 0);
        ChangeState(STATE_MESSAGE);
        return;
    }
    MoveListCursorScroll(1);
    if (mCursor != mListCursors[mTab]) {
        for (int i = 0; i < SKILL_MAX; i++) {
            mSkillBlue[i]->SetTimer(0.0f);
        }
    }
    mListCursors[mTab] = mCursor;
    mListTops[mTab] = mTop;

    const atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        int message = CheckUpGrade(&mEntries[mListCursors[mTab]]);
        if (message == 0) {
            PlaySystemSe(1);
            if (mTab == CATEGORY_CURSED_WEAPON) {
                ShowQuestion(1, QUESTION_UPGRADE_CURSE, 0);
            } else {
                ShowQuestion(1, QUESTION_UPGRADE, 0);
            }
            ChangeState(STATE_QUESTION);
        } else {
            PlaySystemSe(11);
            ShowMessage(1, message, 0);
            ChangeState(STATE_MESSAGE);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_TOP_MENU);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_ONE)) {
        if (mSortType == SORT_NAME) {
            mSortType = SORT_VALUE;
            Entry entry = mEntries[mListCursors[mTab]];
            MakeList();
            SetCursorToEntry(entry, mCursor, mTop);
            mListCursors[mTab] = mCursor;
            mListTops[mTab] = mTop;
        }
        PlaySystemSe(18);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_TWO)) {
        if (mSortType == SORT_VALUE) {
            mSortType = SORT_NAME;
            Entry entry = mEntries[mListCursors[mTab]];
            MakeList();
            SetCursorToEntry(entry, mCursor, mTop);
            mListCursors[mTab] = mCursor;
            mListTops[mTab] = mTop;
        }
        PlaySystemSe(18);
    }
}

void ShopUpGrade::UpdateLoading() {
    if (mLoadings.size() != 0) {
        atn::Loader::sInstance->SetNowLoading(0);
        bool isLoading = false;
        for (unsigned int i = 0; i < mLoadings.size(); i++) {
            if (mLoadings[i].mType == Loading::TYPE_ARMOR) {
                if (mLoadings[i].mProtector->IsLoading()) {
                    isLoading = true;
                    break;
                }
            } else if (mLoadings[i].mType == Loading::TYPE_WEAPON) {
                if (mLoadings[i].mChara->IsLoadingArms()) {
                    isLoading = true;
                    break;
                }
            }
        }
        if (!isLoading) {
            for (unsigned int i = 0; i < mLoadings.size(); i++) {
                if (mLoadings[i].mType == Loading::TYPE_ARMOR) {
                    mLoadings[i].mProtector->CreateMatrixMap();
                    mLoadings[i].mChara->SetProtector(mLoadings[i].mProtector->mKind, mLoadings[i].mProtector);
                    mLoadings[i].mProtector->RestoreParts();
                    if (BattleTask::instance_ != 0) {
                        mLoadings[i].mChara->GetStatus()->ClearBuffSP();
                        BattleTask::instance_->CalcWeaponPassiveSp(mLoadings[i].mChara);
                    }
                    mLoadings[i].mChara->GetStatus()->CalcBaseParam();
                    if (mLoadings[i].mChara->mArmsNo < 0) {
                        mLoadings[i].mChara->GetStatus()->ResetHpMp();
                    }
                }
                if (mLoadings[i].mChara != 0) {
                    mLoadings[i].mChara->UpdateEquipModels(0.0f);
                }
            }
            mLoadings.clear();
            atn::Loader::sInstance->HideLoading();
        }
    } else if (mUpgradeEffectIndex < 0) {
        ChangeState(STATE_ITEM_LIST);
        if (mTab == CATEGORY_CURSED_WEAPON) {
            const db::Item* item = db::GetItem(mOldItemId);
            if (item != 0) {
                ShowMessage(1, 15, item->mName);
                ChangeState(STATE_MESSAGE);
            }
        }
    }
}

void ShopUpGrade::DrawItemPage() {
    char name[64];

    DrawItemList(1);
    if (mListCursors[mTab] < (int)mEntries.size()) {
        DrawDetails(&mEntries[mListCursors[mTab]]);
    }
    if (mEntries.size() != 0) {
        int row = mListCursors[mTab] - mListTops[mTab];
        sprintf(name, "list_cursor%d", row + 1);
        atn::D2ARect rect = mUpgradeListBase->GetRect(name);
        MenuCommonTask::instance_->SetLayoutCursor(mUpgradeList[row], 0, &rect, 0);
    }
    mCampSort->MeltTask();
    atn::D2ARect rect;
    rect.mX = 515.0f;
    rect.mY = 360.0f;
    rect.mWidth = rect.mHeight = 1.0f;
    mCampSort->SetVRect("basePos", rect);
    if (mTab == CATEGORY_ARMOR) {
        mCampSort->GetVars().SetVariableString("sortMainName", GetMenuText(0, 402));
        mCampSort->GetVars().SetVariableString("sortSubName", GetMenuText(0, 406));
    } else {
        mCampSort->GetVars().SetVariableString("sortMainName", GetMenuText(0, 401));
        mCampSort->GetVars().SetVariableString("sortSubName", GetMenuText(0, 406));
    }
    if (mSortType == SORT_VALUE) {
        mCampSort->GetVars().SetVariableFloat("sortID", 1.0f);
        mCampSort->GetVars().SetVariableFloat("sortSub", 0.0f);
    } else if (mSortType == SORT_NAME) {
        mCampSort->GetVars().SetVariableFloat("sortID", 0.0f);
        mCampSort->GetVars().SetVariableFloat("sortSub", 1.0f);
    }
}

void ShopUpGrade::DrawUpgradePage() {
    char name[64];

    int showItems = 0;
    if (mUpgradeEffectIndex >= 0) {
        atn::D2A_Task* task = mUpgradeEffects[mUpgradeEffectIndex];
        if (task == 0 || task->IsFinished()) {
            if (mCursorUpgrade->GetTimer() <= 0.0f) {
                MakeList();
                mItemNum = mEntries.size();
                mRowNum = ROW_MAX;
                SetCursorToItem(mNewItemId, mNewPlayerType, mTab);
                mCursor = mListCursors[mTab];
                mTop = mListTops[mTab];
            }
            sprintf(name, "list_cursor%d", mListCursors[mTab] - mListTops[mTab] + 1);
            atn::D2ARect rect = mUpgradeListBase->GetRect(name);
            mCursorUpgrade->MeltTask();
            mCursorUpgrade->GetVars().SetVariablePos("cursor_pos", rect.mX, 0);
            mCursorUpgrade->GetVars().SetVariablePos("cursor_pos", rect.mY, 1);
            mCursorUpgrade->GetVars().SetVariablePos("cursor_pos", rect.mZ, 4);
            mCursorUpgrade->GetVars().SetVariableFloat("wRate", rect.mWidth);
            mCursorUpgrade->GetVars().SetVariableFloat("hRate", rect.mHeight);
            if (mCursorUpgrade->IsFinished()) {
                mUpgradeEffectIndex = -1;
            }
            showItems = 1;
        } else if (task != 0) {
            task->MeltTask();
        }
    }
    DrawItemList(showItems);
}

void ShopUpGrade::DrawLastState() {
    if (mLastState == STATE_TOP_MENU) {
        mTopBase->MeltTask();
    } else if (mLastState == STATE_SELL_LIST) {
        DrawSellItems();
    } else if (mLastState == STATE_SELL_COUNT) {
        DrawSellItems();
        if (mSellItems.size() != 0 && mSellCursor < (int)mSellItems.size()) {
            const OwnedItem* item = &mSellItems[mSellCursor];
            DrawMarketPrice(item->mItemId);
            DrawEquipDetails(item->mItemId);
            SetHelpText(item->mItemId, item->mIsKnown);
        }
        SetListCursor(mMaterialListBase, mMaterialList[mSellCursor - mSellTop], mSellCursor, mSellTop, 1);
    } else {
        DrawItemList(1);
        if (mListCursors[mTab] < (int)mEntries.size()) {
            DrawDetails(&mEntries[mListCursors[mTab]]);
        }
    }
}

int ShopUpGrade::CheckUpGrade(Entry* entry) {
    const db::Item* item = db::GetItem(entry->mItemId);
    const db::Item* next = db::GetItem(item->mUpgradeId);
    if (entry->mIsKnown == 0) {
        return 8;
    }
    if (entry->mCanUpgrade == 0) {
        return 7;
    }
    if (entry->mPrice > Inventory::instance_->mMoney) {
        return 1;
    }
    if (next == 0 && GameTask::instance_ != 0 &&
        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) {
        if (Inventory::instance_->GetItemNum(ITEM_OUTSIDER_PARTICLE) < 1) {
            return 14;
        }
        if (!CanMakeUpgradeItem(item, 1)) {
            return 2;
        }
        if (Inventory::instance_->GetTotalItemNum(item->mId + EXTRA_ITEM_ID) >= 10) {
            return 2;
        }
    } else {
        for (int i = 0; i < MATERIAL_MAX; i++) {
            const db::Item* material = db::GetItem(item->mMaterialIds[i]);
            if (material != 0 && item->mMaterialIds[i] != 0) {
                if (Inventory::instance_->GetItemNum(material->mId) < item->mMaterialNums[i]) {
                    return 14;
                }
            }
        }
        if (Inventory::instance_->GetTotalItemNum(next->mId) >= 10) {
            return 2;
        }
    }
    return 0;
}

inline void ShopUpGrade::AddExtraItem(const db::Item* item, int& newId) {
    DeleteUnusedUpgradeItems();
    int id = db::CreateUpgradeItem(item, 1);
    if (id >= 0) {
        Inventory::instance_->AddItem(id, 1, 1, 0, 0, 1, 1);
        newId = id;
    }
}

int ShopUpGrade::UpGradeItem(Entry* entry, int addItem) {
    int newId = 0;
    const db::Item* item = db::GetItem(entry->mItemId);
    if (item != 0) {
        newId = item->mUpgradeId;
        const db::Item* next = db::GetItem(newId);
        if (next == 0) {
            Inventory::instance_->SubItem(ITEM_OUTSIDER_PARTICLE, 1);
            Inventory::instance_->SubMoney(entry->mPrice);
            if (addItem != 0) {
                AddExtraItem(item, newId);
            }
        } else {
            for (int i = 0; i < MATERIAL_MAX; i++) {
                const db::Item* material = db::GetItem(item->mMaterialIds[i]);
                if (material != 0 && item->mMaterialIds[i] != 0) {
                    Inventory::instance_->SubItem(material->mId, item->mMaterialNums[i]);
                }
            }
            Inventory::instance_->SubMoney(entry->mPrice);
            if (addItem != 0) {
                Inventory::instance_->AddItem(next->mId, 1, 1, 0, 0, 1, 1);
            } else {
                Inventory::instance_->SetNewestItem(next->mId);
            }
        }
        if (addItem != 0) {
            Inventory::instance_->SubItem(item->mId, 1);
        }
    }
    return newId;
}

// Name of an item without the "+1" at its end.
static void GetBaseName(wchar_t* text, const db::Item* item) {
    atn::swprintf(text, L"%s\0", item->mName);
    wchar_t* plus = wcschr(text, L'+');
    if (plus != 0) {
        *plus = 0;
    }
}

// Orders of the list. The names are descriptive.
struct ArmorNameLess {
    bool operator()(const ShopUpGrade::Entry& a, const ShopUpGrade::Entry& b) const {
        const EquipParam* armorA = db::GetArmorByItemId(a.mItemId);
        const EquipParam* armorB = db::GetArmorByItemId(b.mItemId);
        if (armorA && !armorB) {
            return true;
        }
        if (!armorA && armorB) {
            return false;
        }
        if (a.mItemId == b.mItemId) {
            if (a.mPlayerType >= 0 && b.mPlayerType >= 0) {
                return a.mPlayerType < b.mPlayerType;
            }
            if (a.mPlayerType >= 0) {
                return true;
            }
            return false;
        }
        const db::Item* itemA = db::GetItem(a.mItemId);
        const db::Item* itemB = db::GetItem(b.mItemId);
        wchar_t nameA[64];
        wchar_t nameB[64];
        GetBaseName(nameA, itemA);
        GetBaseName(nameB, itemB);
        if (wcscmp(nameA, nameB) == 0) {
            int lengthA = wcslen(itemA->mName);
            int lengthB = wcslen(itemB->mName);
            if (lengthA != lengthB) {
                return lengthA < lengthB;
            }
        }
        return wcscmp(itemA->mName, itemB->mName) < 0;
    }
};

struct ArmorValueLess {
    bool operator()(const ShopUpGrade::Entry& a, const ShopUpGrade::Entry& b) const {
        const EquipParam* armorA = db::GetArmorByItemId(a.mItemId);
        const EquipParam* armorB = db::GetArmorByItemId(b.mItemId);
        if (armorA && !armorB) {
            return true;
        }
        if (!armorA && armorB) {
            return false;
        }
        if (a.mItemId == b.mItemId) {
            if (a.mPlayerType >= 0 && b.mPlayerType >= 0) {
                return a.mPlayerType < b.mPlayerType;
            }
            if (a.mPlayerType >= 0) {
                return true;
            }
            return false;
        }
        if (fabsf(armorA->mDef - armorB->mDef) < FLT_EPSILON) {
            const db::Item* itemA = db::GetItem(a.mItemId);
            const db::Item* itemB = db::GetItem(b.mItemId);
            return wcscmp(itemA->mName, itemB->mName) < 0;
        }
        return armorA->mDef > armorB->mDef;
    }
};

struct WeaponNameLess {
    bool operator()(const ShopUpGrade::Entry& a, const ShopUpGrade::Entry& b) const {
        const ArmsParam* weaponA = db::GetWeaponByItemId(a.mItemId);
        const ArmsParam* weaponB = db::GetWeaponByItemId(b.mItemId);
        if (weaponA && !weaponB) {
            return true;
        }
        if (!weaponA && weaponB) {
            return false;
        }
        if (a.mItemId == b.mItemId) {
            if (a.mPlayerType >= 0 && b.mPlayerType >= 0) {
                return a.mPlayerType < b.mPlayerType;
            }
            if (a.mPlayerType >= 0) {
                return true;
            }
            return false;
        }
        const db::Item* itemA = db::GetItem(a.mItemId);
        const db::Item* itemB = db::GetItem(b.mItemId);
        wchar_t nameA[64];
        wchar_t nameB[64];
        GetBaseName(nameA, itemA);
        GetBaseName(nameB, itemB);
        if (wcscmp(nameA, nameB) == 0) {
            int lengthA = wcslen(itemA->mName);
            int lengthB = wcslen(itemB->mName);
            if (lengthA != lengthB) {
                return lengthA < lengthB;
            }
        }
        return wcscmp(itemA->mName, itemB->mName) < 0;
    }
};

struct WeaponValueLess {
    bool operator()(const ShopUpGrade::Entry& a, const ShopUpGrade::Entry& b) const {
        const ArmsParam* weaponA = db::GetWeaponByItemId(a.mItemId);
        const ArmsParam* weaponB = db::GetWeaponByItemId(b.mItemId);
        if (weaponA && !weaponB) {
            return true;
        }
        if (!weaponA && weaponB) {
            return false;
        }
        if (a.mItemId == b.mItemId) {
            if (a.mPlayerType >= 0 && b.mPlayerType >= 0) {
                return a.mPlayerType < b.mPlayerType;
            }
            if (a.mPlayerType >= 0) {
                return true;
            }
            return false;
        }
        if (fabsf(weaponA->mAtk - weaponB->mAtk) < FLT_EPSILON) {
            const db::Item* itemA = db::GetItem(a.mItemId);
            const db::Item* itemB = db::GetItem(b.mItemId);
            return wcscmp(itemA->mName, itemB->mName) < 0;
        }
        return weaponA->mAtk > weaponB->mAtk;
    }
};

// Does this kind of shop upgrade the armor?
static bool IsShopArmor(int kind, const EquipParam* armor) {
    bool result = false;
    if (armor != 0) {
        switch (kind) {
        case ShopUpGrade::KIND_NORMAL:
        case ShopUpGrade::KIND_ROTTA:
            if (!(armor->mType >= EquipParam::TYPE_DRESS_MEN && armor->mType <= EquipParam::TYPE_DRESS_WOMEN_2)) {
                result = true;
            }
            break;
        case ShopUpGrade::KIND_WOMEN_DRESS:
            if (armor->mType == EquipParam::TYPE_DRESS_WOMEN || armor->mType == EquipParam::TYPE_DRESS_WOMEN_2) {
                result = true;
            }
            break;
        case ShopUpGrade::KIND_MEN_DRESS:
            if (armor->mType == EquipParam::TYPE_DRESS_MEN) {
                result = true;
            }
            break;
        }
    }
    return result;
}

// Adds an equipped armor to the list if this shop upgrades it. Inlined, the name is descriptive.
// Inferred: playerType is a reference, with a value the registers are others.
inline void ShopUpGrade::AddArmor(const int& playerType, const PlayerEquipInfo* equipment, unsigned int slot) {
    const EquipParam* armor = db::GetEquipParam(slot, equipment->mArmor[slot].mNumber);
    if (armor != 0 && IsShopArmor(mKind, armor)) {
        AddEntry(db::GetItemIdByArmor(armor), playerType, slot, 1);
    }
}

void ShopUpGrade::MakeList() {
    Inventory* inventory = Inventory::Order();
    mEntries.clear();

    atn::static_vector<int, 8> members;
    members.push_back(0);
    const db::MemberTable* party = db::GetMember(GameTask::instance_->GetChapterNo());
    if (party != 0) {
        for (int i = 1; i < Inventory::PARTY_MAX; i++) {
            if (party->mCampMembers[i]) {
                members.push_back(i);
            }
        }
    }

    if (mTab == CATEGORY_WEAPON || mTab == CATEGORY_CURSED_WEAPON) {
        int isCursed = mTab == CATEGORY_CURSED_WEAPON;
        for (unsigned int i = 0; i < members.size(); i++) {
            const PlayerEquipInfo* equipment = &Inventory::instance_->GetEquipInfo(members[i]);
            for (int j = 0; j < 2; j++) {
                const ArmsParam* weapon = GetArmsParam(0, equipment->mWeapon[j].mNumber);
                if (members[i] == 0 && j == 1) {
                    weapon = GetArmsParam(1, equipment->mWeapon[j].mNumber);
                }
                if (weapon != 0 && weapon->mIsCursed == isCursed) {
                    AddEntry(GetItemIdByWeapon(weapon), members[i], j, 1);
                }
            }
        }
        for (int i = 0; i < Inventory::ITEM_MAX; i++) {
            const db::Item* item = db::GetItemByIndex(i);
            if (item != 0) {
                int id = item->mId;
                if (db::IsWeaponItemId(id) && inventory->GetItemNumByIndex(i) > 0) {
                    const ArmsParam* weapon = db::GetWeaponByItemId(id);
                    if (weapon != 0 && weapon->mIsCursed == isCursed) {
                        AddEntry(id, -1, -1, 1);
                    }
                }
            }
        }
    } else if (mTab == CATEGORY_ARMOR) {
        for (int i = 0; i < members.size(); i++) {
            const int& member = members[i];
            const PlayerEquipInfo* equipment = &Inventory::Order()->GetEquipInfo(member);
            for (int j = 0; j < 2; j++) {
                AddArmor(member, equipment, j);
            }
        }
        for (int i = 0; i < Inventory::ITEM_MAX; i++) {
            const db::Item* item = db::GetItemByIndex(i);
            if (item != 0) {
                int id = item->mId;
                if (db::IsArmorItemId(id) && IsShopArmor(mKind, db::GetArmorByItemId(id)) &&
                    inventory->GetItemNumByIndex(i) > 0) {
                    AddEntry(id, -1, -1, 1);
                }
            }
        }
    }

    if (mTab == CATEGORY_WEAPON || mTab == CATEGORY_CURSED_WEAPON) {
        if (mSortType == SORT_VALUE) {
            std::sort(mEntries.begin(), mEntries.end(), WeaponValueLess());
        } else {
            std::sort(mEntries.begin(), mEntries.end(), WeaponNameLess());
        }
    } else if (mTab == CATEGORY_ARMOR) {
        if (mSortType == SORT_VALUE) {
            std::sort(mEntries.begin(), mEntries.end(), ArmorValueLess());
        } else {
            std::sort(mEntries.begin(), mEntries.end(), ArmorNameLess());
        }
    }

    if (mTab == CATEGORY_WEAPON) {
        int num = inventory->GetAppraiseNum();
        for (int i = 0; i < num; i++) {
            AddEntry(inventory->GetUnappraisedItemId(i), -1, -1, 0);
        }
    }
    DeleteUnusedUpgradeItems();
}

void ShopUpGrade::AddEntry(int id, int playerType, int slot, int isKnown) {
    Entry entry;
    int hasExtra = 0;
    const db::Item* item = db::GetItem(id);
    if (item == 0) {
        return;
    }
    if (db::GetItem(item->mUpgradeId) == 0) {
        hasExtra = 0;
        if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) {
            hasExtra = 1;
        }
        if (db::IsWeaponItemId(item->mId) && db::GetWeaponByItemId(item->mId) != 0 &&
            db::GetWeaponByItemId(item->mId)->mCategory != 0) {
            hasExtra = 0;
        }
        if (wcsstr(item->mName, L"+99") != 0) {
            hasExtra = 0;
        }
        if (hasExtra != 0 && isKnown != 0) {
            entry.mPrice = item->mPrice / 500 * 100 + 500;
            entry.mCanUpgrade = 1;
        } else {
            entry.mPrice = 0;
            entry.mCanUpgrade = 0;
        }
    } else if (isKnown == 0) {
        entry.mPrice = 0;
        entry.mCanUpgrade = 0;
    } else {
        hasExtra = 0;
        if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) {
            hasExtra = 1;
        }
        if (hasExtra == 0 && item->mMaterialIds[0] == ITEM_OUTSIDER_PARTICLE) {
            entry.mPrice = 0;
            entry.mCanUpgrade = 0;
        } else {
            entry.mPrice = item->mUpgradePrice;
            if (GameTask::instance_ != 0) {
                int discount = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_UPGRADE_DISCOUNT);
                entry.mPrice = entry.mPrice * (100 - discount) / 100;
            }
            entry.mCanUpgrade = 1;
        }
    }
    if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_UPGRADE_TUTORIAL)) {
        entry.mPrice = 0;
    }
    entry.mItemId = id;
    entry.mPlayerType = playerType;
    entry.mSlot = slot;
    entry.mIsKnown = isKnown;
    mEntries.push_back(entry);
}

void ShopUpGrade::SetCursorToItem(int id, int playerType, int category) {
    if (id < 0) {
        return;
    }
    int cursor = mListCursors[category];
    int scroll = mListTops[category];
    for (unsigned int i = 0; i < mEntries.size(); i++) {
        const Entry& entry = mEntries[i];
        if (entry.mItemId == id && entry.mPlayerType == playerType) {
            cursor = i;
            break;
        }
    }
    if (cursor < scroll) {
        scroll = cursor;
    } else if (cursor >= scroll + ROW_MAX) {
        scroll = cursor - ROW_MAX + 1;
    }
    if (cursor >= mItemNum) {
        cursor = mItemNum - 1 < 0 ? 0 : mItemNum - 1;
    }
    if (cursor >= ROW_MAX && mItemNum - 1 <= scroll + ROW_MAX - 1) {
        scroll = mItemNum - ROW_MAX;
    }
    mListCursors[category] = cursor;
    mListTops[category] = scroll;
}

void ShopUpGrade::SetCursorToEntry(const Entry& entry, int& cursor, int& scroll) {
    int row = cursor - scroll;
    for (int i = 0; i < (int)mEntries.size(); i++) {
        const Entry& other = mEntries[i];
        if (other.mItemId == entry.mItemId) {
            if ((other.mPlayerType < 0 && entry.mPlayerType < 0) ||
                (other.mPlayerType == entry.mPlayerType && other.mSlot == entry.mSlot)) {
                cursor = i;
                scroll = i - row > 0 ? i - row : 0;
                if (mEntries.size() < ROW_MAX) {
                    scroll = 0;
                }
                break;
            }
        }
    }
    int num = mEntries.size();
    if (cursor >= num) {
        cursor = num - 1 < 0 ? 0 : num - 1;
    }
    if (num >= ROW_MAX && num - 1 <= scroll + ROW_MAX - 1) {
        scroll = num - ROW_MAX;
    }
}

void ShopUpGrade::DrawItemList(int showItems) {
    char name[64];

    Inventory* inventory = Inventory::instance_;
    mUpgradeListBase->MeltTask();
    mUpgradeListBase->GetVars().SetVariableFloat("ofsOn", 1.0f);
    mUpgradeContent->MeltTask();
    mUpgradeContent->SetVInt("myMoney", Inventory::instance_->mMoney, 0);
    MoveScrollBar(mUpgradeListBase, mTop, mEntries.size(), ROW_MAX);

    atn::D2ARect rect;
    for (int i = 0; i < ROW_MAX; i++) {
        sprintf(name, "list_point%d", i + 1);
        rect = mUpgradeListBase->GetRect(name);
        mUpgradeList[i]->SetVariableRect("basePos", rect);
        int index = i + mTop;
        if (index < (int)mEntries.size()) {
            Entry* entry = &mEntries[index];
            const db::Item* item = db::GetItem(entry->mItemId);
            int num = inventory->GetItemNum(item->mId);
            if (showItems != 0) {
                if (entry->mPlayerType < 0) {
                    mUpgradeList[i]->SetVariableFloat("faceOn", 0.0f);
                } else {
                    SetFaceTexture(mUpgradeList[i], entry->mPlayerType, 4, 2);
                    mUpgradeList[i]->SetVariableFloat("faceOn", 1.0f);
                    num = -1;
                }
                if (entry->mCanUpgrade != 0) {
                    mUpgradeList[i]->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
                    // BUG: G and B were meant in the second and the third line.
                    mUpgradeList[i]->SetVariableFloat("subColorR", 180.0f);
                    mUpgradeList[i]->SetVariableFloat("subColorR", 180.0f);
                    mUpgradeList[i]->SetVariableFloat("subColorR", 180.0f);
                } else {
                    mUpgradeList[i]->SetVariableColor("itemCol", 128.0f, 128.0f, 128.0f);
                    // BUG: G and B were meant in the second and the third line.
                    mUpgradeList[i]->SetVariableFloat("subColorR", 100.0f);
                    mUpgradeList[i]->SetVariableFloat("subColorR", 100.0f);
                    mUpgradeList[i]->SetVariableFloat("subColorR", 100.0f);
                }
                SetItemTexts(mUpgradeList[i], item, -1, num, -1, entry->mIsKnown);
            } else {
                mUpgradeList[i]->MeltTask();
            }
        }
    }
}

void ShopUpGrade::DrawDetails(Entry* entry) {
    char name[64];

    Inventory* inventory = Inventory::instance_;
    mUpgradeContent->SetVInt("upgradeMoney", entry->mPrice, 0);

    atn::D2ARect rect;
    rect = mUpgradeContent->GetRect("AfterItem");
    mUpgradedItem->SetVariableRect("basePos", rect);
    mUpgradedItem->SetVariableFloat("faceOn", 0.0f);
    mColorListNoitem->SetVariableRect("basePos", rect);
    for (int i = 0; i < SKILL_MAX; i++) {
        sprintf(name, "skill_point%d", i + 1);
        rect = mUpgradeContent->GetRect(name);
        mUpgradeSkillList[i]->SetVariableRect("basePos", rect);
        mSkillBlue[i]->SetVariableRect("basePos", rect);
    }
    for (int i = 0; i < MATERIAL_MAX; i++) {
        sprintf(name, "NeedItem%d", i + 1);
        rect = mUpgradeContent->GetRect(name);
        mMaterials[i]->SetVariableRect("basePos", rect);
        mMaterials[i]->SetVariableFloat("faceOn", 0.0f);
    }

    int isExtra = 0;
    const db::Item* item = db::GetItem(entry->mItemId);
    const db::Item* next = db::GetItem(item->mUpgradeId);
    const EquipParam* newArmor = 0;
    const EquipParam* newLower = 0;
    const ArmsParam* newWeapon = 0;
    if (next != 0) {
        if (entry->mCanUpgrade != 0) {
            newArmor = db::GetArmorByItemId(next->mId);
            newWeapon = db::GetWeaponByItemId(next->mId);
            if (newArmor != 0 && db::IsArmorDress(newArmor)) {
                newLower = db::GetEquipParam(EquipParam::CATEGORY_LOWER, newArmor->mNumber);
            }
        }
    } else if (entry->mCanUpgrade != 0 && GameTask::instance_ != 0 &&
               GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) {
        mNewItem = *item;
        next = &mNewItem;
        if (db::IsArmorItemId(next->mId)) {
            newArmor = db::GetArmorByItemId(next->mId);
        }
        if (db::IsWeaponItemId(next->mId)) {
            newWeapon = db::GetWeaponByItemId(next->mId);
        }
        if (newArmor != 0) {
            MakeUpgradeArmor(&mNewArmor, newArmor, 1);
            newArmor = &mNewArmor;
        }
        if (newWeapon != 0) {
            MakeUpgradeWeapon(&mNewWeapon, newWeapon, 1);
            newWeapon = &mNewWeapon;
        }
        mNewItem.mId += EXTRA_ITEM_ID;
        mNewItem.mName = MakeUpgradeItemName(mNewItem.mId, -1);
        if (newArmor != 0 && db::IsArmorDress(newArmor)) {
            newLower = db::GetEquipParam(EquipParam::CATEGORY_LOWER, newArmor->mNumber);
        }
        isExtra = 1;
    }

    if (entry->mCanUpgrade != 0) {
        int num = MAX(0, inventory->GetItemNum(next->mId));
        SetItemTexts(mUpgradedItem, next, -1, num, -1, 1);
        mUpgradedItem->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
        if (isExtra != 0) {
            const db::Item* material = db::GetItem(ITEM_OUTSIDER_PARTICLE);
            if (material != 0) {
                int num = inventory->GetItemNum(material->mId);
                SetItemTexts(mMaterials[0], material, -1, 1, num, 1);
                if (num >= 1) {
                    mMaterials[0]->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
                } else {
                    mMaterials[0]->SetVariableColor("itemCol", 128.0f, 128.0f, 128.0f);
                }
            }
        } else {
            for (int i = 0; i < MATERIAL_MAX; i++) {
                const db::Item* material = db::GetItem(item->mMaterialIds[i]);
                if (material != 0 && item->mMaterialIds[i] != 0) {
                    int num = inventory->GetItemNum(material->mId);
                    SetItemTexts(mMaterials[i], material, -1, item->mMaterialNums[i], num, 1);
                    if (item->mMaterialNums[i] <= num) {
                        mMaterials[i]->SetVariableColor("itemCol", 255.0f, 255.0f, 255.0f);
                    } else {
                        mMaterials[i]->SetVariableColor("itemCol", 128.0f, 128.0f, 128.0f);
                    }
                }
            }
        }
    } else {
        mColorListNoitem->MeltTask();
    }

    for (int i = 0; i < SKILL_MAX; i++) {
        const db::wp::SP* skill = 0;
        if (newArmor != 0) {
            skill = &newArmor->mSPs[i];
        } else if (newWeapon != 0) {
            skill = &newWeapon->mSPs[i];
        }
        wchar_t text[256];
        mSkillBlue[i]->MeltTask();
        if (entry->mCanUpgrade != 0 && entry->mIsKnown != 0 && skill != 0 && MakeSpText(text, skill)) {
            mUpgradeSkillList[i]->MeltTask();
            mUpgradeSkillList[i]->SetVariableString("skillName", text);
        } else {
            mSkillBlue[i]->SetTimer(0.0f);
        }
    }

    int isWeapon = 0;
    const BattleParam* param = 0;
    const BattleParam* newParam = 0;
    const BattleParam* lowerParam = 0;
    const BattleParam* newLowerParam = 0;
    if (db::IsWeaponItemId(item->mId)) {
        isWeapon = 1;
        const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
        param = weapon;
        newParam = newWeapon;
        if (weapon != 0) {
            if (entry->mIsKnown != 0) {
                MenuCommonTask::GetInstance()->SetHelp(weapon->mHelp, 0);
            } else {
                MenuCommonTask::GetInstance()->SetHelp(GetMenuText(1, ID_SHOP_UNAPPRAISED_DESC), 0);
            }
        }
    } else if (db::IsArmorItemId(item->mId)) {
        isWeapon = 0;
        const EquipParam* armor = db::GetArmorByItemId(item->mId);
        param = armor;
        newParam = newArmor;
        if (db::IsArmorDress(armor)) {
            lowerParam = db::GetEquipParam(EquipParam::CATEGORY_LOWER, armor->mNumber);
            newLowerParam = newLower;
        }
        if (armor != 0) {
            if (entry->mIsKnown != 0) {
                MenuCommonTask::GetInstance()->SetHelp(armor->mHelp, 0);
            } else {
                MenuCommonTask::GetInstance()->SetHelp(GetMenuText(1, ID_SHOP_UNAPPRAISED_DESC), 0);
            }
        }
    }

    int before[5];
    int after[5];
    memset(before, 0, sizeof(before));
    memset(after, 0, sizeof(after));
    if (param != 0) {
        before[0] = (int)param->mAtk;
        before[1] = (int)param->mDef;
        before[2] = 0;
        before[3] = (int)param->mMDef;
        before[4] = (int)param->mMAtk;
    }
    if (lowerParam != 0) {
        before[0] += (int)lowerParam->mAtk;
        before[1] += (int)lowerParam->mDef;
        before[3] += (int)lowerParam->mMDef;
        before[4] += (int)lowerParam->mMAtk;
    }
    int change[5];
    memset(change, 0, sizeof(change));
    if (param != 0 && newParam != 0) {
        change[0] = (int)newParam->mAtk - (int)param->mAtk;
        change[1] = (int)newParam->mDef - (int)param->mDef;
        change[2] = 0;
        change[3] = (int)newParam->mMDef - (int)param->mMDef;
        change[4] = (int)newParam->mMAtk - (int)param->mMAtk;
        if (lowerParam != 0 && newLowerParam != 0) {
            change[0] += (int)newLowerParam->mAtk - (int)lowerParam->mAtk;
            change[1] += (int)newLowerParam->mDef - (int)lowerParam->mDef;
            change[3] += (int)newLowerParam->mMDef - (int)lowerParam->mMDef;
            change[4] += (int)newLowerParam->mMAtk - (int)lowerParam->mMAtk;
        }
        for (int i = 0; i < 5; i++) {
            after[i] = before[i] + change[i];
        }
    }

    for (int i = 0; i < PARAM_MAX; i++) {
        Layout* arrow = 0;
        int index;
        if (isWeapon != 0) {
            index = sWeaponParams[i];
        } else {
            index = sArmorParams[i];
        }
        sprintf(name, "param%02d", i);
        mUpgradeContent->GetVars().SetVariableString(name, GetMenuText(0, sParamTexts[index]));
        if (entry->mIsKnown != 0) {
            sprintf(name, "param%02d_color", i);
            if (change[index] > 0) {
                arrow = mWeaponStatusUp[i];
                mUpgradeContent->SetVColorRGB(name, gBetterColor.r, gBetterColor.g, gBetterColor.b);
            } else if (change[index] == 0) {
                mUpgradeContent->SetVColorRGB(name, gShopSameColor.r, gShopSameColor.g, gShopSameColor.b);
            } else {
                arrow = mWeaponStatusDown[i];
                mUpgradeContent->SetVColorRGB(name, gWorseColor.r, gWorseColor.g, gWorseColor.b);
            }
            sprintf(name, "param%02d_before", i);
            mUpgradeContent->SetVInt(name, before[index], 0);
            sprintf(name, "param%02d_after", i);
            if (newParam != 0) {
                mUpgradeContent->SetVInt(name, after[index], 0);
            } else {
                mUpgradeContent->GetVars().SetVariableString(name, L"");
            }
        } else {
            sprintf(name, "param%02d_color", i);
            mUpgradeContent->SetVColorRGB(name, gShopSameColor.r, gShopSameColor.g, gShopSameColor.b);
            sprintf(name, "param%02d_before", i);
            mUpgradeContent->GetVars().SetVariableString(name, L"???");
            sprintf(name, "param%02d_after", i);
            mUpgradeContent->GetVars().SetVariableString(name, L"???");
        }
        if (arrow != 0) {
            char arrowName[64];
            sprintf(arrowName, "param%02d_updw_pos", i);
            atn::D2ARect arrowRect = mUpgradeContent->GetRect(arrowName);
            arrow->MeltTask();
            arrow->SetVariableRect("basePos", arrowRect);
        }
    }
    if (Config::instance_->GetUI().mShowItemName != 0) {
        MenuCommonTask::instance_->DrawItemName(entry->mItemId);
    }
}

void ShopUpGrade::SetItemTexts(Layout* layout, const db::Item* item, int price, int needNum, int num, int isKnown) {
    int icon = 0;
    layout->MeltTask();
    if (item != 0) {
        if (isKnown == 0) {
            const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
            if (weapon != 0) {
                layout->SetVariableString("itemName",
                                          GameTextList::instance_->GetText(weapon->mKind +
                                                                           ID_WEAPON_UNKNOWN_NAME_NONE));
            } else {
                layout->SetVariableString("itemName", L"--");
            }
            layout->SetVariableString("needNum", L"-");
            layout->SetVariableFloat("showNum2", 0.0f);
            layout->SetVariableString("num", L"");
            icon = Inventory::instance_->GetUnknownIconCell();
        } else {
            layout->SetVariableString("itemName", item->mName);
            if (needNum < 0) {
                layout->SetVariableString("needNum", L"-");
            } else {
                layout->SetVariableNumber("needNum", needNum, 0);
            }
            if (num < 0) {
                layout->SetVariableFloat("showNum2", 0.0f);
                layout->SetVariableString("num", L"");
            } else {
                layout->SetVariableFloat("showNum2", 1.0f);
                layout->SetVariableNumber("num", num, 0);
            }
            icon = Inventory::instance_->GetIconCell(item);
        }
    }
    if (price < 0) {
        layout->SetVariableFloat("showPrice", 0.0f);
        layout->SetVariableString("price", L"");
    } else {
        layout->SetVariableFloat("showPrice", 1.0f);
        layout->SetVariableNumber("price", price, 0);
    }
    atn::Vector4 uv = Inventory::instance_->GetIconUv(icon);
    layout->SetVariableUv("iconUv", uv);
}

void ShopUpGrade::RefreshList() {
    if (mState == STATE_ITEM_LIST) {
        MakeList();
        mItemNum = mEntries.size();
        if (mCursor >= mItemNum) {
            mCursor = mItemNum - 1 < 0 ? 0 : mItemNum - 1;
        }
        if (mCursor >= mRowNum && mItemNum - 1 <= mRowNum + mTop - 1) {
            mTop = mItemNum - mRowNum;
        }
    } else if (mState == STATE_SELL_LIST) {
        MakeSellList();
    }
}

int ShopUpGrade::GetShopType() { return SHOP_ICON_UPGRADE; }
