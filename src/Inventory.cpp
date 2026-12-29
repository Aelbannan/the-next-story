#include "Inventory.h"

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "AttackInfo.h"
#include "BattleTask.h"
#include "Config.h"
#include "GameTask.h"
#include "MP/Manager2.h"
#include "GameTextList.h"
#include "MapTask.h"
#include "MarketTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/ColorPalette.h"
#include "db/Growth.h"
#include "db/InitSetting.h"
#include "db/ItemRare.h"
#include "db/MapTable.h"
#include "db/TreasureBoxParam.h"

// Limits of the rewards and the money. The names are descriptive.
enum { REWARD_MAX = 99999, MONEY_MAX = 999999 };
// Number of items in a treasure box. There is a loop over it: Inventory::AddTreasureBoxItem loads its
// constants before the only turn.
enum { TREASURE_ITEM_NUM = 1 };

// Chance in percent that a weapon needs no appraisal, by ArmsParam::mRank.
static const int sWeaponRate[5] = {0, 0, 100, 100, 100};
// The same for a weapon that has been appraised once (ItemStruct::mFlags 1).
static const int sWeaponRateFlag1[5] = {0, 100, 100, 100, 100};
// Numbers of the armor (two) and of the weapons (two) at the start.
static const int sStartEquipment[Inventory::PARTY_MAX][4] = {
    {0, 0, 301, 581},  {0, 0, 511, -1}, {20, 20, 301, -1},   {20, 20, 308, 308},
    {0, 0, 511, -1},   {0, 0, 511, -1}, {100, 100, 511, -1},
};
// The same with Config::mIsDemo.
static const int sStartEquipmentDebug[Inventory::PARTY_MAX][4] = {
    {0, 0, 658, 581},  {0, 0, 511, -1}, {21, 21, 301, -1},   {20, 20, 308, 406},
    {0, 0, 511, -1},   {0, 0, 511, -1}, {100, 100, 511, -1},
};
// Money by chapter.
static const float sMoneyRate[7] = {1.0f, 1.0f, 1.1f, 1.5f, 2.0f, 3.0f, 3.0f};

Inventory* Inventory::instance_;

void Inventory::Initialize() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) Inventory;
    }
}

void Inventory::Destroy() {
    if (instance_ != 0) {
        delete instance_;
        instance_ = 0;
    }
}

Inventory::Inventory()
    : mIsLoaded(1), mReplaceItems(1), mDropDoping(1), mUseMap(0), mMapType(-1), mMapNo(-1), mSubNo(-1),
      mIsMapFinished(0), mIsMapSecondPlaythrough(0), mLearnedSkill(0) {
    mMoney = 1000;
    memset(&mUnk6004, 0, sizeof(mUnk6004));
    memset(&mGivenExp, 0, sizeof(mGivenExp));
    mMemberExps.clear();
    mExpParam.mBase = 0;
    mExpParam.mBonus = 0;
    for (int i = 0; i < PLAYER_ORDER_MAX; i++) {
        mPlayerOrder[i] = i;
    }
    mPlayerOrderNum = PLAYER_ORDER_MAX;
    for (int i = 0; i < ITEM_MAX; i++) {
        const db::Item* item = db::GetItemByIndex(i);
        if (item != 0) {
            mItems[i].mId = item->mId;
            mItems[i].mNum = 0;
            mItems[i].mOrder = i;
        } else {
            mItems[i].mId = -1;
            mItems[i].mNum = 0;
            mItems[i].mOrder = 0;
        }
    }

    const db::InitSetting* param = GetInitSetting();
    if (param != 0) {
        for (int i = 0; i < 32; i++) {
            if (param->mItems[i].mId > 0) {
                AddItem(param->mItems[i].mId, param->mItems[i].mNum, 1, 0, 0, 1, 1);
            }
        }
        if (Config::instance_->mIsDemo != 0) {
            AddItem(ITEM_ROGUE_EDGE_5, 1, 1, 0, 0, 1, 1);
            AddItem(ITEM_KILLER_CUTTER_5, 1, 1, 0, 0, 1, 1);
            AddItem(ITEM_FANG, 1, 1, 0, 0, 1, 1);
            AddItem(ITEM_BRAVE_ARMOR_1, 1, 1, 0, 0, 1, 1);
            AddItem(ITEM_BRAVE_LEGS_1, 1, 1, 0, 0, 1, 1);
            AddItem(ITEM_INVISIBLE_DYE_UPPER, 1, 1, 0, 0, 1, 1);
            AddItem(ITEM_INVISIBLE_DYE_LOWER, 1, 1, 0, 0, 1, 1);
        }
    }

    const int(*equipment)[4] = Config::instance_->mIsDemo != 0 ? sStartEquipmentDebug : sStartEquipment;
    for (int i = 0; i < PARTY_MAX; i++) {
        for (int j = 0; j < 4; j++) {
            mEquipInfos[i].mArmor[j].mNumber = equipment[i][j % 2];
            mEquipInfos[i].mArmor[j].mColorNo = i * 4 + j;
            if (j < 2) {
                EquipWeaponByPlayerType(j, equipment[i][j + 2], -1, i);
            } else {
                EquipWeaponByPlayerType(j, -1, -1, i);
            }
        }
    }

    for (int i = 0; i < PARTY_MAX; i++) {
        const int* numbers = GetColorPreset(i);
        if (numbers != 0) {
            for (int j = 0; j < 8; j++) {
                mDefaultColors[i].mColorNos[j] = numbers[j];
            }
        }
    }
    for (int i = 0; i < PARTY_MAX; i++) {
        const int* numbers = GetColorPreset(i);
        if (numbers != 0) {
            for (int j = 0; j < 8; j++) {
                mColors[i].mColorNos[j] = numbers[j];
                int index = GetItemIndex(GetColorItemId(numbers[j]));
                if (0 <= index && index < ITEM_MAX) {
                    mItems[index].mNum = 1;
                }
            }
        }
    }
}

int Inventory::IsLoading() {
    if (mIsLoaded) {
        return 0;
    }
    if (!mFile.IsLoading()) {
        mIsLoaded = 1;
        mFile.Release();
        return 0;
    }
    return 1;
}

void Inventory::SetNewestItem(int id) {
    ItemStruct& item = mItems[GetItemIndex(id)];
    if (item.mOrder != 0) {
        for (int i = 0; i < ITEM_MAX; i++) {
            mItems[i].mOrder++;
        }
        item.mOrder = 0;
    }
}

