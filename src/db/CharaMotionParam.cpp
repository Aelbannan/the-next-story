#include "db/CharaParam.h"

#include <std/basic_string.h>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

// Reads /boot/chara_motion_param.csv (0x80209300). The file name is descriptive.
static const char* const sFileName = "/boot/chara_motion_param.csv";

static db::MotionSpeed* sMotionSpeeds;
static unsigned int sMotionSpeedNum;
static db::MotionAttack* sMotionAttacks;
static unsigned int sMotionAttackNum;

void LoadCharaMotionParam() {
    unsigned int size = 0;
    char* data = atn::FileReadBuffer(sFileName, size, false);
    atn::Csv csv(data, size);

    // A line that starts with '@' tells which table the next lines belong to.
    int table = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if ((int)strlen(cell) == 0 || cell[0] == '#') {
            continue;
        }
        if (cell[0] == '@') {
            if (strcmp(cell, "@move") == 0) {
                table = 0;
            } else if (strcmp(cell, "@attack") == 0) {
                table = 1;
            }
            continue;
        }
        if (table == 1) {
            sMotionAttackNum++;
        }
        if (table != 1) {
            sMotionSpeedNum++;
        }
    }
    sMotionSpeeds = new (MEMORY_TAG_1, "", "", 0) db::MotionSpeed[sMotionSpeedNum];
    sMotionAttacks = new (MEMORY_TAG_1, "", "", 0) db::MotionAttack[sMotionAttackNum];

    table = 0;
    csv.SetData(data, size);
    int attackIndex = 0;
    int speedIndex = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if ((int)strlen(cell) == 0 || cell[0] == '#') {
            continue;
        }
        if (cell[0] == '@') {
            if (strcmp(cell, "@move") == 0) {
                table = 0;
            } else if (strcmp(cell, "@attack") == 0) {
                table = 1;
            }
            continue;
        }
        if (table == 1) {
            db::MotionAttack& attack = sMotionAttacks[attackIndex];
            attack.mNameCrc = atn::crc32(cell);
            attack.mCount = atoi(csv.GetNextCell());
            for (unsigned int i = 0; i < 4; i++) {
                attack.mStart[i] = atn::atof(csv.GetNextCell());
                attack.mEnd[i] = atn::atof(csv.GetNextCell());
            }
            for (unsigned int i = 0; i < 4; i++) {
                attack.mHitEffectNos[i] = atoi(csv.GetNextCell());
            }
            for (unsigned int i = 0; i < 4; i++) {
                const char* name = csv.GetNextCell();
                if (strcmp(name, "") == 0) {
                    attack.mDamageMotionNos[i] = -1;
                } else {
                    attack.mDamageMotionNos[i] = db::GetMotionIdFromMotionName(name);
                }
            }
            for (unsigned int i = 0; i < 4; i++) {
                const char* name = csv.GetNextCell();
                if (strcmp(name, "") == 0) {
                    attack.mKnockdownMotionNos[i] = -1;
                } else {
                    attack.mKnockdownMotionNos[i] = db::GetMotionIdFromMotionName(name);
                }
            }
            attackIndex++;
        } else {
            db::MotionSpeed& speed = sMotionSpeeds[speedIndex];
            speed.mNameCrc = atn::crc32(cell);
            speed.mSpeed = atn::atof(csv.GetNextCell());
            speedIndex++;
        }
    }
    atn::FileFreeBuffer(data, false);
}

const db::MotionSpeed* FindMotionSpeed(const char* motionName) {
    unsigned int crc = atn::crc32(atn::FileGetLeaf(motionName).c_str());
    for (unsigned int i = 0; i < sMotionSpeedNum; i++) {
        if (crc == sMotionSpeeds[i].mNameCrc) {
            return &sMotionSpeeds[i];
        }
    }
    return 0;
}

const db::MotionAttack* FindMotionAttack(const char* motionName) {
    unsigned int crc = atn::crc32(atn::FileGetLeaf(motionName).c_str());
    for (unsigned int i = 0; i < sMotionAttackNum; i++) {
        if (crc == sMotionAttacks[i].mNameCrc) {
            return &sMotionAttacks[i];
        }
    }
    return 0;
}
