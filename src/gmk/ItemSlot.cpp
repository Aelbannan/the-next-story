#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickManager.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "db/ItemRare.h"
#include "db/Skill.h"
#include "db/TreasureBoxParam.h"
#include "gmk/ItemSlotAnimeBuffer.h"
#include "gmk/ItemSlotTextCache.h"
#include "gmk/ItemSlot.h"

namespace gmk {

ItemSlotAnimeBuffer* ItemSlotAnimeBuffer::instance_;
ItemSlotTextCache* ItemSlotTextCache::instance_;

// Names of the variables of the layouts. The names here are descriptive.
static const char* const sSlotTextNames[7] = {
    "string0009(1)", "string0008(1)", "string0007(1)", "string0006(1)", "string0005(1)", "string0003(1)", "arrowName02",
};
static const char* const sTextName = "arrowName02";
static const char* const sColorName = "col0001_01";
static const char* const sOkTextNames[3] = {"arrowName02", "string0006(1)", "string0003(1)"};
static const char* const sOkColorNames[3] = {"col0001_01", "col0003", "col0006"};
static const char* const sPopTextNames[3] = {"arrowName02", "string0006(1)", "string0003(1)"};
static const char* const sPosName = "pos0001(1)";

inline void ItemSlot::ReleaseAnime() {
    mState = STATE_LOAD;
    if (mAnime != 0) {
        if (ItemSlotAnimeBuffer::instance_ != 0) {
            mAnime->mAll.FreezeTask();
            ItemSlotAnimeBuffer::instance_->Release(mAnime);
        }
        mAnime = 0;
    }
}

inline void ItemSlot::TakeAnime() {
    if (mAnime == 0) {
        mAnime = ItemSlotAnimeBuffer::instance_->Get();
    }
}

inline atn::D2A_TaskInstance* ItemSlot::GetSlotOk() const {
    return IsRareDrop() ? mAnime->mSlotOk[1] : mAnime->mSlotOk[0];
}

inline atn::D2A_TaskInstance* ItemSlot::GetItemPop() const {
    return IsRareDrop() ? mAnime->mItemPop[1] : mAnime->mItemPop[0];
}

inline void ItemSlot::MakeText(wchar_t* text) const {
    if (mItem != 0) {
        Inventory::GetItemMessage(text, mItem->mId, mNum, mShowName);
    }
}

inline int ItemSlot::IsRare() const {
    if (mItem == 0) {
        return 0;
    }
    if (mItem->mRare != 0) {
        return 1;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        return db::IsRareItem(mItem, map->GetMapType(), map->GetMapId(), map->GetMapSubId());
    }
    return 0;
}

// The counterpart of ShowTakenItem.
inline void ItemSlot::EndItemPop() {
    if (!mHasSlot) {
        return;
    }
    mState = STATE_STOP;
    TakeAnime();
    mAnime->mItemPop.SetTimer(10.0f);
    mAnime->mItemPop.SetStep(1.0f);
    SetLayouts();
}

ItemSlot::ItemSlot()
    : mAnime(0),
      mState(STATE_LOAD),
      mPosition(0.0f, 0.0f, 0.0f),
      mScale(1.0f),
      mSlotTime(0),
      mSlotTime2(0),
      mItem(0),
      mNum(0),
      mHasSlot(1),
      mShowName(1),
      mUnkEC_20(1),
      mAutoShowItem(1),
      mEnableRare(1),
      mShowRareWaiting(0),
      mHideRare(0),
      mSameKindOnly(0),
      mIsItemPop(0) {
    ReleaseAnime();
}

ItemSlot::~ItemSlot() {
    ReleaseAnime();
}

void ItemSlot::Create(atn::Task* parent) {
    if (ItemSlotAnimeBuffer::instance_ == 0) {
        ItemSlotAnimeBuffer::SetTask(GimmickManager::instance_);
        ItemSlotAnimeBuffer::instance_->Create(12);
        ItemSlotAnimeBuffer::instance_->Load();
    }
    if (ItemSlotTextCache::instance_ == 0) {
        ItemSlotTextCache::SetTask(GimmickManager::instance_);
    }
}

int ItemSlot::IsLoading() {
    if (mState > STATE_LOAD) {
        return 0;
    }
    if (ItemSlotAnimeBuffer::instance_->IsLoading()) {
        return 1;
    }
    mState = STATE_WAIT;
    return 0;
}

void ItemSlot::SetItem(const atn::Vector3& position, int slotTime, int slotTime2, const db::Item* item, int num,
                              int showName, int tableId) {
    mPosition = position;
    Update();
    mState = STATE_SET;
    mSlotTime = slotTime;
    mSlotTime2 = slotTime2;
    mItem = item;
    mNum = num;
    mShowName = showName;
    mTableId = tableId;
    if (!mHasSlot) {
        mState = STATE_WAIT;
        if (mAnime == 0) {
            mAnime = ItemSlotAnimeBuffer::instance_->Get();
            if (mAnime != 0 && IsRareDrop()) {
                mAnime->mSlotOk.SetTimer(0.0f);
            }
        }
    }
}

int ItemSlot::HasItem() {
    return mState == STATE_SET && mItem != 0 && mNum > 0;
}

void ItemSlot::StartSlot() {
    if (!mHasSlot) {
        return;
    }
    mState = STATE_ROLL;
    mIsItemPop = 0;
    TakeAnime();
    mAnime->mBase->SetTimer(0.0f);
    mAnime->mBase->SetStep(1.0f);
    for (int i = 0; i < 3; i++) {
        atn::D2A_TaskInstance* slot = mAnime->mSlotH[i];
        slot->SetTimer(3.0f * i + 2.0f);
        slot->SetStep(1.0f);
    }
    for (int i = 0; i < 3; i++) {
        MakeTexts();
    }
    SetLayouts();
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mNextOwner = this;
        atn::SE::Play("SE_UICOM_019", mPosition, 1.0f, 0, -1);
        atn::SoundManager::instance_->mNextOwner = 0;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetChapterNo() >= 105000 &&
        GameTask::instance_->GetCurrentMap() != 0 &&
        GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_DUNGEON) {
        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_SLOT_ITEM);
    }
}