int Inventory::AddItem(int id, int num, int force, int useWeaponRate, int* success, int limit, int newest) {
    CheckRandomDropItem(id, num, 0);
    int index = GetItemIndex(id);
    if (index < 0 || ITEM_MAX <= index) {
        return 0;
    }
    const db::Item* item = db::GetItem(id);
    if (item == 0) {
        return 0;
    }
    int added = 1;
    if (db::IsWeaponItemId(id)) {
        int rate;
        if (useWeaponRate) {
            rate = force ? 100 : GetWeaponRate(id);
        } else {
            rate = force ? 100 : 0;
        }
        if (rate <= rand() % 100) {
            added = 0;
        }
    }
    if (db::IsWeaponItemId(id) || db::IsArmorItemId(id)) {
        if (limit && added) {
            if (num + GetTotalItemNum(id) > 10) {
                num = 10 - GetTotalItemNum(id);
            }
        }
    } else if (item->mMenuCategory == db::Item::CATEGORY_GROWTH) {
        if (item->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS) {
            for (int i = 0; i < PARTY_MAX; i++) {
                UseDoping(item, i);
            }
        } else {
            UseDoping(item, 0);
        }
        num = 0;
    } else if (num + mItems[index].mNum > 99) {
        num = 99 - mItems[index].mNum;
    }
    if (added) {
        mItems[index].mId = id;
        mItems[index].mNum += num;
        if (newest) {
            SetNewestItem(id);
        }
    } else {
        for (int i = 0; i < num; i++) {
            AddUnappraisedItem(id);
        }
        if (GameTask::instance_ != 0) {
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_APPRAISAL);
        }
    }
    if (success != 0) {
        *success = added;
    }
    if (GameTask::instance_ != 0) {
        if (id == ITEM_WIZARD_SLAYER) {
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_WIZARD_SLAYER);
        }
        if (id == ITEM_OUTSIDER_PARTICLE) {
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_OUTSIDER_PARTICLE);
        }
        if ((db::IsWeaponItemId(id) || db::IsArmorItemId(id)) && GameTask::instance_->GetChapterNo() >= 108000) {
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_EQUIPMENT);
        }
        if (item->mMenuCategory == db::Item::CATEGORY_GROWTH &&
            item->mDoping.mKind == db::itm::DOPING_TYPE_SPD) {
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_AGILITY);
        }
        if (db::IsWeaponItemId(id) && db::GetWeaponByItemId(id)->mIsCursed != 0 &&
            GameTask::instance_->GetChapterNo() >= 108000) {
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_CURSED_WEAPON);
        }
        if (db::IsArmorItemId(id)) {
            if ((db::GetArmorByItemId(id)->mCategory == EquipParam::CATEGORY_UPPER &&
                 db::GetArmorByItemId(id)->mUpgradeLevel >= 6) ||
                (db::GetArmorByItemId(id)->mCategory == EquipParam::CATEGORY_LOWER &&
                 db::GetArmorByItemId(id)->mUpgradeLevel >= 7)) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_ARMOR_UPGRADE_SKILL);
            }
        }
        if (db::IsWeaponItemId(id)) {
            const ArmsParam* weapon = db::GetWeaponByItemId(id);
            if ((weapon->mSPs[0].mType == db::wp::SP_TYPE_ENCHANT_SWORD &&
                 weapon->mSPs[0].mValue == CharaParam::ATTRIBUTE_STAR) ||
                (weapon->mSPs[1].mType == db::wp::SP_TYPE_ENCHANT_SWORD &&
                 weapon->mSPs[1].mValue == CharaParam::ATTRIBUTE_STAR) ||
                (weapon->mCategory == ArmsParam::CATEGORY_SWORD && 399 <= weapon->mNumber && weapon->mNumber <= 405)) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_STAR_ELEMENT);
            }
        }
    }
    return num;
}

int Inventory::AddTreasureBoxItem(int treasureId, int showMessage, int index, const PlayerTask* player, int force,
                                  int* itemId, int* num, int* success) {
    const db::TreasureBoxParam* boxParam = db::GetTreasureBoxParam(treasureId);
    if (boxParam == 0) {
        return 0;
    }
    int no;
    if (index < 0) {
        const Inventory* inventory = instance_;
        no = boxParam->CalcPatternIndex(inventory != 0 ? inventory->GetTreasureBoxItemPatternFlag() : 0);
    } else {
        no = index;
    }
    if (no >= 0) {
        const db::TBItem& treasure = boxParam->mItems[no].mItem;
        for (int i = 0; i < TREASURE_ITEM_NUM; i++) {
            const db::Item* item = db::GetItem(treasure.mItemId);
            if (item == 0) {
                AddItem(ITEM_DEBUG, 1, 1, 0, 0, 1, 1);
            } else {
                int id = treasure.mItemId;
                int itemNum = treasure.mNum;
                if (item->mUseType == db::Item::USE_TYPE_INSTANT ||
                    (item->mFlags & db::Skill::FLAG_INSTANT_CONDITION) == db::Skill::FLAG_INSTANT_CONDITION) {
                    // It takes effect at once: its skill hits the first player.
                    PlayerTask* target = PlayerManager::instance_->GetCharaTop();
                    const db::Skill* skill = item->mSkillId > 0 ? db::GetSkill(item->mSkillId) : 0;
                    if (target != 0 && skill != 0) {
                        Battle::ApplyResult result;
                        Battle::ApplySkillChara(&result, skill, target, target, 0, Battle::gNullFactor, 0, 0);
                        BattleTask* battle = BattleTask::instance_;
                        if (battle != 0 &&
                            (skill->mFlags & db::Skill::FLAG_NO_DAMAGE_POPUP) != db::Skill::FLAG_NO_DAMAGE_POPUP &&
                            (MP::Manager2::instance_ == 0 ||
                             (skill->mId != db::SKILL_ID_ACCELERATE &&
                              skill->mId != db::SKILL_ID_ONLINE_ANCIENT_BARRIER))) {
                            battle->PopupDamage(result, target->GetPopupDefaultPos(), target, target, 0, 0);
                        }
                    }
                    if (itemId != 0) {
                        *itemId = id;
                    }
                    if (num != 0) {
                        *num = itemNum;
                    }
                    if (success != 0) {
                        *success = 1;
                    }
                } else {
                    CheckRandomDropItem(id, itemNum, 0);
                    if (id != ITEM_MONEY && id != ITEM_MONEY_2) {
                        int added = 1;
                        instance_->AddItem(id, itemNum, force, 1, &added, 1, 1);
                        if (showMessage) {
                            if (db::IsWeaponItemId(id) && !added) {
                                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_APPRAISE_ITEM, 0, id,
                                                                   itemNum);
                            } else if (item->mMenuCategory != db::Item::CATEGORY_GROWTH) {
                                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_ITEM, 0, id, itemNum);
                            }
                        }
                        if (itemId != 0) {
                            *itemId = id;
                        }
                        if (num != 0) {
                            *num = itemNum;
                        }
                        if (success != 0) {
                            *success = added;
                        }
                    } else {
                        int money = itemNum;
                        if (id == ITEM_MONEY) {
                            money = GetRandomGold(player);
                        }
                        instance_->AddMoney(money);
                        if (showMessage) {
                            BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_MONEY, 0, money, 0);
                        }
                        if (itemId != 0) {
                            *itemId = id;
                        }
                        if (num != 0) {
                            *num = money;
                        }
                        if (success != 0) {
                            *success = 1;
                        }
                    }
                }
            }
        }
        return 1;
    }
    return 0;
}

