#include "db/EquipParam.h"

#include <boost/tokenizer.hpp>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "GameTask.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/EquipNames.h"

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

// Reads /boot/weapon_param.csv (0x80204E54) and its texts (0x8020689C). The file name is descriptive.

static const char* const sFileName = "/boot/weapon_param.csv";
static const char* const sTextFileName = "/boot/weapon_param_text_xx.u16";
static const char* const sWeaponKinds[] = {
    "", "DAGGER", "SWORD", "S.SWORD", "G.SWORD", "AXE", "HAMMER", "X-BOLT",
};

static ArmsParam* sWeapons;
static wchar_t* sWeaponText;
static int sWeaponNum;
static db::WeaponEffect* sWeaponEffects;
static unsigned int sWeaponEffectNum;

enum {
    // Item ids are 100000 + 1000000 * (number / 1000) + 1000 * category + number % 1000.
    WEAPON_ITEM_ID = 100000,
    // The last entries of the table are kept free for weapons made while the game runs.
    NUM_FREE_WEAPONS = 0x80
};

// The names of the following three functions are descriptive.
static inline void ParseWeaponName(const char* name, int& category, int& number) {
    if (name != 0 && strlen(name) > 2) {
        if (strncmp(name, "ws", 2) == 0) {
            category = 0;
        } else if (strncmp(name, "wg", 2) == 0) {
            category = 1;
        } else {
            category = 2;
        }
        number = atoi(name + 2);
    }
}

static inline int FindWeaponKind(const char* name) {
    for (int i = 0; i < 8; i++) {
        if (strcmp(name, sWeaponKinds[i]) == 0) {
            return i;
        }
    }
    return 0;
}

static inline int FindWeaponRank(const char* name) {
    for (int i = 0; i < 5; i++) {
        if (strcmp(name, sWeaponRanks[i]) == 0) {
            return i;
        }
    }
    return 0;
}

void LoadArmsParam() {
    int size = 0;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::Csv csv(data, size);
    int num = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") == 0) {
            num++;
        }
    }
    num += NUM_FREE_WEAPONS;
    sWeapons = new (MEMORY_TAG_3, "", "", 0) ArmsParam[num];
    sWeaponNum = num;

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") != 0) {
            continue;
        }
        ArmsParam& weapon = sWeapons[index];
        ParseWeaponName(csv.GetNextCell(), weapon.mCategory, weapon.mNumber);
        csv.GetNextCell();
        csv.GetNextCell();
        weapon.mFileName = csv.GetNextCell();
        weapon.mSubType = atoi(csv.GetNextCell());
        weapon.mAtk = atn::atof(csv.GetNextCell());
        weapon.mMAtk = atn::atof(csv.GetNextCell());
        weapon.mDef = atn::atof(csv.GetNextCell());
        weapon.mMDef = atn::atof(csv.GetNextCell());
        weapon.mGuardDefRate = atn::atof(csv.GetNextCell());
        weapon.mGuardMDefRate = atn::atof(csv.GetNextCell());
        weapon.mRange = atn::atof(csv.GetNextCell());
        weapon.mSpread = atn::atof(csv.GetNextCell());
        weapon.mShotMax = atoi(csv.GetNextCell());
        weapon.mReloadTime = atoi(csv.GetNextCell());
        weapon.mCriticalRate = atn::atof(csv.GetNextCell());
        weapon.mPhysicalAvoidRate = atn::atof(csv.GetNextCell());
        weapon.mKnockBackPower = atoi(csv.GetNextCell());
        weapon.mKnockBackResist = atoi(csv.GetNextCell());

        std::string text(csv.GetNextCell());
        Tokenizer tokens(text, boost::char_separator<char>(":"));
        int count = 0;
        for (Tokenizer::iterator it = tokens.begin(); it != tokens.end() && count < 7; it++) {
            weapon.mAttributes[count] = atn::atof(it->c_str());
            count++;
        }

        csv.GetNextCell();
        csv.GetNextCell();
        csv.GetNextCell();
        csv.GetNextCell();
        weapon.mSkillIds[0] = atoi(csv.GetNextCell());
        weapon.mSkillIds[1] = atoi(csv.GetNextCell());
        weapon.mSkillIds[2] = atoi(csv.GetNextCell());
        weapon.mKind = FindWeaponKind(csv.GetNextCell());

        const char* user = csv.GetNextCell();
        if (*user == 0) {
            weapon.mUserFlags = ArmsParam::USER_GROUP_ELZA_QUARK | ArmsParam::USER_GROUP_KANAN_YURIS |
                                ArmsParam::USER_GROUP_MANAMIA | ArmsParam::USER_GROUP_JACKAL |
                                ArmsParam::USER_GROUP_SEIREN;
        }
        if (strcmp(user, "elza") == 0) {
            weapon.mUserFlags = ArmsParam::USER_ELZA;
        } else if (strcmp(user, "yuris") == 0) {
            weapon.mUserFlags = ArmsParam::USER_YURIS;
        } else if (strcmp(user, "kanan") == 0) {
            weapon.mUserFlags = ArmsParam::USER_KANAN;
        } else if (strcmp(user, "quark") == 0) {
            weapon.mUserFlags = ArmsParam::USER_QUARK;
        } else if (strcmp(user, "seiren") == 0) {
            weapon.mUserFlags = ArmsParam::USER_SEIREN;
        } else if (strcmp(user, "manamia") == 0) {
            weapon.mUserFlags = ArmsParam::USER_MANAMIA;
        } else if (strcmp(user, "jackal") == 0) {
            weapon.mUserFlags = ArmsParam::USER_JACKAL;
        } else {
            for (int i = 0; i < strlen(user); i++) {
                if (user[i] != '-') {
                    weapon.mUserFlags |= 1 << i;
                }
            }
        }

        weapon.mAttackSpeed = atoi(csv.GetNextCell());
        for (int i = 0; i < 2; i++) {
            weapon.mSPs[i].mType = atoi(csv.GetNextCell());
            weapon.mSPs[i].mValue = atoi(csv.GetNextCell());
            weapon.mSPs[i].mCondition = atoi(csv.GetNextCell());
            weapon.mSPs[i].mArgument = atoi(csv.GetNextCell());
            weapon.mSPs[i].mRate = atoi(csv.GetNextCell());
        }
        weapon.mListPrice = atoi(csv.GetNextCell());
        weapon.mIsCursed = atoi(csv.GetNextCell());
        weapon.mDropMapFirst = csv.GetNextCell();
        weapon.mDropMapLast = csv.GetNextCell();
        weapon.mRare = atoi(csv.GetNextCell());
        weapon.mRank = FindWeaponRank(csv.GetNextCell());

        const char* name = csv.GetNextCell();
        if (*name != 0) {
            weapon.mUncursedNumber = atoi(name + 2);
            if (strncmp(name, "ws", 2) == 0) {
                weapon.mUncursedCategory = 0;
            } else if (strncmp(name, "wg", 2) == 0) {
                weapon.mUncursedCategory = 1;
            } else {
                weapon.mUncursedCategory = 2;
            }
        }

        csv.GetNextCell();
        for (int i = 0; i < 4; i++) {
            csv.GetNextCell();
            csv.GetNextCell();
        }
        csv.GetNextCell();
        csv.GetNextCell();
        weapon.mIdentifyPrice = atoi(csv.GetNextCell());
        weapon.mUpgradeLevel = atoi(csv.GetNextCell());
        csv.GetNextCell();
        weapon.mFlags = atn::atoi(csv.GetNextCell());
        index++;
    }
    for (; index < sWeaponNum; index++) {
        sWeapons[index].mNumber = -1;
    }
    atn::Loader::sInstance->FreeFile(data);
    LoadArmsParamText();
}

