#include "NewCampPartsItem.h"

#include <algorithm>
#include <stdio.h>
#include <wchar.h>

#include <macros.h>

#include "Config.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "NewCampTask.h"
#include "CampCommon.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/StringUtil.h"
#include "db/EquipParam.h"
#include "db/Item.h"

static const NewCampPartsBase::PartName sPartNames[NewCampPartsItem::PART_NUM] = {
    {"shop_board01_0001", "item_logo.d2a", false},
    {"item_board01_0001", "", false},
    {"shop_board03_1001", "item_sort.d2a", false},
    {"protector_in_board18_1001", "", false},
    {"protector_in_board18_1002", "", false},
    {"shop_board04_1001", "item_menu.d2a", false},
    {"shop_board04_1002", "item_menu.d2a", false},
    {"shop_board04_1003", "item_menu.d2a", false},
    {"shop_board04_1004", "item_menu.d2a", false},
    {"shop_board04_1005", "item_menu.d2a", false},
    {"shop_board04_1006", "item_menu.d2a", false},
    {"shop_board04_1007", "item_menu_all.d2a", false},
};

static const char* const sLocatorSetName = "item_board";

// Moves the board away while the hints are shown.
static const atn::Vector3 sHintOffset(0.0f, 340.0f, 0.0f);

// Name of an item without the "+1" at its end.
static void GetBaseName(wchar_t* text, const wchar_t* name) {
    atn::swprintf(text, L"%s\0", name);
    wchar_t* plus = wcschr(text, L'+');
    if (plus != 0) {
        *plus = 0;
    }
}

