#include "CosEditProtector.h"

#include <algorithm>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "CostumeEditChara.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MenuCommonTask.h"
#include "atn/MathConstant.h"
#include "CampCommon.h"
#include "atn/Color.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/Pad.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "db/PlayerPriority.h"
#include "db/SpText.h"

// The third source file of CosEditProtector: input and lists of the equipment page. The name of the file is
// descriptive.

static const atn::Vector3 sColorPosition(0.0f, -600.0f, 0.0f);  // its initializer is 0x801E7FD8; not used in this file

// Order of the lists. All names are descriptive.
struct ArmorDefLess {
    bool operator()(const CosEditProtector::ArmorItem& a, const CosEditProtector::ArmorItem& b) const {
        if (a.mNumber == b.mNumber) {
            if (a.mCharaId >= 0 && b.mCharaId >= 0) {
                return a.mCharaId < b.mCharaId;
            }
            if (a.mCharaId >= 0) {
                return true;
            }
            return false;
        }
        if (fabsf(a.mArmor->mDef - b.mArmor->mDef) < FLT_EPSILON) {
            const db::Item* itemA = db::GetItem(db::GetItemIdByArmor(a.mArmor));
            const db::Item* itemB = db::GetItem(db::GetItemIdByArmor(b.mArmor));
            return wcscmp(itemA->mName, itemB->mName) < 0;
        }
        return a.mArmor->mDef > b.mArmor->mDef;
    }
};

struct ArmorMDefLess {
    bool operator()(const CosEditProtector::ArmorItem& a, const CosEditProtector::ArmorItem& b) const {
        if (a.mNumber == b.mNumber) {
            if (a.mCharaId >= 0 && b.mCharaId >= 0) {
                return a.mCharaId < b.mCharaId;
            }
            if (a.mCharaId >= 0) {
                return true;
            }
            return false;
        }
        if (fabsf(a.mArmor->mMDef - b.mArmor->mMDef) < FLT_EPSILON) {
            const db::Item* itemA = db::GetItem(db::GetItemIdByArmor(a.mArmor));
            const db::Item* itemB = db::GetItem(db::GetItemIdByArmor(b.mArmor));
            return wcscmp(itemA->mName, itemB->mName) < 0;
        }
        return a.mArmor->mMDef > b.mArmor->mMDef;
    }
};

struct WeaponAtkLess {
    bool operator()(const CosEditBase::WeaponItem& a, const CosEditBase::WeaponItem& b) const {
        if (a.mItemId == b.mItemId) {
            if (a.mCharaId >= 0 && b.mCharaId >= 0) {
                if (a.mCharaId == b.mCharaId) {
                    return a.mSlot < b.mSlot;
                }
                return a.mCharaId < b.mCharaId;
            }
            if (a.mCharaId >= 0) {
                return true;
            }
            return false;
        }
        if (fabsf(a.mWeapon->mAtk - b.mWeapon->mAtk) < FLT_EPSILON) {
            const db::Item* itemA = db::GetItem(GetItemIdByWeapon(a.mWeapon));
            const db::Item* itemB = db::GetItem(GetItemIdByWeapon(b.mWeapon));
            return wcscmp(itemA->mName, itemB->mName) < 0;
        }
        return a.mWeapon->mAtk > b.mWeapon->mAtk;
    }
};

struct WeaponMAtkLess {
    bool operator()(const CosEditBase::WeaponItem& a, const CosEditBase::WeaponItem& b) const {
        if (a.mItemId == b.mItemId) {
            if (a.mCharaId >= 0 && b.mCharaId >= 0) {
                if (a.mCharaId == b.mCharaId) {
                    return a.mSlot < b.mSlot;
                }
                return a.mCharaId < b.mCharaId;
            }
            if (a.mCharaId >= 0) {
                return true;
            }
            return false;
        }
        if (fabsf(a.mWeapon->mMAtk - b.mWeapon->mMAtk) < FLT_EPSILON) {
            const db::Item* itemA = db::GetItem(GetItemIdByWeapon(a.mWeapon));
            const db::Item* itemB = db::GetItem(GetItemIdByWeapon(b.mWeapon));
            return wcscmp(itemA->mName, itemB->mName) < 0;
        }
        return a.mWeapon->mMAtk > b.mWeapon->mMAtk;
    }
};

// Name of an item without the "+1" of an upgraded one. The name is descriptive.
static void GetBaseName(wchar_t* name, const db::Item* item) {
    atn::swprintf(name, L"%s\0", item->mName);
    wchar_t* plus = wcschr(name, L'+');
    if (plus != 0) {
        *plus = 0;
    }
}

// Compare the names without the "+1" of an upgraded item, then the length of the whole names.
struct ArmorNameLess {
    bool operator()(const CosEditProtector::ArmorItem& a, const CosEditProtector::ArmorItem& b) const {
        if (a.mNumber == b.mNumber) {
            if (a.mCharaId >= 0 && b.mCharaId >= 0) {
                return a.mCharaId < b.mCharaId;
            }
            if (a.mCharaId >= 0) {
                return true;
            }
            return false;
        }
        const db::Item* itemA = db::GetItem(db::GetItemIdByArmor(a.mArmor));
        const db::Item* itemB = db::GetItem(db::GetItemIdByArmor(b.mArmor));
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

struct WeaponNameLess {
    bool operator()(const CosEditBase::WeaponItem& a, const CosEditBase::WeaponItem& b) const {
        if (a.mItemId == b.mItemId) {
            if (a.mCharaId >= 0 && b.mCharaId >= 0) {
                if (a.mCharaId == b.mCharaId) {
                    return a.mSlot < b.mSlot;
                }
                return a.mCharaId < b.mCharaId;
            }
            if (a.mCharaId >= 0) {
                return true;
            }
            return false;
        }
        const db::Item* itemA = db::GetItem(GetItemIdByWeapon(a.mWeapon));
        const db::Item* itemB = db::GetItem(GetItemIdByWeapon(b.mWeapon));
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

// Is the player wearing a dress, which covers the legs too. Inlined in both places; the name is descriptive. The weak
// functions of Inventory at 0x801D80A0 show a function at this place that the linker removed.
static int IsWearingDress(int playerType) {
    return db::IsArmorDress(
        db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                          Inventory::Order()->GetEquipInfo(playerType).mArmor[EquipParam::CATEGORY_UPPER].mNumber));
}

// 0x801D80BC
void CosEditProtector::ExecEquipSelect() {
    switch (mSelectCursor) {
        case SELECT_WEAPON:
        case SELECT_WEAPON_2: {
            int slot = mSelectCursor == SELECT_WEAPON ? 0 : 1;
            const ArmsParam* weapon = GetEquippedWeapon(GetEditChara()->GetPlayerType(), slot);
            SetWeaponSkills(mEquipSelect, weapon, 1);
            const db::Item* item = db::GetItem(GetItemIdByWeapon(weapon));
            if (item != 0) {
                MenuCommonTask::instance_->SetHelp(item->mHelp, 0);
            }
            break;
        }
        case SELECT_UPPER:
        case SELECT_LOWER: {
            int category = mSelectCursor == SELECT_UPPER ? 0 : 1;
            const EquipParam* armor = GetEquippedArmor(GetEditChara()->GetPlayerType(), category);
            SetArmorSkills(mEquipSelect, armor, 1);
            const db::Item* item = db::GetItem(db::GetItemIdByArmor(armor));
            if (item != 0) {
                MenuCommonTask::instance_->SetHelp(item->mHelp, 0);
            }
            break;
        }
        default:
            SetArmorSkills(mEquipSelect, 0, 1);
            break;
    }

    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mSelectCursor == SELECT_BEST) {
            if (!GameTask::instance_->GetGlobalFlag(TUTORIAL_AUTO_EQUIP)) {
                GameTask::instance_->SetGlobalFlag(TUTORIAL_AUTO_EQUIP, 1, 0);
            }
            PlaySystemSe(1);
            ChangeState(STATE_BEST_MENU);
        } else if (mSelectCursor == SELECT_WEAPON || mSelectCursor == SELECT_WEAPON_2) {
            int slot = mSelectCursor == SELECT_WEAPON ? 0 : 1;
            int playerType = GetEditChara()->GetPlayerType();
            const ArmsParam* weapon = GetEquippedWeapon(playerType, slot);
            ListWeapons(playerType, slot);
            if (!mWeaponItems.empty()) {
                if (weapon == 0) {
                    PlaySystemSe(11);
                    if (GameTask::instance_ != 0) {
                        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_SUB_WEAPON);
                    }
                } else {
                    PlaySystemSe(1);
                    PlaySystemSe(10);
                    mSlot = slot;
                    ChangeState(STATE_WEAPON);
                }
            } else if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ZANGURG_DEFEATED) &&
                       GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ZANGURG_SWORD_TIME)) {
                PlaySystemSe(11);
                MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_EQUIP));
            } else {
                PlaySystemSe(11);
                if (GameTask::instance_ != 0) {
                    GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_SUB_WEAPON);
                }
            }
        } else {
            CostumeEditChara* chara = GetEditChara();
            PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(chara->GetPlayerType());
            if (mSelectCursor == SELECT_LOWER &&
                db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                   equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
                PlaySystemSe(11);
            } else {
                mSlot = mSelectCursor == SELECT_UPPER ? 0 : 1;
                PlaySystemSe(1);
                PlaySystemSe(10);
                ChangeState(STATE_ARMOR);
            }
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_CLOSE);
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_BGM, 0,
                                                           atn::SoundManager::PAUSE_CAMP_MENU, 30);
            atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_ENV, 0,
                                                           atn::SoundManager::PAUSE_CAMP_MENU, 15);
        }
    } else {
        int old = mCursor;
        MoveCursorVertical(1, 3);
        if (old != mCursor) {
            mSelectCursor = mCursor;
        }
    }
}