void LoadArmsParamText() {
    if (sWeapons == 0) {
        return;
    }
    unsigned int size = 0;
    char* data = atn::FileReadBuffer(sTextFileName, size, false);
    atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
    int length = 0;
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (*cell != 0 && *cell != L'#') {
            length += wcslen(csv.GetNextCell()) + 1;
            csv.GetNextCell();
            length += wcslen(csv.GetNextCell()) + 1;
        }
    }
    sWeaponText = new (MEMORY_TAG_3, "", "", 0) wchar_t[length];

    int position = 0;
    csv.Reset();
    int index = 0;
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (*cell != 0 && *cell != L'#') {
            ArmsParam& weapon = sWeapons[index];
            wcscpy(sWeaponText + position, csv.GetNextCell());
            weapon.mName = sWeaponText + position;
            position += wcslen(sWeaponText + position) + 1;
            csv.GetNextCell();
            wcscpy(sWeaponText + position, csv.GetNextCell());
            weapon.mHelp = sWeaponText + position;
            position += wcslen(sWeaponText + position) + 1;
            index++;
        }
    }
    atn::FileFreeBuffer(data, false);
}

ArmsParam* GetArmsParam(int category, int number) {
    for (unsigned int i = 0; i < sWeaponNum; i++) {
        if (category == sWeapons[i].mCategory && number == sWeapons[i].mNumber) {
            return &sWeapons[i];
        }
    }
    return 0;
}

namespace db {

int GetArmsParamNumber() { return sWeaponNum; }

ArmsParam* GetArmsParamByIndex(int index) {
    if (index < 0 || index >= sWeaponNum) {
        return 0;
    }
    return &sWeapons[index];
}

int IsWeaponItemId(int id) { return id / 100000 % 10 == 1; }

}  // namespace db

int GetItemIdByWeapon(const ArmsParam* weapon) {
    if (weapon == 0) {
        return 0;
    }
    int id = WEAPON_ITEM_ID;
    id += weapon->mCategory * 1000;
    id += weapon->mNumber % 1000;
    id += weapon->mNumber / 1000 * 1000000;
    return id;
}

