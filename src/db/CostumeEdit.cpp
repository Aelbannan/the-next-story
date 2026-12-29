#include "db/CostumeEdit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/CompositeIntensityTintMulti.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/ModelBase.h"
#include "atn/StringUtil.h"
#include "db/ColorPalette.h"
#include "db/EquipNames.h"
#include "db/EquipParam.h"
#include "std/basic_string.h"

// Colours and parts of the armors that can be edited. The file name is descriptive.

enum { NUM_COLOR_CATEGORIES = 8, NUM_ARMOR_TYPES = 11, NUM_PLACES = 4, NUM_PARTS = 16, NUM_LEVELS = 10 };

static const char sArmorTypes[] = "abdfgjlmwxy";
static const char* const sColorCategories[NUM_COLOR_CATEGORIES] = {"B", "F", "M", "L", "A", "J", "P", "S"};
static const char* const sPlaceNames[NUM_PLACES] = {"UPPER", "LOWER", "GAUNTLET", "WAIST"};

// The names of the types are descriptive.
struct OptionTable {
    db::OptionList mLists[NUM_ARMOR_TYPES][NUM_PLACES];
};
struct LevelTable {
    bool mVisible[NUM_LEVELS][NUM_ARMOR_TYPES][NUM_PLACES][NUM_PARTS];
};

static OptionTable* sOptions;
static LevelTable* sLevels;

// Masks of one texture. The names are descriptive.
struct MaskInfo {
    MaskInfo() {
        mEnabled[0] = 0;
        mEnabled[1] = 0;
        mEnabled[2] = 0;
    }

    atn::static_string<32, char> mName;  // +0x00
    int mEnabled[3];                     // +0x20
    atn::Color mColors[3];               // +0x2C
};
struct TextureInfo {
    TextureInfo() : mMaskNum(0) {}

    bool IsEnabled() const {
        for (int i = 0; i < mMaskNum; i++) {
            if (mMasks[i].mEnabled[0] != 0 || mMasks[i].mEnabled[1] != 0 || mMasks[i].mEnabled[2] != 0) {
                return true;
            }
        }
        return false;
    }

    atn::static_string<32, char> mName;  // +0x000
    MaskInfo mMasks[6];                  // +0x020
    int mMaskNum;                        // +0x248
};

// Reads a line "hide" or "base_hide": the material and the names of the parts that hide it, up to the first that is not
// a part. Inlined twice in ParseCostumeEditInfo; the name is descriptive.
static inline void ReadHideInfo(db::CostumeEditInfo::HideInfo& hide, const db::CostumeEditInfo& info, atn::Csv& csv) {
    hide.mMaterial = csv.GetNextCell();
    hide.mOptionNum = 0;
    while (true) {
        const char* name = csv.GetNextCell();
        int no = -1;
        for (int i = 0; i < info.mOptionNum; i++) {
            if (info.mOptions[i].mParts == name) {
                no = i;
                break;
            }
        }
        if (no < 0) {
            break;
        }
        hide.mOptionNo[hide.mOptionNum++] = no;
    }
}

// The name is descriptive.
static inline int GetPlace(const char* name) {
    for (int i = 0; i < NUM_PLACES; i++) {
        if (strncmp(sPlaceNames[i], name, strlen(sPlaceNames[i])) == 0) {
            return i;
        }
    }
    return 0;
}

// The name is descriptive.
static inline const bool* GetLevelParts(int level, int type, int place) {
    if (level < 0 || NUM_LEVELS <= level) {
        return 0;
    }
    if (type < 0 || NUM_ARMOR_TYPES <= type) {
        return 0;
    }
    if (place < 0 || NUM_PLACES <= place) {
        return 0;
    }
    return sLevels->mVisible[level][type][place];
}