void ItemSlot::StartSlotL() {
    if (!mHasSlot) {
        return;
    }
    mState = STATE_ROLL_L;
    mSlotTime = 0;
    TakeAnime();
    mAnime->mBase->SetTimerEnd();
    for (int i = 0; i < 3; i++) {
        atn::D2A_TaskInstance* slot = mAnime->mSlotL[i];
        slot->SetTimer(3.0f * i + 2.0f);
        slot->SetStep(1.0f);
        slot->SetVariableColor(sColorName, 200.0f, 0);
    }
    SetLayouts();
}

void ItemSlot::StopSlot(int skip) {
    if (!mHasSlot) {
        return;
    }
    mState = STATE_STOP;
    mSlotTime = 0;
    TakeAnime();
    mAnime->mBase->SetTimer(10.0f);
    mAnime->mBase->SetStep(1.0f);
    for (int i = 0; i < 3; i++) {
        atn::D2A_TaskInstance* slot = mAnime->mSlotL[i];
        slot->SetTimer(3.0f * i + 2.0f);
        slot->SetStep(0.0f);
    }
    if (skip == 0) {
        mAnime->mSlotOk.SetTimer(5.0f);
        mAnime->mSlotOk.SetStep(0.35f);
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->StopOwner(this, 0);
            atn::SE::Play("SE_UICOM_020", mPosition, 1.0f, 0, -1);
        }
    } else {
        mAnime->mBase->SetTimerEnd();
        mAnime->mSlotOk.SetTimer(10.0f);
        mAnime->mSlotOk.SetStep(0.35f);
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->StopOwner(this, 0);
        }
    }
    SetLayouts();
    if (mAutoShowItem) {
        ShowItem();
    }
}