// Orders of the list. The names are descriptive.
struct ItemTypeLess {
    bool operator()(const NewCampPartsItem::Entry& a, const NewCampPartsItem::Entry& b) const {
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
        wchar_t baseA[64];
        wchar_t baseB[64];
        GetBaseName(baseA, nameA);
        GetBaseName(baseB, nameB);
        if (wcscmp(baseA, baseB) == 0) {
            if (a.mIsKnown == 0 && b.mIsKnown == 0) {
                if (wcscmp(itemA->mName, itemB->mName) == 0) {
                    return a.mOrder < b.mOrder;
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

struct ItemOrderLess {
    bool operator()(const NewCampPartsItem::Entry& a, const NewCampPartsItem::Entry& b) const {
        return a.mOrder < b.mOrder;
    }
};

NewCampPartsItem* NewCampPartsItem::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampPartsItem(parent);
    }
    return 0;
}

NewCampPartsItem::NewCampPartsItem(NewCampTask* parent)
    : NewCampPartsBase(parent), mCategory(0), mSortType(SORT_TYPE), mItemListBase(0), mTextNoItem(0), mScrollBar(0),
      mPartsOffset(0.0f, 0.0f, 0.0f) {
    mFolderName = "item_board";
    mListCursor = 0;
    mListTop = 0;
    mPartNum = PART_NUM;
    if (mPartNum > 0) {
        mParts.reset(new (MEMORY_TAG_1, "", "", 0) LayoutPart[mPartNum]);
        CreateParts(mPartNum, mParts.get(), sPartNames, 0, 0);
        StartParts(mPartNum, mParts.get(), 1);
    }
    mXsca.LoadRequest("camera/ui/item_camera.xsca");
    mItems.clear();
    mItemListBase = atn::D3Anime::SetTask(this, "/data/d2anime/item_list_base.d2a", 1);
    mItemListBase->SetTaskPause(1);
    mTextNoItem = atn::D3Anime::SetTask(this, "/data/d2anime/shop_text_noitem.d2a", 1);
    mTextNoItem->SetTaskPause(1);
    for (int i = 0; i < ROW_NUM; i++) {
        mItemList[i] = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/item_list.d2a", 1);
        mItemList[i]->SetTaskPause(1);
    }
    mScrollBar = atn::D3AnimeInstance::SetTask(this, "scroll_bar.d2a", 1);
    mScrollBar->SetTaskPause(1);
    mCampSort = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_sort.d2a", 0);
    mCampSort->SetTaskPause(1);
}

NewCampPartsItem::~NewCampPartsItem() {}

int NewCampPartsItem::IsLoading() {
    return 0;
}

void NewCampPartsItem::SetMap(MapTask* map) {
    PlaceParts(map, mParts.get(), sPartNames, mPartNum, sLocatorSetName);
    mCursor = 0;
    mItemNum = CATEGORY_NUM;
    mTop = 0;
    mRowNum = CATEGORY_NUM;
    mListCursor = 0;
    mListTop = 0;
    mItemListBase->SetTaskPause(0);
    mTextNoItem->SetTaskPause(0);
    for (int i = 0; i < ROW_NUM; i++) {
        mItemList[i]->SetTaskPause(0);
    }
    mScrollBar->SetTaskPause(0);
    mCampSort->SetTaskPause(0);
}

void NewCampPartsItem::Execute() {
    SetupLayouts();
}

void NewCampPartsItem::Draw() {
    int isActive = 0;
    if (IsActivePage() && mCampTask->IsCameraMove() != 1) {
        isActive = 1;
    }
    SetLayoutVisible(isActive);

    atn::Vector3 offset = mCampTask->GetPage() == NewCampTask::PAGE_HINT ? sHintOffset : atn::constant::VEC3_ZERO;
    mPartsOffset = atn::Lerp(mPartsOffset, offset, 0.2f);
    for (int i = 0; i < mPartNum; i++) {
        LayoutPart* part = &mParts[i];
        UpdatePartMotion(part, 0,
                         atn::MotionBuffer::FLAG_TRANSLATION | atn::MotionBuffer::FLAG_ROTATION |
                         atn::MotionBuffer::FLAG_SCALE, 0.0f);
        if (part->GetInstance() != 0) {
            atn::Matrix3x4 matrix(part->GetInstance()->mMtx);
            atn::Vector3 position = matrix.GetTranslation() + mPartsOffset;
            matrix.SetTranslation(position);
            part->GetInstance()->SetMatrix(matrix);
        }
        SetPartRotation(part, "reference");
        PlacePart(part, "reference");
        UpdatePartScale(part);
    }

    char name[0x40];
    atn::D2ARect rect;
    LayoutPart* cursor = &mParts[mCategory + PART_CATEGORY];
    for (int i = 0; i < CATEGORY_NUM; i++) {
        LayoutPart* part = &mParts[i + PART_CATEGORY];
        if (part->mAnime->GetModel() != 0) {
            if (mCategory == i) {
                part->mAnime->GetModel()->SetTimer(11.0f);
                if (isActive) {
                    int isList = mState != STATE_CATEGORY;
                    sprintf(name, "cursor_point");
                    rect = cursor->mAnime->GetModel()->GetRect(name);
                    PlaceCursor(cursor->mAnime->GetModel(), 0, cursor, &rect, isList);
                }
            } else {
                part->mAnime->GetModel()->SetTimer(10.0f);
            }
        }
    }

    PlaceAnime(&mParts[PART_LIST], mItemListBase, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
               "reference");
    PlaceAnime(&mParts[PART_LIST], mTextNoItem, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
               "reference");
    PlaceAnime(&mParts[PART_LIST], mScrollBar, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
               "reference");
    if (mItemListBase->GetModel() != 0) {
        for (int i = 0; i < ROW_NUM; i++) {
            if (mItemList[i]->GetModel() != 0) {
                sprintf(name, "item_list%d", i + 1);
                rect = mItemListBase->GetModel()->GetRect(name);
                mItemList[i]->GetModel()->SetVariableRect("base_point", rect);
                PlaceAnime(&mParts[PART_LIST], mItemList[i], atn::Vector3(0.0f, 0.0f, 0.0f),
                           atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
            }
        }
        if (mState == STATE_LIST) {
            int row = mListCursor - mListTop;
            sprintf(name, "item_cursor%d", row + 1);
            rect = mItemListBase->GetModel()->GetRect(name);
            SetPartCursor(mItemList[row]->GetModel(), 0, &mParts[PART_LIST], &rect, 0);
        }
        if (mScrollBar->GetModel() != 0) {
            sprintf(name, "scroll_point");
            rect = mItemListBase->GetModel()->GetRect(name);
            mScrollBar->GetModel()->SetVariableRect("basePos", rect);
            mScrollBar->GetModel()->SetVariableFloat("s_hightMax", 245.0f);
            SetScrollBar(mScrollBar->GetModel(), mListTop, mItems.size(), ROW_NUM);
        }
    }

    if (mCampSort != 0) {
        mCampSort->FreezeTask();
        if (mState == STATE_LIST && MenuCommonTask::instance_->GetInfoBarOffset() >= -5.0f) {
            mCampSort->MeltTask();
            rect.mX = 515.0f;
            rect.mY = 360.0f;
            rect.mWidth = rect.mHeight = 1.0f;
            mCampSort->SetVRect("basePos", rect);
            mCampSort->GetVars().SetVariableString("sortMainName", GetMenuText(0, 406));
            mCampSort->GetVars().SetVariableString("sortSubName", GetMenuText(0, 407));
            if (mSortType == SORT_TYPE) {
                mCampSort->GetVars().SetVariableFloat("sortID", 1.0f);
                mCampSort->GetVars().SetVariableFloat("sortSub", 0.0f);
            } else if (mSortType == SORT_ORDER) {
                mCampSort->GetVars().SetVariableFloat("sortID", 0.0f);
                mCampSort->GetVars().SetVariableFloat("sortSub", 1.0f);
            }
        }
    }
}

void NewCampPartsItem::SetupLayouts() {
    if (!mNeedsSetup) {
        return;
    }
    int isLoaded = 1;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->IsLoading()) {
            isLoaded = 0;
            break;
        }
    }
    if (mItemListBase->IsLoading()) {
        isLoaded = 0;
    }
    if (mTextNoItem->IsLoading()) {
        isLoaded = 0;
    }
    for (int i = 0; i < ROW_NUM; i++) {
        if (mItemList[i]->IsLoading()) {
            isLoaded = 0;
        }
    }
    if (!isLoaded) {
        return;
    }

    for (int i = 0; i < mPartNum; i++) {
        StartLayoutAnime(mParts[i].mAnime, 1, 0.0f, 0, 1.0f);
    }
    StartLayoutAnime(mItemListBase, 1, 0.0f, 0, 1.0f);
    StartLayoutAnime(mTextNoItem, 0, 0.0f, 0, 1.0f);
    for (int i = 0; i < ROW_NUM; i++) {
        StartLayoutAnime(mItemList[i], 0, 0.0f, 0, 1.0f);
    }
    StartLayoutAnime(mScrollBar, 1, 0.0f, 0, 1.0f);
    StartLayoutAnime(mCampSort, 1, 0.0f, 0, 1.0f);
    for (int i = 0; i < CATEGORY_NUM; i++) {
        LayoutPart* part = &mParts[i + PART_CATEGORY];
        if (part->mAnime->GetModel() != 0) {
            part->mAnime->GetModel()->SetVariableString("name", GetItemCategoryName(i));
            part->mAnime->GetModel()->SetTimerStep(0.0f);
            part->mAnime->GetModel()->SetTimer(10.0f);
        }
    }
    if (mTextNoItem->GetModel() != 0) {
        mTextNoItem->GetModel()->SetVariableString("message", GetMenuText(0, 10049));
    }
    MakeItemList();
    SetListTexts();
    ResetFrameOn();
    mNeedsSetup = false;
}

void NewCampPartsItem::Open() {
    mNeedsSetup = true;
    mSortType = SORT_TYPE;
    mCursor = 0;
    mCategory = 0;
    mListCursor = 0;
    mListTop = 0;
    MakeItemList();
    SetListTexts();
}

void NewCampPartsItem::Close() {
    mPageTimer = -1.0f;
    mItems.clear();
    SetState(STATE_CATEGORY);
    mSortType = SORT_TYPE;
    mPartsOffset = atn::constant::VEC3_ZERO;
    mNeedsSetup = false;
}

void NewCampPartsItem::SetLayoutVisible(int visible) {
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mShowWithPage) {
            if (mParts[i].GetAnime() != 0) {
                mParts[i].GetAnime()->SetVisible(visible);
            }
            if (mParts[i].GetLocator() != 0) {
                mParts[i].GetLocator()->mFlag.mIsHidden = visible == 0;
            }
        }
    }
}