int Inventory::SubItem(int id, int num) {
    int index = GetItemIndex(id);
    if (index < 0 || ITEM_MAX <= index) {
        return 0;
    }
    ItemStruct& item = mItems[index];
    int result = item.mNum;
    if (result < num) {
        item.mNum = 0;
    } else {
        item.mNum = result - num;
        result = num;
    }
    if (MarketTask::instance_ != 0 && MarketTask::instance_->IsMarketItem(id) && item.mNum <= 0) {
        MarketTask::instance_->ClearBoughtItem(id);
    }
    return result;
}

int Inventory::GetItemNum(int id) const {
    int index = GetItemIndex(id);
    if (index < 0 || ITEM_MAX <= index) {
        return -1;
    }
    return mItems[index].mNum;
}

int Inventory::GetItemNumByIndex(int index) const {
    if (index < 0 || ITEM_MAX <= index) {
        return -1;
    }
    return mItems[index].mNum;
}

int Inventory::GetTotalItemNum(int id) const {
    int num = GetItemNum(id);
    if (db::IsWeaponItemId(id)) {
        for (unsigned int i = 0; i < PARTY_MAX; i++) {
            const PlayerEquipInfo& equipment = instance_->GetEquipInfo(i);
            for (int j = 0; j < 2; j++) {
                const ArmsParam* weapon = GetArmsParam(0, equipment.mWeapon[j].mNumber);
                if (i == 0 && j == 1) {
                    weapon = GetArmsParam(1, equipment.mWeapon[j].mNumber);
                }
                if (weapon != 0 && id == GetItemIdByWeapon(weapon)) {
                    num++;
                }
            }
        }
    }
    if (db::IsArmorItemId(id)) {
        for (unsigned int i = 0; i < PARTY_MAX; i++) {
            const PlayerEquipInfo& equipment = instance_->GetEquipInfo(i);
            for (int j = 0; j < 2; j++) {
                const EquipParam* armor = db::GetEquipParam(j, equipment.mArmor[j].mNumber);
                if (armor != 0 && id == db::GetItemIdByArmor(armor)) {
                    num++;
                }
            }
        }
    }
    return num;
}

int Inventory::FindItemIdBySkill(int kind, int value) const {
    for (int i = 0; i < db::GetItemNum(); i++) {
        const db::Item* item = db::GetItemByIndex(i);
        if (item != 0 && item->mMenuCategory == kind && item->mSkillId == value) {
            return item->mId;
        }
    }
    return 0;
}

Inventory::ItemStruct* Inventory::GetItemStruct(int id) {
    ItemStruct* item = mItems;
    for (int i = 0; i < ITEM_MAX; item++, i++) {
        if (item->mId < 0) {
            break;
        }
        if (item->mId == id) {
            return item;
        }
    }
    return 0;
}

Inventory::ItemStruct* Inventory::GetItemStructForIndex(int index) {
    if (0 <= index && index < ITEM_MAX) {
        return &mItems[index];
    }
    return 0;
}

// Item with this dye type. Inlined in the next three functions; the name is descriptive.
static int FindItemId(const atn::static_string<8, char>& name) {
    for (int i = 0; i < db::GetItemNum(); i++) {
        const db::Item* item = db::GetItemByIndex(i);
        if (item != 0 && item->mDyeType == name) {
            return item->mId;
        }
    }
    return 0;
}

int Inventory::GetColorItemId(int no) const {
    atn::static_string<8, char> name(GetColorGroupName(no));
    return FindItemId(name);
}

int Inventory::GetEffectColorItemId(int no) const {
    atn::static_string<8, char> name(GetEffectColorName(no));
    return FindItemId(name);
}

int Inventory::GetInvisibleItemId(int no) const {
    atn::static_string<8, char> name(db::GetInvisibleName(no));
    return FindItemId(name);
}

int Inventory::GetIconCell(int id) const {
    return GetIconCell(db::GetItem(id));
}

// The number in the last column of item_param.csv is 100 times the row and the column, both from 1.
int Inventory::GetIconCell(const db::Item* item) const {
    int cell = 0;
    if (item == 0) {
        return 0;
    }
    if (item->mIconNo > 0) {
        cell = (item->mIconNo / 100 - 1) * 16 + (item->mIconNo % 100 - 1);
    }
    return cell;
}

int Inventory::GetUnknownIconCell() const {
    return 88;
}

atn::Vector4 Inventory::GetIconUv(int cell) const {
    // The whole texture; all four values are replaced. The 1.0f is in .sdata2 in front of the 0.0625f.
    atn::Vector4 uv(0.0f, 0.0f, 1.0f, 1.0f);
    int x = cell % 16;
    int y = cell / 16;
    float size = 1.0f / 16;
    uv.x = x * size;
    uv.y = y * size;
    uv.z = (x + 1) * size;
    uv.w = (y + 1) * size;
    return uv;
}

int Inventory::GetItemMessage(wchar_t* text, int id, int num, int showName) {
    const db::Item* item = db::GetItem(id);
    if (item == 0 || text == 0 || GameTextList::instance_ == 0 || item->mName == 0) {
        return 0;
    }
    if (db::IsWeaponItemId(item->mId)) {
        if (showName) {
            atn::swprintf(text, GameTextList::instance_->GetText(ID_ITEMNAME_ONE), item->mName);
        } else {
            const ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
            if (weapon != 0) {
                const wchar_t* category = GameTextList::instance_->GetText(weapon->mKind + ID_WEAPON_UNKNOWN_NAME_NONE);
                atn::swprintf(text, GameTextList::instance_->GetText(ID_WEAPON_UNKNOWN_ITEM_NAME), category);
            }
        }
    } else if (db::IsArmorItemId(item->mId)) {
        atn::swprintf(text, GameTextList::instance_->GetText(ID_ITEMNAME_ONE), item->mName);
    } else if (item->mId == ITEM_MONEY || item->mId == ITEM_MONEY_2) {
        atn::swprintf(text, GameTextList::instance_->GetText(ID_ITEMNAME_GOLD), num);
    } else if (num == 1) {
        atn::swprintf(text, GameTextList::instance_->GetText(ID_ITEMNAME_ONE), item->mName);
    } else {
        atn::swprintf(text, GameTextList::instance_->GetText(ID_ITEMNAME_SOME), item->mName, num);
    }
    return 1;
}