void SetPartColors(const CostumeEditParamEx* colors, const db::CostumeEditInfo& info, CostumeEditParam* param) {
    if (param == 0) {
        return;
    }
    for (int category = 0; category < NUM_COLOR_CATEGORIES; category++) {
        for (int i = 0; i < info.mColorNum; i++) {
            if (category == info.mColors[i].mCategory) {
                atn::Color color;
                int effectNo;
                const db::ColorPalette* palette = db::GetColorPalette(colors->mColorNos[category]);
                if (palette == 0) {
                    color = info.mColors[i].mColor;
                    effectNo = 0;
                } else {
                    color = palette->mColor;
                    effectNo = palette->mNo;
                }
                param->mColors[i].mColorNo = colors->mColorNos[category];
                param->mColors[i].mEffectNo = effectNo;
                param->mColors[i].mColor.r = color.r;
                param->mColors[i].mColor.g = color.g;
                param->mColors[i].mColor.b = color.b;
            }
        }
    }
}

void ParseCostumeEditInfo(db::CostumeEditInfo& info, const char* data, unsigned int size) {
    info.mColorNum = 0;
    info.mOptionNum = 0;
    info.mHideNum = 0;
    info.mBodyHideNum = 0;
    if (data == 0 || size == 0) {
        return;
    }
    atn::Csv csv(data, size);
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';' || cell[0] == '\0') {
            continue;
        }
        if (strcmp(cell, "option") == 0) {
            info.mOptions[info.mOptionNum].mName = csv.GetNextCell();
            info.mOptions[info.mOptionNum].mParts = csv.GetNextCell();
            info.mOptions[info.mOptionNum].mVisible = atoi(csv.GetNextCell());
            info.mOptionNum++;
        } else if (strcmp(cell, "color") == 0) {
            csv.GetNextCell();
            csv.GetNextCell();
            info.mColors[info.mColorNum].mTexture = csv.GetNextCell();
            info.mColors[info.mColorNum].mMask = csv.GetNextCell();
            const char* channel = csv.GetNextCell();
            if (channel[0] == 'R') {
                info.mColors[info.mColorNum].mChannel = 0;
            } else if (channel[0] == 'G') {
                info.mColors[info.mColorNum].mChannel = 1;
            } else {
                info.mColors[info.mColorNum].mChannel = 2;
            }
            info.mColors[info.mColorNum].mColor.r = atn::atof(csv.GetNextCell());
            info.mColors[info.mColorNum].mColor.g = atn::atof(csv.GetNextCell());
            info.mColors[info.mColorNum].mColor.b = atn::atof(csv.GetNextCell());
            info.mColors[info.mColorNum].mColor.a = 0.0f;
            const char* category = csv.GetNextCell();
            info.mColors[info.mColorNum].mCategory = -1;
            for (int i = 0; i < NUM_COLOR_CATEGORIES; i++) {
                if (category[0] == sColorCategories[i][0]) {
                    info.mColors[info.mColorNum].mCategory = i;
                    break;
                }
            }
            info.mColors[info.mColorNum].mEnabled = atoi(csv.GetNextCell()) != 0;
            const char* type = csv.GetNextCell();
            if (type[0] == '1') {
                info.mColors[info.mColorNum].mCategory2 = 1;
            } else if (type[0] == '2') {
                info.mColors[info.mColorNum].mCategory2 = 2;
            } else {
                info.mColors[info.mColorNum].mCategory2 = 0;
            }
            info.mColorNum++;
        } else if (strcmp(cell, "hide") == 0) {
            ReadHideInfo(info.mHides[info.mHideNum], info, csv);
            info.mHideNum++;
        } else if (strcmp(cell, "base_hide") == 0) {
            ReadHideInfo(info.mBodyHides[info.mBodyHideNum], info, csv);
            info.mBodyHideNum++;
        }
    } while (csv.NextLine());
}

