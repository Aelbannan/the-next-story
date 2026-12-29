#pragma once
#ifndef GMK_COFFIN_H
#define GMK_COFFIN_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/EfpFile.h"
#include "atn/SoundHandle.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gmk {

// sizeof 0x6A0 (allocation in Coffin::SetTask). Vtable 0x8078D818.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Coffin : public GimmickCommon {
public:
    // Values of mCharaKind. Names descriptive.
    enum { CHARA_KIND_NONE = 0, CHARA_KIND_ENEMY = 1, CHARA_KIND_PLAYER = 2 };
    // Values of mState. Names descriptive, from Execute and ScriptTrigger. The sides are those of the words
    // COLLI_AFTER_LEFT and COLLI_AFTER_RIGHT.
    enum {
        STATE_INIT = 0,          // Execute calls Start
        STATE_CLOSED = 1,
        STATE_OPEN_REQUEST = 2,
        STATE_OPEN_START = 3,    // the player begins to open it
        STATE_OPENING = 4,
        STATE_OPENED_LEFT = 5,   // mOpenSide is 0
        STATE_OPENED_RIGHT = 6   // mOpenSide is 1
    };
    Coffin(atn::Task* parent, const gs::GimmickPoint* point);  // 0x804114B4
    virtual ~Coffin();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetGimmickState(int state);

    static Coffin* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80411440

private:
    void WakeUpChara();  // inlined twice in ScriptTrigger; the name is descriptive
    void FindChara();    // 0x80412968

    atn::Model mModel;               // +0xF4
    atn::ColliObject mColli;         // +0x4C4
    atn::ColliObject mColliAfter[2];  // +0x54C
    const gs::GimmickPoint* mPoint;  // +0x65C
    atn::EfpFile mEfp;               // +0x660
    atn::EfpFile mOpenEfp[2];        // +0x66C
    atn::SoundHandle mUnk684;        // +0x684, never used
    int mEfpTimer;                   // +0x688
    int mOpenSide;                   // +0x68C
    int mOpenTimer;                  // +0x690
    int mCharaKind;                  // +0x694, who is in it: 0 nobody, it explodes, 1 an enemy, 2 a player
    CharaTask* mChara;               // +0x698
    unsigned char mUnk69C[4];        // +0x69C, never used
};

}  // namespace gmk

#endif  // GMK_COFFIN_H
