#include "Sequence.h"

#include "BootTask.h"
#include "Config.h"
#include "GameLoadTask.h"
#include "GameTask.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "NewTitleTask.h"
#include "StrapTask.h"
#include "atn/SequenceControl.h"

Sequence* Sequence::instance_;

namespace {

// A sequence that starts the game at a fixed place.
struct StageEntry {
    const char* mName;  // 0 at the end of a table
    GameTask::Option mOption;
};

// The story flags for the town at noon.
void SetNoonTownFlags(GameTask* game) {
    game->SetGlobalFlag(0x14, 100, 0);
    game->SetGlobalFlag(0x72B, 100, 0);
    game->SetGlobalFlag(0x71E, 1, 0);
}

StageEntry s_demoStages[] = {
    {"Lizard's Cave 1", GameTask::Option(2, 4, 1, 101000, -1, 1)},
    {"Road To Castle (save point)", GameTask::Option(2, 8, 1, 102000, -1, 1)},
    {"Cryptoporticus", GameTask::Option(2, 19, 1, 302000, -1, 1)},
    {"Mansion", GameTask::Option(2, 7, 1, 303000, -1, 1)},
    {"Ruri Castle (kanan)", GameTask::Option(2, 29, 6, 405000, -1, 1)},
    {"Noon Town", GameTask::Option(1, 2, 1, 409000, -1, 1, SetNoonTownFlags)},
    {0, GameTask::Option(1, 1, 1, 0)},
};

StageEntry s_stages[] = {
    {"dg042_01 Lizard's Cave 5 01 -beta+-", GameTask::Option(2, 42, 1, 601000)},
    {"dg001_01 Mother's Chapel 01 -beta+-", GameTask::Option(2, 1, 1, 601000)},
    {"dg041_02 Ruri Castle(Postwar) -beta+-", GameTask::Option(2, 41, 2, 601000)},
    {"dg056_01 Ariel's 3 -beta+-", GameTask::Option(2, 56, 1, 107000)},
    {"dg060_02 Ruri Castle(Before the guard) -beta+-", GameTask::Option(2, 60, 2, 108000)},
    {"dg027_01 Trista's ship 01 -beta+-", GameTask::Option(2, 27, 1, 205000)},
    {"dg040_01 LastWorld 01 -beta+-", GameTask::Option(2, 40, 1, 508000)},
    {"dg067_01 Tasha battle -beta+-", GameTask::Option(2, 67, 1, 601000)},
    {"tw04_01  Noon Town(Postwar) -beta+-", GameTask::Option(1, 4, 1, 601000)},
    {"dg009_06 Arena 3 -beta+-", GameTask::Option(2, 9, 6, 601000)},
    {"dg043_01 Knight's Oath -beta+-", GameTask::Option(2, 43, 1, 601000)},
    {"dg066_01 Hill Outside Of Town -beta+-", GameTask::Option(2, 66, 1, 601000)},
    {"dg048_01 Observatory 1 -beta+-", GameTask::Option(2, 48, 1, 106000)},
    {"dg053_01 Observatory 2 -beta+-", GameTask::Option(2, 53, 1, 601000)},
    {"dg054_01 Observatory 3 -beta+-", GameTask::Option(2, 54, 1, 601000)},
    {"dg009_05 arena 2 -beta-", GameTask::Option(2, 9, 5, 407000)},
    {"dg032_01 gurg castle 01 -beta-", GameTask::Option(2, 32, 1, 408000)},
    {"dg033_01 ruri castle(false victory) 01 -beta-", GameTask::Option(2, 33, 1, 409000)},
    {"dg063_01 lizard's cave 3 01 -beta-", GameTask::Option(2, 63, 1, 409100)},
    {"dg034_01 ruri castle(conferment ceremony) 01 -beta-", GameTask::Option(2, 34, 1, 410000)},
    {"dg035_02 ruri castle(shell a castle) 02 -beta-", GameTask::Option(2, 35, 2, 501000)},
    {"dg036_01 fortress island 01 -beta-", GameTask::Option(2, 36, 1, 505000)},
    {"dg036_07 ruri castle (jill 01) -beta-", GameTask::Option(2, 36, 7, 505000)},
    {"dg037_01 gurg ship 3 01 -beta-", GameTask::Option(2, 37, 1, 506000)},
    {"dg039_01 lizard's cave 4 01 -beta-", GameTask::Option(2, 39, 1, 507000)},
    {"tw06_01  night town -5th-", GameTask::Option(1, 6, 1, 0)},
    {"dg058_01 chase a knucker -5th-", GameTask::Option(2, 58, 1, 401000)},
    {"dg014_08 military facilities -5th-", GameTask::Option(2, 14, 8, 0)},
    {"dg014_09 viewing deck -5th-", GameTask::Option(2, 14, 9, 0)},
    {"dg014_11 library room -5th-", GameTask::Option(2, 14, 11, 0)},
    {"dg016_01 gurg ship (town) 01 -5th-", GameTask::Option(2, 16, 1, 203000)},
    {"dg017_01 wrecked ship 01 -5th-", GameTask::Option(2, 17, 1, 203000)},
    {"dg020_01 darkness corridor 01 -5th-", GameTask::Option(2, 20, 1, 305000)},
    {"dg021_01 ruri castle (move) 01 -5th-", GameTask::Option(2, 21, 1, 401000)},
    {"dg022_01 trial ground 01 -5th-", GameTask::Option(2, 22, 1, 402000)},
    {"dg023_01 lizard's cave 2 01 -5th-", GameTask::Option(2, 23, 1, 403000)},
    {"dg024_02 ruri castle (raided) 02 -5th-", GameTask::Option(2, 24, 2, 404000)},
    {"dg025_01 turret underground 01 -5th-", GameTask::Option(2, 25, 1, 502000)},
    {"dg025_04 ayatsuri no ryoiki -5th-", GameTask::Option(2, 25, 4, 502000)},
    {"dg029_02 ruri castle (escape) 02 -5th-", GameTask::Option(2, 29, 2, 405000)},
    {"dg030_01 ruri castle (sneak) 01 -5th-", GameTask::Option(2, 30, 1, 406000)},
    {"dg031_01 ruri castle (arrival) 01 -5th-", GameTask::Option(2, 31, 1, 407000)},
    {"dg018_01 mysterious forest 01 -alpha-", GameTask::Option(2, 18, 1, 203000)},
    {"dg019_01 cryptoporticus 01 -alpha-", GameTask::Option(2, 19, 1, 302000)},
    {"dg026_01 underpass 01 -alpha-", GameTask::Option(2, 26, 1, 504000)},
    {"tw01_01  sunset town -2nd-", GameTask::Option(1, 1, 1, 0)},
    {"tw02_01  noon town -3rd-", GameTask::Option(1, 2, 1, 0)},
    {"tw03_01  night town (fireworks) -4th-", GameTask::Option(1, 3, 1, 0)},
    {"dg001_01 abbey -1st-", GameTask::Option(2, 1, 1, 602000)},
    {"dg002_01 ship01 -2nd-", GameTask::Option(2, 2, 1, 201000)},
    {"dg003_01 tavern -2nd-", GameTask::Option(2, 3, 1, 303000)},
    {"dg004_01 lizard01 -3rd-", GameTask::Option(2, 4, 1, 101000)},
    {"dg005_01 castle01 -3rd-", GameTask::Option(2, 5, 1, 108000)},
    {"dg006_01 cliff01 -3rd-", GameTask::Option(2, 6, 1, 110000)},
    {"dg007_01 mansion -3rd-", GameTask::Option(2, 7, 1, 303000)},
    {"dg008_01 road for castle -4th-", GameTask::Option(2, 8, 1, 102000)},
    {"dg009_01 arena01 -4th-", GameTask::Option(2, 9, 1, 103000)},
    {"dg010_01 storehouse01 -4th-", GameTask::Option(2, 10, 1, 105000)},
    {"dg011_01 lizards' gallery01  -4th-", GameTask::Option(2, 11, 1, 303000)},
    {"dg012_01 gurgbase01 -4th-", GameTask::Option(2, 12, 1, 204000)},
    {"dg013_01 harbor -4th-", GameTask::Option(2, 13, 1, 503000)},
    {"dg014_01 ball court -4th-", GameTask::Option(2, 14, 1, 301000)},
    {"dg014_02 large hall -4th-", GameTask::Option(2, 14, 2, 301000)},
    {"dg014_03 patio -4th-", GameTask::Option(2, 14, 3, 301000)},
    {"dg014_04 arganan's room -4th-", GameTask::Option(2, 14, 4, 301000)},
    {"dg014_05 interrogation center -4th-", GameTask::Option(2, 14, 5, 301000)},
    {"dg014_06 cage -4th-", GameTask::Option(2, 14, 6, 301000)},
    {"dg014_07 deep underground -4th-", GameTask::Option(2, 14, 7, 301000)},
    {"dg015_01 ariel's -4th-", GameTask::Option(2, 15, 1, 0)},
    {"Game", GameTask::Option(2, 1, 1, 0)},
    {0, GameTask::Option(1, 1, 1, 0)},
};

StageEntry s_testStages[] = {
    {"dg999_01 throw test", GameTask::Option(2, 999, 1, 0)},
    {"dg999_02 simple test", GameTask::Option(2, 999, 2, 0)},
    {"dg999_04 crowd test", GameTask::Option(2, 999, 4, 0)},
    {"dg999_05 battle test", GameTask::Option(2, 999, 5, 0)},
    {"dg999_96 shop test", GameTask::Option(2, 999, 96, 0)},
    {"dg999_97 npc test", GameTask::Option(2, 999, 97, 0)},
    {"dg999_98 simple map", GameTask::Option(2, 999, 98, 0)},
    {"dg999_20 test dungeon A1", GameTask::Option(2, 999, 20, 0)},
    {"dg999_20 test dungeon A2", GameTask::Option(2, 999, 24, 0)},
    {"dg999_21 test dungeon B", GameTask::Option(2, 999, 21, 0)},
    {"dg999_26 damage test", GameTask::Option(2, 999, 26, 0)},
    {"dg999_27 chara test", GameTask::Option(2, 999, 27, 0)},
    {"dg999_10 damage test 2", GameTask::Option(2, 999, 10, 0)},
    {0, GameTask::Option(1, 1, 1, 0)},
};

}  // namespace