void NewCampPartsItem::ExecutePage() {
    switch (mState) {
        case STATE_CATEGORY:
            UpdateCategory();
            break;
        case STATE_LIST:
            UpdateList();
            break;
    }
}

void NewCampPartsItem::EnterPage() {
    mCursor = 0;
    mCategory = 0;
    mListCursor = 0;
    mListTop = 0;
    MakeItemList();
    SetListTexts();
}

void NewCampPartsItem::MakeItemList() {
    Entry entry;
    int lastOrder = Inventory::ITEM_MAX;
    mItems.clear();
    Inventory* inventory = Inventory::Order();
    for (int i = 0; i < Inventory::ITEM_MAX; i++) {
        Inventory::ItemStruct* itemStruct = inventory->GetItemStructForIndex(i);
        if (itemStruct != 0 && itemStruct->mNum > 0) {
            const db::Item* item = db::GetItemByIndex(i);
            if (IsItemInCategory(mCategory, item)) {
                entry.mItemId = item->mId;
                entry.mOrder = itemStruct->mOrder;
                entry.mNum = itemStruct->mNum;
                entry.mIsKnown = 1;
                entry.mIndex = -1;
                entry.mItem = item;
                entry.mItemIndex = GetItemIndex(entry.mItemId);
                mItems.push_back(entry);
                if (entry.mOrder > lastOrder) {
                    lastOrder = entry.mOrder;
                }
            }
        }
    }
    if (mCategory == 6 || mCategory == 1) {
        int num = inventory->GetAppraiseNum();
        for (int i = 0; i < num; i++) {
            entry.mItemId = inventory->GetUnappraisedItemId(i);
            entry.mOrder = lastOrder + num - i;
            entry.mNum = 1;
            entry.mIsKnown = 0;
            entry.mIndex = i;
            entry.mItem = db::GetItem(entry.mItemId);
            entry.mItemIndex = GetItemIndex(entry.mItemId);
            mItems.push_back(entry);
        }
    }
    switch (mSortType) {
        case SORT_TYPE:
            std::sort(mItems.begin(), mItems.end(), ItemTypeLess());
            break;
        case SORT_ORDER:
            std::sort(mItems.begin(), mItems.end(), ItemOrderLess());
            break;
    }
}