// 0x801D8560
void CosEditProtector::ExecArmorSelect() {
    if (mArmorItems[mSlot].size() != 0 && mCursor < (int)mArmorItems[mSlot].size()) {
        ArmorItem* item = &mArmorItems[mSlot][mCursor];
        if (item != 0) {
            SetArmorSkills(mEquipSelect, item->mArmor, 1);
            const db::Item* param = db::GetItem(db::GetItemIdByArmor(item->mArmor));
            if (param != 0) {
                MenuCommonTask::instance_->SetHelp(param->mHelp, 0);
            }
        }
    }

    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mArmorItems[mSlot].size() != 0 && mCursor < (int)mArmorItems[mSlot].size()) {
            CharaTask* chara = GetEditChara()->GetChara();
            int playerType = GetEditChara()->GetPlayerType();
            ArmorItem* item = 0;
            if (mArmorItems[mSlot].size() != 0) {
                item = &mArmorItems[mSlot][mCursor];
            }
            if (item == 0) {
                PlaySystemSe(11);
                return;
            }
            PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
            if (mSlot == EquipParam::CATEGORY_LOWER &&
                db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                   equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
                MenuCommonTask::GetInstance()->OpenMessage(GameTextList::instance_->GetText(ID_EQUIP_CHANGE_ENABLE));
                PlaySystemSe(11);
                return;
            }
            int changed;
            if (item->mCharaId >= 0) {
                const EquipParam* armor = GetEquippedArmor(playerType, mSlot);
                if (!item->mCanEquip) {
                    PlaySystemSe(11);
                    const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(item->mCharaId);
                    const wchar_t* format = GameTextList::instance_->GetText(ID_CAMP_CANT_CHANGE);
                    wchar_t text[256];
                    atn::swprintf(text, format, table->mName, db::GetItem(db::GetItemIdByArmor(armor))->mName);
                    MenuCommonTask::GetInstance()->SetWarningMessage(text);
                    return;
                }
                int otherType = db::GetPlayerTypeFromCharaId(item->mCharaId);
                PlayerEquipInfo& current = Inventory::Order()->GetEquipInfo(playerType);
                CharaTask* other = mCampTask->GetMemberByType(otherType).mChara;
                ArmorItem old;
                old.mArmor = armor;
                old.mCategory = mSlot;
                old.mNumber = current.mArmor[mSlot].mNumber;
                old.mCharaId = -1;
                old.mCanEquip = 1;
                if (db::IsArmorDress(armor)) {
                    EquipArmor(otherType, other, &old, 0, 0);
                    changed = EquipArmor(playerType, chara, item, 0, 0);
                } else {
                    changed = EquipArmor(playerType, chara, item, 0, 0);
                    EquipArmor(otherType, other, &old, 0, 0);
                }
            } else {
                if (!item->mCanEquip) {
                    PlaySystemSe(11);
                    MenuCommonTask::GetInstance()->OpenMessage(
                        GameTextList::instance_->GetText(ID_CAMP_CANT_CHANGE_DRESS));
                    return;
                }
                changed = EquipArmor(playerType, chara, item, 1, 1);
            }
            if (changed) {
                ListArmors(playerType);
                SetCursorToEquipArmor(GetEditChara()->GetPlayerType(), mSlot, mCursor, mTop, 0);
                UpdateArmorList();
            }
            PlaySystemSe(13);
        } else {
            PlaySystemSe(11);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        PlaySystemSe(10);
        ChangeState(STATE_SELECT);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_TWO) && mArmorItems[mSlot].size() != 0) {
        PlaySystemSe(18);
        mArmorSort = SORT_NAME;
        ArmorItem item;
        if (mArmorItems[mSlot].size() != 0) {
            item = mArmorItems[mSlot][mCursor];
        }
        ListArmors(GetEditChara()->GetPlayerType());
        SelectArmor(item, mSlot, mCursor, mTop);
        UpdateArmorList();
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_ONE) && mArmorItems[mSlot].size() != 0) {
        PlaySystemSe(18);
        mArmorSort = SORT_VALUE;
        ArmorItem item;
        if (mArmorItems[mSlot].size() != 0) {
            item = mArmorItems[mSlot][mCursor];
        }
        ListArmors(GetEditChara()->GetPlayerType());
        SelectArmor(item, mSlot, mCursor, mTop);
        UpdateArmorList();
    } else {
        int old = mCursor;
        MoveListCursor(&mCursor, &mTop, mItemNum, mRowNum, 1, 3);
        if (old != mCursor) {
            UpdateArmorList();
        }
    }
}

// 0x801D8CC4
void CosEditProtector::ExecWeaponSelect() {
    if (mWeaponItems.size() != 0 && mCursor < (int)mWeaponItems.size()) {
        const WeaponItem& item = mWeaponItems[mCursor];
        const ArmsParam* weapon = db::GetWeaponByItemId(item.mItemId);
        SetWeaponSkills(mEquipSelect, weapon, item.mUnappraisedIndex < 0);
        const db::Item* param = db::GetItem(GetItemIdByWeapon(weapon));
        if (param != 0) {
            MenuCommonTask::instance_->SetHelp(param->mHelp, 0);
        }
    }

    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (!CanChangeWeapon(GetEditChara()->GetPlayerType(), mSlot)) {
            PlaySystemSe(11);
            MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_EQUIP));
            return;
        }
        if (mWeaponItems.size() != 0 && mCursor < (int)mWeaponItems.size()) {
            CharaTask* chara = GetEditChara()->GetChara();
            int playerType = GetEditChara()->GetPlayerType();
            WeaponItem& item = mWeaponItems[mCursor];
            int changed;
            if (item.mCharaId >= 0) {
                const ArmsParam* weapon = GetEquippedWeapon(playerType, mSlot);
                if (!item.mCanEquip) {
                    PlaySystemSe(11);
                    if (!CanChangeWeapon(db::GetPlayerTypeFromCharaId(item.mCharaId), item.mSlot)) {
                        MenuCommonTask::GetInstance()->OpenMessage(
                            GameTextList::instance_->GetText(ID_CAMP_CANT_EQUIP));
                    } else {
                        const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(item.mCharaId);
                        const wchar_t* format = GameTextList::instance_->GetText(ID_CAMP_CANT_CHANGE);
                        wchar_t text[256];
                        atn::swprintf(text, format, table->mName, db::GetItem(GetItemIdByWeapon(weapon))->mName);
                        MenuCommonTask::GetInstance()->SetWarningMessage(text);
                    }
                    return;
                }
                int otherType = db::GetPlayerTypeFromCharaId(item.mCharaId);
                CharaTask* other = mCampTask->GetMemberByType(otherType).mChara;
                WeaponItem old;
                old.mWeapon = weapon;
                old.mItemId = GetItemIdByWeapon(weapon);
                old.mUnappraisedIndex = -1;
                old.mCharaId = -1;
                old.mCanEquip = 1;
                old.mSlot = item.mSlot;
                EquipWeapon(otherType, other, &old, item.mSlot, 0, 0);
                changed = EquipWeapon(playerType, chara, &item, mSlot, 0, 0);
            } else {
                changed = EquipWeapon(playerType, chara, &item, mSlot, 1, 1);
            }
            if (changed) {
                ListWeapons(playerType, mSlot);
                SetCursorToEquipWeapon(playerType, mSlot, mCursor, mTop, 0);
                UpdateWeaponList();
            }
            PlaySystemSe(13);
        } else {
            PlaySystemSe(11);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        PlaySystemSe(10);
        ChangeState(STATE_SELECT);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_TWO) && mWeaponItems.size() != 0) {
        PlaySystemSe(18);
        mWeaponSort = SORT_NAME;
        WeaponItem item;
        if (mWeaponItems.size() != 0) {
            item = mWeaponItems[mCursor];
        }
        ListWeapons(GetEditChara()->GetPlayerType(), mSlot);
        SetCursorToWeapon(item, mSlot, mCursor, mTop);
        UpdateWeaponList();
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_ONE) && mWeaponItems.size() != 0) {
        PlaySystemSe(18);
        mWeaponSort = SORT_VALUE;
        WeaponItem item;
        if (mWeaponItems.size() != 0) {
            item = mWeaponItems[mCursor];
        }
        ListWeapons(GetEditChara()->GetPlayerType(), mSlot);
        SetCursorToWeapon(item, mSlot, mCursor, mTop);
        UpdateWeaponList();
    } else {
        int old = mCursor;
        MoveListCursor(&mCursor, &mTop, mItemNum, mRowNum, 1, 3);
        if (old != mCursor) {
            UpdateWeaponList();
        }
    }
}

