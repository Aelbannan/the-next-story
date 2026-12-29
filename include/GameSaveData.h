#pragma once
#ifndef GAMESAVEDATA_H
#define GAMESAVEDATA_H

#include <string.h>

#include "CharaStatus.h"
#include "CharaTask.h"
#include "GlobalFlag.h"
#include "Inventory.h"
#include "SetConfig.h"
#include "atn/Vector3.h"

namespace MP {
struct EquipData;
struct WeaponData;
}  // namespace MP

// The records of GameSaveData. LastWorld_tools.rso has these seven classes and their nested types; they are assigned
// by elimination, the members have descriptive names.
//
// The map, the flags and the characters of the scene, sizeof 0x4F58.
struct GameSceneSaveData {
    // sizeof 8.
    struct CharaLoadInfo {
        int mId;                  // +0x00, number of the character in the scene
        unsigned char mType;      // +0x04, CharaTask::TYPE_
        unsigned char mHasTextures;   // +0x05, CharaTask::mTexturesLoaded
        unsigned char mUnk06[2];  // +0x06, never used
    };

    // The map of the saved game, sizeof 8; the header has a copy (0x803BE8C0).
    struct MapInfo {
        unsigned char mType;   // +0x00
        unsigned char mSubId;  // +0x01
        unsigned short mId;    // +0x02
        int mUnk04;            // +0x04, never used
    };

    enum { GLOBAL_FLAG_NUM = 0x1000, LOCAL_FLAG_NUM = 0x100, EVENT_MAX = 0x80, CHARA_MAX = 0x100, PARTS_NUM = 0x40 };

    // Part of the map that a script has changed, copy of GameEventScript::MapPartsInfo. sizeof 8.
    struct MapPartsInfo {
        unsigned int mName;   // +0x00, checksum of the name, 0 if the entry is free
        unsigned int mFlags;  // +0x04
    };

    GameSceneSaveData() : mChapterNo(0), mEventNum(0) {
        memset(mGlobalFlag, 0, sizeof(mGlobalFlag));
        memset(mLocalFlag, 0, sizeof(mLocalFlag));
    }

    void Save();       // 0x803B9804, name descriptive: saves the flags, the map and the characters in it
    void LoadFlags();  // 0x803B9C98, name descriptive: loads the chapter and the global flags
    void LoadMap();    // 0x803B9D78, name descriptive: loads the local flags, the events and the parts of the map
    const CharaLoadInfo* FindCharaLoadInfo(int type, int id) const;  // 0x803BA0CC, name descriptive: 0 if there is none
    void InitNewGame(int type);  // 0x803BA120, name descriptive: type 2: only keeps what a new game takes over

    int mChapterNo;                         // +0x0000
    int mGlobalFlag[GLOBAL_FLAG_NUM];       // +0x0004
    int mLocalFlag[LOCAL_FLAG_NUM];         // +0x4004
    unsigned short mEvents[EVENT_MAX];      // +0x4404, numbers of the pages that were run
    unsigned short mEventNum;               // +0x4504
    CharaLoadInfo mCharas[CHARA_MAX];       // +0x4508
    unsigned short mCharaNum;               // +0x4D08
    MapInfo mMapInfo;                       // +0x4D0C
    unsigned int mPlayerId;                 // +0x4D14, CharaTask::mScriptID of the first player, -1 for none
    MapPartsInfo mMapParts[PARTS_NUM];      // +0x4D18
    unsigned char mUnk4F18[0x40];           // +0x4F18, never used
};

// The players of the scene, sizeof 0x440.
struct PlayerSaveData {
    enum { PLAYER_MAX = 16 };
    enum {
        FLAG_VALID = 1,
        FLAG_DEAD = 2,       // CharaStatus::COND_DEAD
        FLAG_HIDE = 4,       // hides at a wall
        FLAG_UNTARGETABLE = 8,       // CharaTask::CHARA_FLAG_UNTARGETABLE
        FLAG_POINT_MOVE = 0x10
    };
    // sizeof 0x44.
    struct Info {
        Info() : mFlags(0) {}