void NewCampPartsItem::SetListTexts() {
    for (int i = 0; i < ROW_NUM; i++) {
        atn::D2A_TaskInstanceBase<32, 8>* model = mItemList[i]->GetModel();
        if (model != 0) {
            int isVisible = 0;
            int index = mListTop + i;
            if (index < (int)mItems.size()) {
                const Entry& entry = mItems[index];
                const db::Item* item = db::GetItem(entry.mItemId);
                if (item != 0) {
                    int icon;
                    if (entry.mIsKnown != 0) {
                        if (IsArrow(item)) {
                            model->SetVariableString("num", L"--");
                        } else {
                            model->SetVariableNumber("num", Inventory::instance_->GetItemNum(item->mId), 0);
                        }
                        model->SetVariableString("item", item->mName);
                        icon = Inventory::instance_->GetIconCell(item);
                        // The game does not use this one.
                        atn::Vector4 uv = Inventory::instance_->GetIconUv(icon);
                    } else {
                        const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
                        model->SetVariableString("num", L"1");
                        model->SetVariableString("item",
                                                 GameTextList::instance_->GetText(weapon->mKind +
                                                                                  ID_WEAPON_UNKNOWN_NAME_NONE));
                        icon = Inventory::instance_->GetUnknownIconCell();
                    }
                    atn::Vector4 uv = Inventory::instance_->GetIconUv(icon);
                    model->SetVariableUv("iconUv", uv);
                    isVisible = 1;
                }
            }
            mItemList[i]->SetVisible(isVisible);
        }
    }
    if (mItems.size() != 0) {
        mTextNoItem->SetVisible(0);
    } else {
        mTextNoItem->SetVisible(1);
    }
}