// 0x801D924C
void CosEditProtector::ExecBestEquipMenu() {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        switch (mBestCursor) {
            case BEST_ONE:
                PlaySystemSe(18);
                ChangeState(STATE_BEST);
                break;
            case BEST_ALL:
                PlaySystemSe(18);
                ChangeState(STATE_BEST_ALL);
                break;
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_SELECT);
    } else {
        int old = mCursor;
        MoveCursorVertical(1, 3);
        if (old != mCursor) {
            mBestCursor = mCursor;
        }
    }
}

// 0x801D9388
void CosEditProtector::ExecBestEquip() {
    int playerType = GetEditChara()->mPlayerType;
    CharaTask* chara = GetEditChara()->mChara;
    ListArmors(playerType);
    if (CanChangeWeapon(playerType, 0)) {
        EquipBestWeapon(playerType, chara, 0, 1);
    }
    if (playerType == db::PLAYER_TYPE_SEIREN) {
        EquipBestWeapon(playerType, chara, 1, 1);
    }
    EquipArmor(playerType, chara, FindBestArmor(playerType, 0, 1), 1, 1);
    if (!IsWearingDress(playerType)) {
        EquipArmor(playerType, chara, FindBestArmor(playerType, 1, 1), 1, 1);
    }
    ChangeState(STATE_SELECT);
}

// 0x801D94D0
void CosEditProtector::ExecBestEquipAll() {
    if (mBestPlayerType < 0) {
        // Everybody gives back everything.
        mRestMembers.clear();
        mDressMembers.clear();
        mDoneMembers.clear();
        int memberNum = mCampTask->GetMemberNum();
        for (int i = 0; i < memberNum; i++) {
            const NewCampTask::MemberParam& member = mCampTask->GetMember(i);
            PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(member.mPlayerType);
            for (int j = 0; j < 2; j++) {
                if (j == 1 && member.mPlayerType != db::PLAYER_TYPE_SEIREN) {
                    continue;
                }
                if (CanChangeWeapon(member.mPlayerType, j)) {
                    int id = GetItemIdByWeapon(GetEquippedWeapon(member.mPlayerType, j));
                    if (id > 0) {
                        Inventory::instance_->AddItem(id, 1, 1, 0, 0, 0, 0);
                        equipment.mWeapon[j].mNumber = -1;
                    }
                }
            }
            for (int j = 0; j < 2; j++) {
                int id = db::GetItemIdByArmor(GetEquippedArmor(member.mPlayerType, j));
                if (id > 0) {
                    Inventory::instance_->AddItem(id, 1, 1, 0, 0, 0, 0);
                    equipment.mArmor[j].mNumber = -1;
                    if (j == 0) {
                        equipment.mArmor[EquipParam::CATEGORY_UPPER_2].mNumber = -1;
                    } else if (j == 1) {
                        equipment.mArmor[EquipParam::CATEGORY_LOWER_2].mNumber = -1;
                    }
                }
            }
        }
        mBestPlayerType = GetEditChara()->mPlayerType;
        for (int i = 0; i < memberNum; i++) {
            const NewCampTask::MemberParam* member = &mCampTask->GetMember(i);
            if (member != 0) {
                if (member->mPlayerType == mBestPlayerType) {
                    mRestMembers.insert(mRestMembers.begin(), member);
                } else {
                    mRestMembers.push_back(member);
                }
            }
        }
    } else if (mRestMembers.empty()) {
        for (unsigned int i = 0; i < mDressMembers.size(); i++) {
            const NewCampTask::MemberParam* member = mDressMembers[i];
            int playerType = member->GetPlayerType();
            CharaTask* chara = member->GetChara();
            if (CanChangeWeapon(playerType, 0)) {
                EquipBestWeapon(playerType, chara, 0, 0);
            }
            if (playerType == db::PLAYER_TYPE_SEIREN) {
                EquipBestWeapon(playerType, chara, 1, 0);
            }
            if (member->mPlayerType == mBestPlayerType) {
                mDoneMembers.insert(mDoneMembers.begin(), member);
            } else {
                mDoneMembers.push_back(member);
            }
        }
        mDoneMembers.clear();
        mDressMembers.clear();
        ChangeState(STATE_SELECT);
    } else {
        if (mHasEnoughArmor == 0) {
            // Is there enough armor for everybody? The dresses are given away first if not.
            mUpperArmors.clear();
            mLowerArmors.clear();
            mWomenDresses.clear();
            mMenDresses.clear();
            for (int i = 0; i < db::GetItemNum(); i++) {
                const db::Item* item = db::GetItemByIndex(i);
                if (item == 0 || !db::IsArmorItemId(item->mId)) {
                    continue;
                }
                const EquipParam* armor = db::GetArmorByItemId(item->mId);
                if (armor == 0) {
                    continue;
                }
                int num = Inventory::instance_->GetItemNum(item->mId);
                if (num <= 0) {
                    continue;
                }
                std::vector<ArmorItem>* list = 0;
                if (armor->mCategory == EquipParam::CATEGORY_UPPER) {
                    if (db::IsArmorDress(armor)) {
                        if (armor->mType == EquipParam::TYPE_DRESS_MEN) {
                            list = &mMenDresses;
                        } else {
                            list = &mWomenDresses;
                        }
                    } else {
                        list = &mUpperArmors;
                    }
                } else if (armor->mCategory == EquipParam::CATEGORY_LOWER) {
                    list = &mLowerArmors;
                }
                if (list == 0) {
                    continue;
                }
                for (int j = 0; j < num; j++) {
                    ArmorItem entry;
                    entry.mCategory = armor->mCategory;
                    entry.mNumber = armor->mNumber;
                    entry.mCharaId = -1;
                    entry.mArmor = armor;
                    entry.mCanEquip = 1;
                    entry.mItemId = item->mId;
                    list->push_back(entry);
                }
            }
            if (mUpperArmors.size() >= mRestMembers.size() && mLowerArmors.size() >= mRestMembers.size()) {
                mHasEnoughArmor = 1;
            } else {
                int menNum = 0;
                int womenNum = 0;
                for (int i = mRestMembers.size() - 1; i >= 0; i--) {
                    int playerType = mRestMembers[i]->mPlayerType;
                    if (playerType == db::PLAYER_TYPE_KANAN || playerType == db::PLAYER_TYPE_SEIREN ||
                        playerType == db::PLAYER_TYPE_MANAMIA) {
                        womenNum++;
                    } else {
                        menNum++;
                    }
                }
                const NewCampTask::MemberParam* found = 0;
                int index = -1;
                int current = -1;
                for (unsigned int i = 0; i < mRestMembers.size(); i++) {
                    if (mBestPlayerType == mRestMembers[i]->mPlayerType) {
                        current = i;
                        break;
                    }
                }
                ArmorItem* item = 0;
                if (mWomenDresses.size() != 0) {
                    std::sort(mWomenDresses.begin(), mWomenDresses.end(), ArmorDefLess());
                    item = &mWomenDresses[0];
                    for (int i = mRestMembers.size() - 1; i >= 0; i--) {
                        int playerType = mRestMembers[i]->mPlayerType;
                        if (playerType == db::PLAYER_TYPE_KANAN || playerType == db::PLAYER_TYPE_SEIREN ||
                            playerType == db::PLAYER_TYPE_MANAMIA) {
                            if (mBestPlayerType != playerType || womenNum < 2) {
                                index = i;
                                break;
                            }
                        }
                    }
                    if (index >= 0 && current >= 0 && index != current) {
                        if (mBestPlayerType == db::PLAYER_TYPE_KANAN || mBestPlayerType == db::PLAYER_TYPE_SEIREN ||
                            mBestPlayerType == db::PLAYER_TYPE_MANAMIA) {
                            ListArmors(mBestPlayerType);
                            ArmorItem* best = FindBestArmor(mBestPlayerType, 0, 0);
                            if (best != 0 && best->mNumber == item->mNumber) {
                                index = current;
                            }
                        }
                    }
                    if (index >= 0 && index < (int)mRestMembers.size()) {
                        found = mRestMembers[index];
                        mRestMembers.erase(mRestMembers.begin() + index);
                    }
                }
                if (found == 0 && mMenDresses.size() != 0) {
                    std::sort(mMenDresses.begin(), mMenDresses.end(), ArmorDefLess());
                    item = &mMenDresses[0];
                    for (int i = mRestMembers.size() - 1; i >= 0; i--) {
                        int playerType = mRestMembers[i]->mPlayerType;
                        if (playerType == db::PLAYER_TYPE_ELZA || playerType == db::PLAYER_TYPE_QUARK ||
                            playerType == db::PLAYER_TYPE_YURIS || playerType == db::PLAYER_TYPE_JACKAL) {
                            if (mBestPlayerType != playerType || menNum < 2) {
                                index = i;
                                break;
                            }
                        }
                    }
                    if (index >= 0 && current >= 0 && index != current) {
                        if (mBestPlayerType == db::PLAYER_TYPE_ELZA || mBestPlayerType == db::PLAYER_TYPE_QUARK ||
                            mBestPlayerType == db::PLAYER_TYPE_YURIS || mBestPlayerType == db::PLAYER_TYPE_JACKAL) {
                            ListArmors(mBestPlayerType);
                            ArmorItem* best = FindBestArmor(mBestPlayerType, 0, 0);
                            if (best != 0 && best->mNumber == item->mNumber) {
                                index = current;
                            }
                        }
                    }
                    if (index >= 0 && index < (int)mRestMembers.size()) {
                        found = mRestMembers[index];
                        mRestMembers.erase(mRestMembers.begin() + index);
                    }
                }
                if (found != 0) {
                    int playerType = found->mPlayerType;
                    if (playerType == mBestPlayerType) {
                        CharaTask* chara = found->GetChara();
                        if (CanChangeWeapon(playerType, 0)) {
                            EquipBestWeapon(playerType, chara, 0, 0);
                        }
                        if (playerType == db::PLAYER_TYPE_SEIREN) {
                            EquipBestWeapon(playerType, chara, 1, 0);
                        }
                        mDoneMembers.push_back(found);
                    } else {
                        mDressMembers.push_back(found);
                    }
                    EquipArmor(found->mPlayerType, found->mChara, item, 0, 1);
                }
                return;
            }
        }
        const NewCampTask::MemberParam* member = mRestMembers[0];
        ListArmors(member->mPlayerType);
        int playerType = member->GetPlayerType();
        CharaTask* chara = member->GetChara();
        if (CanChangeWeapon(playerType, 0)) {
            EquipBestWeapon(playerType, chara, 0, 0);
        }
        if (playerType == db::PLAYER_TYPE_SEIREN) {
            EquipBestWeapon(playerType, chara, 1, 0);
        }
        EquipArmor(playerType, chara, FindBestArmor(playerType, 0, 0), 0, 1);
        if (!IsWearingDress(playerType)) {
            EquipArmor(playerType, chara, FindBestArmor(playerType, 1, 0), 0, 1);
        }
        mDoneMembers.push_back(member);
        mRestMembers.erase(mRestMembers.begin());
    }
}