int Inventory::GetRandomGold(const CharaTask* player) {
    int level = 0;
    int chapter = 0;
    if (player == 0) {
        player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    }
    if (player != 0) {
        level = player->mStatus.mNakedParam.mLv;
    } else if (GameTask::instance_ != 0 && GameTask::instance_->mChapterTable != 0) {
        level = GameTask::instance_->mChapterTable->mAddLevel;
    } else if (instance_ != 0 && instance_->mUseMap != 0 && instance_->mMapType == MapTask::MAP_TYPE_DUNGEON) {
        const db::ChapterTable* table = db::GetChapterTable(MapTask::MAP_TYPE_DUNGEON, instance_->mMapNo);
        level = table != 0 ? table->mAddLevel : 0;
    }
    float rate = 1.0f;
    if (GameTask::instance_ != 0) {
        chapter = MIN(MAX(GameTask::instance_->GetChapterNo(), 0), 600000);
    } else if (instance_->mUseMap != 0 && instance_->mMapType == MapTask::MAP_TYPE_DUNGEON) {
        const db::ChapterTable* table = db::GetChapterTable(MapTask::MAP_TYPE_DUNGEON, instance_->mMapNo);
        if (table != 0) {
            chapter = MIN(MAX(table->mChapter, 0), 600000);
        }
    }
    if (chapter > 0) {
        rate *= sMoneyRate[chapter / 100000];
    }
    return rate * ((level * 3) * (8.0f + 8.0f * RANDOM_RATE()));
}

// Calls 0x80213B78 with the map that is loaded, or without a GameTask with the one that is set in the Inventory.
// The name is descriptive.
static inline int IsRareItemOfMap(int id) {
    int mapType = -1;
    int mapNo = -1;
    int subNo = -1;
    if (GameTask::instance_ != 0) {
        if (GameTask::instance_->GetCurrentMap() != 0) {
            MapTask* map = GameTask::instance_->GetCurrentMap();
            mapType = map->GetMapType();
            mapNo = map->GetMapId();
            subNo = map->GetMapSubId();
        }
    } else if (Inventory::instance_ != 0 && Inventory::instance_->mUseMap != 0) {
        mapType = Inventory::instance_->mMapType;
        mapNo = Inventory::instance_->mMapNo;
        subNo = Inventory::instance_->mSubNo;
    }
    return IsRareItemById(id, mapType, mapNo, subNo);
}

// 0 to 100. The name is descriptive.
static inline float RandomPercent() {
    return 100.0f * RANDOM_RATE();
}

int Inventory::CheckRandomDropItem(int& id, int& num, int fromTreasureBox) {
    CandidateList list;
    int sum = 0;
    const db::InitSetting* param = GetInitSetting();
    int isRare = 0;
    int rareNum = 0;
    int found = 1;
    switch (id) {
        case ITEM_RANDOM_WEAPON:
        case ITEM_RANDOM_WEAPON_EXPENSIVE:
        case ITEM_RANDOM_WEAPON_PLUS:
        case ITEM_RANDOM_WEAPON_RARE: {
            if (!GetRandomDropItemList(list, id, num, fromTreasureBox)) {
                break;
            }
            for (unsigned int i = 0; i < list.size(); i++) {
                if (IsRareItemOfMap(list[i].mId)) {
                    rareNum++;
                }
            }
            float rate = param->mDrop.mWeaponRate;
            if (id == ITEM_RANDOM_WEAPON_RARE) {
                rate *= 5.0f;
            }
            if (rate > RandomPercent()) {
                isRare = 1;
            }
            if (isRare) {
                if (rareNum > 0) {
                    for (IdWait* it = list.begin(); it != list.end();) {
                        if (!IsRareItemOfMap(it->mId)) {
                            list.erase(it);
                        } else {
                            ++it;
                        }
                    }
                }
            } else {
                for (IdWait* it = list.begin(); it != list.end();) {
                    if (IsRareItemOfMap(it->mId)) {
                        list.erase(it);
                    } else {
                        ++it;
                    }
                }
            }
            for (unsigned int i = 0; i < list.size(); i++) {
                sum += list[i].mRate;
            }
            break;
        }
        case ITEM_RANDOM_ARMOR:
        case ITEM_RANDOM_ARMOR_EXPENSIVE:
            if (GetRandomDropItemList(list, id, num, fromTreasureBox)) {
                for (unsigned int i = 0; i < list.size(); i++) {
                    sum += list[i].mRate;
                }
            }
            break;
        case ITEM_RANDOM_ITEM:
        case ITEM_RANDOM_GROWTH_ITEM: {
            if (!GetRandomDropItemList(list, id, num, fromTreasureBox)) {
                break;
            }
            for (unsigned int i = 0; i < list.size(); i++) {
                if (IsRareItemOfMap(list[i].mId)) {
                    rareNum++;
                }
            }
            float rate = param->mDrop.mItemRate;
            if (id == ITEM_RANDOM_GROWTH_ITEM) {
                rate = param->mDrop.mGrowthItemRate;
            }
            if (rate > RandomPercent()) {
                isRare = 1;
            }
            if (isRare) {
                if (rareNum > 0) {
                    for (IdWait* it = list.begin(); it != list.end();) {
                        if (!IsRareItemOfMap(it->mId)) {
                            list.erase(it);
                        } else {
                            ++it;
                        }
                    }
                }
            } else {
                for (IdWait* it = list.begin(); it != list.end();) {
                    if (IsRareItemOfMap(it->mId)) {
                        list.erase(it);
                    } else {
                        ++it;
                    }
                }
            }

            // The items of one kind share the rate of the kind.
            int kindNum[10];
            memset(kindNum, 0, sizeof(kindNum));
            for (unsigned int i = 0; i < list.size(); i++) {
                const db::Item* item = static_cast<const db::Item*>(list[i].mParam);
                if (IsRareItemOfMap(item->mId)) {
                    rareNum++;
                }
                kindNum[item->mMenuCategory]++;
            }
            int kindRate[10];
            if (id == ITEM_RANDOM_ITEM) {
                memset(kindRate, 0, sizeof(kindRate));
                for (int i = 0; i < 10; i++) {
                    if (kindNum[i] > 0) {
                        kindRate[i] = param->mDrop.mKindRates[i] * 100 / kindNum[i];
                    }
                }
            } else {
                for (int i = 0; i < 10; i++) {
                    kindRate[i] = 10;
                }
            }
            for (unsigned int i = 0; i < list.size(); i++) {
                IdWait& candidate = list[i];
                candidate.mRate = kindRate[db::GetItem(candidate.mId)->mMenuCategory];
                sum += candidate.mRate;
            }
            break;
        }
        case ITEM_MONEY:
            if (GetRandomDropItemList(list, id, num, fromTreasureBox)) {
                for (unsigned int i = 0; i < list.size(); i++) {
                    sum += list[i].mRate;
                }
            }
            break;
        default:
            found = 0;
            break;
    }

    if (found) {
        if (sum > 0) {
            int value = rand() % sum;
            for (unsigned int i = 0; i < list.size(); i++) {
                const IdWait& candidate = list[i];
                if (value < candidate.mRate) {
                    id = candidate.mId;
                    num = candidate.mNum;
                    break;
                }
                value -= candidate.mRate;
            }
        } else {
            id = ITEM_MONEY;
            num = GetRandomGold(0);
        }
    }
    if (mReplaceItems != 0 &&
        ((GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) ||
         (mUseMap != 0 && mIsMapSecondPlaythrough > 0)) &&
        (id == ITEM_GNOME_COPPER || id == ITEM_GNOME_SILVER)) {
        id = ITEM_GNOME_GOLD;
    }
    return found;
}