void Sequence::Create(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) Sequence(parent);
    }
}

void Sequence::SetNextSequence(const char* name) {
    if (atn::SequenceControl::m_pSequenceControl != 0) {
        atn::SequenceControl::m_pSequenceControl->SetNextId(
            atn::SequenceControl::m_pSequenceControl->GetSequenceId(name));
    }
}

void Sequence::AddSequences() {
    mHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const int>("Title", NewTitleTask::SetTask, -1));
    for (const StageEntry* entry = s_demoStages; entry->mName != 0; ++entry) {
        mHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const GameTask::Option>(entry->mName, GameTask::SetTask,
                                                                                     entry->mOption));
    }
    mHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const GameLoadTask::Option>(
        "GameLoadMultiplayer", GameLoadTask::SetTask, GameLoadTask::Option("Multiplayer", 1)));
    mHolder->Add(atn::SequenceHolder::SequenceUnit("Multiplayer", MP::Manager2::SetTask));
    mHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const GameLoadTask::Option>(
        "GameLoad", GameLoadTask::SetTask, GameLoadTask::Option("Game", 1)));
    mHolder->Add(atn::SequenceHolder::SequenceUnit("Strap", StrapTask::SetTask));
    mHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const GameTask::Option>(
        "Game", GameTask::SetTask, GameTask::Option(2, 4, 1, 101000, -1, 1)));
    mHolder->Add(atn::SequenceHolder::SequenceUnit("BootTask", BootTask::Create));
}

