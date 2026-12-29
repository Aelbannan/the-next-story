#include "db/EquipParam.h"

#include <boost/tokenizer.hpp>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/EquipNames.h"

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

// Reads /boot/equip_param.csv (0x8020DF88) and its texts (0x8020EB0C). The file name is descriptive.

static const char sArmorTypes[] = "ABDFGJLMWXY";
static const char* const sFileName = "/boot/equip_param.csv";
static const char* const sTextFileName = "/boot/equip_param_text_xx.u16";

static EquipParam* sArmors;
static wchar_t* sArmorText;
static int sArmorNum;

enum {
    // Item ids are 200000 + 1000000 * (number / 1000) + 1000 * category + number % 1000.
    ARMOR_ITEM_ID = 200000,
    // The last entries of the table are kept free for armor made while the game runs.
    NUM_FREE_ARMORS = 0x80
};

void LoadEquipParam() {
    int size = 0;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::Csv csv(data, size);
    int num = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") == 0) {
            num++;
        }
    }
    num += NUM_FREE_ARMORS;
    sArmors = new (MEMORY_TAG_3, "", "", 0) EquipParam[num];
    sArmorNum = num;

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") != 0) {
            continue;
        }
        EquipParam& armor = sArmors[index];
        armor.mCategory = -1;
        armor.mNumber = 0;
        const char* name = csv.GetNextCell();
        for (int i = 0; i < 5; i++) {
            if (strncmp(name, sArmorKinds[i], 2) == 0) {
                armor.mCategory = i;
                armor.mNumber = atoi(name + 2);
                break;
            }
        }
        csv.GetNextCell();
        csv.GetNextCell();
        armor.mFileName = csv.GetNextCell();
        armor.mAtk = atn::atof(csv.GetNextCell());
        armor.mMAtk = atn::atof(csv.GetNextCell());
        armor.mDef = atn::atof(csv.GetNextCell());
        armor.mMDef = atn::atof(csv.GetNextCell());
        armor.mGuardDefRate = atn::atof(csv.GetNextCell());
        armor.mGuardMDefRate = atn::atof(csv.GetNextCell());
        armor.mRange = atn::atof(csv.GetNextCell());
        armor.mSpread = atn::atof(csv.GetNextCell());
        armor.mCriticalRate = atn::atof(csv.GetNextCell());
        armor.mPhysicalAvoidRate = atn::atof(csv.GetNextCell());
        armor.mKnockBackPower = atoi(csv.GetNextCell());
        armor.mKnockBackResist = atoi(csv.GetNextCell());

        std::string text(csv.GetNextCell());
        Tokenizer tokens(text, boost::char_separator<char>(":"));
        int count = 0;
        for (Tokenizer::iterator it = tokens.begin(); it != tokens.end() && count < 7; it++) {
            armor.mAttributes[count] = atn::atof(it->c_str());
            count++;
        }

        csv.GetNextCell();
        csv.GetNextCell();
        csv.GetNextCell();
        csv.GetNextCell();
        for (int i = 0; i < 4; i++) {
            armor.mSkillIds[i] = atoi(csv.GetNextCell());
        }
        armor.mListPrice = atoi(csv.GetNextCell());
        armor.mDropMapFirst = csv.GetNextCell();
        armor.mDropMapLast = csv.GetNextCell();
        armor.mUpgradeLevel = atoi(csv.GetNextCell());
        for (int i = 0; i < 2; i++) {
            armor.mSPs[i].mType = atoi(csv.GetNextCell());
            armor.mSPs[i].mValue = atoi(csv.GetNextCell());
            armor.mSPs[i].mCondition = atoi(csv.GetNextCell());
            armor.mSPs[i].mArgument = atoi(csv.GetNextCell());
            armor.mSPs[i].mRate = atoi(csv.GetNextCell());
        }
        csv.GetNextCell();
        for (int i = 0; i < 4; i++) {
            csv.GetNextCell();
            csv.GetNextCell();
        }
        csv.GetNextCell();
        csv.GetNextCell();
        csv.GetNextCell();

        armor.mType = -1;
        if (armor.mFileName.c_str()[0] == 'p' && armor.mFileName.c_str()[1] == 'c') {
            switch (armor.mFileName.c_str()[9]) {
            case 'a':
                armor.mType = EquipParam::TYPE_LEATHER;
                break;
            case 'b':
                armor.mType = EquipParam::TYPE_DRAGON;
                break;
            case 'd':
                armor.mType = EquipParam::TYPE_BRAVE;
                break;
            case 'f':
                armor.mType = EquipParam::TYPE_STEALTH;
                break;
            case 'g':
                armor.mType = EquipParam::TYPE_HUNTER;
                break;
            case 'j':
                armor.mType = EquipParam::TYPE_FEATHER;
                break;
            case 'l':
                armor.mType = EquipParam::TYPE_CLOTH;
                break;
            case 'm':
                armor.mType = EquipParam::TYPE_HEAVY;
                break;
            case 'w':
                armor.mType = EquipParam::TYPE_DRESS_MEN;
                break;
            case 'x':
                armor.mType = EquipParam::TYPE_DRESS_WOMEN;
                break;
            case 'y':
                armor.mType = EquipParam::TYPE_DRESS_WOMEN_2;
                break;
            default:
                armor.mType = -1;
                break;
            }
        }
        index++;
    }
    for (; index < sArmorNum; index++) {
        sArmors[index].mNumber = -1;
    }
    atn::Loader::sInstance->FreeFile(data);
    LoadEquipParamText();
}