void NewCampPartsItem::MoveCursorToEntry(const Entry& entry, int* cursor, int* top) {
    int row = *cursor - *top;
    for (int i = 0; i < (int)mItems.size(); i++) {
        const Entry& other = mItems[i];
        if (other.mItemId == entry.mItemId && other.mIsKnown == entry.mIsKnown && other.mIndex == entry.mIndex) {
            *cursor = i;
            *top = MAX(i - row, 0);
            if (mItems.size() < ROW_NUM) {
                *top = 0;
            }
        }
    }
    int num = mItems.size();
    if (*cursor >= num) {
        *cursor = MAX(0, num - 1);
    }
    if (num >= ROW_NUM && num - 1 <= *top + (ROW_NUM - 1)) {
        *top = num - ROW_NUM;
    }
}

void NewCampPartsItem::UpdateCategory() {
    atn::Pad* pad = atn::Pad::instance_;
    int category = mCategory;
    MoveListCursor(&mCategory, CATEGORY_NUM, CATEGORY_NUM, 1, 4);
    if (category != mCategory) {
        mListTop = 0;
        mListCursor = 0;
        MakeItemList();
        SetListTexts();
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mItems.size() != 0) {
            SetState(STATE_LIST);
            PlaySystemSe(1);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        mCampTask->ChangePage(NewCampTask::PAGE_TOP);
        PlaySystemSe(8);
    }
}

void NewCampPartsItem::UpdateList() {
    atn::Pad* pad = atn::Pad::GetInstance();
    int cursor = mListCursor;
    if (mItems.size() != 0) {
        MoveListCursor(&mListCursor, &mListTop, mItems.size(), ROW_NUM, 1, 3);
        if (cursor != mListCursor) {
            SetListTexts();
        }
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        SetState(STATE_CATEGORY);
        PlaySystemSe(2);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_ONE)) {
        PlaySystemSe(18);
        mSortType = SORT_TYPE;
        Entry entry = mItems[mListCursor];
        MakeItemList();
        MoveCursorToEntry(entry, &mListCursor, &mListTop);
        SetListTexts();
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_TWO)) {
        PlaySystemSe(18);
        mSortType = SORT_ORDER;
        Entry entry = mItems[mListCursor];
        MakeItemList();
        MoveCursorToEntry(entry, &mListCursor, &mListTop);
        SetListTexts();
    }
    if (mListCursor < (int)mItems.size()) {
        const Entry& entry = mItems[mListCursor];
        if (entry.mIsKnown != 0) {
            const db::Item* item = db::GetItem(entry.mItemId);
            if (item != 0) {
                MenuCommonTask::instance_->SetHelp(item->mHelp, 0);
            }
        } else {
            MenuCommonTask::GetInstance()->SetHelp(GetMenuText(1, ID_SHOP_UNAPPRAISED_DESC), 0);
        }
        if (Config::Order()->GetUI().mShowItemName != 0) {
            MenuCommonTask::instance_->DrawItemName(entry.mItemId);
        }
    }
}

void NewCampPartsItem::ResetFrameOn() {
    float frameOn = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mIsInstance == 1) {
            if (mParts[i].mAnimeInstance != 0 && mParts[i].mAnimeInstance->GetModel() != 0) {
                mParts[i].mAnimeInstance->GetModel()->SetVariableFloat("frameOn", frameOn);
            }
        } else {
            if (mParts[i].mAnime != 0 && mParts[i].mAnime->GetModel() != 0) {
                mParts[i].mAnime->GetModel()->SetVariableFloat("frameOn", frameOn);
            }
        }
    }
    if (mItemListBase->GetModel() != 0) {
        mItemListBase->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
}