// The names are descriptive.
static inline void AddCandidate(Inventory::CandidateList& list, int id, short num, const void* param) {
    if (!list.full()) {
        list.push_back(Inventory::IdWait(id, num, 10, param));
    }
}

static inline void AddItemCandidate(Inventory::CandidateList& list, int id, short num) {
    AddCandidate(list, id, num, db::GetItem(id));
}

static inline void AddItemCandidate(Inventory::CandidateList& list, const db::Item* item) {
    short num = 1;
    int id = item->mId;
    if (item->mSetNum > 0) {
        num = item->mSetNum;
    }
    AddCandidate(list, id, num, item);
}

// Is it armor for the upper or the lower part of the body? The name is descriptive.
static inline int IsBodyArmor(const EquipParam* armor) {
    if (armor == 0) {
        return 0;
    }
    if (armor->mCategory != EquipParam::CATEGORY_UPPER && armor->mCategory != EquipParam::CATEGORY_LOWER) {
        return 0;
    }
    return 1;
}

// Orders of the candidates, the best one first. The names are descriptive.
struct CompareWeapon {
    bool operator()(const Inventory::IdWait& a, const Inventory::IdWait& b) const {
        const ArmsParam* weaponA = static_cast<const ArmsParam*>(a.mParam);
        const ArmsParam* weaponB = static_cast<const ArmsParam*>(b.mParam);
        if (weaponA->mListPrice != weaponB->mListPrice) {
            return weaponA->mListPrice > weaponB->mListPrice;
        }
        if (weaponA->mNumber != weaponB->mNumber) {
            return weaponA->mNumber < weaponB->mNumber;
        }
        return weaponA < weaponB;
    }
};

struct CompareArmor {
    bool operator()(const Inventory::IdWait& a, const Inventory::IdWait& b) const {
        const EquipParam* armorA = static_cast<const EquipParam*>(a.mParam);
        const EquipParam* armorB = static_cast<const EquipParam*>(b.mParam);
        if (armorA->mListPrice != armorB->mListPrice) {
            return armorA->mListPrice > armorB->mListPrice;
        }
        if (armorA->mNumber != armorB->mNumber) {
            return armorA->mNumber < armorB->mNumber;
        }
        return armorA < armorB;
    }
};

int Inventory::GetRandomDropItemList(CandidateList& list, int id, int num, int fromTreasureBox) {
    switch (id) {
        case ITEM_RANDOM_WEAPON:
        case ITEM_RANDOM_WEAPON_EXPENSIVE:
        case ITEM_RANDOM_WEAPON_PLUS:
        case ITEM_RANDOM_WEAPON_RARE: {
            int weaponNum = db::GetArmsParamNumber();
            for (int i = 0; i < weaponNum; i++) {
                const ArmsParam* weapon = db::GetArmsParamByIndex(i);
                if (!IsMapBetween(weapon->mDropMapFirst.c_str(), weapon->mDropMapLast.c_str())) {
                    continue;
                }
                if (IsRareItemOfMap(GetItemIdByWeapon(weapon)) &&
                    !(weapon->mCategory == ArmsParam::CATEGORY_SWORD && 617 <= weapon->mNumber &&
                      weapon->mNumber <= 620)) {
                    int ownedNum = GetTotalItemNum(GetItemIdByWeapon(weapon));
                    int limit = 2;
                    if (weapon->mCategory == ArmsParam::CATEGORY_SWORD && 434 <= weapon->mNumber &&
                        weapon->mNumber <= 461) {
                        limit = 1;
                    }
                    if (ownedNum >= limit && GameTask::instance_ != 0 && GameTask::instance_->mIsDungeonFinished == 0 &&
                        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) <= 0) {
                        continue;
                    }
                }
                AddCandidate(list, GetItemIdByWeapon(weapon), 1, weapon);
            }
            if (id == ITEM_RANDOM_WEAPON_PLUS) {
                int upgradeNum = 0;
                for (unsigned int i = 0; i < list.size(); i++) {
                    if (static_cast<const ArmsParam*>(list[i].mParam)->mUpgradeLevel > 0) {
                        upgradeNum++;
                    }
                }
                if (upgradeNum > 0) {
                    for (IdWait* it = list.begin(); it != list.end();) {
                        if (static_cast<const ArmsParam*>(it->mParam)->mUpgradeLevel <= 0) {
                            list.erase(it);
                        } else {
                            ++it;
                        }
                    }
                }
            }
            if (id == ITEM_RANDOM_WEAPON_EXPENSIVE) {
                // Only the better half.
                std::sort(list.begin(), list.end(), CompareWeapon());
                unsigned int removeNum = list.size() / 2;
                for (unsigned int i = 0; i < removeNum; i++) {
                    list.pop_back();
                }
            }
            if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CHEAP_TREASURE) > 0) {
                // Only the cheaper half.
                std::sort(list.begin(), list.end(), CompareWeapon());
                unsigned int removeNum = list.size() / 2;
                for (unsigned int i = 0; i < removeNum; i++) {
                    list.erase(list.begin());
                }
            }
            break;
        }
        case ITEM_RANDOM_ARMOR:
        case ITEM_RANDOM_ARMOR_EXPENSIVE: {
            int armorNum = db::GetEquipParamNumber();
            for (int i = 0; i < armorNum; i++) {
                const EquipParam* armor = db::GetEquipParamByIndex(i);
                if (IsBodyArmor(armor) && IsMapBetween(armor->mDropMapFirst.c_str(), armor->mDropMapLast.c_str())) {
                    AddCandidate(list, db::GetItemIdByArmor(armor), 1, armor);
                }
            }
            if (id == ITEM_RANDOM_ARMOR_EXPENSIVE) {
                std::sort(list.begin(), list.end(), CompareArmor());
                unsigned int removeNum = list.size() / 2;
                for (unsigned int i = 0; i < removeNum; i++) {
                    list.pop_back();
                }
            }
            if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CHEAP_TREASURE) > 0) {
                std::sort(list.begin(), list.end(), CompareArmor());
                unsigned int removeNum = list.size() / 2;
                for (unsigned int i = 0; i < removeNum; i++) {
                    list.erase(list.begin());
                }
            }
            break;
        }
        case ITEM_RANDOM_ITEM:
        case ITEM_RANDOM_GROWTH_ITEM: {
            int itemNum = db::GetItemNum();
            for (int i = 0; i < itemNum; i++) {
                const db::Item* item = db::GetItemByIndex(i);
                if (id == ITEM_RANDOM_ITEM) {
                    if (item->mMenuCategory == db::Item::CATEGORY_GROWTH ||
                        item->mMenuCategory == db::Item::CATEGORY_TRADE) {
                        continue;
                    }
                } else if (mDropDoping == 0 || item->mMenuCategory != db::Item::CATEGORY_GROWTH ||
                           item->mDoping.mKind > 7) {
                    continue;
                }
                if (IsMapBetween(item->mDropMapFirst.c_str(), item->mDropMapLast.c_str())) {
                    AddItemCandidate(list, item);
                }
            }
            break;
        }
        case ITEM_MONEY:
            if (db::GetItem(id) != 0) {
                for (int i = 0; i < 5; i++) {
                    AddItemCandidate(list, id, GetRandomGold(0));
                }
            } else {
                return 0;
            }
            break;
        default:
            if (db::GetItem(id) != 0) {
                short itemNum = num;
                AddItemCandidate(list, id, itemNum);
            } else {
                return 0;
            }
            break;
    }

    if ((id >= ITEM_RANDOM_WEAPON && id <= ITEM_RANDOM_WEAPON_PLUS) || id == ITEM_RANDOM_WEAPON_RARE) {
        if ((GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) ||
           (mUseMap != 0 && mIsMapSecondPlaythrough > 0)) {
            if (fromTreasureBox != 0 || id == ITEM_RANDOM_ITEM || id == ITEM_RANDOM_GROWTH_ITEM) {
                const db::Item* item = db::GetItem(ITEM_OUTSIDER_PARTICLE);
                if (item != 0) {
                    AddItemCandidate(list, item);
                }
            }
        }
    }
    return 1;
}