void LoadEquipParamText() {
    if (sArmors == 0) {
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
    sArmorText = new (MEMORY_TAG_3, "", "", 0) wchar_t[length];

    int position = 0;
    csv.Reset();
    int index = 0;
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (*cell != 0 && *cell != L'#') {
            EquipParam& armor = sArmors[index];
            wcscpy(sArmorText + position, csv.GetNextCell());
            armor.mName = sArmorText + position;
            position += wcslen(sArmorText + position) + 1;
            csv.GetNextCell();
            wcscpy(sArmorText + position, csv.GetNextCell());
            armor.mHelp = sArmorText + position;
            position += wcslen(sArmorText + position) + 1;
            index++;
        }
    }
    atn::FileFreeBuffer(data, false);
}

namespace db {

EquipParam* GetEquipParam(int category, int number) {
    if (number >= 1000) {
        if (category >= EquipParam::CATEGORY_UPPER_2) {
            number %= 1000;
        } else if (category == EquipParam::CATEGORY_LOWER) {
            if (450 <= number % 1000 && number % 1000 <= 480) {
                number %= 1000;
            }
        }
    }
    for (unsigned int i = 0; i < sArmorNum; i++) {
        if (category == sArmors[i].mCategory && number == sArmors[i].mNumber) {
            return &sArmors[i];
        }
    }
    return 0;
}

int GetEquipParamNumber() { return sArmorNum; }

EquipParam* GetEquipParamByIndex(int index) {
    if (index < 0 || index >= sArmorNum) {
        return 0;
    }
    return &sArmors[index];
}

}  // namespace db

int GetArmorSlotFromName(const char* name) {
    for (int i = 0; i < 5; i++) {
        if (strncmp(sArmorSlots[i], name, 2) == 0) {
            return i;
        }
    }
    return -1;
}

namespace db {

int IsArmorItemId(int id) { return id / 100000 % 10 == 2; }

int IsArmorDress(const EquipParam* armor) {
    if (armor == 0) {
        return 0;
    }
    return armor->mType == EquipParam::TYPE_DRESS_MEN || armor->mType == EquipParam::TYPE_DRESS_WOMEN ||
           armor->mType == EquipParam::TYPE_DRESS_WOMEN_2;
}

int GetItemIdByArmor(const EquipParam* armor) {
    if (armor == 0) {
        return 0;
    }
    int id = ARMOR_ITEM_ID;
    id += armor->mCategory * 1000;
    id += armor->mNumber % 1000;
    id += armor->mNumber / 1000 * 1000000;
    return id;
}

EquipParam* GetArmorByItemId(int id) {
    id -= ARMOR_ITEM_ID;
    return GetEquipParam(id / 1000 % 10, id % 1000 + id / 1000000 * 1000);
}

}  // namespace db

int GetArmorTypeFromName(const char* name) {
    for (int i = 0; i < 11; i++) {
        if (sArmorTypes[i] == name[0]) {
            return i;
        }
    }
    return -1;
}

int CanEquipArmor(const EquipParam* armor, int player) {
    if (armor == 0) {
        return 0;
    }
    int result = 0;
    switch (player) {
    case db::PLAYER_TYPE_ELZA:
    case db::PLAYER_TYPE_QUARK:
    case db::PLAYER_TYPE_JACKAL:
    case db::PLAYER_TYPE_YURIS:
        if (armor->mType != EquipParam::TYPE_DRESS_WOMEN && armor->mType != EquipParam::TYPE_DRESS_WOMEN_2) {
            result = 1;
        }
        break;
    case db::PLAYER_TYPE_SEIREN:
    case db::PLAYER_TYPE_KANAN:
    case db::PLAYER_TYPE_MANAMIA:
        if (armor->mType != EquipParam::TYPE_DRESS_MEN) {
            result = 1;
        }
        break;
    }
    return result;
}