// 0x801DC42C
int CosEditProtector::EquipArmor(int playerType, CharaTask* chara, const ArmorItem* item, int giveBack, int take) {
    if (item != 0 && item->mNumber >= 0) {
        PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
        int slot = 0;
        if (item->mArmor->mCategory == EquipParam::CATEGORY_LOWER ||
            item->mArmor->mCategory == EquipParam::CATEGORY_LOWER_2) {
            slot = 1;
        }
        if (mBoardKind == BOARD_ARMOR && item->mNumber == equipment.mArmor[slot].mNumber) {
            return 0;
        }
        int wasDress = slot == EquipParam::CATEGORY_UPPER &&
        db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                           equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber));
        int isDress = slot == EquipParam::CATEGORY_UPPER &&
                      db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER, item->mNumber));
        ResetArmorOptions(playerType, slot, item->mNumber);
        if (slot == EquipParam::CATEGORY_UPPER) {
            ResetArmorOptions(playerType, 2, item->mNumber);
        } else if (slot == EquipParam::CATEGORY_LOWER) {
            ResetArmorOptions(playerType, 3, item->mNumber);
        }
        if (isDress) {
            ResetArmorOptions(playerType, 1, item->mNumber);
            ResetArmorOptions(playerType, 3, item->mNumber);
        }
        if (giveBack) {
            const EquipParam* armor = GetEquippedArmor(playerType, slot);
            Inventory::Order()->AddItem(db::GetItemIdByArmor(armor), 1, 1, 0, 0, 0, 0);
        }
        if (!wasDress && isDress) {
            const EquipParam* armor = GetEquippedArmor(playerType, 1);
            Inventory::Order()->AddItem(db::GetItemIdByArmor(armor), 1, 1, 0, 0, 0, 0);
        }
        Inventory::instance_->EquipProtectorByPlayerType(slot, item->mNumber, playerType * 4 + slot, playerType);
        if (slot == EquipParam::CATEGORY_UPPER) {
            Inventory::instance_->EquipProtectorByPlayerType(2, item->mNumber, playerType * 4 + 2, playerType);
        } else if (slot == EquipParam::CATEGORY_LOWER) {
            Inventory::instance_->EquipProtectorByPlayerType(3, item->mNumber, playerType * 4 + 3, playerType);
        }
        if (isDress) {
            Inventory::instance_->EquipProtectorByPlayerType(1, item->mNumber, playerType * 4 + 1, playerType);
            Inventory::instance_->EquipProtectorByPlayerType(3, item->mNumber, playerType * 4 + 3, playerType);
        }
        if (take) {
            const EquipParam* armor = db::GetEquipParam(slot, item->mNumber);
            Inventory::Order()->SubItem(db::GetItemIdByArmor(armor), 1);
        }
        CharaStatus& status = Inventory::instance_->GetPlayerStatusInfo(playerType);
        DressProtector(playerType, chara, slot, item->mNumber, -1, 0, isDress ? 0 : status.IsHiddenArmor(slot), 14);
        if (slot == EquipParam::CATEGORY_UPPER) {
            DressProtector(playerType, chara, EquipParam::CATEGORY_UPPER_2, item->mNumber, -1, 0,
                           isDress ? 0 : status.IsHiddenArmor(EquipParam::CATEGORY_UPPER_2), 14);
        } else if (slot == EquipParam::CATEGORY_LOWER) {
            DressProtector(playerType, chara, EquipParam::CATEGORY_LOWER_2, item->mNumber, -1, 0,
                           isDress ? 0 : status.IsHiddenArmor(EquipParam::CATEGORY_LOWER_2), 14);
        }
        if (isDress) {
            DressProtector(playerType, chara, EquipParam::CATEGORY_LOWER, item->mNumber, -1, 0, 0, 14);
            DressProtector(playerType, chara, EquipParam::CATEGORY_LOWER_2, item->mNumber, -1, 0,
                           isDress ? 0 : status.IsHiddenArmor(EquipParam::CATEGORY_LOWER_2), 14);
        }
        if (wasDress && !isDress) {
            ListArmors(playerType);
            EquipArmor(playerType, chara, FindBestArmor(playerType, 1, 0), 0, 1);
        }
        return 1;
    }
    return 0;
}

// 0x801DC8C8
void CosEditProtector::ResetArmorOptions(int playerType, int category, int number) {
    PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
    int oldNumber = equipment.mArmor[category].mNumber;
    const EquipParam* oldArmor = db::GetEquipParam(category, oldNumber);
    const EquipParam* newArmor = db::GetEquipParam(category, number);
    int index = category + playerType * 4;
    if (oldArmor == 0) {
        CostumeEditParam* param = Inventory::instance_->GetProtectorEditParam(index);
        if (param != 0) {
            param->mOptions = -1;
        }
    } else if (oldArmor != 0 && newArmor != 0 && oldArmor->mType != newArmor->mType) {
        CostumeEditParam* param = Inventory::instance_->GetProtectorEditParam(index);
        if (param != 0) {
            param->mOptions = -1;
        }
    }
}

// 0x801DC9A4
const EquipParam* CosEditProtector::GetBetterArmor(const PlayerPriority* priority, const EquipParam* a,
                                                   const EquipParam* b) {
    if (priority == 0) {
        return a;
    }
    if (a != 0 && b == 0) {
        return a;
    }
    if (a == 0 && b != 0) {
        return b;
    }
    for (int i = 0; i < 30; i++) {
        const PlayerPriority::Entry& entry = priority->mEntries[i];
        if (entry.mType == PlayerPriority::Entry::TYPE_END) {
            break;
        }
        switch (entry.mType) {
            case PlayerPriority::Entry::TYPE_ATK:
                if (a->mAtk > b->mAtk) {
                    return a;
                }
                if (a->mAtk < b->mAtk) {
                    return b;
                }
                break;
            case PlayerPriority::Entry::TYPE_DEF:
                if (a->mDef > b->mDef) {
                    return a;
                }
                if (a->mDef < b->mDef) {
                    return b;
                }
                break;
            case PlayerPriority::Entry::TYPE_MATK:
                if (a->mMAtk > b->mMAtk) {
                    return a;
                }
                if (a->mMAtk < b->mMAtk) {
                    return b;
                }
                break;
            case PlayerPriority::Entry::TYPE_MDEF:
                if (a->mMDef > b->mMDef) {
                    return a;
                }
                if (a->mMDef < b->mMDef) {
                    return b;
                }
                break;
            case PlayerPriority::Entry::TYPE_SP: {
                const db::wp::SP* skillA = 0;
                if (a->mSPs[0].mType == entry.mNumber && a->mSPs[0].mValue > 0) {
                    skillA = &a->mSPs[0];
                }
                if (a->mSPs[1].mType == entry.mNumber && a->mSPs[1].mValue > 0) {
                    skillA = &a->mSPs[1];
                }
                const db::wp::SP* skillB = 0;
                if (b->mSPs[0].mType == entry.mNumber && b->mSPs[0].mValue > 0) {
                    skillB = &b->mSPs[0];
                }
                if (b->mSPs[1].mType == entry.mNumber && b->mSPs[1].mValue > 0) {
                    skillB = &b->mSPs[1];
                }
                if (skillA != 0 && skillB != 0) {
                    if (skillA->mValue > skillB->mValue) {
                        return a;
                    }
                    if (skillA->mValue < skillB->mValue) {
                        return b;
                    }
                } else {
                    if (skillA != 0 && skillB == 0) {
                        return a;
                    }
                    if (skillA == 0 && skillB != 0) {
                        return b;
                    }
                }
                break;
            }
        }
    }
    return a;
}

