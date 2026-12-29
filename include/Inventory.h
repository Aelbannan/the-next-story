#pragma once
#ifndef INVENTORY_H
#define INVENTORY_H

#include <string.h>

#include "CharaStatus.h"
#include "CostumeEditParam.h"
#include "atn/LH_Binary.h"
#include "atn/Vector4.h"
#include "atn/static_vector.h"
#include "db/EquipParam.h"
#include "db/Item.h"

class CharaTask;
class PlayerTask;

int GetItemIndex(int id);  // 0x8021150C, name descriptive: index of an item, -1 if there is none

// Equipment of one member: armor by EquipParam::mCategory and two weapons, sizeof 0x40. The names of the two types are
// in LastWorld_tools.rso, assigned by elimination.
struct PlayerEquipInfo {
    struct Param {
        int mNumber;   // +0x00, EquipParam::mNumber or ArmsParam::mNumber, -1: empty
        int mColorNo;  // +0x04, armor: index in mCostumeEditParams, else -1
    };

    Param mArmor[4];   // +0x00
    Param mWeapon[4];  // +0x20, 0x80444564 reads the first two
};

// Items, equipment and saved state of the party, sizeof 0xDFC4. The class name and the two method names are in
// LastWorld_tools.rso; member names are descriptive.
class Inventory {
public:
    enum { ITEM_MAX = 0x600, PARTY_MAX = 7, PLAYER_ORDER_MAX = 18 };

    // One owned item, sizeof 0x10. The names of the types with a comment "RSO" are in LastWorld_tools.rso.
    struct ItemStruct {
        ItemStruct() : mId(0), mNum(0), mOrder(0), mFlags(0) {}

        int mId;                // +0x00, -1: no item
        int mNum;               // +0x04
        unsigned short mOrder;  // +0x08, 0 for the item that came last
        unsigned int mFlags;    // +0x0C, 1: has been appraised once (Inventory::AddItem)
    };

    // The same in the save data, sizeof 8. RSO.
    struct ItemStruct16 {
        int mId;                 // +0x00
        unsigned char mNum;      // +0x04
        unsigned char mFlags;    // +0x05
        unsigned short mOrder;   // +0x06
    };

    // The same in the save data before version 10, sizeof 0xC. RSO.
    struct ItemStruct16_old {
        int mId;                 // +0x00
        unsigned short mNum;     // +0x04
        unsigned short mOrder;   // +0x06
        int mFlags;              // +0x08
    };

    // Experience for the party. The name is in LastWorld_tools.rso, whose debug symbols have it between ItemStruct and
    // the vector of CharaExpData; the size of its record is that of two members. Their names are descriptive.
    struct ExpParam {
        int mBase;   // +0x00
        int mBonus;  // +0x04, the part that depends on the enemy
    };

    // What one member has got, sizeof 0x90. Filled by Inventory::GiveExp. RSO: the element of its
    // only static_vector<, 8>.
    struct CharaExpData {
        CharaExpData() : mPlayer(0), mBaseExp(0), mBonusExp(0), mExp(0), mLevelUpNum(0) {}

        PlayerTask* mPlayer;  // +0x00
        CharaGrowth mGrowth;  // +0x04, filled by CharaStatus::AddExp
        int mBaseExp;         // +0x80, share of Inventory::mExpParam
        int mBonusExp;        // +0x84, share of Inventory::mExpParam
        int mExp;             // +0x88, sum of both
        int mLevelUpNum;      // +0x8C, number of the new levels, result of CharaStatus::AddExp
    };

    // Something that Inventory::CheckRandomDropItem can draw, sizeof 0x0C. The names of the members are descriptive.
    struct IdWait {
        IdWait(int id = 0, short num = 1, short rate = 10, const void* param = 0)
            : mId(id), mNum(num), mRate(rate), mParam(param) {}