int Inventory::IsMapBetween(const char* from, const char* to) {
    if (from == 0 || *from == 0) {
        return 0;
    }
    if (to == 0 || *to == 0) {
        return 0;
    }

    MapTask* map = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentMap() : 0;
    int mapType = map != 0 ? map->GetMapType() : -1;
    int mapNo = map != 0 ? map->GetMapId() : 0;
    int subNo = map != 0 ? map->GetMapSubId() : 0;
    if (mapType == MapTask::MAP_TYPE_DUNGEON && mapNo == db::DUNGEON_ARENA) {
        if (subNo == 12) {
            subNo = 2;
        }
        if (subNo == 15) {
            subNo = 5;
        }
        if (subNo == 16) {
            subNo = 6;
        }
    }
    if (mapType != MapTask::MAP_TYPE_DUNGEON || mapNo == db::DUNGEON_TEST) {
        if (mUseMap == 0) {
            return 1;
        }
        mapType = mMapType;
        mapNo = mMapNo;
        subNo = mSubNo;
    }

    int result = 0;
    if (strcmp(from, "any") == 0) {
        result = 1;
    } else if (strncmp(from, "dg", 2) == 0) {
        int fromNo = atoi(from + 2);
        if (fromNo == mapNo) {
            if (strlen(from) >= 6) {
                int fromSubNo = atoi(from + 6);
                if (fromSubNo == subNo) {
                    result = 1;
                } else {
                    result = 0;
                }
            } else {
                result = 1;
            }
        }
    }
    if (!result) {
        if (strcmp(to, "any") == 0) {
            if (GameTask::instance_ != 0 && GameTask::instance_->IsFinishedDungeonByName(from)) {
                result = 1;
            } else if (mUseMap != 0 && strncmp(from, "dg", 2) == 0 && mMapType == MapTask::MAP_TYPE_DUNGEON) {
                const db::ChapterTable* fromTable = db::GetChapterTable(MapTask::MAP_TYPE_DUNGEON, atoi(from + 2));
                const db::ChapterTable* table = db::GetChapterTable(MapTask::MAP_TYPE_DUNGEON, mMapNo);
                result = fromTable <= table;
            }
        } else if (strncmp(from, "dg", 2) == 0 && strncmp(to, "to_dg", 5) == 0) {
            int fromNo = atoi(from + 2);
            int fromSubNo = 0;
            if (strlen(from) >= 6) {
                fromSubNo = atoi(from + 6);
            }
            int toNo = atoi(to + 5);
            int toSubNo = 0;
            if (strlen(to) >= 9) {
                toSubNo = atoi(to + 9);
            }
            int isInside = 0;
            for (int i = 0; i < db::GetChapterTableSize(); i++) {
                const db::ChapterTable* table = db::GetChapterTableByIndex(i);
                if (table->mMapType == MapTask::MAP_TYPE_DUNGEON && table->mMapNo == fromNo &&
                    (fromSubNo <= 0 || table->mSubNo == fromSubNo)) {
                    isInside = 1;
                    continue;
                }
                if (isInside && table->mMapType == mapType && table->mMapNo == mapNo &&
                    (table->mSubNo <= 0 || table->mSubNo == subNo)) {
                    result = 1;
                    break;
                }
                if (table->mMapType == MapTask::MAP_TYPE_DUNGEON && table->mMapNo == toNo &&
                    (toSubNo <= 0 || table->mSubNo == toSubNo)) {
                    break;
                }
            }
        } else if (strncmp(to, "dg", 2) == 0) {
            int toNo = atoi(to + 2);
            if (toNo == mapNo) {
                if (strlen(to) >= 6) {
                    int toSubNo = atoi(to + 6);
                    if (toSubNo == subNo) {
                        result = 1;
                    } else {
                        result = 0;
                    }
                } else {
                    result = 1;
                }
            }
        }
    }
    return result;
}

int Inventory::GetWeaponRate(int id) const {
    int rate = 100;
    if (db::IsWeaponItemId(id)) {
        const ArmsParam* weapon = db::GetWeaponByItemId(id);
        if ((GetItemFlags(id) & 1) == 1) {
            rate = sWeaponRateFlag1[weapon->mRank];
        } else {
            rate = sWeaponRate[weapon->mRank];
        }
        if (GameTask::instance_ != 0) {
            if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_APPRAISAL) == 1) {
                rate = 0;
            } else if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_APPRAISAL) >= 2) {
                rate = 100;
            }
        }
    }
    return rate;
}

unsigned int Inventory::GetTreasureBoxItemPatternFlag() const {
    unsigned int flags = 0;
    if ((GameTask::instance_ != 0 && GameTask::instance_->mIsDungeonFinished != 0) ||
        (mUseMap != 0 && mIsMapFinished != 0)) {
        flags |= (db::TreasureBoxParam::FLAG_MORE_MATERIAL | db::TreasureBoxParam::FLAG_MORE_MONEY);
    }
    return flags;
}