int ItemSlot::IsFinished() const {
    if (mState == STATE_WAIT) {
        return 1;
    }
    bool isStopped = IsStopped();
    if (isStopped) {
        atn::D2A_TaskInstance* ok = GetSlotOk();
        atn::D2A_TaskInstance* pop = GetItemPop();
        if ((!ok->IsFreezeTask() && ok->IsFinished()) || (!pop->IsFreezeTask() && pop->IsFinished())) {
            return 1;
        }
        if (mState == STATE_STOP && !ok->IsFreezeTask() && fabsf(ok->GetTimer() - 10.0f) < FLT_EPSILON &&
            mAnime->mBase->IsFinished()) {
            return 1;
        }
    }
    return 0;
}

void ItemSlot::ShowItem() {
    mState = STATE_SHOW_ITEM;
    TakeAnime();
    if (mHasSlot) {
        if (mAnime->mBase->GetTimer() < 20.0f) {
            mAnime->mBase->SetTimer(20.0f);
            mAnime->mBase->SetStep(1.0f);
        }
    }
    mAnime->mSlotOk.SetTimer(10.0f);
    mAnime->mSlotOk.SetStep(1.0f);
    MakeTexts();
    SetLayouts();
}

void ItemSlot::ShowTakenItem() {
    if (!mHasSlot) {
        return;
    }
    mState = STATE_SHOW_TAKEN_ITEM;
    mIsItemPop = 1;
    TakeAnime();
    mAnime->mItemPop.SetTimer(0.0f);
    mAnime->mItemPop.SetStep(1.0f);
    MakeTexts();
    SetLayouts();
}

// Do the layouts stand still? The name is descriptive.
static inline int IsFrozen() {
    return ItemSlotAnimeBuffer::instance_ != 0 ? ItemSlotAnimeBuffer::instance_->IsFreezeTask() : 0;
}

void ItemSlot::Update() {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_EVENT &&
        (mState == STATE_ROLL || mState == STATE_ROLL_L || (mState == STATE_STOP && !IsFinished()))) {
        StopSlot(1);
    }
    if (IsFrozen()) {
        return;
    }
    MakeTexts();
    SetLayouts();
    if (mState == STATE_ROLL) {
        if (--mSlotTime <= 0) {
            StartSlotL();
        }
    } else if (mState == STATE_ROLL_L) {
        if (--mSlotTime2 <= 0) {
            StopSlot(0);
        }
    } else if (mState == STATE_STOP) {
        if (IsFinished()) {
            mState = STATE_WAIT;
            if (mAnime != 0 && !IsRareDrop()) {
                mAnime->mSlotOk.FreezeTask();
                ItemSlotAnimeBuffer::instance_->Release(mAnime);
                mAnime = 0;
            }
        }
    } else if (mState == STATE_SHOW_ITEM) {
        if (IsFinished()) {
            mState = STATE_WAIT;
            if (mAnime != 0) {
                mAnime->mAll.FreezeTask();
                ItemSlotAnimeBuffer::instance_->Release(mAnime);
                mAnime = 0;
            }
        }
    } else if (mState == STATE_SHOW_TAKEN_ITEM) {
        if (GetItemPop()->GetTimer() >= 10.0f) {
            EndItemPop();
        }
    }
}