        bool IsValid() const { return (mFlags & FLAG_VALID) == FLAG_VALID; }
        bool IsChara(const CharaTask* chara) const { return mId == chara->mScriptID; }

        unsigned short mFlags;       // +0x00
        unsigned char mBattleMode;   // +0x02, CharaAIData::mBattleMode
        signed char mArms;           // +0x03, index of the weapon, negative for none
        int mId;                     // +0x04, CharaTask::mScriptID
        atn::Vector3 mPosition;      // +0x08
        atn::Vector3 mRotation;      // +0x14
        int mAreaID;                 // +0x20, CharaAIData::mAreaID
        unsigned short mMoveType;    // +0x24, CharaPointMove::mDestKind
        unsigned short mMoveFlags;   // +0x26, CharaPointMove::mFlags
        int mMoveId;                 // +0x28, point or character to go to
        int mMoveDistance;           // +0x2C
        unsigned char mUnk30[0x14];  // +0x30, never used
    };

    void Save();  // 0x803BA408, name descriptive: saves them
    void Load();  // 0x803BA620, name descriptive: loads them
    void Clear() {
        for (int i = 0; i < PLAYER_MAX; i++) {
            mPlayers[i].mFlags = 0;
        }
    }
    void InitNewGame(int type) {
        if (type == 2) {
            Clear();
        }
    }

    Info mPlayers[PLAYER_MAX];  // +0x00
};

// State of the party, sizeof 0xFC4, constructor 0x803BAA90. GameTask has another one.
struct PlayerStatusSaveData {
    PlayerStatusSaveData();  // 0x803BAA90

    void Save();  // 0x803BAAE0, name descriptive: saves the members
    void LoadSceneMembers();  // 0x803BAD6C, name descriptive: loads the ones that are in the scene
    // 0x803BAE54, name descriptive: is an armor hidden, and its effect; false if the character is no member
    bool GetEquipData(MP::EquipData& data, int charaId, int slot) const;
    // Loads the members, inlined in GameSaveData::LoadCommon. The name is descriptive.
    void Load() const {
        if (Inventory::instance_ != 0) {
            for (unsigned int i = 0; i < Inventory::PARTY_MAX; i++) {
                if ((mSavedMembers & (1 << i)) == 1 << i) {
                    Inventory::instance_->GetPlayerStatusInfo(i).Copy(mStatus[i]);
                    Inventory::instance_->GetPlayerStatusInfo(i).SetOwner(0);
                    Inventory::instance_->GetPlayerStatusInfo(i).ClearBuffSPs();
                }
            }
        }
    }
    // 0x804D6114, weak, the name is descriptive.
    CharaStatusBase* GetStatus(int index) {
        if ((mSavedMembers & (1U << index)) == 1U << index) {
            return &mStatus[index];
        }
        return 0;
    }
    // The third member starts again with the level of the first. The name is descriptive.
    void InitNewGame(int type) {
        if (type == 2) {
            mStatus[2].mGrowth.mLv = mStatus[0].mGrowth.mLv;
            mStatus[2].mNakedParam.mLv = mStatus[0].mNakedParam.mLv;
            mStatus[2].mBaseParam.mLv = mStatus[0].mBaseParam.mLv;
            mStatus[2].mTension = 1.0f;
        }
    }

    CharaStatusBase mStatus[7];  // +0x000, see CharaStatus.h
    unsigned int mSavedMembers;  // +0xFC0, one bit for each member that is saved
};

// The enemies of the scene, sizeof 0xB00.
struct EnemySaveData {
    enum { ENEMY_MAX = 64 };
    enum {
        FLAG_VALID = 1,
        FLAG_DEAD = 2,
        FLAG_HIDE = 4,
        FLAG_UNTARGETABLE = 8,
        FLAG_TEXTURES_LOADED = 0x10,  // sets CharaTask::mTexturesLoaded
        FLAG_TEXTURES_RELEASED = 0x20,  // sets CharaTask::mReleaseTextures
        FLAG_DEAD_DONE = 0x40   // sets CharaTask::mDeadDone
    };
    // sizeof 0x2C.
    struct Info {
        Info() : mFlags(0) {}

