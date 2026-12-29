#pragma once
#ifndef GAMESOUNDCONTROL_H
#define GAMESOUNDCONTROL_H

#include "atn/MindowsScopePtr.h"
#include "atn/Task.h"
#include "atn/static_vector.h"

// sizeof 0x88. Creator 0x803CD9A8 with the constructor inlined in it, destructor 0x803CDA5C, vtable 0x8078BDD0.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, unless a comment says something else.
class GameSoundControl : public atn::Task {
public:
    // Saved playback position of one piece of music, sizeof 0x8 (0x803CE074, 0x803CE0B4). The name is descriptive.
    struct BgmPosition {
        unsigned int mSoundId;  // +0x00
        int mPosition;          // +0x04
    };

    explicit GameSoundControl(atn::Task* parent)
        : atn::Task(parent), mUnk4C(0), mUnk50(0), mUnk54(0), mUnk58(0), mUnk5C(0.5f), mUnk60(15) {}
    virtual ~GameSoundControl();  // slot 0, 0x803CDA5C
    virtual void Execute();       // slot 2, 0x803CDCA0

    // 0x803CD9A8. Named like the creators in LastWorld_tools.rso.
    static GameSoundControl* SetTask(atn::Task* parent);

    void StartBirdViewBgm();                                   // 0x803CDAE4, name descriptive
    void EndBirdViewBgm();                                // 0x803CDB64, name descriptive: empty
    void StartBattleBgm();                                // 0x803CDB68, name descriptive
    void StartBattleEndBgm();                             // 0x803CDC48, name descriptive
    void UpdateSituationBgm();                            // 0x803CDF84, name descriptive
    void fn_803CE070();                                   // 0x803CE070, empty; called when the field menu closes
    int GetBgmPosition(unsigned int sound) const;         // 0x803CE074, name descriptive, saved position in ms, or -1
    // 0x803CE0B4, name descriptive, saves position of up to 4 pieces of music
    int SaveBgmPosition(unsigned int sound, int position);

    // 0x803CE148, name in LastWorld_tools.rso; GameTask takes this one of the two if the map is not like a town.
    static unsigned int GetSoundHeapSizeDungeon();
    static unsigned int GetSoundHeapSizeTown();  // 0x803CE154, name descriptive, after the one above

    static GameSoundControl* GetInstance() { return instance_; }
    static GameSoundControl* instance_;  // 0x8087F480, name as in the other task singletons

    atn::MindowsScopePtr mMindows;                     // +0x48, destroyed at 0x803CDAA8
    int mUnk4C;                                        // +0x4C, 0x803CDA20, only set by the constructor
    int mUnk50;                                        // +0x50, 0x803CDA24, only set by the constructor
    int mUnk54;                                        // +0x54, 0x803CDA28, only set by the constructor
    int mUnk58;                                        // +0x58, 0x803CDA2C, only set by the constructor
    float mUnk5C;                                      // +0x5C, 0x803CDA30, only set by the constructor
    int mUnk60;                                        // +0x60, 0x803CDA34, only set by the constructor
    atn::static_vector<BgmPosition, 4> mBgmPositions;  // +0x64, 0x803CDA38
};

int IsTownLikeMap(int mapType, int mapId, int mapSubId);  // 0x803CE160, name descriptive: a town, 2-16 or 2-68-1
// 0x803CE278, name descriptive: map whose environment sound goes on, at a lower volume, while music plays
int IsEnvSeKeptMap(int mapType, int mapId, int mapSubId);

#endif  // GAMESOUNDCONTROL_H
