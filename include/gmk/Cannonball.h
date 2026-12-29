#pragma once
#ifndef GMK_CANNONBALL_H
#define GMK_CANNONBALL_H

#include "GimmickCommon.h"
#include "atn/EfpFile.h"
#include "atn/SoundHandle.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace atn {
class ColliBase;
}  // namespace atn

namespace gmk {

class DropItem;

// sizeof 0x528 (allocation in Cannonball::SetTask). Vtable 0x8078CE90.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Cannonball : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,
        STATE_SET = 1,        // at the place of the scene
        STATE_CARRIED = 2,
        STATE_DROPPED = 3,
        STATE_ON_GROUND = 4,
        STATE_THROWN = 5,
        STATE_SHOT = 6,       // reaches the target after a given time
        STATE_MINE = 7,       // explodes when a character comes near
        STATE_EXPLODED = 8
    };
    Cannonball(atn::Task* parent, const gs::GimmickPoint* point);  // 0x803F9FA8
    virtual ~Cannonball();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled);
    virtual void Operate(CharaTask* chara);
    virtual bool IsActive();
    virtual void SetGimmickState(int state);

    float GetExplodeRadius() const;                                            // 0x803FB830
    void Explode(const atn::Vector3& pos, CharaTask* attacker, int ignoreTargetType);  // 0x803FB870, name descriptive
    void TriggerExplosion(const atn::Vector3& pos);  // 0x803FBC34, name descriptive

    // inlined in CharaTask::ApplyDamage, weak at 0x803FAE84, the name is descriptive
    void SetUserPlayerId(int playerId) { mUserPlayerId = playerId; }

    static Cannonball* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x803F9F34

    unsigned char GetUserPlayerId() const { return mUserPlayerId; }  // inlined in 0x804EB938, the name is descriptive
    // inlined in MP::Manager2::OnEvent, the name is descriptive
    void SetPendingMessage(int pendingMessage) { mPendingMessage = pendingMessage; }

private:
    atn::Model mModel;                   // +0xF4
    const gs::GimmickPoint* mPoint;      // +0x4C4
    CharaTask* mCarrier;                 // +0x4C8
    const atn::ColliBase* mIgnoreColli;  // +0x4CC
    int mTimer;                          // +0x4D0
    float mFallSpeed;                    // +0x4D4
    atn::Vector3 mThrowTarget;           // +0x4D8
    atn::Vector3 mVelocity;              // +0x4E4
    int mHitEnabled;                     // +0x4F0
    int mExplodeTime;                    // +0x4F4, csv EXPLODE_PARAM
    int mExplodeSkill;                   // +0x4F8, csv EXPLODE_PARAM
    int mResetParam;                     // +0x4FC
    atn::EfpFile mEfpExplode;            // +0x500
    atn::EfpFile mEfpCarry;              // +0x50C
    atn::SoundHandle mTimerSound;        // +0x518
    DropItem* mDropItem;                 // +0x51C, child task, 0x803FA0B4
    unsigned char mUserPlayerId;         // +0x520, 0xFF

public:
    int mPendingMessage;             // +0x524, -1; read directly by chr::ControlCannonLift (0x801A1548)
};

}  // namespace gmk

#endif  // GMK_CANNONBALL_H
