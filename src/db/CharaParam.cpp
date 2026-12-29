#include "db/CharaParam.h"

#include <boost/tokenizer.hpp>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads /boot/chara_param.csv (0x80209960). The file name is descriptive.

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

// Words of four columns; the parser stores their index.
static const char* const sAttributeWords[] = {"aN", "aI", "aF", "aW", "aE", "aH", "aD", "aS"};
static const char* const sRaceWords[] = {"SP", "HM", "GG", "LZ", "UD", "GI", "BS", "RN", "MN", "DM"};
static const char* const sJobWords[] = {"cX", "cF", "cM", "cH", "cA"};
static const char* const sSexWords[] = {"sN", "sM", "sW", "sR"};

static const char* const sFileName = "/boot/chara_param.csv";

static CharaParam* sCharaParams;
static int sCharaParamNum;

// Index of the text in the list, 0 if it is not there.
int GetWordIndex(const char* text, const char* const* words, int num) {  // 0x802098E0, name descriptive
    for (int i = 0; i < num; i++) {
        if (strcmp(text, words[i]) == 0) {
            return i;
        }
    }
    return 0;
}

void LoadCharaParam() {
    int size = 0;
    atn::Csv csv;
    if (sCharaParams != 0) {
        return;
    }
    char* data = atn::Loader::Order()->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        if ((int)strlen(csv.GetNextCell()) != 0) {
            sCharaParamNum++;
        }
    }
    sCharaParams = new (MEMORY_TAG_3, "", "", 0) CharaParam[sCharaParamNum];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        const char* name = csv.GetNextCell();
        if ((int)strlen(name) == 0) {
            continue;
        }
        memset(&sCharaParams[index], 0, sizeof(CharaParam));
        sCharaParams[index].mNameCrc = atn::crc32(name);
        csv.GetNextCell();
        sCharaParams[index].mLv = atoi(csv.GetNextCell());
        sCharaParams[index].mLevelAdd = atoi(csv.GetNextCell());
        sCharaParams[index].mGrowthCurveId = atoi(csv.GetNextCell());
        sCharaParams[index].mExp = atoi(csv.GetNextCell());
        sCharaParams[index].mStarNum = atoi(csv.GetNextCell());
        sCharaParams[index].mMaxLife = atoi(csv.GetNextCell());
        sCharaParams[index].mMaxHP = atoi(csv.GetNextCell());
        sCharaParams[index].mMaxMP = atoi(csv.GetNextCell());
        if (sCharaParams[index].mMaxMP <= 0) {
            sCharaParams[index].mMaxMP = 100;
        }
        sCharaParams[index].mAtk = atn::atof(csv.GetNextCell());
        sCharaParams[index].mMAtk = atn::atof(csv.GetNextCell());
        sCharaParams[index].mDef = atn::atof(csv.GetNextCell());
        sCharaParams[index].mMDef = atn::atof(csv.GetNextCell());
        sCharaParams[index].mGuardDefRate = atn::atof(csv.GetNextCell());
        sCharaParams[index].mGuardMDefRate = atn::atof(csv.GetNextCell());
        sCharaParams[index].mAgi = atoi(csv.GetNextCell());
        sCharaParams[index].mRange = atn::atof(csv.GetNextCell());
        sCharaParams[index].mSpread = atn::atof(csv.GetNextCell());
        sCharaParams[index].mShotMax = atoi(csv.GetNextCell());
        sCharaParams[index].mReloadTime = atoi(csv.GetNextCell());
        sCharaParams[index].mCriticalRate = atn::atof(csv.GetNextCell());
        sCharaParams[index].mPhysicalAvoidRate = atn::atof(csv.GetNextCell());
        sCharaParams[index].mKnockBackPower = atoi(csv.GetNextCell());
        sCharaParams[index].mKnockBackResist = atoi(csv.GetNextCell());
        sCharaParams[index].mMoveSpeed = atn::atof(csv.GetNextCell());
        sCharaParams[index].mHPRecovery = atn::atof(csv.GetNextCell());
        sCharaParams[index].mMPRecovery = atn::atof(csv.GetNextCell());
        if (sCharaParams[index].mMPRecovery <= 0.0f) {
            sCharaParams[index].mMPRecovery = 5.0f;
        }

        std::string cell(csv.GetNextCell());
        Tokenizer tokens(cell, boost::char_separator<char>(":"));
        int count = 0;
        for (Tokenizer::iterator it = tokens.begin(); it != tokens.end() && count < 7; it++) {
            sCharaParams[index].mAttributes[count] = atn::atof(it->c_str());
            count++;
        }
        cell = csv.GetNextCell();
        tokens.assign(cell, boost::char_separator<char>(":"));
        count = 0;
        for (Tokenizer::iterator it = tokens.begin(); it != tokens.end() && count < 7; it++) {
            sCharaParams[index].mAttributeResists[count] = atn::atof(it->c_str());
            count++;
        }

        sCharaParams[index].mHateDistance = atn::atof(csv.GetNextCell());
        sCharaParams[index].mDistanceHateMax = atoi(csv.GetNextCell());
        sCharaParams[index].mDistanceHateMin = atoi(csv.GetNextCell());
        sCharaParams[index].mPatience = atoi(csv.GetNextCell());
        sCharaParams[index].mTreasureId = atoi(csv.GetNextCell());
        sCharaParams[index].mJobType = atoi(csv.GetNextCell());
        for (int i = 0; i < 4; i++) {
            if (strcmp(csv.GetNextCell(), "") == 0) {
                sCharaParams[index].mArmsCategories[i] = 3;
                sCharaParams[index].mArmsNumbers[i] = 0;
            } else {
                if (strncmp(csv.GetCurrentCell(), "ws", 2) == 0) {
                    sCharaParams[index].mArmsCategories[i] = 0;
                } else if (strncmp(csv.GetCurrentCell(), "wg", 2) == 0) {
                    sCharaParams[index].mArmsCategories[i] = 1;
                } else {
                    sCharaParams[index].mArmsCategories[i] = 2;
                }
                sCharaParams[index].mArmsNumbers[i] = atoi(csv.GetCurrentCell() + 2);
            }
        }
        for (int i = 0; i < 4; i++) {
            SkillPack pack;  // the two numbers are written like an array
            int skillCount = 0;
            std::string skills(csv.GetNextCell());
            Tokenizer skillTokens(skills, boost::char_separator<char>(":"));
            for (Tokenizer::iterator it = skillTokens.begin(); it != skillTokens.end() && skillCount < 2; ++it) {
                pack.mSkillIds[skillCount] = atoi(it->c_str());
                skillCount++;
            }
            sCharaParams[index].mSkillPacks[i] = pack;
        }
        for (int i = 0; i < 5; i++) {
            sCharaParams[index].mProtectorNumbers[i] = atoi(csv.GetNextCell() + 2);
        }
        sCharaParams[index].mFlags = atoi(csv.GetNextCell());
        sCharaParams[index].mChantSpeedRate = atn::atof(csv.GetNextCell());
        sCharaParams[index].mAttribute = GetWordIndex(csv.GetNextCell(), sAttributeWords, 8);
        sCharaParams[index].mRace = GetWordIndex(csv.GetNextCell(), sRaceWords, 10);
        sCharaParams[index].mJob = GetWordIndex(csv.GetNextCell(), sJobWords, 5);
        sCharaParams[index].mSex = GetWordIndex(csv.GetNextCell(), sSexWords, 4);
        sCharaParams[index].mWeakPointMessageId = atoi(csv.GetNextCell());
        index++;
    }
    atn::Loader::Order()->FreeFile(data);
}

namespace db {

CharaParam* GetCharaParam(const char* name) {
    if (name != 0) {
        unsigned int crc = atn::crc32(name);
        for (int i = 0; i < sCharaParamNum; i++) {
            if (crc == sCharaParams[i].mNameCrc) {
                return &sCharaParams[i];
            }
        }
    }
    return sCharaParams;
}

}  // namespace db

CharaParam* GetCharaParamFromPlayerType(int playerType) {
    const db::CharaIdTable* chara = GetCharaIdTableFromPlayerType(playerType);
    if (chara != 0) {
        return db::GetCharaParam(chara->mParamName);
    }
    return 0;
}