        unsigned short mFlags;       // +0x00
        unsigned char mBattleMode;   // +0x02, CharaAIData::mBattleMode
        unsigned char mArms;         // +0x03, index of the weapon
        int mId;                     // +0x04, CharaTask::mScriptID
        int mAreaID;                 // +0x08, CharaAIData::mAreaID
        unsigned char mUnk0C[0x20];  // +0x0C, never used
    };

    void Save();  // 0x803BAEF8, name descriptive: saves them
    void Load();  // 0x803BB0E0, name descriptive: loads them
    void Clear() {
        for (int i = 0; i < ENEMY_MAX; i++) {
            mEnemies[i].mFlags = 0;
        }
    }
    void InitNewGame(int type) {
        if (type == 2) {
            Clear();
        }
    }

    Info mEnemies[ENEMY_MAX];  // +0x00
};

// The gimmicks of the scene, sizeof 0x3000.
struct GimmickSaveData {
    enum { GIMMICK_MAX = 512 };
    enum { FLAG_VALID = 1 };
    // sizeof 0x18.
    struct Info {
        Info() : mFlags(0) {}

        int mId;                     // +0x00
        unsigned short mNo;          // +0x04
        unsigned char mFlags;        // +0x06
        unsigned char mState;        // +0x07
        unsigned char mUnk08[0x10];  // +0x08, never used
    };

    void Save();  // 0x803BB248, name descriptive: saves the kinds that keep their state
    void Clear() {
        for (int i = 0; i < GIMMICK_MAX; i++) {
            mGimmicks[i].mFlags = 0;
        }
    }
    void InitNewGame(int type) {
        if (type == 2) {
            Clear();
        }
    }
    void Load();

    Info mGimmicks[GIMMICK_MAX];  // +0x00
};

// Items and equipment, sizeof 0x9548, saved by InventorySaveData::Save.
struct InventorySaveData {
    enum { ITEM_MAX = 0x600, OLD_ITEM_MAX = 0x400, OLD_ITEM2_MAX = 0x100, UNIT = 1000000 };

    void Save();               // 0x803BB584, name descriptive: saves the inventory
    void Load();               // 0x803BC2D4, name descriptive
    // 0x803BD0FC (name descriptive), 0x803BD22C: an armor and a weapon of a member; false if the character is no member
    bool GetEquipData(MP::EquipData& data, int charaId, int slot) const;
    bool GetWeaponData(MP::WeaponData& data, int charaId, int slot) const;  // 0x803BD22C, name descriptive
    int AddItem(int itemId, int num);      // 0x803BD2B0, name descriptive: adds an item, 0 if there is no room
    // 0x803BD49C, name descriptive: number of an item with all its upgrades and the equipped ones
    int GetItemNumAll(int itemId) const;
    // 0x803BD6C0, name descriptive: type 2: takes the items away that a new game does not have
    void InitNewGame(int type);

    int mMoney;                                  // +0x0000
    CostumeEditParamEx mSavedColors[16];          // +0x0004
    Inventory::ItemStruct16_old mOldItems2[OLD_ITEM2_MAX];  // +0x0404, items 0x400 to 0x4FF before version 10
    CostumeEditParamEx mColors[7];                // +0x1004
    CostumeEditParamSet mCostumeEditParams[28];  // +0x11C4
    union {
        Inventory::ItemStruct16 mItems[ITEM_MAX];  // +0x60F4
        Inventory::ItemStruct16_old mOldItems[OLD_ITEM_MAX];  // before version 10
    };
    PlayerEquipInfo mEquipInfos[7];         // +0x90F4
    unsigned short mUnappraisedItems[0x100];   // +0x92B4, ids of the unappraised weapons, minus 100000
    signed char mPlayerOrder[Inventory::PLAYER_ORDER_MAX];  // +0x94B4, Inventory::mPlayerOrder
    signed char mPlayerOrderNum;            // +0x94C6, Inventory::mPlayerOrderNum
    int mPlayTime;                          // +0x94C8, GameTask::mPlayTime
    unsigned char mUnk94CC[0x7C];           // +0x94CC, never used
};

