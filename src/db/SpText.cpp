#include "db/SpText.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/SimpleArray.h"
#include "atn/StringUtil.h"
#include "atn/ptr_string.h"
#include "db/CharaParam.h"
#include "db/EquipParam.h"

// Texts of the skills of the weapons. The file name is descriptive. The offsets in the string pool (0, 8, 0x16, 0x2A at
// 0x807834D4) show that every format string ends with two zeros.

static const char* const sTypesFileName = "/boot/sp_types_text_xx.u16";
static const char* const sCondsFileName = "/boot/sp_conds_text_xx.u16";
static const char* const sFileName = "/boot/sp_text_xx.u16";

enum { NUM_TYPES = 73, NUM_CONDITIONS = 27 };

typedef atn::ptr_string_base<wchar_t, 0> Text;

// Text for one argument of a condition, sizeof 0xC. Constructor 0x8021BE80, destructor 0x8021BE40. The name is
// descriptive.
struct ArgumentText {
    int mArgument;  // +0x00
    Text mText;     // +0x04
};

// Text for a whole skill, sizeof 0x14. The name is descriptive.
struct SkillText {
    int mType;             // +0x00
    int mCondition;        // +0x04
    int mArgument;         // +0x08
    const wchar_t* mText;  // +0x0C
    int mShowsRate;        // +0x10
};

static Text* sTypeTexts;
static wchar_t* sTypeBuffer;
static Text* sConditionTexts;
static wchar_t* sConditionBuffer;
static SkillText* sSkillTexts;
static unsigned int sSkillTextNum;
static wchar_t* sSkillBuffer;

// One array per section of sp_conds_text_xx.u16 after the first. The names are translations of the column titles there.
static atn::SimpleArray<ArgumentText> sAttributeTexts;
static atn::SimpleArray<ArgumentText> sJobTexts;
static atn::SimpleArray<ArgumentText> sRaceTexts;
static atn::SimpleArray<ArgumentText> sActionTexts;
static atn::SimpleArray<ArgumentText> sComboTexts;
static atn::SimpleArray<ArgumentText> sBadConditionTexts;

// The names of the inline functions are descriptive.
static inline const wchar_t* GetArgumentText(const atn::SimpleArray<ArgumentText>& texts, int argument) {
    for (unsigned int i = 0; i < texts.size(); i++) {
        if (argument == texts[i].mArgument) {
            return texts[i].mText.c_str();
        }
    }
    return 0;
}

// Not static: the start of LoadSpTypesText is that of a function with another one in front of it in the file. Which of
// the helpers that was is not proven.
const SkillText* GetSkillText(int type, int condition, int argument) {
    for (unsigned int i = 0; i < sSkillTextNum; i++) {
        if (type == sSkillTexts[i].mType && condition == sSkillTexts[i].mCondition &&
            (argument == 0 || argument == sSkillTexts[i].mArgument)) {
            return &sSkillTexts[i];
        }
    }
    return 0;
}

enum ArgumentFormat {
    ARGUMENT_NONE,
    ARGUMENT_TEXT,
    ARGUMENT_TYPE_NAME,
    ARGUMENT_NUMBER,
    ARGUMENT_NUMBER_50,
    ARGUMENT_NUMBER_2,
    ARGUMENT_TENTH,
    ARGUMENT_PERCENT
};