void Inventory::UseDoping(const db::Item* item, int no) {
    if (PlayerManager::instance_ == 0) {
        return;
    }
    int type = item->mDoping.mKind;
    int isSkill = 8 <= type && type <= 10;
    int kind = -1;
    if (type == db::itm::DOPING_TYPE_ARROW_DAMAGE) {
        kind = type;
    } else if (!isSkill) {
        kind = type;
    } else {
        switch (type) {
            case db::itm::DOPING_TYPE_SKILL_GATHERING:
                kind = db::SKILL_GROWTH_GATHERING;
                break;
            case db::itm::DOPING_TYPE_SKILL_HASTE:
                kind = db::SKILL_GROWTH_ACCELERATE;
                break;
        }
    }
    PlayerTask* player = PlayerManager::instance_->GetPlayerByType(no);
    CharaStatus* status = player != 0 ? player->GetStatus() : &mStatus[no];
    status->ApplyDoping(item, kind);
    status->CalcBaseParam();
    if (GameTask::instance_ == 0 || !GameTask::instance_->IsBattle()) {
        status->ResetHpMp();
    }
}

void Inventory::CalcReward(int& baseExp, int& bonusExp, int level, int starNum, int base, float rate) {
    if (GameTask::instance_ != 0 && !GameTask::instance_->IsRevisitedDungeon()) {
        level -= GameTask::instance_->GetDungeonLevel(false);
        level = MAX(1, level);
    }
    if (1.0f < rate && rate <= 3.5f && GameTask::instance_ != 0) {
        int gameLevel = GameTask::instance_->GetAdditionalLevel();
        if (level > gameLevel) {
            rate = MAX(1.1f, rate + (gameLevel - level));
        }
    }
    baseExp = 60.0f * (float)pow((float)MIN(69, MAX(1, level - 1)), 1.8f) / 10.0f;
    baseExp += base;
    bonusExp = 0.25f * (baseExp * starNum);
    baseExp *= rate;
    bonusExp *= rate;
    baseExp = MIN(baseExp, REWARD_MAX);
    bonusExp = MIN(bonusExp, REWARD_MAX);
}

void Inventory::AdjustReward(int& baseExp, int& bonusExp, int playerLevel, int level) {
    if (Config::instance_->mPlayer.mLevelCorrection == 0) {
        return;
    }
    if (playerLevel <= level) {
        if (Config::instance_->mCurrentLevel == Config::LEVEL_VERY_HARD) {
            baseExp *= MAX(1.0f, MIN(3.0f, 0.1f * (level - playerLevel)));
            bonusExp *= MAX(1.0f, MIN(3.0f, 0.1f * (level - playerLevel)));
        } else {
            baseExp *= MAX(0.1f, MIN(100.0f, 0.75f * (level - playerLevel) + 1.0f));
            bonusExp *= MAX(0.1f, MIN(100.0f, 0.75f * (level - playerLevel) + 1.0f));
        }
    } else {
        int isReduced = GameTask::instance_ != 0 ? GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_FIXED_EXP) == 0 : 1;
        if (isReduced || playerLevel - level > 10) {
            baseExp *= MAX(0.05f, MIN(100.0f, 0.18f * (level - playerLevel) + 1.0f));
            bonusExp *= MAX(0.05f, MIN(100.0f, 0.18f * (level - playerLevel) + 1.0f));
        }
    }
    baseExp = MAX(1, MIN(baseExp, REWARD_MAX));
    bonusExp = MAX(0, MIN(bonusExp, REWARD_MAX - baseExp));
}

void Inventory::AddExp(CharaTask* attacker, int level, int starNum, int base, float rate) {
    if (MP::Manager2::instance_ == 0) {
        int baseExp = 0;
        int bonusExp = 0;
        CalcReward(baseExp, bonusExp, level, starNum, base, rate);
        mExpParam.mBase += baseExp;
        mExpParam.mBonus += bonusExp;
        if (Config::instance_->GetPlayerConfig().mAddExpImmediately != 0) {
            GiveExp(attacker, level);
        }
    }
}

// Orders the members by the number of the player character, all others at the end. The name is descriptive.
struct CompareMember {
    bool operator()(const Inventory::CharaExpData& a, const Inventory::CharaExpData& b) const {
        int typeA = db::GetPlayerTypeFromCharaId(a.mPlayer->GetCharaId());
        int typeB = db::GetPlayerTypeFromCharaId(b.mPlayer->GetCharaId());
        if (typeA < 0 && typeB >= 0) {
            return false;
        }
        if (typeA >= 0 && typeB < 0) {
            return true;
        }
        if (typeA < 0 && typeB < 0) {
            return a.mPlayer->GetCharaId() < b.mPlayer->GetCharaId();
        }
        return typeA < typeB;
    }
};

void Inventory::GiveExp(const CharaTask* attacker, int level) {
    atn::static_vector<CharaExpData, 8> members;
    members.clear();
    CharaExpData member;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (player->IsRunning() && !player->IsUntargetable() && player->GetAiNo() != 0 && player->IsMainChara() &&
            !members.full()) {
            member.mPlayer = player;
            members.push_back(member);
        }
    }

    int first = mExpParam.mBase;
    int second = mExpParam.mBonus;
    unsigned int i = 0;
    if (!members.empty()) {
        for (; i < members.size(); i++) {
            members[i].mBaseExp = first;
            members[i].mBonusExp = second;
            if (Config::instance_->mPlayer.mExpKillBounus != 0 && members[i].mPlayer == attacker) {
                members[i].mBaseExp = 1.2f * members[i].mBaseExp;
                members[i].mBonusExp = 1.2f * members[i].mBonusExp;
            }
        }
    }

    int gameLevel = GameTask::instance_->GetAdditionalLevel();
    if (level > gameLevel && Config::instance_->mCurrentLevel == Config::LEVEL_VERY_HARD) {
        gameLevel = level;
    }
    for (unsigned int i = 0; i < members.size(); i++) {
        AdjustReward(members[i].mBaseExp, members[i].mBonusExp, members[i].mPlayer->GetStatus()->mNakedParam.mLv,
                     gameLevel);
        members[i].mExp = members[i].mBaseExp + members[i].mBonusExp;
        members[i].mLevelUpNum = members[i].mPlayer->GetStatus()->AddExp(members[i].mExp, &members[i].mGrowth);
    }

    unsigned int memberNum = mMemberExps.size();
    for (unsigned int i = 0; i < members.size(); i++) {
        CharaExpData* total = 0;
        for (unsigned int j = 0; j < mMemberExps.size(); j++) {
            if (mMemberExps[j].mPlayer == members[i].mPlayer) {
                total = &mMemberExps[j];
                break;
            }
        }
        if (total == 0 && !mMemberExps.full()) {
            CharaExpData newMember;
            newMember.mPlayer = members[i].mPlayer;
            mMemberExps.push_back(newMember);
            total = &mMemberExps[mMemberExps.size() - 1];
        }
        if (total != 0) {
            total->mBaseExp += members[i].mBaseExp;
            total->mBonusExp += members[i].mBonusExp;
            total->mExp += members[i].mExp;
            total->mLevelUpNum += members[i].mLevelUpNum;
            total->mGrowth += members[i].mGrowth;
        }
    }
    if (memberNum != mMemberExps.size()) {
        std::sort(mMemberExps.begin(), mMemberExps.end(), CompareMember());
    }
    mGivenExp.mBase += mExpParam.mBase;
    mGivenExp.mBonus += mExpParam.mBonus;
    mExpParam.mBase = 0;
    mExpParam.mBonus = 0;
}