void ItemSlot::SetLayouts() {
    if ((IsWaiting() && !mShowRareWaiting) || mAnime == 0) {
        if (mAnime != 0) {
            if (!mAnime->mSlotRare->IsFreezeTask()) {
                mAnime->mSlotRare->FreezeTask();
            }
            if (mState == STATE_WAIT) {
                mAnime->mAll.FreezeTask();
            }
        }
        return;
    }
    mAnime->mAll.FreezeTask();

    atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(mPosition);
    if (0.0f <= position.z && position.z <= 1.0f) {
        mAnime->mAll.SetVariablePos(sPosName, position.x, 0);
        mAnime->mAll.SetVariablePos(sPosName, position.y, 1);
        mAnime->mAll.SetVariablePos(sPosName, mScale, 2);
        mAnime->mAll.SetVariablePos(sPosName, mScale, 3);
    }
    if (MP::Manager2::instance_ != 0 && !MP::Manager2::instance_->IsPlayRunning()) {
        return;
    }

    if (mEnableRare && !mHideRare && IsRareDrop() &&
        (mState == STATE_STOP || mState == STATE_SHOW_ITEM || mShowRareWaiting)) {
        if (mUnkEC_20 || (GetSlotOk() != 0 && GetSlotOk()->GetTimer() < 30.0f)) {
            mAnime->mSlotRare->MeltTask();
        } else {
            mAnime->mSlotRare->FreezeTask();
        }
    } else {
        mAnime->mSlotRare->FreezeTask();
    }

    if (mState == STATE_ROLL) {
        mAnime->mBase->MeltTask();
        if (mAnime->mBase->GetTimer() > 10.0f) {
            mAnime->mBase->SetTimer(10.0f);
        }
        for (int i = 0; i < 3; i++) {
            atn::D2A_TaskInstance* slot = mAnime->mSlotH[i];
            if (mAnime->mBase->GetTimer() >= 10.0f) {
                slot->MeltTask();
                for (int j = 0; j < 7; j++) {
                    slot->SetVariableString(sSlotTextNames[j], mText[i].c_str());
                }
            }
        }
    } else if (mState == STATE_ROLL_L || mState == STATE_STOP) {
        if (mIsItemPop == 0) {
            mAnime->mBase->MeltTask();
            if (mState == STATE_ROLL_L && mAnime->mBase->GetTimer() > 10.0f) {
                mAnime->mBase->SetTimer(10.0f);
            }
            for (int i = 0; i < 3; i++) {
                atn::D2A_TaskInstance* slot = mAnime->mSlotL[i];
                slot->MeltTask();
                if (mState == STATE_ROLL_L || i != 1) {
                    slot->SetVariableString(sTextName, mText[i].c_str());
                } else {
                    slot->SetVariableString(sTextName, L"");
                }
            }
            if (mState == STATE_STOP) {
                atn::D2A_TaskInstance* ok = GetSlotOk();
                ok->MeltTask();
                if (ok->GetTimer() > 10.0f) {
                    ok->SetTimer(10.0f);
                }
                float alpha = 200.0f * MIN(MAX((10.0f - ok->GetTimer()) / 5.0f, 0.0f), 1.0f);
                for (int i = 0; i < 3; i++) {
                    mAnime->mSlotL[i]->SetVariableColor(sColorName, alpha, 0);
                }
                for (int i = 0; i < 3; i++) {
                    ok->SetVariableColor(sOkColorNames[i], alpha, 0);
                    if (mUnkEC_20 || i != 0) {
                        ok->SetVariableString(sOkTextNames[i], mText[1].c_str());
                    } else {
                        ok->SetVariableString(sOkTextNames[i], L"");
                    }
                }
            }
        } else {
            GetItemPop()->MeltTask();
        }
    } else if (mState == STATE_SHOW_ITEM) {
        if (mHasSlot) {
            mAnime->mBase->MeltTask();
        }
        atn::D2A_TaskInstance* ok = GetSlotOk();
        ok->MeltTask();
        float alpha = 200.0f * MIN(MAX((5.0f - (ok->GetTimer() - 10.0f)) / 5.0f, 0.0f), 1.0f);
        for (int i = 0; i < 3; i++) {
            mAnime->mSlotL[i]->SetVariableColor(sColorName, alpha, 0);
        }
        for (int i = 0; i < 3; i++) {
            ok->SetVariableColor(sOkColorNames[i], 200.0f, 0);
            if (mUnkEC_20 || i != 0) {
                ok->SetVariableString(sOkTextNames[i], mText[1].c_str());
            } else {
                ok->SetVariableString(sOkTextNames[i], L"");
            }
        }
    } else if (mState == STATE_SHOW_TAKEN_ITEM) {
        atn::D2A_TaskInstance* pop = GetItemPop();
        pop->MeltTask();
        for (int i = 0; i < 3; i++) {
            pop->SetVariableString(sPopTextNames[i], mText[0].c_str());
        }
    }
}