static inline ArgumentFormat GetArgumentFormat(int type) {
    switch (type) {
        case db::wp::SP_TYPE_DAMAGEX:
        case db::wp::SP_TYPE_SPEEDSHOT:
            return ARGUMENT_TENTH;
        case db::wp::SP_TYPE_GAUGE_REC_UP:
        case db::wp::SP_TYPE_POWUP:
        case db::wp::SP_TYPE_P_POWUP:
        case db::wp::SP_TYPE_DIFFUSIONX:
        case db::wp::SP_TYPE_GATHERINGSLOW:
            return ARGUMENT_PERCENT;
        case db::wp::SP_TYPE_CRITICAL:
        case db::wp::SP_TYPE_HPDR:
        case db::wp::SP_TYPE_P_HPDR:
        case db::wp::SP_TYPE_COMBO_CONT:
        case db::wp::SP_TYPE_SPEEDUP:
        case db::wp::SP_TYPE_ENEMY_DEF:
        case db::wp::SP_TYPE_P_DEF:
        case db::wp::SP_TYPE_ENEMY_MDEF:
        case db::wp::SP_TYPE_P_MDEF:
        case db::wp::SP_TYPE_HP_REC:
        case db::wp::SP_TYPE_DEFMDEFUP:
        case db::wp::SP_TYPE_CASTUP:
        case db::wp::SP_TYPE_XPUP:
        case db::wp::SP_TYPE_GUARDUP:
        case db::wp::SP_TYPE_HATE:
        case db::wp::SP_TYPE_GOLD:
        case db::wp::SP_TYPE_TENSIONUP:
        case db::wp::SP_TYPE_TENSION_CONT:
        case db::wp::SP_TYPE_DWALL:
        case db::wp::SP_TYPE_HIDEHEAL:
        case db::wp::SP_TYPE_LVGUARD:
        case db::wp::SP_TYPE_HPMAX:
        case db::wp::SP_TYPE_RATE_DAMAGE:
        case db::wp::SP_TYPE_BARRIERX:
        case db::wp::SP_TYPE_HP_REC_RATE:
            return ARGUMENT_NUMBER;
        case db::wp::SP_TYPE_ENCHANT_SWORD:
            return ARGUMENT_TEXT;
        default:
            return ARGUMENT_TYPE_NAME;
        case db::wp::SP_TYPE_NONE:
            return ARGUMENT_NONE;
    }
}