// 0x801DCBA8
const ArmsParam* CosEditProtector::GetBetterWeapon(const PlayerPriority* priority, const ArmsParam* a,
                                                   const ArmsParam* b) {
    if (priority == 0) {
        return a;
    }
    if (a != 0 && b == 0) {
        return a;
    }
    if (a == 0 && b != 0) {
        return b;
    }
    for (int i = 0; i < 30; i++) {
        const PlayerPriority::Entry& entry = priority->mEntries[i];
        if (entry.mType == PlayerPriority::Entry::TYPE_END) {
            break;
        }
        switch (entry.mType) {
            case PlayerPriority::Entry::TYPE_ATK:
                if (a->mAtk > b->mAtk) {
                    return a;
                }
                if (a->mAtk < b->mAtk) {
                    return b;
                }
                break;
            case PlayerPriority::Entry::TYPE_DEF:
                if (a->mDef > b->mDef) {
                    return a;
                }
                if (a->mDef < b->mDef) {
                    return b;
                }
                break;
            case PlayerPriority::Entry::TYPE_MATK:
                if (a->mMAtk > b->mMAtk) {
                    return a;
                }
                if (a->mMAtk < b->mMAtk) {
                    return b;
                }
                break;
            case PlayerPriority::Entry::TYPE_MDEF:
                if (a->mMDef > b->mMDef) {
                    return a;
                }
                if (a->mMDef < b->mMDef) {
                    return b;
                }
                break;
            case PlayerPriority::Entry::TYPE_SP: {
                const db::wp::SP* skillA = 0;
                if (a->mSPs[0].mType == entry.mNumber && a->mSPs[0].mValue > 0) {
                    skillA = &a->mSPs[0];
                }
                if (a->mSPs[1].mType == entry.mNumber && a->mSPs[1].mValue > 0) {
                    skillA = &a->mSPs[1];
                }
                const db::wp::SP* skillB = 0;
                if (b->mSPs[0].mType == entry.mNumber && b->mSPs[0].mValue > 0) {
                    skillB = &b->mSPs[0];
                }
                if (b->mSPs[1].mType == entry.mNumber && b->mSPs[1].mValue > 0) {
                    skillB = &b->mSPs[1];
                }
                if (skillA != 0 && skillB != 0) {
                    if (skillA->mValue > skillB->mValue) {
                        return a;
                    }
                    if (skillA->mValue < skillB->mValue) {
                        return b;
                    }
                } else {
                    if (skillA != 0 && skillB == 0) {
                        return a;
                    }
                    if (skillA == 0 && skillB != 0) {
                        return b;
                    }
                }
                break;
            }
        }
    }
    return a;
}

// 0x801DCDAC
CosEditBase::WeaponItem* CosEditProtector::FindBestWeapon(int playerType, int slot, int useCurrent) {
    const PlayerPriority* priority = GetWeaponPriority(playerType);
    const ArmsParam* best = GetEquippedWeapon(playerType, slot);
    WeaponItem* result = 0;
    if (!useCurrent) {
        best = 0;
    }
    ListWeapons(playerType, slot);
    unsigned int num = mWeaponItems.size();
    for (unsigned int i = 0; i < num; i++) {
        WeaponItem* item = &mWeaponItems[i];
        if (item->mCharaId < 0) {
            const ArmsParam* weapon = db::GetWeaponByItemId(item->mItemId);
            if (GetBetterWeapon(priority, best, weapon) == weapon) {
                best = weapon;
                result = item;
            }
        }
    }
    return result;
}

// 0x801DCE88
CosEditProtector::ArmorItem* CosEditProtector::FindBestArmor(int playerType, int category, int useCurrent) {
    const EquipParam* armor;
    const PlayerPriority* priority = GetProtectorPriority(playerType);
    ArmorItem* result = 0;
    const EquipParam* best = GetEquippedArmor(playerType, category);
    if (!useCurrent) {
        best = 0;
    }
    unsigned int num = mArmorItems[category].size();
    for (unsigned int i = 0; i < num; i++) {
        ArmorItem* item = &mArmorItems[category][i];
        if (item->mCharaId < 0 && item->mCanEquip) {
            armor = item->mArmor;
            if (GetBetterArmor(priority, best, armor) == armor) {
                best = armor;
                result = item;
            }
        }
    }
    return result;
}

// 0x801DCF60
void CosEditProtector::EquipBestWeapon(int playerType, CharaTask* chara, int slot, int useCurrent) {
    WeaponItem* item = FindBestWeapon(playerType, slot, useCurrent);
    if (item != 0) {
        EquipWeapon(playerType, chara, item, slot, useCurrent, 1);
    }
    if (Inventory::Order()->GetEquipInfo(playerType).mWeapon[slot].mNumber < 0 && !mDoneMembers.empty()) {
        for (int i = mDoneMembers.size() - 1; i >= 0; i--) {
            const NewCampTask::MemberParam* member = mDoneMembers[i];
            for (int j = 0; j < 2; j++) {
                if (j == 1 && member->mPlayerType != db::PLAYER_TYPE_SEIREN) {
                    continue;
                }
                const ArmsParam* weapon = GetEquippedWeapon(member->mPlayerType, j);
                if (CanEquipWeapon(weapon, playerType, slot)) {
                    WeaponItem* other = FindBestWeapon(member->mPlayerType, j, 0);
                    if (other == 0) {
                        other = SwapWeapon(member, j);
                    }
                    if (other != 0 && CanEquipWeapon(weapon, playerType, slot)) {
                        WeaponItem entry;
                        entry.mWeapon = weapon;
                        entry.mItemId = GetItemIdByWeapon(weapon);
                        entry.mUnappraisedIndex = -1;
                        entry.mCharaId = -1;
                        entry.mCanEquip = 1;
                        entry.mSlot = -1;
                        EquipWeapon(playerType, chara, &entry, slot, 0, 0);
                        EquipWeapon(member->mPlayerType, member->mChara, other, j, 0, 1);
                        return;
                    }
                }
            }
        }
    }
}

// 0x801DD12C
CosEditBase::WeaponItem* CosEditProtector::SwapWeapon(const NewCampTask::MemberParam* member, int slot) {
    for (int i = mDoneMembers.size() - 1; i >= 0; i--) {
        const NewCampTask::MemberParam* other = mDoneMembers[i];
        if (member == other) {
            continue;
        }
        for (int j = 0; j < 2; j++) {
            if (j == 1 && other->mPlayerType != db::PLAYER_TYPE_SEIREN) {
                continue;
            }
            const ArmsParam* weapon = GetEquippedWeapon(other->mPlayerType, j);
            if (CanEquipWeapon(weapon, member->mPlayerType, slot)) {
                WeaponItem* item = FindBestWeapon(other->mPlayerType, j, 0);
                if (item != 0) {
                    mSwapWeaponItem.mWeapon = weapon;
                    mSwapWeaponItem.mItemId = GetItemIdByWeapon(weapon);
                    mSwapWeaponItem.mUnappraisedIndex = -1;
                    mSwapWeaponItem.mCharaId = -1;
                    mSwapWeaponItem.mCanEquip = 1;
                    mSwapWeaponItem.mSlot = -1;
                    EquipWeapon(member->mPlayerType, member->mChara, &mSwapWeaponItem, slot, 0, 0);
                    EquipWeapon(other->mPlayerType, other->mChara, item, j, 0, 1);
                    return &mSwapWeaponItem;
                }
            }
        }
    }
    return 0;
}