        int mId;             // +0x00
        short mNum;          // +0x04
        short mRate;         // +0x06, share of the sum of all rates
        const void* mParam;  // +0x08, db::Item, ArmsParam or EquipParam, which have no common base class
    };
    typedef atn::static_vector<IdWait, 384> CandidateList;

    Inventory();  // 0x80442FF4

    static void Initialize();   // 0x80442F10: creates instance_
    static void Destroy();      // 0x80442F68: deletes it
    // Weak functions, the names are descriptive.
    // inlined in BattleResult::Open and GameUI::UpdateBattleLayouts; the name is descriptive
    atn::static_vector<CharaExpData, 8>& GetMemberExps() { return mMemberExps; }
    int GetPlayerOrder(int index) const { return mPlayerOrder[index]; }  // inlined, name in LastWorld_tools.rso
    int GetPlayerOrderNum() const { return mPlayerOrderNum; }            // the same
    // 0x801D80B4, name in LastWorld_tools.rso, assigned by elimination
    static Inventory* Order() { return instance_; }
    const CharaExpData& GetLearnResult() const { return mLearnResult; }
    PlayerEquipInfo& GetEquipInfo(int playerType) { return mEquipInfos[playerType]; }  // 0x801D80A0

    int IsLoading();             // 0x8044386C: is mFile still loading
    void SetNewestItem(int id);  // 0x804438E0, name descriptive: makes the item the newest one
    // 0x804439FC: adds num items and returns the number added. force: a weapon never needs an appraisal;
    // useWeaponRate: the chance of GetWeaponRate, else 0; limit: never more than ten of a weapon or armor.
    // The names of the parameters are descriptive.
    int AddItem(int id, int num, int force, int useWeaponRate, int* success, int limit, int newest);
    int SubItem(int id, int num);                  // 0x8044441C: takes up to num items away, returns the number
    int GetItemNum(int id) const;                  // 0x804444E8, -1 if there is no such item
    int GetItemNumByIndex(int index) const;        // 0x8044453C: the same by index
    int GetTotalItemNum(int id) const;             // 0x80444564, name descriptive: the same with the equipped ones
    ItemStruct* GetItemStruct(int id);             // 0x80444744, name descriptive
    ItemStruct* GetItemStructForIndex(int index);  // 0x80444804
    // 0x80445130: replaces ITEM_RANDOM_WEAPON to ITEM_RANDOM_WEAPON_RARE by an item that is drawn from a list. Returns
    // 0 for all other ids.
    int CheckRandomDropItem(int& id, int& num, int fromTreasureBox);
    // 0x80445F44: makes that list, 0 without an item
    int GetRandomDropItemList(CandidateList& list, int id, int num, int fromTreasureBox);
    // 0x80448B80: is the current map between two maps ("dg001_02", "to_dg003" or "any"). The names are descriptive.
    int IsMapBetween(const char* from, const char* to);
    int GetWeaponRate(int id) const;  // 0x80448F9C, name descriptive: percent that need no appraisal
    // 0x80444020, name descriptive: gives the contents of a treasure box; index -1 draws one. player: who opens it. The
    // other pointers return the item, its number and if it could be added.
    int AddTreasureBoxItem(int treasureId, int showMessage, int index, const PlayerTask* player, int force, int* itemId,
                           int* num, int* success);
    // 0x804446BC, name descriptive: id of the item with these mMenuCategory and mSkillId, or 0
    int FindItemIdBySkill(int kind, int value) const;
    // 0x80444828, name descriptive: id of the item with the name db 0x8020BD3C gives
    int GetColorItemId(int no) const;
    int GetEffectColorItemId(int no) const;        // 0x8044493C, name descriptive: the same with GetEffectColorName
    int GetInvisibleItemId(int no) const;          // 0x80444A50, name descriptive: the same with db::GetInvisibleName
    // Inlined in CosEditProtector::DrawContents; the name is descriptive.
    int GetInvisibleItemNum(int no) { return GetItemNum(GetInvisibleItemId(no)); }  // name descriptive
    int GetIconCell(int id) const;                 // 0x80444B64, name descriptive: cell of the item in the icon texture
    int GetIconCell(const db::Item* item) const;   // 0x80444BE8, name descriptive: the same
    int GetUnknownIconCell() const;                // 0x80444C48, name descriptive: cell of an unknown item
    atn::Vector4 GetIconUv(int cell) const;        // 0x80444C50, name descriptive: texture coordinates of the cell
    // Inlined in Inventory::AddItem. The names are descriptive.
    unsigned int GetItemFlags(int id) const {
        int index = GetItemIndex(id);
        if (index < 0 || ITEM_MAX <= index) {
            return 0;
        }
        return mItems[index].mFlags;
    }
    // Inlined in Inventory::AddItem. AddUnappraisedWeapon (0x8044D404) does the same,
    // but takes the id by reference and gives other code there.
    void AddUnappraisedItem(int id) {
        const db::Item* item = db::GetItem(id);
        if (item != 0 && item->mMenuCategory == db::Item::CATEGORY_WEAPON && !mUnappraisedItems.full()) {
            mUnappraisedItems.push_back(id);
        }
    }

