#pragma once
#ifndef GAMESAVETASK_H
#define GAMESAVETASK_H

#include "GameSaveLoadCommon.h"
#include "GameTask.h"

class GameSaveBackground;

// sizeof 0x142E0. Creator 0x803B7944 with the constructor inlined in it, destructor 0x803B7A08, vtable 0x8078B508.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, unless a comment says something else.
class GameSaveTask : public GameSaveLoadCommon {
public:
    // Values of mState. Names descriptive, from what each value does.
    enum {
        STATE_INIT = 0,
        STATE_SELECT = 1,
        STATE_OVERWRITE = 2,  // asks whether the file is to be replaced
        STATE_CLOSE = 3,
        STATE_SAVING = 4,
        STATE_DELETING = 5
    };
    GameSaveTask(atn::Task* parent, GameSaveBackground* background)
        : GameSaveLoadCommon(parent), mOverwrite(0), mState(STATE_INIT), mBackground(background) {
        StartReadHeaders(-1);
    }
    virtual ~GameSaveTask();     // slot 0, 0x803B7A08
    virtual bool Query();        // slot 1, 0x803B7A60
    virtual void Execute();  // slot 2, 0x803B7AD0
    virtual void Draw();         // slot 3, 0x803B7E20

    // 0x803B7944. Named like the creators in LastWorld_tools.rso.
    static GameSaveTask* SetTask(atn::Task* parent, GameSaveBackground* background);

    void StartSave(int slot);    // 0x803B7FC8, name descriptive: saves the game
    void StartDelete(int slot);  // 0x803B807C, name descriptive: deletes a slot

    int mOverwrite;                   // +0xD68, 0x803B79BC: the question to overwrite is answered with yes
    int mState;                       // +0xD6C, 0x803B79C4
    GameSaveBackground* mBackground;  // +0xD70, the second constructor argument
    unsigned char mUnkD74[0xC];       // +0xD74, never used
    GameSaveWriteBuffer mBuffer;      // +0xD80, save file: a GameSaveDataHeader and 0x134A8 bytes of GameSaveData,
                                      // cleared at 0x803B79CC
};

#endif  // GAMESAVETASK_H