// 0x801DD26C
void CosEditProtector::ListArmors(int playerType) {
    std::vector<ArmorItem> equipped[2];
    for (int i = 0; i < 2; i++) {
        mArmorItems[i].clear();
    }
    PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
    if (Inventory::Order() != 0) {
        for (int category = 0; category < 2; category++) {
            const EquipParam* current = GetEquippedArmor(playerType, category);
            for (int i = 0; i < mCampTask->GetMemberNum(); i++) {
                const NewCampTask::MemberParam& member = mCampTask->GetMember(i);
                PlayerEquipInfo& other = Inventory::Order()->GetEquipInfo(member.mPlayerType);
                int charaId = db::GetCharaIdFromPlayerType(member.mPlayerType);
                const EquipParam* armor = db::GetEquipParam(category, other.mArmor[category].mNumber);
                ArmorItem entry;
                entry.mCategory = category;
                entry.mNumber = other.mArmor[category].mNumber;
                entry.mCharaId = charaId;
                entry.mArmor = armor;
                entry.mCanEquip = 0;
                if (CanEquipArmor(armor, playerType) && CanEquipArmor(current, member.mPlayerType)) {
                    entry.mCanEquip = 1;
                }
                equipped[category].push_back(entry);
            }
            for (int i = 0; i < db::GetItemNum(); i++) {
                if (Inventory::Order() == 0) {
                    continue;
                }
                const db::Item* item = db::GetItemByIndex(i);
                if (item == 0 || !db::IsArmorItemId(item->mId)) {
                    continue;
                }
                const EquipParam* armor = db::GetArmorByItemId(item->mId);
                if (armor == 0 || armor->mCategory != category) {
                    continue;
                }
                if (armor->mCategory == EquipParam::CATEGORY_LOWER && db::IsArmorDress(armor)) {
                    continue;
                }
                if (!CanEquipArmor(armor, playerType)) {
                    continue;
                }
                int known = 0;
                for (unsigned int j = 0; j < mArmorItems[category].size(); j++) {
                    if (item->mId == mArmorItems[category][j].mItemId) {
                        known = 1;
                        break;
                    }
                }
                if (known) {
                    continue;
                }
                for (unsigned int j = 0; j < equipped[category].size(); j++) {
                    if (armor->mNumber == equipped[category][j].mNumber) {
                        mArmorItems[category].push_back(equipped[category][j]);
                    }
                }
                int num = Inventory::Order()->GetItemNum(item->mId);
                for (int j = 0; j < num; j++) {
                    ArmorItem entry;
                    entry.mCategory = category;
                    entry.mNumber = armor->mNumber;
                    entry.mCharaId = -1;
                    entry.mArmor = armor;
                    entry.mCanEquip = 1;
                    entry.mItemId = item->mId;
                    mArmorItems[category].push_back(entry);
                }
            }
        }
        if (db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                               equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
            // Without a dress the player needs another armor for the legs.
            int found = 0;
            for (unsigned int i = 0; i < mArmorItems[EquipParam::CATEGORY_LOWER].size(); i++) {
                if (mArmorItems[EquipParam::CATEGORY_LOWER][i].mCharaId < 0) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                for (unsigned int i = 0; i < mArmorItems[EquipParam::CATEGORY_UPPER].size(); i++) {
                    if (mArmorItems[EquipParam::CATEGORY_UPPER][i].mCharaId < 0 &&
                        !db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                            mArmorItems[EquipParam::CATEGORY_UPPER][i].mNumber))) {
                        mArmorItems[EquipParam::CATEGORY_UPPER][i].mCanEquip = 0;
                    }
                }
            }
        }
        switch (mArmorSort) {
            case SORT_NAME:
                std::sort(mArmorItems[EquipParam::CATEGORY_UPPER].begin(),
                          mArmorItems[EquipParam::CATEGORY_UPPER].end(), ArmorNameLess());
                std::sort(mArmorItems[EquipParam::CATEGORY_LOWER].begin(),
                          mArmorItems[EquipParam::CATEGORY_LOWER].end(), ArmorNameLess());
                break;
            case SORT_VALUE:
                if (playerType == db::PLAYER_TYPE_ELZA || playerType == db::PLAYER_TYPE_QUARK ||
                    playerType == db::PLAYER_TYPE_SEIREN || playerType == db::PLAYER_TYPE_JACKAL) {
                    std::sort(mArmorItems[EquipParam::CATEGORY_UPPER].begin(),
                              mArmorItems[EquipParam::CATEGORY_UPPER].end(), ArmorDefLess());
                    std::sort(mArmorItems[EquipParam::CATEGORY_LOWER].begin(),
                              mArmorItems[EquipParam::CATEGORY_LOWER].end(), ArmorDefLess());
                } else if (playerType == db::PLAYER_TYPE_KANAN || playerType == db::PLAYER_TYPE_YURIS ||
                           playerType == db::PLAYER_TYPE_MANAMIA) {
                    std::sort(mArmorItems[EquipParam::CATEGORY_UPPER].begin(),
                              mArmorItems[EquipParam::CATEGORY_UPPER].end(), ArmorMDefLess());
                    std::sort(mArmorItems[EquipParam::CATEGORY_LOWER].begin(),
                              mArmorItems[EquipParam::CATEGORY_LOWER].end(), ArmorMDefLess());
                }
                break;
        }
    }
}

// 0x801E07A4
void CosEditProtector::ListWeapons(int playerType, int slot) {
    WeaponItem entry;
    mWeaponItems.clear();
    mEquippedWeaponItems.clear();
    const ArmsParam* current = GetEquippedWeapon(playerType, slot);
    for (int i = 0; i < mCampTask->GetMemberNum(); i++) {
        const NewCampTask::MemberParam& member = mCampTask->GetMember(i);
        Inventory::Order()->GetEquipInfo(member.mPlayerType);  // the result is not used
        for (int j = 0; j < 4; j++) {
            const ArmsParam* weapon = GetEquippedWeapon(member.mPlayerType, j);
            int id = GetItemIdByWeapon(weapon);
            entry.mWeapon = weapon;
            entry.mItemId = id;
            entry.mUnappraisedIndex = -1;
            entry.mSlot = j;
            entry.mCharaId = db::GetCharaIdFromPlayerType(member.mPlayerType);
            entry.mCanEquip = 0;
            if (CanEquipWeapon(weapon, playerType, slot) && CanEquipWeapon(current, member.mPlayerType, j)) {
                entry.mCanEquip = 1;
                entry.mSlot = j;
            }
            mEquippedWeaponItems.push_back(entry);
        }
    }
    for (int i = 0; i < db::GetItemNum(); i++) {
        if (Inventory::Order() == 0) {
            continue;
        }
        const db::Item* item = db::GetItemByIndex(i);
        if (item == 0 || !db::IsWeaponItemId(item->mId)) {
            continue;
        }
        const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
        if (weapon == 0 || !CanEquipWeapon(weapon, playerType, slot)) {
            continue;
        }
        int known = 0;
        for (unsigned int j = 0; j < mWeaponItems.size(); j++) {
            if (item->mId == mWeaponItems[j].mItemId) {
                known = 1;
                break;
            }
        }
        if (known) {
            continue;
        }
        for (unsigned int j = 0; j < mEquippedWeaponItems.size(); j++) {
            if (item->mId == mEquippedWeaponItems[j].mItemId) {
                mWeaponItems.push_back(mEquippedWeaponItems[j]);
            }
        }
        int num = Inventory::Order()->GetItemNumByIndex(i);
        for (int j = 0; j < num; j++) {
            entry.mWeapon = weapon;
            entry.mItemId = item->mId;
            entry.mUnappraisedIndex = -1;
            entry.mCharaId = -1;
            entry.mCanEquip = 1;
            entry.mSlot = -1;
            mWeaponItems.push_back(entry);
        }
    }
    switch (mWeaponSort) {
        case SORT_NAME:
            std::sort(mWeaponItems.begin(), mWeaponItems.end(), WeaponNameLess());
            break;
        case SORT_VALUE:
            if (playerType == db::PLAYER_TYPE_ELZA || playerType == db::PLAYER_TYPE_QUARK ||
                playerType == db::PLAYER_TYPE_SEIREN || playerType == db::PLAYER_TYPE_JACKAL) {
                std::sort(mWeaponItems.begin(), mWeaponItems.end(), WeaponAtkLess());
            } else if (playerType == db::PLAYER_TYPE_KANAN || playerType == db::PLAYER_TYPE_YURIS ||
                       playerType == db::PLAYER_TYPE_MANAMIA) {
                std::sort(mWeaponItems.begin(), mWeaponItems.end(), WeaponMAtkLess());
            }
            break;
    }
}