void ItemSlot::MakeTexts() {
    bool isWaiting = mState == STATE_WAIT || mState == STATE_SET;
    if (!isWaiting && mItem != 0 && mState >= STATE_ROLL) {
        wchar_t text[64];
        memset(text, 0, sizeof(text));
        if (mState != STATE_SHOW_TAKEN_ITEM) {
            if (mState == STATE_ROLL || mState == STATE_ROLL_L) {
                for (int i = 2; i > 0; i--) {
                    mText[i] = mText[i - 1];
                }
                GetRandomItemText(text);
                mText[0] = text;
            } else {
                wchar_t itemText[64];
                memset(itemText, 0, sizeof(itemText));
                MakeText(itemText);
                mText[1] = itemText;
            }
        } else {
            wchar_t itemText[64];
            memset(itemText, 0, sizeof(itemText));
            MakeText(itemText);
            mText[0] = itemText;
        }
    }
}

void ItemSlot::GiveItem() {
    if (Inventory::instance_ == 0 || mItem == 0) {
        return;
    }
    if (mItem->mId == ITEM_MONEY || mItem->mId == ITEM_MONEY_2) {
        Inventory::instance_->AddMoney(mNum);
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_MONEY, 0, mNum, 0);
        }
    } else if ((mItem != 0 && mItem->mUseType == db::Item::USE_TYPE_INSTANT) ||
               (mItem->mFlags & db::Skill::FLAG_INSTANT_CONDITION) == db::Skill::FLAG_INSTANT_CONDITION) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        const db::Skill* skill = mItem->mSkillId > 0 ? db::GetSkill(mItem->mSkillId) : 0;
        if (player != 0 && skill != 0 && (MP::Manager2::instance_ == 0 || player->IsLiving())) {
            Battle::ApplyResult result;
            Battle::ApplySkillChara(&result, skill, player, player, 0, Battle::gNullFactor, 0, 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->PopupDamage(result, player->GetPopupDefaultPos(), 0, 0, 0, 1);
            }
        }
    } else {
        Inventory::instance_->AddItem(mItem->mId, mNum, mShowName, 0, 0, 1, 1);
        if (BattleTask::instance_ != 0) {
            if (db::IsWeaponItemId(mItem->mId) && !mShowName) {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_APPRAISE_ITEM, 0, mItem->mId, mNum);
            } else if (mItem->mMenuCategory != db::Item::CATEGORY_GROWTH) {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_ITEM, 0, mItem->mId, mNum);
            }
        }
    }
    if (mItem != 0 && mItem->mDoping.mKind != db::itm::DOPING_TYPE_NONE && GameUI::instance_ != 0) {
        GameUI::instance_->StartItemGet(mItem->mId, mNum, 1);
    }
}

int ItemSlot::GetItemId() const {
    return mItem != 0 ? mItem->mId : 0;
}

int ItemSlot::IsRareDrop() const {
    if (mItem == 0) {
        return 0;
    }
    if (mItem->mId == ITEM_SALAMANDER_BONE) {
        return 1;
    }
    return IsRare();
}

void ItemSlot::FreezeLayouts() {
    if (ItemSlotAnimeBuffer::instance_ != 0) {
        ItemSlotAnimeBuffer::instance_->FreezeTask();
    }
}

void ItemSlot::MeltLayouts() {
    if (ItemSlotAnimeBuffer::instance_ != 0) {
        ItemSlotAnimeBuffer::instance_->MeltTask();
    }
}

int ItemSlot::IsRandomItemId(int id) {
    if ((id >= ITEM_RANDOM_WEAPON && id <= ITEM_RANDOM_WEAPON_PLUS) || id == ITEM_RANDOM_WEAPON_RARE) {
        return 1;
    }
    return 0;
}

