#pragma once
#ifndef GMK_SAVEPOINT_H
#define GMK_SAVEPOINT_H

#include "GameUI.h"
#include "GimmickCommon.h"
#include "atn/EfpFile.h"
#include "atn/ModelBase.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x348 (allocation in SavePoint::SetTask). Vtable 0x8078EED8.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class SavePoint : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_CLOSED = 0,  // not usable, as in battles
        STATE_OPEN = 1,
        STATE_NEAR = 2     // the player is near
    };
    SavePoint(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no),
          mModel(9),
          mFollowsBattle(1),
          mNearRadius(30.0f),
          mNearTimer(0.0f),
          mPoint(0),
          mIsEnabled(1),
          mIsTargeted(0) {
        mState = STATE_CLOSED;
        mHelpAction = GameUI::IconInfo::ICON_TALK;
        mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_SAVE;
    }
    virtual ~SavePoint();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled);
    virtual void Operate(CharaTask* chara);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* parent);
    virtual void SetGimmickState(int state);

    static SavePoint* SetTask(atn::Task* parent, int id, int no);  // 0x80435CE4
    static SavePoint* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80435DEC

private:
    void PlayEffect(const atn::EfpFile& efp);  // inlined in ScriptTrigger, descriptive name

    atn::ModelBase mModel;           // +0xF4
    atn::EfpFile mEfp[3];            // +0x308
    int mFollowsBattle;              // +0x32C, closed by battles and opened after them; 0: closed by the script
    float mNearRadius;               // +0x330
    float mNearTimer;                // +0x334
    const gs::GimmickPoint* mPoint;  // +0x338, only set by the SetTask that takes a point
    int mIsEnabled;                  // +0x33C
    int mIsTargeted;                 // +0x340
    unsigned char mUnk344[4];        // +0x344, never used
};

}  // namespace gmk

#endif  // GMK_SAVEPOINT_H
