#include "db/ColorPalette.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Font.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads the palettes of the costume edit (0x8020B2BC) and its presets (0x8020BB0C). The file name is descriptive.

enum { NUM_COLORS = 64, NUM_EFFECTS = 32, NUM_INVISIBLES = 2, NUM_PRESETS = 7, NUM_PRESET_COLORS = 8 };

// A group has four colours.
static const char* const sGroupNames[NUM_COLORS / 4] = {
    "sv00", "rd00", "pk00", "pu00", "bl00", "bk00", "gr00", "kh00",
    "yl00", "or00", "sk00", "br00", "yy00", "gg00", "rr00", "bb00",
};
static const char* const sColorNames[NUM_COLORS + 1] = {
    "sv01", "sv02", "sv03", "sv04", "rd01", "rd02", "rd03", "rd04",
    "pk01", "pk02", "pk03", "pk04", "pu01", "pu02", "pu03", "pu04",
    "bl01", "bl02", "bl03", "bl04", "bk01", "bk02", "bk03", "bk04",
    "gr01", "gr02", "gr03", "gr04", "kh01", "kh02", "kh03", "kh04",
    "yl01", "yl02", "yl03", "yl04", "or01", "or02", "or03", "or04",
    "sk01", "sk02", "sk03", "sk04", "br01", "br02", "br03", "br04",
    "yy01", "yy02", "yy03", "yy04", "gg01", "gg02", "gg03", "gg04",
    "rr01", "rr02", "rr03", "rr04", "bb01", "bb02", "bb03", "bb04",
    "",
};
static const char* const sEffectNames[NUM_EFFECTS] = {
    "ef001", "ef002", "ef003", "ef011", "ef021", "ef022", "ef031", "ef041",
    "ef051", "ef052", "ef053", "ef061", "ef062", "ef071", "ef072", "ef073",
    "ef081", "ef082", "ef083", "ef091", "ef092", "ef093", "ef101", "ef102",
    "ef111", "ef112", "ef113", "ef121", "ef122", "ef123", "ef124", "",
};
static const char* sInvisibleNames[NUM_INVISIBLES] = {"inv_up", "inv_low"};

// The names of the types are descriptive.
struct ColorTable {
    db::ColorPalette mPalettes[NUM_COLORS];
};
struct EffectTable {
    db::ColorPalette mPalettes[NUM_EFFECTS];
};
struct ColorOrder {
    int mNos[NUM_COLORS];
};
struct EffectOrder {
    int mNos[NUM_EFFECTS];
};
struct PresetTable {
    int mNos[NUM_PRESETS][NUM_PRESET_COLORS];
};

static ColorTable* sColors;
static EffectTable* sEffects;
static PresetTable* sPresets;
static ColorOrder* sColorOrder;
static EffectOrder* sEffectOrder;

void LoadColorPalette() {
    if (sColorOrder == 0) {
        sColorOrder = new (MEMORY_TAG_1, "", "", 0) ColorOrder;
    }
    if (sColors == 0) {
        sColors = new (MEMORY_TAG_1, "", "", 0) ColorTable;
    }
    {
        char path[0x100];
        sprintf(path, "database/cosedit/palette/db_palette_id_table.csv");
        int size;
        char* data = atn::Loader::sInstance->ReadFile(path, &size, 0x20);
        atn::Csv csv(data, size);
        while (csv.NextLine()) {
            const char* cell = csv.GetNextCell();
            if (cell[0] == ';' || cell[0] == '#' || strcmp(cell, "") == 0) {
                continue;
            }
            char name[8];
            strcpy(name, cell);
            int position = atn::atoi(csv.GetNextCell());
            int no = -1;
            for (int i = 0; i < NUM_COLORS; i++) {
                if (strcmp(name, sColorNames[i]) == 0) {
                    no = i;
                    break;
                }
            }
            if (no >= 0) {
                sColorOrder->mNos[position] = no;
                atn::Color color;
                color.a = 1.0f;
                color.r = atn::atof(csv.GetNextCell());
                color.g = atn::atof(csv.GetNextCell());
                color.b = atn::atof(csv.GetNextCell());
                sColors->mPalettes[no].mColor = color;
                sColors->mPalettes[no].mNo = 0;
            }
        }
        atn::Loader::sInstance->FreeFile(data);
    }
    {
        char path[0x100];
        sprintf(path, "database/cosedit/palette/db_palette_name_table_xx.u16");
        int size;
        char* data = atn::Loader::sInstance->ReadFile(path, &size, 0x20);
        atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
        while (csv.NextLine()) {
            const wchar_t* cell = csv.GetNextCell();
            if (cell[0] == L';' || cell[0] == L'#' || wcscmp(cell, L"") == 0) {
                continue;
            }
            char name[8];
            atn::Font::instance_->ConvertSjis(name, cell, sizeof(name));
            int no = -1;
            for (int i = 0; i < NUM_COLORS; i++) {
                if (strcmp(name, sColorNames[i]) == 0) {
                    no = i;
                    break;
                }
            }
            if (no >= 0) {
                sColors->mPalettes[no].mName = csv.GetNextCell();
            }
        }
        atn::Loader::sInstance->FreeFile(data);
    }

    if (sEffectOrder == 0) {
        sEffectOrder = new (MEMORY_TAG_1, "", "", 0) EffectOrder;
    }
    if (sEffects == 0) {
        sEffects = new (MEMORY_TAG_1, "", "", 0) EffectTable;
    }
    {
        char path[0x100];
        sprintf(path, "database/cosedit/palette/db_eff_palette_id_table.csv");
        int size;
        char* data = atn::Loader::sInstance->ReadFile(path, &size, 0x20);
        atn::Csv csv(data, size);
        while (csv.NextLine()) {
            const char* cell = csv.GetNextCell();
            if (cell[0] == ';' || cell[0] == '#' || strcmp(cell, "") == 0) {
                continue;
            }
            char name[8];
            strcpy(name, cell);
            int position = atn::atoi(csv.GetNextCell());
            int no = -1;
            for (int i = 0; i < NUM_EFFECTS; i++) {
                if (strcmp(name, sEffectNames[i]) == 0) {
                    no = i;
                    break;
                }
            }
            if (no >= 0) {
                sEffectOrder->mNos[position] = no;
                sEffects->mPalettes[no].mNo = no;
            }
        }
        atn::Loader::sInstance->FreeFile(data);
    }
    {
        char path[0x100];
        sprintf(path, "database/cosedit/palette/db_eff_palette_name_table_xx.u16");
        int size;
        char* data = atn::Loader::sInstance->ReadFile(path, &size, 0x20);
        atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
        while (csv.NextLine()) {
            const wchar_t* cell = csv.GetNextCell();
            if (cell[0] == L';' || cell[0] == L'#' || wcscmp(cell, L"") == 0) {
                continue;
            }
            char name[8];
            atn::Font::instance_->ConvertSjis(name, cell, sizeof(name));
            int no = -1;
            for (int i = 0; i < NUM_EFFECTS; i++) {
                if (strcmp(name, sEffectNames[i]) == 0) {
                    no = i;
                    break;
                }
            }
            if (no >= 0) {
                sEffects->mPalettes[no].mName = csv.GetNextCell();
            }
        }
        atn::Loader::sInstance->FreeFile(data);
    }
}