// 0x801E6714
void CosEditProtector::UpdateArmorList() {
    mItemNum = mArmorItems[mSlot].size();
    mRowNum = 10;
    if (mCursor >= mItemNum) {
        mCursor = mItemNum - 1 < 0 ? 0 : mItemNum - 1;
    }
    if (mItemNum >= mRowNum && mItemNum - 1 <= mTop + mRowNum - 1) {
        mTop = mItemNum - mRowNum;
    }
    int playerType = GetEditChara()->mPlayerType;
    PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
    if (mBoards[0].mBase != 0) {
        atn::D2A_Task* task = mBoards[0].mBase->GetModel();
        SetEquipItem(GetEditChara()->mPlayerType, task, mSelectCursor);
    }
    for (int i = 0; i < mRowNum; i++) {
        atn::D2A_TaskInstanceBase<32, 8>* task = mBoards[0].mLines[i]->GetModel();
        int index = mTop + i;
        if (index >= 0 && index < (int)mArmorItems[mSlot].size()) {
            const ArmorItem& line = mArmorItems[mSlot][index];
            int slot = 0;
            if (line.mArmor->mCategory == EquipParam::CATEGORY_LOWER ||
                line.mArmor->mCategory == EquipParam::CATEGORY_LOWER_2) {
                slot = 1;
            }
            int id = db::GetItemIdByArmor(line.mArmor);
            const db::Item* item = db::GetItem(id);
            int cell = Inventory::instance_->GetIconCell(id);
            atn::Vector4 faceUv(1.0f, 1.0f, 1.0f, 1.0f);
            atn::Vector4 iconUv = Inventory::instance_->GetIconUv(cell);
            if (item != 0) {
                task->SetVariableString("item01", item->mName);
            } else if (line.mArmor != 0) {
                task->SetVariableString("item01", line.mArmor->mName);
            }
            task->SetVariableUv("iconUv01", iconUv);
            if (line.mCharaId >= 0) {
                const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(line.mCharaId);
                int faceNo = table != 0 ? table->mFaceNo : 0;
                if (faceNo > 0) {
                    faceNo--;
                    int column = faceNo % 4;
                    int row = faceNo / 4;
                    faceUv = atn::Vector4(column * 0.25f, row * 0.5f, (column + 1) * 0.25f, (row + 1) * 0.5f);
                }
            }
            task->SetVariableUv("uv0001", faceUv);
            task->SetVariableUv("mask_uv0001", faceUv);
            if (line.mNumber == equipment.mArmor[slot].mNumber && equipment.mArmor[slot].mColorNo < 0) {
                task->SetTimer(2.0f);
            } else if (!line.mCanEquip) {
                task->SetTimer(3.0f);
            } else {
                task->SetTimer(1.0f);
            }
        } else {
            task->SetTimer(0.0f);
        }
    }
}

// 0x801E6B10
void CosEditProtector::UpdateWeaponList() {
    mItemNum = mWeaponItems.size();
    mRowNum = 10;
    if (mCursor >= mItemNum) {
        mCursor = mItemNum - 1 < 0 ? 0 : mItemNum - 1;
    }
    if (mItemNum >= mRowNum && mItemNum - 1 <= mTop + mRowNum - 1) {
        mTop = mItemNum - mRowNum;
    }
    if (mBoards[0].mBase != 0) {
        atn::D2A_Task* task = mBoards[0].mBase->GetModel();
        SetEquipItem(GetEditChara()->GetPlayerType(), task, mSelectCursor);
    }
    int playerType = GetEditChara()->GetPlayerType();
    for (int i = 0; i < mRowNum; i++) {
        atn::D2A_TaskInstanceBase<32, 8>* task = mBoards[0].mLines[i]->GetModel();
        int index = mTop + i;
        if (index >= 0 && index < (int)mWeaponItems.size()) {
            const WeaponItem& line = mWeaponItems[index];
            const db::Item* item = db::GetItem(line.mItemId);
            const ArmsParam* weapon = db::GetWeaponByItemId(line.mItemId);
            if (item != 0 && weapon != 0) {
                int cell;
                if (line.mUnappraisedIndex < 0) {
                    cell = Inventory::instance_->GetIconCell(item);
                    task->SetVariableString("item01", item->mName);
                } else {
                    cell = Inventory::instance_->GetUnknownIconCell();
                    int text = weapon->mKind + ID_WEAPON_UNKNOWN_NAME_NONE;
                    task->SetVariableString("item01", GameTextList::instance_->GetText(text));
                }
                atn::Vector4 iconUv = Inventory::instance_->GetIconUv(cell);
                task->SetVariableUv("iconUv01", iconUv);
                atn::Vector4 faceUv(1.0f, 1.0f, 1.0f, 1.0f);
                if (line.mCharaId >= 0) {
                    const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(line.mCharaId);
                    int faceNo = table != 0 ? table->mFaceNo : 0;
                    if (faceNo > 0) {
                        faceNo--;
                        int column = faceNo % 4;
                        int row = faceNo / 4;
                        faceUv = atn::Vector4(column * 0.25f, row * 0.5f, (column + 1) * 0.25f, (row + 1) * 0.5f);
                    }
                    // BUG: compares a character id with a player type, and the next lines set the timer again.
                    if (line.mCharaId == playerType) {
                        task->SetTimer(2.0f);
                    }
                    if (line.mCanEquip) {
                        task->SetTimer(1.0f);
                    } else {
                        task->SetTimer(3.0f);
                    }
                } else {
                    task->SetTimer(1.0f);
                }
                task->SetVariableUv("uv0001", faceUv);
                task->SetVariableUv("mask_uv0001", faceUv);
            }
        } else {
            task->SetTimer(0.0f);
        }
    }
}

// 0x801E6EF0
void CosEditProtector::SetCursorToEquipArmor(int playerType, int category, int& cursor, int& top, int reset) {
    int charaId = db::GetCharaIdFromPlayerType(playerType);
    for (int i = 0; i < (int)mArmorItems[category].size(); i++) {
        const ArmorItem& line = mArmorItems[category][i];
        if (line.mCharaId == charaId) {
            cursor = i;
            if (reset) {
                top = i;
            } else {
                if (top > i) {
                    top = i;
                }
                if (top < cursor - 9) {
                    top = cursor - 9;
                }
            }
            if (mArmorItems[category].size() < 10) {
                top = 0;
            }
            break;
        }
    }
}

// The armor version of SetCursorToWeapon, inlined in both places. The name is descriptive. The order of the weak
// functions after 0x801D8560 shows that it is defined later in the file.
void CosEditProtector::SelectArmor(const ArmorItem& item, int category, int& cursor, int& top) {
    int row = cursor - top;
    for (int i = 0; i < (int)mArmorItems[category].size(); i++) {
        const ArmorItem& line = mArmorItems[category][i];
        if (line.mCharaId == item.mCharaId && line.mNumber == item.mNumber) {
            cursor = i;
            top = i - row > 0 ? i - row : 0;
            if (mArmorItems[category].size() < 10) {
                top = 0;
            }
            return;
        }
    }
}

// 0x801E6FC8
void CosEditProtector::SetCursorToEquipWeapon(int playerType, int slot, int& cursor, int& top, int reset) {
    int charaId = db::GetCharaIdFromPlayerType(playerType);
    for (int i = 0; i < (int)mWeaponItems.size(); i++) {
        const WeaponItem& line = mWeaponItems[i];
        if (line.mCharaId == charaId && line.mSlot == slot) {
            cursor = i;
            if (reset) {
                top = i;
            } else {
                if (top > i) {
                    top = i;
                }
                if (top < cursor - 9) {
                    top = cursor - 9;
                }
            }
            if (mWeaponItems.size() < 10) {
                top = 0;
            }
        }
    }
}

// 0x801E7098
void CosEditProtector::SetCursorToWeapon(const WeaponItem& item, int slot, int& cursor, int& top) {
    int row = cursor - top;
    for (int i = 0; i < (int)mWeaponItems.size(); i++) {
        const WeaponItem& line = mWeaponItems[i];
        if (line.mItemId == item.mItemId) {
            if ((line.mCharaId < 0 && item.mCharaId < 0) ||
                (line.mCharaId == item.mCharaId && line.mSlot == item.mSlot)) {
                cursor = i;
                top = i - row > 0 ? i - row : 0;
                if (mWeaponItems.size() < 10) {
                    top = 0;
                }
                return;
            }
        }
    }
}