int ItemSlot::HasSeveralItems(int tableId, int itemId, int fromTreasureBox) {
    if (MP::Manager2::instance_ != 0) {
        return 0;
    }
    const db::TreasureBoxParam* boxParam = db::GetTreasureBoxParam(tableId);
    if (boxParam != 0) {
        Inventory::CandidateList list;
        if (ItemSlotTextCache::instance_ != 0) {
            ItemSlotTextCache::instance_->GetList(list, tableId, itemId, fromTreasureBox);
        } else {
            for (unsigned int i = 0; i < boxParam->mItemNum; i++) {
                const db::TBItemTable& entry = boxParam->mItems[i];
                if (entry.mRate > 0.0f && entry.mItem.mItemId > 0) {
                    Inventory::CandidateList items;
                    if (Inventory::instance_->GetRandomDropItemList(items, entry.mItem.mItemId, entry.mItem.mNum,
                                                                      fromTreasureBox)) {
                        for (unsigned int j = 0; j < items.size(); j++) {
                            list.push_back(items[j]);
                        }
                    }
                }
            }
        }
        if (list.size() > 1) {
            return 1;
        }
    }
    return 0;
}

int ItemSlot::GetRandomItemText(wchar_t* text) {
    if (mItem == 0 || text == 0) {
        return 0;
    }
    if (mTableId > 0) {
        const db::TreasureBoxParam* boxParam = db::GetTreasureBoxParam(mTableId);
        if (boxParam != 0) {
            Inventory::CandidateList list;
            if (ItemSlotTextCache::instance_ != 0) {
                ItemSlotTextCache::instance_->GetList(list, mTableId, mSameKindOnly ? mItem->mId : 0, !mSameKindOnly);
            } else {
                for (unsigned int i = 0; i < boxParam->mItemNum; i++) {
                    const db::TBItemTable& entry = boxParam->mItems[i];
                    if (entry.mRate > 0.0f && entry.mItem.mItemId > 0) {
                        Inventory::CandidateList items;
                        if (Inventory::instance_->GetRandomDropItemList(items, entry.mItem.mItemId, entry.mItem.mNum,
                                                                          0)) {
                            for (unsigned int j = 0; j < items.size(); j++) {
                                list.push_back(items[j]);
                                list.back().mRate = MAX(entry.mRate / items.size(), 1.0f);
                            }
                        }
                    }
                }
            }
            if (!list.empty()) {
                int sum = 0;
                for (unsigned int i = 0; i < list.size(); i++) {
                    sum += list[i].mRate;
                }
                int value = rand() % sum;
                for (unsigned int i = 0; i < list.size(); i++) {
                    const Inventory::IdWait& candidate = list[i];
                    if (value < candidate.mRate) {
                        Inventory::GetItemMessage(text, candidate.mId, candidate.mNum, mShowName);
                        break;
                    }
                    value -= candidate.mRate;
                }
            } else {
                int tableId = mTableId;
                mTableId = 0;
                GetRandomItemText(text);
                mTableId = tableId;
            }
        }
    } else if (db::IsWeaponItemId(mItem->mId)) {
        const ArmsParam* weapon = db::GetArmsParamByIndex(rand() % db::GetArmsParamNumber());
        if (!mShowName) {
            rand();
        }
        Inventory::GetItemMessage(text, GetItemIdByWeapon(weapon), 1, mShowName);
    } else if (db::IsArmorItemId(mItem->mId)) {
        const EquipParam* armor = db::GetEquipParamByIndex(rand() % db::GetEquipParamNumber());
        if (armor->mCategory == EquipParam::CATEGORY_UPPER_2) {
            armor = db::GetEquipParam(EquipParam::CATEGORY_UPPER, armor->mNumber);
        } else if (armor->mCategory == EquipParam::CATEGORY_LOWER_2) {
            armor = db::GetEquipParam(EquipParam::CATEGORY_LOWER, armor->mNumber);
        }
        Inventory::GetItemMessage(text, db::GetItemIdByArmor(armor), 1, 1);
    } else if (mItem->mId == ITEM_MONEY) {
        int num = MAX(mNum * (rand() % 5 - 2), 1);
        Inventory::GetItemMessage(text, mItem->mId, rand() % num, 1);
    } else if (mItem->mId == ITEM_MONEY_2) {
        Inventory::GetItemMessage(text, mItem->mId, mNum, 1);
    } else {
        const db::Item* item = db::GetItemByIndex(rand() % db::GetItemNum());
        Inventory::GetItemMessage(text, item->mId, rand() % (mNum * 5), 1);
    }
    return 1;
}

}  // namespace gmk
