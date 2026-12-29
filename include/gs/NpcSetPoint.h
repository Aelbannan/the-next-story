#pragma once
#ifndef GS_NPCSETPOINT_H
#define GS_NPCSETPOINT_H

#include "atn/SimpleArray.h"
#include "atn/Vector3.h"
#include "gs/BaseLocation.h"

namespace gs {

// One character placement of a map. sizeof 0x148 (element copy at 0x803C7A24).
//
// LastWorld_tools.rso has atn::SimpleArray<gs::NpcSetPoint>, which is returned by
// GameScene::GetEnemySetPointList(): GameScene +0x88, from which GameScene::CreateEnemy makes the enemies.
// The names of the members are descriptive, unless a comment says something else.
struct NpcSetPoint : public BaseLocation {
    // Bits of mFlags, also of CharaTask::mPointFlags. Names descriptive, from the uses in CharaTask and GameScene. No
    // name for 0x40 (no new arms at the start of the scene) and 0x2000 (for the hate, only in db::DUNGEON_HARBOR).
    enum {
        FLAG_NO_PUSH = 1,             // others do not push it away
        FLAG_FALL_DEAD = 2,           // a hit makes it fall to its death (CharaTask::StartFallDead)
        FLAG_LOOK = 4,                // looks at its target also without an AI
        FLAG_NO_SHADOW = 8,
        FLAG_REVIVABLE = 0x20,        // CharaTask::mIsRevivable
        FLAG_NO_TEXTURES = 0x80,      // begins without its textures
        FLAG_MOTION_MOVE = 0x100,     // CharaTask::SetMotionMoveFlags
        FLAG_KEEP_AI = 0x200,         // the AI does not change with the hate
        FLAG_SUMMONED = 0x400,        // CharaTask::IsSummoned
        FLAG_ALL_CONDITIONS = 0x800,  // all conditions of the pages count, not only the chapter
        FLAG_ATTRACT_FAR = 0x1000,    // its hate is attracted from any distance
        FLAG_COLLI_AT_HIPS = 0x4000,  // the collision object follows the hips
        FLAG_HEAVY = 0x8000,          // a friend that is hard to push
        FLAG_NO_SLIP = 0x10000
    };
    int mNumber;                     // +0x10, number in the file
    float mRotationY;                // +0x14
    int mFlag;                       // +0x18, column 「Flag」, never read
    int mAiNo;                       // +0x1C, number for the AI of an enemy without event pages
    int mCharaId;                    // +0x20, last constructor argument of the character
    int mPageAiNo;                   // +0x24, number for the AI while an event page is active
    int mWaitMotionNo;               // +0x28, waiting motion, 1 is MOTION_ID::CH_SWAP01; 0: none
    char mUserData[0x100];           // +0x2C, comma-separated text with entries such as "db_name=" (0x805A3D6C)
    int mFlags;                      // +0x12C, bit flags
    int mUnk130[3];                  // +0x130, read in a loop (0x803C78AC), never read
    int mPageMode;                   // +0x13C, condition bits (0x803C0714), see EventBox
    atn::SimpleArray<int> mPages;    // +0x140, numbers of the event pages
};

}  // namespace gs

#endif  // GS_NPCSETPOINT_H