// 0x801E714C
void CosEditProtector::SetEquipNames(int playerType, atn::D2A_Task* task) {
    if (task != 0) {
        PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
        int cell;
        atn::Vector4 uv(0.0f, 0.0f, 0.0f, 0.0f);
        const ArmsParam* weapon = GetEquippedWeapon(playerType, 0);
        const db::Item* item = db::GetItem(GetItemIdByWeapon(weapon));
        if (weapon != 0 && item != 0) {
            cell = Inventory::instance_->GetIconCell(item);
            task->GetVars().SetVariableString("main", item->mName);
            uv = Inventory::instance_->GetIconUv(cell);
            task->SetVariableUv("mainIconUv", uv);
        } else {
            task->GetVars().SetVariableString("main", L"――――");
            uv = atn::constant::VEC4_ZERO;
            task->SetVariableUv("mainIconUv", uv);
        }

        const ArmsParam* sub = GetEquippedWeapon(playerType, 1);
        const db::Item* subItem = db::GetItem(GetItemIdByWeapon(sub));
        if (sub != 0 && subItem != 0) {
            cell = Inventory::instance_->GetIconCell(subItem);
            task->GetVars().SetVariableString("sub", subItem->mName);
            uv = Inventory::instance_->GetIconUv(cell);
            task->SetVariableUv("subIconUv", uv);
        } else {
            task->GetVars().SetVariableString("sub", L"――――");
            uv = atn::constant::VEC4_ZERO;
            task->SetVariableUv("subIconUv", uv);
        }

        const EquipParam* armor = db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                    equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber);
        int id = db::GetItemIdByArmor(armor);
        const db::Item* upItem = db::GetItem(id);
        if (armor != 0 && upItem != 0) {
            task->GetVars().SetVariableString("protector01", upItem->mName);
            cell = Inventory::instance_->GetIconCell(id);
            uv = Inventory::instance_->GetIconUv(cell);
            task->SetVariableUv("upIconUv", uv);
        } else {
            task->GetVars().SetVariableString("protector01", L"――――");
            uv = atn::constant::VEC4_ZERO;
            task->SetVariableUv("upIconUv", uv);
        }

        const EquipParam* lower = db::GetEquipParam(EquipParam::CATEGORY_LOWER,
                                                    equipment.mArmor[EquipParam::CATEGORY_LOWER].mNumber);
        if (db::IsArmorDress(lower)) {
            lower = db::GetEquipParam(EquipParam::CATEGORY_UPPER, equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber);
        }
        id = db::GetItemIdByArmor(lower);
        const db::Item* lowItem = db::GetItem(id);
        if (lower != 0 && lowItem != 0) {
            task->GetVars().SetVariableString("protector02", lowItem->mName);
            cell = Inventory::instance_->GetIconCell(id);
            uv = Inventory::instance_->GetIconUv(cell);
            task->SetVariableUv("lowIconUv", uv);
        } else {
            task->GetVars().SetVariableString("protector02", L"――――");
            uv = atn::constant::VEC4_ZERO;
            task->SetVariableUv("lowIconUv", uv);
        }
    }
}

// 0x801E75F8
void CosEditProtector::SetStatusParams(int playerType, CharaStatus* status, int, LayoutPart* part) {
    if (part == 0 || part->mAnime == 0 || part->mAnime->GetModel() == 0) {
        return;
    }
    atn::D2A_Task* task = part->mAnime->GetModel();
    PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
    CharaParamBase param = status->CalcEquipParam(playerType, 0, 0, 0, 0, 0, 0);
    int values[5];
    values[0] = (int)param.mAtk;
    values[1] = (int)param.mDef;
    values[4] = (int)param.mMAtk;
    values[3] = (int)param.mMDef;
    values[2] = param.mAgi;
    int diffs[5];
    memset(diffs, 0, sizeof(diffs));
    if (mState == STATE_ARMOR) {
        const ArmorItem* item = 0;
        if (mArmorItems[mSlot].size() != 0) {
            item = &mArmorItems[mSlot][mCursor];
        }
        if (item != 0) {
            // A dress is both, and without it something else is needed for the legs.
            int category = 0;
            int kind = 0;
            int number = 0;
            if (mSlot == EquipParam::CATEGORY_UPPER) {
                if (db::IsArmorDress(item->mArmor)) {
                    kind = 2;
                    category = 1;
                    number = item->mNumber;
                } else if (db::IsArmorDress(db::GetEquipParam(mSlot, equipment.mArmor[mSlot].mNumber))) {
                    const ArmorItem* best = FindBestArmor(playerType, 1, 0);
                    if (best != 0) {
                        kind = 2;
                        category = 1;
                        number = best->mNumber;
                    }
                }
            }
            CharaParamBase next = status->CalcEquipParam(playerType, 2, mSlot, item->mNumber, kind, category, number);
            diffs[0] = (int)next.mAtk - (int)param.mAtk;
            diffs[1] = (int)next.mDef - (int)param.mDef;
            diffs[2] = 0;
            diffs[3] = (int)next.mMDef - (int)param.mMDef;
            diffs[4] = (int)next.mMAtk - (int)param.mMAtk;
            for (int i = 0; i < 5; i++) {
                values[i] += diffs[i];
            }
        }
    } else if (mState == STATE_WEAPON) {
        const ArmsParam* weapon = 0;
        if (mWeaponItems.size() != 0 && mCursor < (int)mWeaponItems.size()) {
            weapon = db::GetWeaponByItemId(mWeaponItems[mCursor].mItemId);
        }
        if (weapon != 0) {
            CharaParamBase next = status->CalcEquipParam(playerType, 1, mSlot, weapon->mNumber, 0, 0, 0);
            diffs[0] = (int)next.mAtk - (int)param.mAtk;
            diffs[1] = (int)next.mDef - (int)param.mDef;
            diffs[2] = 0;
            diffs[3] = (int)next.mMDef - (int)param.mMDef;
            diffs[4] = (int)next.mMAtk - (int)param.mMAtk;
            for (int i = 0; i < 5; i++) {
                values[i] += diffs[i];
            }
        }
    }
    for (int i = 0; i < 5; i++) {
        char name[64];
        sprintf(name, "%sparam", GetStatusParamPrefix(i));
        task->SetVInt(name, values[i], 0);
        char arrow[64];
        char subColor[64];
        sprintf(arrow, "%supdw_disp", GetStatusParamPrefix(i));
        sprintf(name, "%scol", GetStatusParamPrefix(i));
        sprintf(subColor, "%scolSub", GetStatusParamPrefix(i));
        if (diffs[i] > 0) {
            task->SetVariableFloat(arrow, 1.0f);
            task->SetVColorRGB(name, gBetterColor.r, gBetterColor.g, gBetterColor.b);
            task->SetVColorRGB(subColor, gBetterColor.r, gBetterColor.g, gBetterColor.b);
        } else if (diffs[i] == 0) {
            task->SetVariableFloat(arrow, 0.0f);
            task->SetVColorRGB(name, gSameColor.r, gSameColor.g, gSameColor.b);
            task->SetVColorRGB(subColor, gSameColor.r, gSameColor.g, gSameColor.b);
        } else {
            task->SetVariableFloat(arrow, 1.0f);
            task->SetVColorRGB(name, gWorseColor.r, gWorseColor.g, gWorseColor.b);
            task->SetVColorRGB(subColor, gWorseColor.r, gWorseColor.g, gWorseColor.b);
        }
    }
    for (int i = 0; i < 5; i++) {
        if (mWeaponStatusUp[i]->GetModel() == 0 || mWeaponStatusDown[i]->GetModel() == 0) {
            continue;
        }
        mWeaponStatusUp[i]->SetVisible(0);
        mWeaponStatusDown[i]->SetVisible(0);
        char name[64];
        sprintf(name, "%supdw_pos", GetStatusParamPrefix(i));
        atn::D2ARect rect = task->GetRect(name);
        atn::D3Anime* anime = 0;
        if (diffs[i] > 0) {
            anime = mWeaponStatusUp[i];
        } else if (diffs[i] < 0) {
            anime = mWeaponStatusDown[i];
        }
        if (anime != 0 && (mState == STATE_ARMOR || mState == STATE_WEAPON)) {
            PlaceAnime(part, anime, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
            anime->SetVisible(1);
            anime->GetModel()->GetVars().SetVariablePos("basePos", rect.mX, 0);
            anime->GetModel()->GetVars().SetVariablePos("basePos", rect.mY, 1);
        }
    }
}

// 0x801E7D78
void CosEditProtector::SetWeaponSkills(atn::D3Anime* anime, const ArmsParam* weapon, int known) {
    if (anime == 0 || anime->GetModel() == 0) {
        return;
    }
    wchar_t text[2][64];
    memset(text[0], 0, sizeof(text[0]));
    memset(text[1], 0, sizeof(text[1]));
    for (int i = 0; i < 2; i++) {
        if (weapon == 0) {
            wcscpy(text[i], L"-----");
        } else if (!known) {
            wcscpy(text[i], L"?????");
        } else {
            const db::wp::SP* skill = &weapon->mSPs[i];
            if (skill == 0 || !MakeSpText(text[i], skill)) {  // skill is never 0
                wcscpy(text[i], L"-----");
            }
        }
        char name[64];
        sprintf(name, "skill_name%02d", i);
        anime->GetModel()->GetVars().SetVariableString(name, text[i]);
    }
}

// 0x801E7EA8
void CosEditProtector::SetArmorSkills(atn::D3Anime* anime, const EquipParam* armor, int known) {
    if (anime == 0 || anime->GetModel() == 0) {
        return;
    }
    wchar_t text[2][64];
    memset(text[0], 0, sizeof(text[0]));
    memset(text[1], 0, sizeof(text[1]));
    for (int i = 0; i < 2; i++) {
        if (armor == 0) {
            wcscpy(text[i], L"-----");
        } else if (!known) {
            wcscpy(text[i], L"?????");
        } else {
            const db::wp::SP* skill = &armor->mSPs[i];
            if (skill == 0 || !MakeSpText(text[i], skill)) {  // skill is never 0
                wcscpy(text[i], L"-----");
            }
        }
        char name[64];
        sprintf(name, "skill_name%02d", i);
        anime->GetModel()->GetVars().SetVariableString(name, text[i]);
    }
}