namespace db {

ArmsParam* GetWeaponByItemId(int id) {
    id -= WEAPON_ITEM_ID;
    int category = id / 1000 % 10;
    int number = id % 1000 + id / 1000000 * 1000;
    return GetArmsParam(category, number);
}

}  // namespace db

// Tells whether a character (order of CharaParam) can use a weapon in the hand or as the second weapon.
int CanEquipWeapon(const ArmsParam* weapon, int player, int slot) {
    if (weapon == 0) {
        return 0;
    }
    int result = 0;
    switch (player) {
    case db::PLAYER_TYPE_ELZA:
        if (weapon->mUserFlags & (ArmsParam::USER_GROUP_ELZA_QUARK | ArmsParam::USER_ELZA)) {
            if (slot == 0) {
                if (weapon->mCategory != ArmsParam::CATEGORY_CROSSBOW) {
                    result = 1;
                }
                GetArmsParam(0, Inventory::instance_->GetEquipInfo(0).mWeapon[slot].mNumber);  // the result is not used
                if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ZANGURG_DEFEATED) &&
                    GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ZANGURG_SWORD_TIME)) {
                    result = 0;
                }
            } else if (weapon->mCategory == ArmsParam::CATEGORY_CROSSBOW) {
                result = 1;
            }
        }
        break;
    case db::PLAYER_TYPE_SEIREN:
        if ((weapon->mUserFlags & (ArmsParam::USER_GROUP_SEIREN | ArmsParam::USER_SEIREN)) &&
            weapon->mCategory != ArmsParam::CATEGORY_CROSSBOW) {
            result = 1;
        }
        break;
    case db::PLAYER_TYPE_QUARK:
        if ((weapon->mUserFlags & (ArmsParam::USER_GROUP_ELZA_QUARK | ArmsParam::USER_QUARK)) && slot == 0 &&
            weapon->mCategory != ArmsParam::CATEGORY_CROSSBOW) {
            result = 1;
        }
        break;
    case db::PLAYER_TYPE_JACKAL:
        if ((weapon->mUserFlags & (ArmsParam::USER_GROUP_JACKAL | ArmsParam::USER_JACKAL)) && slot == 0 &&
            weapon->mCategory != ArmsParam::CATEGORY_CROSSBOW) {
            result = 1;
        }
        break;
    case db::PLAYER_TYPE_KANAN:
        if ((weapon->mUserFlags & (ArmsParam::USER_GROUP_KANAN_YURIS | ArmsParam::USER_KANAN)) && slot == 0 &&
            weapon->mCategory != ArmsParam::CATEGORY_CROSSBOW) {
            result = 1;
        }
        break;
    case db::PLAYER_TYPE_MANAMIA:
        if ((weapon->mUserFlags & (ArmsParam::USER_GROUP_MANAMIA | ArmsParam::USER_MANAMIA)) && slot == 0 &&
            weapon->mCategory != ArmsParam::CATEGORY_CROSSBOW) {
            result = 1;
        }
        break;
    case db::PLAYER_TYPE_YURIS:
        if ((weapon->mUserFlags & (ArmsParam::USER_GROUP_KANAN_YURIS | ArmsParam::USER_YURIS)) && slot == 0 &&
            weapon->mCategory != ArmsParam::CATEGORY_CROSSBOW) {
            result = 1;
        }
        break;
    }
    return result;
}

static const char* const sWeaponEffectFile = "/boot/weapon_effect.csv";

void LoadWeaponEffect() {
    if (sWeaponEffects != 0) {
        return;
    }
    int size = 0;
    char* text = atn::Loader::sInstance->ReadFile(sWeaponEffectFile, &size, 0x20);
    atn::Csv csv(text, size);
    int num = 0;
    while (csv.NextLine()) {
        if (*csv.GetNextCell() == 0) {
            csv.GetNextCell();
            csv.GetNextCell();
            if (atoi(csv.GetNextCell()) > 0 && *csv.GetNextCell() != 0) {
                num++;
            }
        }
    }
    sWeaponEffects = new (MEMORY_TAG_3, "", "", 0) db::WeaponEffect[num];
    sWeaponEffectNum = num;
    csv.SetData(text, size);
    int i = 0;
    while (csv.NextLine()) {
        if (*csv.GetNextCell() != 0) {
            continue;
        }
        db::WeaponEffect effect;
        ParseWeaponName(csv.GetNextCell(), effect.mCategory, effect.mNumber);
        csv.GetNextCell();
        effect.mCondition = atoi(csv.GetNextCell());
        if (effect.mCondition > 0) {
            effect.mName = csv.GetNextCell();
            if ((int)strlen(effect.mName.c_str()) != 0) {
                sWeaponEffects[i] = effect;
                i++;
            }
        }
    }
    atn::Loader::sInstance->FreeFile(text);
}

db::WeaponEffect* GetWeaponEffect(int category, int number) {
    number %= 1000;
    for (unsigned int i = 0; i < sWeaponEffectNum; i++) {
        db::WeaponEffect& effect = sWeaponEffects[i];
        if (effect.mCategory == category && effect.mNumber == number) {
            return &effect;
        }
    }
    return 0;
}