// The settings of the player, sizeof 0xFC.
struct ConfigSaveData {
    enum { MAGIC = 0xDEADBEEF, FLAG_ALWAYS_BIRDVIEW = 1 };

    ConfigSaveData() { memset(mUnk8C, 0, sizeof(mUnk8C)); }

    void Load();  // 0x803BD79C, name descriptive: loads them
    void Save();
    void InitNewGame(int type) {
        if (type == 2) {
            mEventUI.mEventSkipType = SetConfig::EventUIConfig::EVENT_SKIP_NORMAL;
            mEventUI.mEventCameraControl = 1;
        }
    }

    unsigned int mMagic;                      // +0x00
    unsigned int mFlags;                      // +0x04
    SetConfig::ControllerConfig mController;  // +0x08
    SetConfig::CameraConfig mCamera;          // +0x24
    SetConfig::BattleUIConfig mBattleUI;      // +0x3C
    SetConfig::EventUIConfig mEventUI;        // +0x5C
    SetConfig::SoundConfig mSound;            // +0x78
    int mBrightness;                          // +0x88
    unsigned char mUnk8C[0x70];               // +0x8C, never read
};

// Save data that is loaded at the start. The name is from LastWorld_tools.rso, sizeof 0x134A8 (memcpy 0x80365D14).
// The inline destructor in GameTask::SetTask shows two classes; the RSO has __dt__17InventorySaveDataFv.
struct GameSaveData {
    GameSaveData();  // 0x803BDB60

    void Save();               // 0x803BDEE4, name descriptive: saves the game
    // 0x803BE550, name descriptive: sets the checksum. The game takes the version of the save data that is loaded; it
    // must be that of the header that goes with this.
    void SetCrc(int version);
    void LoadCommon();         // 0x803BE590, name descriptive: loads what does not depend on the scene
    void LoadMap();      // 0x803BE670, name descriptive: loads the state of the map
    void LoadCharas();   // 0x803BE6B8, name descriptive: loads the characters and the gimmicks
    void Swap();               // 0x803BE850, name in LastWorld_tools.rso, likely this one: empty
    int IsBroken() const;      // 0x803BE854, name descriptive: is the checksum wrong; 0 before version 12

    // Checksum of everything before mCrc, in the file. The version is that of the header.
    unsigned int CalcCrc(int version) const;

    PlayerStatusSaveData* GetStatusInfo() { return &mStatusInfo; }        // 0x804D6140, weak, the name is descriptive
    InventorySaveData* GetInventoryInfo() { return &mInventoryInfo; }  // inlined in 0x804E46E4

    // Inlined in GameSaveData::Save, the name is descriptive.
    void InitNewGame(int type) {
        mMap.InitNewGame(type);
        mPlayerInfo.InitNewGame(type);
        mStatusInfo.InitNewGame(type);
        mEnemyInfo.InitNewGame(type);
        mGimmickInfo.InitNewGame(type);
        mInventoryInfo.InitNewGame(type);
        mConfigInfo.InitNewGame(type);
    }

    int mIsSaved;                    // +0x0000, 1 when the game was saved
    GameSceneSaveData mMap;                    // +0x0004
    PlayerSaveData mPlayerInfo;             // +0x4F5C
    PlayerStatusSaveData mStatusInfo;             // +0x539C
    EnemySaveData mEnemyInfo;              // +0x6360
    GimmickSaveData mGimmickInfo;            // +0x6E60
    InventorySaveData mInventoryInfo;          // +0x9E60
    ConfigSaveData mConfigInfo;            // +0x133A8
    unsigned int mCrc;               // +0x134A4
};

#endif  // GAMESAVEDATA_H