void LoadColorPreset() {
    if (sPresets == 0) {
        sPresets = new (MEMORY_TAG_1, "", "", 0) PresetTable;
    }
    char path[0x100];
    sprintf(path, "database/cosedit/preset/edit_preset.csv");
    int size;
    char* data = atn::Loader::sInstance->ReadFile(path, &size, 0x20);
    atn::Csv csv(data, size);
    atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);  // not used, but the game sets it (0x8020BBF4)
    int index = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';' || cell[0] == '#' || strcmp(cell, "") == 0) {
            continue;
        }
        for (int i = 0; i < NUM_PRESETS; i++) {
            cell = csv.GetNextCell();
            sPresets->mNos[i][index] = -1;
            for (int j = 0; j < NUM_COLORS; j++) {
                if (strcmp(cell, sColorNames[j]) == 0) {
                    sPresets->mNos[i][index] = j;
                    break;
                }
            }
        }
        index++;
    }
    atn::Loader::sInstance->FreeFile(data);
}

const db::ColorPalette* db::GetColorPalette(int no) {
    if (no < 0 || NUM_COLORS <= no) {
        return 0;
    }
    return &sColors->mPalettes[no];
}

const db::ColorPalette* GetEffectPalette(int no) {
    if (no < 0 || NUM_EFFECTS <= no) {
        return 0;
    }
    return &sEffects->mPalettes[no];
}

const char* GetColorGroupName(int no) {
    if (0 <= no && no < NUM_COLORS) {
        return sGroupNames[no / 4];
    }
    return sColorNames[NUM_COLORS];
}

// BUG: without a valid number this reads one entry behind the table (here and in db::GetInvisibleName).
const char* GetEffectColorName(int no) {
    if (0 <= no && no < NUM_EFFECTS) {
        return sEffectNames[no];
    }
    return sEffectNames[NUM_EFFECTS];
}

const char* db::GetInvisibleName(int no) {
    if (0 <= no && no < NUM_INVISIBLES) {
        return sInvisibleNames[no];
    }
    return sEffectNames[NUM_EFFECTS];
}

int GetColorNoByPosition(int position) {
    if (sColorOrder != 0 && 0 <= position && position < NUM_COLORS) {
        return sColorOrder->mNos[position];
    }
    return 0;
}

int GetEffectNoByPosition(int position) {
    if (sEffectOrder != 0 && 0 <= position && position < NUM_EFFECTS) {
        return sEffectOrder->mNos[position];
    }
    return 0;
}

int GetColorPosition(int no) {
    for (int i = 0; i < NUM_COLORS; i++) {
        if (no == sColorOrder->mNos[i]) {
            return i;
        }
    }
    return 0;
}

int GetEffectPosition(int no) {
    for (int i = 0; i < NUM_EFFECTS; i++) {
        if (no == sEffectOrder->mNos[i]) {
            return i;
        }
    }
    return NUM_EFFECTS - 1;
}

const int* GetColorPreset(int no) {
    if (0 <= no && no < NUM_PRESETS) {
        return sPresets->mNos[no];
    }
    return 0;
}