// The tests for ';' and '#' here and in LoadSpText are inferred, see db/TreasureTable.cpp: '\0' alone decides, so they
// leave no instructions, but without them the compiler optimises the second loop, which the game does not show.
void LoadSpTypesText() {
    const wchar_t* text;
    int position;
    atn::CsvU csv;
    sTypeTexts = new (MEMORY_TAG_3, "", "", 0) Text[NUM_TYPES];
    sConditionTexts = new (MEMORY_TAG_3, "", "", 0) Text[NUM_CONDITIONS];
    if (sTypeBuffer != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sTypesFileName, &size, 0x20);
    int length = 0;
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L';' && cell[0] != L'#' && cell[0] == L'\0') {
            csv.GetNextCell();
            length += wcslen(csv.GetNextCell()) + 1;
        }
    }
    sTypeBuffer = new (MEMORY_TAG_12, "", "", 0) wchar_t[length];

    int index = 0;
    position = 0;
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L';' && cell[0] != L'#' && cell[0] == L'\0') {
            csv.GetNextCell();
            text = csv.GetNextCell();
            atn::swprintf(&sTypeBuffer[position], L"%s\0", text);
            if (index < NUM_TYPES) {
                sTypeTexts[index].mText = &sTypeBuffer[position];
            }
            position += wcslen(text) + 1;
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

void LoadSpCondsText() {
    const wchar_t* text;
    int index;
    int position;
    int textSection;
    atn::CsvU csv;
    if (sConditionBuffer != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sCondsFileName, &size, 0x20);
    int count = 0;
    int length = 0;
    int section = 0;
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    while (csv.NextLine()) {
        if (section == 0) {
            if (csv.GetNextCell()[0] == L'\0') {
                if (csv.GetNextCell()[0] != L'\0') {
                    length += wcslen(csv.GetNextCell()) + 1;
                    count++;
                } else {
                    count = 0;
                    section++;
                }
            }
        } else if (section == 1) {
            if (csv.GetNextCell()[0] == L'\0') {
                if (csv.GetNextCell()[0] != L'\0') {
                    length += wcslen(csv.GetNextCell()) + 1;
                    count++;
                } else {
                    sAttributeTexts.Create(count);
                    count = 0;
                    section++;
                }
            }
        } else if (section == 2) {
            if (csv.GetNextCell()[0] == L'\0') {
                if (csv.GetNextCell()[0] != L'\0') {
                    length += wcslen(csv.GetNextCell()) + 1;
                    count++;
                } else {
                    sJobTexts.Create(count);
                    count = 0;
                    section++;
                }
            }
        } else if (section == 3) {
            if (csv.GetNextCell()[0] == L'\0') {
                if (csv.GetNextCell()[0] != L'\0') {
                    length += wcslen(csv.GetNextCell()) + 1;
                    count++;
                } else {
                    sRaceTexts.Create(count);
                    count = 0;
                    section++;
                }
            }
        } else if (section == 4) {
            if (csv.GetNextCell()[0] == L'\0') {
                if (csv.GetNextCell()[0] != L'\0') {
                    length += wcslen(csv.GetNextCell()) + 1;
                    count++;
                } else {
                    sActionTexts.Create(count);
                    count = 0;
                    section++;
                }
            }
        } else if (section == 5) {
            if (csv.GetNextCell()[0] == L'\0') {
                if (csv.GetNextCell()[0] != L'\0') {
                    length += wcslen(csv.GetNextCell()) + 1;
                    count++;
                } else {
                    sComboTexts.Create(count);
                    count = 0;
                    section++;
                }
            }
        } else if (section == 6) {
            if (csv.GetNextCell()[0] == L'\0') {
                if (csv.GetNextCell()[0] != L'\0') {
                    length += wcslen(csv.GetNextCell()) + 1;
                    count++;
                } else {
                    sBadConditionTexts.Create(count);
                    count = 0;
                    section++;
                }
            }
        } else {
            break;
        }
    }
    if (count > 0) {
        sBadConditionTexts.Create(count);
    }
    sConditionBuffer = new (MEMORY_TAG_12, "", "", 0) wchar_t[length];

    index = 0;
    position = 0;
    textSection = 0;
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    while (csv.NextLine()) {
        if (textSection == 0) {
            if (csv.GetNextCell()[0] == L'\0') {
                if (csv.GetNextCell()[0] != L'\0') {
                    text = csv.GetNextCell();
                    atn::swprintf(&sConditionBuffer[position], L"%s\0", text);
                    if (index < NUM_CONDITIONS) {
                        sConditionTexts[index].mText = &sConditionBuffer[position];
                    }
                    position += wcslen(text) + 1;
                    index++;
                } else {
                    index = 0;
                    textSection++;
                }
            }
        } else if (textSection == 1) {
            if (csv.GetNextCell()[0] == L'\0') {
                const wchar_t* cell = csv.GetNextCell();
                if (cell[0] != L'\0') {
                    int argument = atn::atoi(cell);
                    text = csv.GetNextCell();
                    atn::swprintf(&sConditionBuffer[position], L"%s\0", text);
                    sAttributeTexts[index].mArgument = argument;
                    sAttributeTexts[index].mText.mText = &sConditionBuffer[position];
                    index++;
                    position += wcslen(text) + 1;
                } else {
                    index = 0;
                    textSection++;
                }
            }
        } else if (textSection == 2) {
            if (csv.GetNextCell()[0] == L'\0') {
                const wchar_t* cell = csv.GetNextCell();
                if (cell[0] != L'\0') {
                    int argument = atn::atoi(cell);
                    text = csv.GetNextCell();
                    atn::swprintf(&sConditionBuffer[position], L"%s\0", text);
                    sJobTexts[index].mArgument = argument;
                    sJobTexts[index].mText.mText = &sConditionBuffer[position];
                    index++;
                    position += wcslen(text) + 1;
                } else {
                    index = 0;
                    textSection++;
                }
            }
        } else if (textSection == 3) {
            if (csv.GetNextCell()[0] == L'\0') {
                const wchar_t* cell = csv.GetNextCell();
                if (cell[0] != L'\0') {
                    int argument = atn::atoi(cell);
                    text = csv.GetNextCell();
                    atn::swprintf(&sConditionBuffer[position], L"%s\0", text);
                    sRaceTexts[index].mArgument = argument;
                    sRaceTexts[index].mText.mText = &sConditionBuffer[position];
                    index++;
                    position += wcslen(text) + 1;
                } else {
                    index = 0;
                    textSection++;
                }
            }
        } else if (textSection == 4) {
            if (csv.GetNextCell()[0] == L'\0') {
                const wchar_t* cell = csv.GetNextCell();
                if (cell[0] != L'\0') {
                    int argument = atn::atoi(cell);
                    text = csv.GetNextCell();
                    atn::swprintf(&sConditionBuffer[position], L"%s\0", text);
                    sActionTexts[index].mArgument = argument;
                    sActionTexts[index].mText.mText = &sConditionBuffer[position];
                    index++;
                    position += wcslen(text) + 1;
                } else {
                    index = 0;
                    textSection++;
                }
            }
        } else if (textSection == 5) {
            if (csv.GetNextCell()[0] == L'\0') {
                const wchar_t* cell = csv.GetNextCell();
                if (cell[0] != L'\0') {
                    int argument = atn::atoi(cell);
                    text = csv.GetNextCell();
                    atn::swprintf(&sConditionBuffer[position], L"%s\0", text);
                    sComboTexts[index].mArgument = argument;
                    sComboTexts[index].mText.mText = &sConditionBuffer[position];
                    index++;
                    position += wcslen(text) + 1;
                } else {
                    index = 0;
                    textSection++;
                }
            }
        } else if (textSection == 6) {
            if (csv.GetNextCell()[0] == L'\0') {
                const wchar_t* cell = csv.GetNextCell();
                if (cell[0] != L'\0') {
                    int argument = atn::atoi(cell);
                    text = csv.GetNextCell();
                    atn::swprintf(&sConditionBuffer[position], L"%s\0", text);
                    sBadConditionTexts[index].mArgument = argument;
                    sBadConditionTexts[index].mText.mText = &sConditionBuffer[position];
                    index++;
                    position += wcslen(text) + 1;
                } else {
                    index = 0;
                    textSection++;
                }
            }
        } else {
            break;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

int MakeSpTypeText(wchar_t* text, const db::wp::SP* sp) {
    if (sp != 0) {
        int type = sp->mType;
        int value = sp->mValue;
        const wchar_t* format = sTypeTexts[type].c_str();
        switch (type) {
            case db::wp::SP_TYPE_DAMAGEX:
            case db::wp::SP_TYPE_SPEEDSHOT:
                atn::swprintf(text, format, value / 10.0f);
                return 1;
            case db::wp::SP_TYPE_CRITICAL:
            case db::wp::SP_TYPE_GAUGE_REC_UP:
            case db::wp::SP_TYPE_HPDR:
            case db::wp::SP_TYPE_P_HPDR:
            case db::wp::SP_TYPE_COMBO_CONT:
            case db::wp::SP_TYPE_SPEEDUP:
            case db::wp::SP_TYPE_ENEMY_DEF:
            case db::wp::SP_TYPE_P_DEF:
            case db::wp::SP_TYPE_ENEMY_MDEF:
            case db::wp::SP_TYPE_P_MDEF:
            case db::wp::SP_TYPE_POWUP:
            case db::wp::SP_TYPE_P_POWUP:
            case db::wp::SP_TYPE_DEFMDEFUP:
            case db::wp::SP_TYPE_CASTUP:
            case db::wp::SP_TYPE_XPUP:
            case db::wp::SP_TYPE_GUARDUP:
            case db::wp::SP_TYPE_HATE:
            case db::wp::SP_TYPE_GOLD:
            case db::wp::SP_TYPE_TENSIONUP:
            case db::wp::SP_TYPE_TENSION_CONT:
            case db::wp::SP_TYPE_DWALL:
            case db::wp::SP_TYPE_HIDEHEAL:
            case db::wp::SP_TYPE_LVGUARD:
            case db::wp::SP_TYPE_HPMAX:
            case db::wp::SP_TYPE_RATE_DAMAGE:
            case db::wp::SP_TYPE_DIFFUSIONX:
            case db::wp::SP_TYPE_BARRIERX:
            case db::wp::SP_TYPE_LIFEMAX:
            case db::wp::SP_TYPE_HP_REC_RATE:
                atn::swprintf(text, format, value);
                return 1;
            case db::wp::SP_TYPE_ENCHANT_SWORD:
                atn::swprintf(text, format, sAttributeTexts[value].mText.c_str());
                return 1;
            default:
                atn::swprintf(text, format);
                return 1;
            case db::wp::SP_TYPE_NONE:
                return 0;
        }
    }
    return 0;
}

int MakeSpCondText(wchar_t* text, int condition, int argument) {
    const wchar_t* format = sConditionTexts[condition].c_str();
    switch (condition) {
        case db::wp::SP_COND_ANY:
            text[0] = L'\0';
            return 1;
        case db::wp::SP_COND_VS_ATTRIBUTE:
            atn::swprintf(text, format, GetArgumentText(sAttributeTexts, argument));
            return 1;
        case db::wp::SP_COND_VS_CLASS:
            atn::swprintf(text, format, GetArgumentText(sJobTexts, argument));
            return 1;
        case db::wp::SP_COND_VS_RACE:
            atn::swprintf(text, format, GetArgumentText(sRaceTexts, argument));
            return 1;
        case db::wp::SP_COND_VS_ACTION:
            atn::swprintf(text, format, GetArgumentText(sActionTexts, argument));
            return 1;
        case db::wp::SP_COND_COMBO: {
            const wchar_t* name = GetArgumentText(sComboTexts, argument);
            if (argument == 0) {
                atn::swprintf(text, format, name);
            } else {
                const ArmsParam* weapon = GetArmsParam(0, argument + 300);
                if (weapon == 0) {
                    break;
                }
                wchar_t weaponName[256];
                atn::swprintf(weaponName, name, weapon->mName);
                atn::swprintf(text, format, weaponName);
            }
            return 1;
        }
        case db::wp::SP_COND_VS_BAD_CONDITION:
            atn::swprintf(text, format, GetArgumentText(sBadConditionTexts, argument));
            return 1;
        case db::wp::SP_COND_MODEL: {
            const db::CharaIdTable* table = 0;
            for (unsigned int i = 0; i < db::GetCharaIdTableSize(); i++) {
                // BUG: when no id fits, table is the last one and not 0.
                table = db::GetCharaIdTableFromIndex(i);
                if (strlen(table->mFileName) >= 13) {
                    int id = atoi(table->mFileName + 2) * 10000 + atoi(table->mFileName + 8) * 100 +
                             atoi(table->mFileName + 11);
                    if (id == argument) {
                        break;
                    }
                }
            }
            if (table == 0) {
                break;
            }
            atn::swprintf(text, format, table->mName);
            return 1;
        }
        default:
            atn::swprintf(text, format);
            return 1;
        case db::wp::SP_COND_NONE:
            break;
    }
    return 0;
}

void LoadSpText() {
    const wchar_t* text;
    int position;
    atn::CsvU csv;
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    int length = 0;
    sSkillTextNum = 0;
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L';' && cell[0] != L'#' && cell[0] == L'\0') {
            csv.GetNextCell();
            csv.GetNextCell();
            csv.GetNextCell();
            length += wcslen(csv.GetNextCell()) + 1;
            sSkillTextNum++;
        }
    }
    sSkillBuffer = new (MEMORY_TAG_12, "", "", 0) wchar_t[length];
    sSkillTexts = new (MEMORY_TAG_3, "", "", 0) SkillText[sSkillTextNum];

    int index = 0;
    position = 0;
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L';' && cell[0] != L'#' && cell[0] == L'\0') {
            int type = atn::atoi(csv.GetNextCell());
            int condition = atn::atoi(csv.GetNextCell());
            int argument = atn::atoi(csv.GetNextCell());
            text = csv.GetNextCell();
            atn::swprintf(&sSkillBuffer[position], L"%s\0", text);
            sSkillTexts[index].mType = type;
            sSkillTexts[index].mCondition = condition;
            sSkillTexts[index].mArgument = argument;
            sSkillTexts[index].mText = &sSkillBuffer[position];
            position += wcslen(text) + 1;
            int showsRate = atn::atoi(csv.GetNextCell());
            sSkillTexts[index].mShowsRate = showsRate;
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

// Inferred: inlined in GetCombinedText, whose code asks for a function. The name is descriptive.
static inline int GetConditionText(wchar_t* text, const db::wp::SP* sp) {
    if (sp != 0) {
        return MakeSpCondText(text, sp->mCondition, sp->mArgument);
    }
    return 0;
}

// Condition and effect without a text of their own. Always inlined and not in the game as a function of its own; the
// name is descriptive.
int GetCombinedText(wchar_t* text, const db::wp::SP* sp) {
    if (sp != 0) {
        wchar_t condition[256];
        wchar_t type[256];
        memset(condition, 0, sizeof(condition));
        memset(type, 0, sizeof(type));
        if (GetConditionText(condition, sp) && MakeSpTypeText(type, sp)) {
            if (condition[0] != L'\0') {
                atn::swprintf(text, L"%s %s\0", condition, type);
            } else {
                atn::swprintf(text, L"%s\0", type);
            }
            return 1;
        }
    }
    return 0;
}

int MakeSpText(wchar_t* text, const db::wp::SP* sp) {
    if (sp != 0) {
        const SkillText* skill = GetSkillText(sp->mType, sp->mCondition, sp->mArgument);
        if (skill != 0 && skill->mText[0] != L'\0') {
            switch (GetArgumentFormat(sp->mType)) {
                case ARGUMENT_NONE:
                    atn::swprintf(text, skill->mText);
                    break;
                case ARGUMENT_TEXT:
                    atn::swprintf(text, skill->mText, sAttributeTexts[sp->mValue].mText.c_str());
                    break;
                case ARGUMENT_TYPE_NAME:
                    atn::swprintf(text, skill->mText, sTypeTexts[sp->mType].c_str());
                    break;
                case ARGUMENT_NUMBER:
                    atn::swprintf(text, skill->mText, sp->mValue);
                    break;
                case ARGUMENT_NUMBER_50:
                    atn::swprintf(text, skill->mText, sp->mValue / 50 + 1);
                    break;
                case ARGUMENT_NUMBER_2:
                    atn::swprintf(text, skill->mText, sp->mValue / 2 + 1);
                    break;
                case ARGUMENT_TENTH:
                    atn::swprintf(text, skill->mText, sp->mValue / 10.0f);
                    break;
                case ARGUMENT_PERCENT:
                    atn::swprintf(text, skill->mText, 1.0f + sp->mValue / 100.0f);
                    break;
            }
            if (skill->mShowsRate != 0) {
                if (atn::GetLangType() == 2 || atn::GetLangType() == 3) {
                    atn::swprintf(text, L"%s(%d %%)", text, sp->mRate);
                } else {
                    atn::swprintf(text, L"%s(%d%%)", text, sp->mRate);
                }
            }
            return 1;
        }
        return GetCombinedText(text, sp);
    }
    return 0;
}