    // 0x80444CF8, name descriptive: message for a found item
    static int GetItemMessage(wchar_t* text, int id, int num, int showName);
    static int GetRandomGold(const CharaTask* player);                     // 0x80444EFC: money in a treasure box
    unsigned int GetTreasureBoxItemPatternFlag() const;  // 0x8044909C: flags for db::TreasureBoxParam::CalcPatternIndex
    void UseDoping(const db::Item* item, int no);  // 0x804490E0, name descriptive: uses a doping item on member no
    // 0x804491F4: calculates the experience and its bonus from a level. rate multiplies both, base is added to the
    // first. The names are descriptive.
    static void CalcReward(int& baseExp, int& bonusExp, int level, int starNum, int base, float rate);
    // 0x80449448, name descriptive: changes them by the difference between the level of a member and another level.
    static void AdjustReward(int& baseExp, int& bonusExp, int playerLevel, int level);
    // 0x80449A18: adds the rewards to mExpParam
    void AddExp(CharaTask* attacker, int level, int starNum, int base, float rate);
    void GiveExp(const CharaTask* attacker, int level);  // 0x80449ABC, name descriptive: gives them to the players

    void ClearMemberExps();  // 0x8044D028, name descriptive: clears mMemberExps
    CostumeEditParam* GetProtectorEditParam(int index);  // 0x8044D034: from mCostumeEditParams, 0 if there is none
    // The equipment of a member, by the id of the character or by the number no of the member.
    void EquipProtector(int slot, int number, int colorNo, int charaId);  // 0x8044D060: sets an armor
    void EquipProtectorByPlayerType(int slot, int number, int colorNo, int playerType);  // 0x8044D0DC: the same
    void EquipWeapon(int slot, int number, int color, int charaId);  // 0x8044D104: sets a weapon
    void EquipWeaponByPlayerType(int slot, int number, int color, int playerType);  // 0x8044D184: the same
    // 0x8044D1A4, name descriptive: PlayerEquipInfo::Param::mColorNo of an armor, -1 for another character
    int GetEquipProtectorColor(int slot, int charaId) const;
    int GetEquipProtector(int slot, int charaId);  // 0x8044D208, name descriptive: number of an armor
    int GetEquipWeapon(int slot, int charaId) const;  // 0x8044D3A0, name descriptive: number of a weapon
    // The unappraised weapons.
    void AddUnappraisedWeapon(const int& id);      // 0x8044D404, name descriptive: adds one if it is a weapon
    void RemoveUnappraisedItem(int index);         // 0x8044D490, name descriptive: removes one
    void ClearUnappraisedItems();                  // 0x8044D4F0, name descriptive: removes all
    int GetUnappraisedItemId(int index) const;     // 0x8044D500, name descriptive: id of one, -1 if there is none
    int GetUnappraisedItem(int index) const;  // 0x8044D530, name descriptive: the same, for the save data
    int GetAppraiseNum();                   // 0x8044D560: their number
    void FinishAppraise(int index);         // 0x8044D56C: appraises one and adds it
    void AddMoney(int money);               // 0x8044D678: adds money
    void SubMoney(int money);               // 0x8044D6AC, name descriptive: takes money
    void SetMoney(int money);               // 0x8044D6E0, name descriptive



