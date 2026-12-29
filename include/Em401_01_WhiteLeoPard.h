#pragma once
#ifndef EM401_01_WHITELEOPARD_H
#define EM401_01_WHITELEOPARD_H

#include "BattleTask.h"
#include "EnemyTask.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x15A8 (operator new before 0x805A57AC). Constructor 0x8031EB3C, destructor 0x8031EC5C, vtable 0x80788A10.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em401_01_WhiteLeoPard : public EnemyTask {
public:
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_DASH_READY = 6,  // looks at mDashTarget during mRushWait
        ACTION_MODE_DASH = 7         // at mDashSpeed
    };

    Em401_01_WhiteLeoPard(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em401_01_WhiteLeoPard();                     // slot 0  0x8031EC5C
    virtual bool Query();                                 // slot 1  0x8031ECDC
    virtual void Execute();                               // slot 2  0x8031F654
    virtual void Draw();                                  // slot 3  0x8031F810
    virtual void UpdateCollision();                       // slot 6  0x80321BCC
    virtual void ControlMotion();                         // slot 7  0x8032130C
    // slot 11 0x803209D0
    virtual void ControlActionSub(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara);
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x8031FBFC
    virtual void InitDamageSphere();                      // slot 18 0x80321E20
    virtual void UpdateDamageSphere();                    // slot 19 0x8032268C

    void SelectTarget();                      // 0x8031FAA4, name descriptive: looks for a target
    void ReactToDamage(AttackInfo& info);     // 0x8031FD34, name descriptive: called by Damaged
    void UpdateAction();                      // 0x8031FE4C, name descriptive: per-frame part of mActionMode
    void UpdateMove();                        // 0x803202E0, name descriptive: moves the character
    // 0x803209E0, name descriptive
    void TurnAndMove(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara);
    // 0x80321724, name descriptive: motion callback
    void MotionCallback(atn::MotionBuffer* buffers, int count);
    // 0x80321900, name descriptive: node callback
    void NodeCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node);
    void StartDash();                         // 0x803227A0, name descriptive: starts ACTION_MODE_DASH
    void UpdateDash();                        // 0x80322AD4, name descriptive: ACTION_MODE_DASH


    void InitMindows();                       // removed by the linker, see the source

    // Inlined at 0x80320888; the name is descriptive.
    void StartRush(CharaTask* target) {
        mActionMode = ACTION_MODE_DASH_READY;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mHitId = BattleTask::instance_->GetHitId();
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 1, 0, 0.1f, 1);
        mRushWait = 30;
        mDashTarget = target;
    }

    unsigned char mUnk14B0[0x10];   // +0x14B0, never used
    float mUnk14C0;                 // +0x14C0, 0x8031EBC0, only set by the constructor
    float mBodyTurn;                // +0x14C4, 0x8031EBC4
    float mUnk14C8;                 // +0x14C8, 0x8031EBC8, only set by the constructor
    unsigned char mUnk14CC[0x28];   // +0x14CC, never used
    float mUnk14F4;                 // +0x14F4, 0x8031EC04, only cleared
    float mUnk14F8;                 // +0x14F8, 0x8031EC08, only cleared
    float mPointDistance;           // +0x14FC, 0x8031EC0C
    float mUnk1500;                 // +0x1500, 0x8031EC10, only cleared
    float mUnk1504;                 // +0x1504, 0x8031EC14, only cleared
    int mUnk1508;                   // +0x1508, 0x8031EC18, never read
    int mUnk150C;                   // +0x150C, 0x8031EC1C, never read
    int mUnk1510;                   // +0x1510, 0x8031EC20, only cleared
    int mUnk1514;                   // +0x1514, 0x8031EC24, only cleared
    float mUnk1518;                 // +0x1518, 0x8031EC28, never read
    float mUnk151C;                 // +0x151C, 0x8031EC2C, never read
    float mUnk1520;                 // +0x1520, 0x8031EC30, never read
    float mAttackDistance;          // +0x1524, 0x8031EC34
    float mRushDistance;            // +0x1528, 0x8031EC38
    float mUnk152C;                 // +0x152C, 0x8031EC3C, never read
    unsigned char mUnk1530[0x2C];   // +0x1530, never used
    int mBlinkFrame;                // +0x155C, 0x8031EBCC
    int mAttackWaitTimer;           // +0x1560, 0x8031EBD0
    int mAttackCount;               // +0x1564, 0x8031EBD4: attacks since the last walk to a point
    int mMovePointId;               // +0x1568, 0x8031EBD8
    unsigned int mPrevAttractHate;  // +0x156C, 0x8031EBDC, bit flags
    int mRushWait;                  // +0x1570, 0x8031FED4
    CharaTask* mDashTarget;         // +0x1574, 0x80320940
    float mDashDistance;            // +0x1578, 0x803228DC
    atn::Vector3 mDashDirection;    // +0x157C, 0x80322870
    float mDashSpeed;               // +0x1588, 0x803228FC
    atn::MindowsScopePtr mMindows;  // +0x158C, destroyed at 0x8031ECA0
    // The names are the labels of the debug folder, see InitMindows.
    int mDebugDisp;                 // +0x1590, 0x8031EBE4
    int mDamageIgnore;              // +0x1594, 0x8031EBE8
    float mReturnEndLength;         // +0x1598, 0x8031EBEC
    int mUpPhysicalAttack;          // +0x159C, 0x8031EBF0
    int mInterval;                  // +0x15A0, 0x8031EBF4, frames between attacks
    int mAttackTime;                // +0x15A4, 0x8031EBF8, attacks until the character walks to a point
};

#endif  // EM401_01_WHITELEOPARD_H