void Inventory::ClearMemberExps() {
    mMemberExps.clear();
}

CostumeEditParam* Inventory::GetProtectorEditParam(int index) {
    if (index < 0 || 28 <= index) {
        return 0;
    }
    return &mCostumeEditParams[index].mParam;
}

void Inventory::EquipProtector(int slot, int number, int colorNo, int charaId) {
    int no = db::GetPlayerTypeFromCharaId(charaId);
    if (0 <= no && no < PARTY_MAX) {
        EquipProtectorByPlayerType(slot, number, colorNo, no);
    }
}

void Inventory::EquipProtectorByPlayerType(int slot, int number, int colorNo, int playerType) {
    mEquipInfos[playerType].mArmor[slot].mNumber = number;
    mEquipInfos[playerType].mArmor[slot].mColorNo = playerType * 4 + slot;
}

void Inventory::EquipWeapon(int slot, int number, int color, int charaId) {
    int no = db::GetPlayerTypeFromCharaId(charaId);
    if (0 <= no && no < PARTY_MAX) {
        EquipWeaponByPlayerType(slot, number, color, no);
    }
}

void Inventory::EquipWeaponByPlayerType(int slot, int number, int color, int playerType) {
    mEquipInfos[playerType].mWeapon[slot].mNumber = number;
    mEquipInfos[playerType].mWeapon[slot].mColorNo = color;
}

int Inventory::GetEquipProtectorColor(int slot, int charaId) const {
    int no = db::GetPlayerTypeFromCharaId(charaId);
    if (no < 0 || no > PARTY_MAX - 1) {
        return -1;
    }
    return mEquipInfos[no].mArmor[slot].mColorNo;
}

int Inventory::GetEquipProtector(int slot, int charaId) {
    int no = db::GetPlayerTypeFromCharaId(charaId);
    if (no < 0 || no > PARTY_MAX - 1) {
        return -1;
    }
    if (Config::instance_->mUseDefaultProtector != 0) {
        switch (no) {
            case db::PLAYER_TYPE_ELZA:
                return 0;
            case db::PLAYER_TYPE_QUARK:
                return 20;
            case db::PLAYER_TYPE_SEIREN:
                return 40;
            case db::PLAYER_TYPE_YURIS:
                return 60;
            case db::PLAYER_TYPE_MANAMIA:
                return 80;
            case db::PLAYER_TYPE_JACKAL:
                return 100;
            case db::PLAYER_TYPE_KANAN:
                return 120;
        }
    } else if (Config::instance_->mRandomEquip != 0 && slot == 2) {
        // Random armor.
        int upper = rand() % 8 * 20 + rand() % 10;
        int lower = rand() % 8 * 20 + rand() % 10;
        mEquipInfos[no].mArmor[EquipParam::CATEGORY_UPPER].mNumber = upper;
        mEquipInfos[no].mArmor[EquipParam::CATEGORY_LOWER].mNumber = lower;
        mEquipInfos[no].mArmor[EquipParam::CATEGORY_UPPER_2].mNumber = upper;
        mEquipInfos[no].mArmor[EquipParam::CATEGORY_LOWER_2].mNumber = upper;  // BUG: lower was meant
    }
    return mEquipInfos[no].mArmor[slot].mNumber;
}

int Inventory::GetEquipWeapon(int slot, int charaId) const {
    int no = db::GetPlayerTypeFromCharaId(charaId);
    if (no < 0 || no > PARTY_MAX - 1) {
        return -1;
    }
    return mEquipInfos[no].mWeapon[slot].mNumber;
}

void Inventory::AddUnappraisedWeapon(const int& id) {
    const db::Item* item = db::GetItem(id);
    if (item != 0 && item->mMenuCategory == db::Item::CATEGORY_WEAPON && !mUnappraisedItems.full()) {
        mUnappraisedItems.push_back(id);
    }
}

void Inventory::RemoveUnappraisedItem(int index) {
    if (index < 0 || index >= (int)mUnappraisedItems.size()) {
        return;
    }
    mUnappraisedItems.erase(mUnappraisedItems.begin() + index);
}

void Inventory::ClearUnappraisedItems() {
    mUnappraisedItems.clear();
}

int Inventory::GetUnappraisedItemId(int index) const {
    if (index < 0 || index >= (int)mUnappraisedItems.size()) {
        return -1;
    }
    return mUnappraisedItems[index];
}

int Inventory::GetUnappraisedItem(int index) const {
    if (index < 0 || index >= (int)mUnappraisedItems.size()) {
        return -1;
    }
    return mUnappraisedItems[index];
}

int Inventory::GetAppraiseNum() {
    return mUnappraisedItems.size();
}

void Inventory::FinishAppraise(int index) {
    if (index < 0 || index >= (int)mUnappraisedItems.size()) {
        return;
    }
    int itemIndex = GetItemIndex(mUnappraisedItems[index]);
    if (itemIndex < 0 || ITEM_MAX <= itemIndex) {
        return;
    }
    AddItem(mUnappraisedItems[index], 1, 1, 0, 0, 1, 1);
    itemIndex = GetItemIndex(mUnappraisedItems[index]);
    if (0 <= itemIndex && itemIndex < ITEM_MAX) {
        mItems[itemIndex].mFlags = 1;
    }
    mUnappraisedItems.erase(mUnappraisedItems.begin() + index);
}

void Inventory::AddMoney(int money) {
    mMoney += money;
    if (mMoney < 0) {
        mMoney = 0;
    } else if (mMoney > MONEY_MAX) {
        mMoney = MONEY_MAX;
    }
}

void Inventory::SubMoney(int money) {
    mMoney -= money;
    if (mMoney < 0) {
        mMoney = 0;
    } else if (mMoney > MONEY_MAX) {
        mMoney = MONEY_MAX;
    }
}

void Inventory::SetMoney(int money) {
    mMoney = money;
    if (mMoney < 0) {
        mMoney = 0;
    } else if (mMoney > MONEY_MAX) {
        mMoney = MONEY_MAX;
    }
}