void ApplyCostumeColors(atn::ModelBase* model, const db::CostumeEditInfo& info, const CostumeEditParam* param) {
    int maskNum;
    TextureInfo textures[32];
    unsigned int textureNum = 0;
    for (int i = 0; i < info.mColorNum; i++) {
        TextureInfo* texture = 0;
        // BUG: only the first 6 of the 32 textures are searched, so a later one gets an entry for each of its colours.
        for (unsigned int j = 0; j < 6; j++) {
            if (info.mColors[i].mTexture == textures[j].mName) {
                texture = &textures[j];
                break;
            }
        }
        if (texture == 0) {
            texture = &textures[textureNum];
            textureNum++;
            texture->mName = info.mColors[i].mTexture;
        }
        MaskInfo* mask = 0;
        maskNum = texture->mMaskNum;
        for (int j = 0; j < maskNum; j++) {
            if (texture->mMasks[j].mName == info.mColors[i].mMask) {
                mask = &texture->mMasks[j];
                break;
            }
        }
        if (mask == 0) {
            mask = &texture->mMasks[maskNum];
            texture->mMaskNum++;
            mask->mName = info.mColors[i].mMask;
        }
        if (param == 0 || param->mColors[i].mColorNo < 0) {
            mask->mEnabled[info.mColors[i].mChannel] = info.mColors[i].mEnabled;
            mask->mColors[info.mColors[i].mChannel] = info.mColors[i].mColor;
        } else {
            mask->mEnabled[info.mColors[i].mChannel] = param->mColors[i].mColorNo >= 0;
            mask->mColors[info.mColors[i].mChannel] = param->mColors[i].mColor;
        }
    }

    for (unsigned int i = 0; i < textureNum; i++) {
        const TextureInfo& texture = textures[i];
        if (!texture.IsEnabled()) {
            continue;
        }
        std::string path = atn::FileGetBranchPath(model->GetName());
        std::string textureName = texture.mName.c_str();
        std::string name = atn::FileGetNameWithoutExtension(texture.mName.c_str());
        textureName = path + "/textures/" + textureName;

        std::string maskNames[6];
        atn::CompositeIntensityTintMulti::Mask masks[6];
        for (int j = 0; j < texture.mMaskNum; j++) {
            maskNames[j] = texture.mMasks[j].mName.c_str();
            maskNames[j] = path + "/mask/" + maskNames[j];
            masks[j].mName = maskNames[j].c_str();
            memcpy(masks[j].mEnabled, texture.mMasks[j].mEnabled, sizeof(masks[j].mEnabled));
            memcpy(masks[j].mColors, texture.mMasks[j].mColors, sizeof(masks[j].mColors));
        }
        atn::CompositeIntensityTintMulti* compositor = new (MEMORY_TAG_6, "", "", 0)
            atn::CompositeIntensityTintMulti(textureName.c_str(), masks, texture.mMaskNum);
        model->AddTextureOverride(name.c_str(), compositor);
    }
}

int GetOptionIndex(const db::CostumeEditInfo* info, unsigned int nameCrc) {
    for (int i = 0; i < info->mOptionNum; i++) {
        unsigned int crc = atn::crc32(info->mOptions[i].mName.c_str());
        if (crc == nameCrc) {
            return i;
        }
    }
    return -1;
}

void LoadOptionParts() {
    if (sOptions == 0) {
        sOptions = new (MEMORY_TAG_1, "", "", 0) OptionTable;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile("database/cosedit/option/option_parts.csv", &size, 0x20);
    int nameSize;
    char* nameData =
        atn::Loader::sInstance->ReadFile("database/cosedit/option/option_parts_name_xx.u16", &nameSize, 0x20);
    atn::Csv csv(data, size);
    atn::CsvU nameCsv((wchar_t*)nameData, nameSize / sizeof(wchar_t));
    while (csv.NextLine()) {
        nameCsv.NextLine();
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';' || cell[0] == '#' || strcmp(cell, "") == 0) {
            continue;
        }
        int type = GetArmorTypeFromName(cell);
        int place = GetPlace(csv.GetNextCell());
        if (type < 0 || NUM_ARMOR_TYPES <= type || place < 0 || NUM_PLACES <= place) {
            continue;
        }
        db::OptionList& list = sOptions->mLists[type][place];
        db::OptionName& option = list.mOptions[list.mNum];
        option.mNo = atn::atoi(csv.GetNextCell());
        for (int i = 0; i < 3; i++) {
            option.mNameCrcs[i] = atn::crc32(csv.GetNextCell());
        }
        csv.GetNextCell();
        option.mName = nameCsv.GetNextCell();
        if (strncmp(csv.GetNextCell(), "FREE", 4) == 0) {
            option.mFree = 1;
        }
        list.mNum++;
    }
    atn::Loader::sInstance->FreeFile(data);
    atn::Loader::sInstance->FreeFile(nameData);
}

