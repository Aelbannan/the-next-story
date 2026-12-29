#pragma once
#ifndef DB_INITSETTING_H
#define DB_INITSETTING_H

namespace db {

// Contents of /boot/init_setting.csv, sizeof 0x434. The names are descriptive; those of the blocks come from the file.
struct InitSetting {
    struct ItemEntry {
        ItemEntry() : mId(0), mNum(0) {}

        int mId;   // +0x00
        int mNum;  // +0x04
    };

    struct EquipEntry {
        EquipEntry() : mKind(-1), mNo(-1), mNum(0) {}

        int mKind;  // +0x00, -1 if unknown
        int mNo;    // +0x04
        int mNum;   // +0x08
    };

    struct Drop {
        Drop() : mWeaponRate(5.0f), mItemRate(5.0f), mGrowthItemRate(5.0f) {
            for (int i = 0; i < 10; i++) {
                mKindRates[i] = 10;
            }
        }

        int mKindRates[10];     // +0x00, "DropItem", by db::Item::mMenuCategory
        float mWeaponRate;      // +0x28, "DropItemRare", in percent: chance of a rare weapon
        float mItemRate;        // +0x2C, of a rare item
        float mGrowthItemRate;  // +0x30, of a rare one for ITEM_RANDOM_GROWTH_ITEM
    };

    ItemEntry mItems[32];        // +0x000, "Item"
    Drop mDrop;                  // +0x100
    EquipEntry mProtectors[32];  // +0x134, "Protector"
    EquipEntry mWeapons[32];     // +0x2B4, "Weapon"
};

}  // namespace db

void LoadInitSetting();  // 0x80210244, name descriptive: reads the file
const db::InitSetting* GetInitSetting();  // 0x80210AC4, name descriptive

#endif  // DB_INITSETTING_H