    // Inlined in CosEditProtector::ExecColorSelect, the name is descriptive.
    CostumeEditParamEx& GetColors(int index) { return mColors[index]; }
    // The next two are inlined in InventorySaveData::Save and Load, the names are descriptive.
    CostumeEditParamSet& GetCostumeEditParams(int index) { return mCostumeEditParams[index]; }
    CostumeEditParamEx& GetSavedColors(int index) { return mSavedColors[index]; }

    // 0x805282AC, name in LastWorld_tools.rso
    CharaStatus& GetPlayerStatusInfo(int playerType) { return mStatus[playerType]; }

    // Map that the chances of an item are taken from in place of the current one. Inlined at 0x8043845C; the name is
    // descriptive.
    void SetMap(int enable, int mapType, int mapNo, int subNo) {
        mUseMap = enable;
        mMapType = mapType;
        mMapNo = mapNo;
        mSubNo = subNo;
        mIsMapFinished = 0;
        mIsMapSecondPlaythrough = 0;
    }

    static Inventory* instance_;  // 0x8087F4F0

    ItemStruct mItems[ITEM_MAX];                  // +0x0000
    int mMoney;                                   // +0x6000, 1000 at the start, at most 999999
    ExpParam mUnk6004;                            // +0x6004, never read
    ExpParam mGivenExp;                           // +0x600C, sum of the experience that was given
    ExpParam mExpParam;                           // +0x6014, experience that is not given yet
    atn::static_vector<CharaExpData, 8> mMemberExps;  // +0x601C
    // The name of the order and of its getter is in LastWorld_tools.rso, PLAYER_ORDER_MAX is descriptive.
    int mPlayerOrder[PLAYER_ORDER_MAX];           // +0x64A0, player types, 0 to 17 at the start
    int mPlayerOrderNum;                          // +0x64E8, number of the entries of mPlayerOrder
    CharaStatus mStatus[PARTY_MAX];               // +0x64EC
    PlayerEquipInfo mEquipInfos[PARTY_MAX];       // +0x8290
    CostumeEditParamSet mCostumeEditParams[28];   // +0x8450
    CostumeEditParamEx mColors[PARTY_MAX];        // +0xD380
    CostumeEditParamEx mSavedColors[16];          // +0xD540
    CostumeEditParamEx mDefaultColors[PARTY_MAX];  // +0xD940
    atn::LH_Binary mFile;                         // +0xDB00
    int mIsLoaded;                                // +0xDB08, 1 when mFile is not needed any more
    int mReplaceItems;                            // +0xDB0C, the second playthrough turns gnome coins into gold
    int mDropDoping;                              // +0xDB10, items of the doping kinds 0 to 7 can drop
    int mUseMap;                                  // +0xDB14, the next three are set
    int mMapType;                                 // +0xDB18, for db::GetChapterTable
    int mMapNo;                                   // +0xDB1C
    int mSubNo;                                   // +0xDB20
    int mIsMapFinished;                           // +0xDB24, GameTask::mIsDungeonFinished for the chosen map
    int mIsMapSecondPlaythrough;                  // +0xDB28, GLOBAL_FLAG_SECOND_PLAYTHROUGH for the chosen map
    atn::static_vector<int, 256> mUnappraisedItems;  // +0xDB2C, the unappraised weapons
    CharaExpData mLearnResult;                    // +0xDF30
    int mLearnedSkill;                            // +0xDFC0, for db::GetSkillGrowth
};

#endif  // INVENTORY_H
