#pragma once
#ifndef CHARAMOTIONCOMMAND_H
#define CHARAMOTIONCOMMAND_H

#include "atn/LH_MotionCommandData.h"
#include "atn/Matrix3x4.h"
#include "atn/SoundHandle.h"

class CharaTask;

// Effects and sounds that a character plays at given motion frames. sizeof 0x34, constructor 0x80120F5C, destructor
// 0x80121048, LoadRequest 0x801210B4.
// The names of the members are descriptive, unless a comment says something else.
class CharaMotionCommand {
public:
    CharaMotionCommand();
    ~CharaMotionCommand();

    void LoadRequest(const char* name);  // 0x801210B4
    int GetMotionNo() const { return mMotionNo; }
    bool IsEnabled() const { return mEnabled; }  // inlined in Event::Actor::SaveState
    int IsLoading();                     // 0x801210C4
    void SetOwner(CharaTask* owner);     // 0x80121114, name descriptive, stores mOwner
    void Update();                       // 0x8012111C, name descriptive, runs the commands of the current frame
    void StopLoop(int atOnce);           // 0x80121E14, name descriptive, stops the looped effect and the sound

private:
    // 0x8012133C, name descriptive: result 1 if something was played;
    // found is set if the file has commands for the motion.
    int ExecCommands(const atn::MotionCommandData* data, int* found);

public:
    CharaTask* mOwner;                  // +0x00, owner of the commands
    int mMotionNo;                      // +0x04, last motion; never written by the constructor
    int mMotionSetNo;                   // +0x08, motion set with the largest weight; never written by the constructor
    int mUnk0C;                         // +0x0C, only set by the constructor
    bool mEnabled;                      // +0x10, initially 1; 0 stops everything
    bool mSeEnabled;                    // +0x11, initially 1; 0 switches the sounds off
    unsigned char mHasCommands;         // +0x12, initially 1; has the present motion commands
    atn::LH_MotionCommandData mFile;    // +0x14
    const atn::MotionCommandData* mData;  // +0x20, 0 until the file has been loaded
    const atn::EfpFile* mLoopEfp;         // +0x24, looped effect
    atn::SoundHandle mLoopSound;          // +0x28
    const atn::Matrix3x4* mLoopSoundMtx;  // +0x2C, node that mLoopSound follows, or 0
    unsigned int mMotionCrc;              // +0x30, CRC of the last motion file
};

#endif  // CHARAMOTIONCOMMAND_H
