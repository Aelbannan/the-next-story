#include "db/CharaParam.h"

#include <stdlib.h>
#include <string.h>

#include "CharaTask.h"
#include "Config.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "db/Growth.h"

// Reads /boot/player_param.csv (0x80218BD4). The file name is descriptive.
static const char* const sFileName = "/boot/player_param.csv";
static const char* const sDemoFileName = "/boot/player_param_demo.csv";

enum { NUM_PLAYER_TYPES = 7, NUM_LEVELS = 32 };

static PlayerSkillParam* sPlayerParams;

void LoadPlayerParam() {
    int size;
    char* data =
        atn::Loader::sInstance->ReadFile(Config::instance_->mIsDemo != 0 ? sDemoFileName : sFileName, &size, 0x20);
    sPlayerParams = new (MEMORY_TAG_3, "", "", 0) PlayerSkillParam[NUM_PLAYER_TYPES * NUM_LEVELS];
    atn::Csv csv(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "begin") != 0 || strcmp(csv.GetNextCell(), "skill") != 0) {
            continue;
        }
        int playerType = atoi(csv.GetNextCell());
        int index = 0;
        while (csv.NextLine() && index < NUM_LEVELS) {
            cell = csv.GetNextCell();
            if (strcmp(cell, "end") == 0) {
                break;
            }
            // The tests for ';' and '#' are inferred, the other tables have them: '\0' alone decides, so they leave no
            // instructions. But the compiler then joins the tests and does not
            // optimise the loop around them, as in the game.
            if (cell[0] == ';' || cell[0] == '#' || cell[0] != '\0') {
                continue;
            }
            int level = atoi(csv.GetNextCell());
            int growth = atoi(csv.GetNextCell());
            int slot = atoi(csv.GetNextCell());
            if (growth <= 0) {
                continue;
            }
            if (sPlayerParams[index + playerType * NUM_LEVELS].mLevel < level) {
                index++;
            }
            for (int i = index; i < NUM_LEVELS; i++) {
                PlayerSkillParam& param = sPlayerParams[i + playerType * NUM_LEVELS];
                param.mPlayerType = playerType;
                param.mLevel = level;
                param.mLearned[growth] = 1;
                param.mSkills[slot] = growth;
            }
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

const PlayerSkillParam* GetPlayerSkillParam(const CharaTask* chara) {
    int playerType = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
    int level = chara->mStatus.mNakedParam.mLv;
    return GetPlayerSkillParam(playerType, level);
}

const PlayerSkillParam* GetPlayerSkillParam(int playerType, int level) {
    if (playerType < 0 || playerType >= NUM_PLAYER_TYPES) {
        return 0;
    }
    const PlayerSkillParam* result = 0;
    for (int i = 0; i < NUM_LEVELS; i++) {
        const PlayerSkillParam* param = &sPlayerParams[playerType * NUM_LEVELS + i];
        if (param->mLevel >= 0) {
            if (level < param->mLevel) {
                break;
            }
            result = param;
        }
    }
    return result;
}

// The number for one of the skills at a level, like db::GetPlayerSkill. Inlined in GetPlayerSkillId,
// the name is descriptive.
static inline int GetPlayerSkillNumber(int playerType, int level, int index) {
    const PlayerSkillParam* param = GetPlayerSkillParam(playerType, level);
    if (param != 0) {
        return GetSkillIdFromGrowthId(param->mSkills[index]);
    }
    return 0;
}

int GetPlayerSkillId(const CharaTask* chara, int index) {
    if (chara == 0) {
        return 0;
    }
    int playerType = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
    int level = chara->mStatus.mNakedParam.mLv;
    return GetPlayerSkillNumber(playerType, level, index);
}

const db::Skill* GetCharaSkill(const CharaTask* chara, int index) {
    if (chara == 0) {
        return 0;
    }
    int playerType = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
    int level = chara->mStatus.mNakedParam.mLv;
    return db::GetPlayerSkill(playerType, level, index);
}

namespace db {

const Skill* GetPlayerSkill(int playerType, int level, int index) {
    const PlayerSkillParam* param = GetPlayerSkillParam(playerType, level);
    if (param != 0) {
        return GetSkillFromGrowthId(param->mSkills[index]);
    }
    return 0;
}

}  // namespace db