void Sequence::AddDebugSequences() {
    mDebugHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const int>("Title", NewTitleTask::SetTask, -1));
    for (const StageEntry* entry = s_stages; entry->mName != 0; ++entry) {
        mDebugHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const GameTask::Option>(
            entry->mName, GameTask::SetTask, entry->mOption));
    }
    mDebugHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const GameLoadTask::Option>(
        "GameLoadMultiplayer", GameLoadTask::SetTask, GameLoadTask::Option("Multiplayer", 1)));
    mDebugHolder->Add(atn::SequenceHolder::SequenceUnit("Multiplayer", MP::Manager2::SetTask));
    mDebugHolder->Add(atn::SequenceHolder::SequenceUnitParam1<const GameLoadTask::Option>(
        "GameLoad", GameLoadTask::SetTask, GameLoadTask::Option("Game", 1)));
}

// Inlined in Create. Its place here, behind the functions that call Add(const SequenceUnit&), follows from the order
// of the weak functions.
Sequence::Sequence(atn::Task* parent) : mParent(parent) {
    mHolder = new (MEMORY_TAG_1, "", "", 0) atn::SequenceHolder;
    mDebugHolder = new (MEMORY_TAG_1, "", "", 0) atn::SequenceHolder;
    mUnk0C = new (MEMORY_TAG_1, "", "", 0) atn::SequenceHolder;
    mUnk10 = new (MEMORY_TAG_1, "", "", 0) atn::SequenceHolder;
    atn::SequenceControl::SetTask(mParent, mHolder);
    if (Config::instance_->mUnk1B0 == 2) {
        AddSequence("BootTask", BootTask::Create);
    } else {
        AddSequences();
    }
    AddDebugSequences();
    SetNextSequence("BootTask");
}