db::OptionList* GetOptionList(int type, int place) {
    if (0 <= type && type < NUM_ARMOR_TYPES && 0 <= place && place < NUM_PLACES) {
        return &sOptions->mLists[type][place];
    }
    return 0;
}

void LoadOptionLevel() {
    if (sLevels == 0) {
        LevelTable* levels = new (MEMORY_TAG_1, "", "", 0) LevelTable;
        if (levels != 0) {
            memset(levels, 0, sizeof(LevelTable));
        }
        sLevels = levels;
    }
    int place = -1;
    int part = 0;
    for (int type = 0; type < NUM_ARMOR_TYPES; type++) {
        char path[0x100];
        sprintf(path, "database/cosedit/option/pc_set_%c_level.csv", sArmorTypes[type]);
        int size;
        char* data = atn::Loader::sInstance->ReadFile(path, &size, 0x20);
        atn::Csv csv(data, size);
        while (csv.NextLine()) {
            const char* cell = csv.GetNextCell();
            if (strcmp(cell, "\0") == 0 || cell[0] == ';' || cell[0] == '#') {
                continue;
            }
            if (strcmp(cell, "option") == 0) {
                csv.GetNextCell();
                csv.GetNextCell();
                for (int level = 0; level < NUM_LEVELS; level++) {
                    bool* visible = sLevels->mVisible[level][type][place];
                    visible[part] = strncmp(csv.GetNextCell(), "1", 1) == 0;
                }
                part++;
            } else if (strcmp(cell, "<up>") == 0) {
                place = 0;
                part = 0;
            } else if (strcmp(cell, "<ga>") == 0) {
                place = 2;
                part = 0;
            } else if (strcmp(cell, "<wa>") == 0) {
                place = 3;
                part = 0;
            } else if (strcmp(cell, "<lo>") == 0) {
                place = 1;
                part = 0;
            } else if (strncmp(cell, "</", 2) == 0) {
                place = -1;
                part = 0;
            }
        }
        atn::Loader::sInstance->FreeFile(data);
    }
}

// Shows the parts of a level of an armor. Inlined in ShowLevelOptions, the name is descriptive.
static inline void SetLevelParts(db::CostumeEditInfo& info, int level, int type, int place) {
    const bool* visible = GetLevelParts(level, type, place);
    if (visible != 0) {
        for (int i = 0; i < info.mOptionNum; i++) {
            info.mOptions[i].mVisible = *visible++;
        }
    }
}

void ShowLevelOptions(db::CostumeEditInfo& info, const char* name) {
    int length = strlen(name);
    int level = -1;
    int type = -1;
    int place = -1;
    if (length >= 9) {
        for (int i = 0; i < NUM_PLACES; i++) {
            if (strncmp(sArmorSlots[i], name + 8, 2) == 0) {
                place = i;
                break;
            }
        }
    }
    if (length >= 11) {
        for (int i = 0; i < NUM_ARMOR_TYPES; i++) {
            if (sArmorTypes[i] == name[11]) {
                type = i;
                break;
            }
        }
    }
    if (length >= 15) {
        level = atn::atoi(name + 15);
    }
    SetLevelParts(info, level, type, place);
}
