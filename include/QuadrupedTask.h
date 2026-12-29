#pragma once
#ifndef QUADRUPEDTASK_H
#define QUADRUPEDTASK_H

#include "CharaManager.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

// Enemy on four legs. sizeof 0x1568 (operator new(0x1568) at 0x805A5410). Constructor 0x80566424,
// destructor 0x805664E0, vtable 0x807956F8 (60 slots, none added). Base list: EnemyTask. Nothing
// derives from it: LastCocoonQuadruped is an EnemyTask of its own.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class QuadrupedTask : public EnemyTask {
public:
    QuadrupedTask(atn::Task* parent, int charaId);  // 0x80566424
    virtual ~QuadrupedTask();                       // slot 0, 0x805664E0
    virtual bool Query();                           // slot 1, 0x80566560
    virtual void Execute();                         // slot 2, 0x80566CF8
    virtual void Draw();                            // slot 3, 0x80566E94
    virtual void UpdateCollision();                 // slot 6, 0x80568B9C
    virtual void ControlMotion();                   // slot 7, 0x805682DC
    // slot 11, 0x8056795C
    virtual void ControlActionSub(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara);
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13, 0x80566F04
    virtual void StartMountle(const atn::Vector3& direction);  // slot 27, 0x80568DF0
    virtual void StartDropDown(const atn::Vector3& velocity);  // slot 33, 0x80568E6C

private:
    // The names are descriptive.
    void InitMindows();  // removed by the linker; only its texts "Quadruped" and "DebugDisp" are left (0x8075FE44)
    void UpdateAction();  // 0x80566FB8, name descriptive: called by Execute, handles the action mode
    // UpdateMove calls SelectAiAction, then one of the five functions behind it by mAIData.mActMode.
    bool SelectAiAction(CharaTask* chara);  // 0x80567428, name descriptive
    void UpdateMove();  // 0x80567600, name descriptive
    // 0x8056796C, name descriptive: moves the character
    void TurnAndMove(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara);
    // 0x805686F4, name descriptive: callback of the motions
    void MotionCallback(atn::MotionBuffer* buffers, int count);
    // 0x805688D0, name descriptive: callback of the nodes
    void NodeCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node);
    void CalcWaitMove(float* speed, atn::Vector3* rotation);  // 0x80568EE4, name descriptive
    void CalcTurnMove(float* speed, atn::Vector3* rotation);  // 0x80568F14, name descriptive
    void CalcPointMove(float* speed, atn::Vector3* rotation);  // 0x805693D0, name descriptive
    void CalcBattleMove(float* speed, atn::Vector3* rotation);  // 0x80569664, name descriptive
    void CalcAttackMove(float* speed, atn::Vector3* rotation);  // 0x8056A040, name descriptive

    float mUnk14B0;                  // +0x14B0, only set by the constructor
    float mBodyTurn;                 // +0x14B4, turn of the waist about y, limited per frame (Execute, NodeCallback)
    float mUnk14B8;                  // +0x14B8, only set by the constructor
    int mUnk14BC[4];                 // +0x14BC, never used
    float mHandHeight;               // +0x14CC, height of a hand node above node mReferenceNodeNo (0x80566560)
    int mUnk14D0[10];                // +0x14D0, never used
    float mUnk14F8;                  // +0x14F8, only cleared
    float mUnk14FC;                  // +0x14FC, only cleared
    float mTargetDistance;           // +0x1500, distance kept from the target (QuadrupedTask::CalcBattleMove)
    float mUnk1504;                  // +0x1504, only cleared
    float mUnk1508;                  // +0x1508, only cleared
    int mWaitFrameMin;               // +0x150C, least frames of a wait (QuadrupedTask::SelectAiAction)
    int mWaitFrameRand;              // +0x1510, the wait is longer by rand() % this (QuadrupedTask::SelectAiAction)
    int mUnk1514;                    // +0x1514, only cleared
    int mUnk1518;                    // +0x1518, only cleared
    float mUnk151C;                  // +0x151C, never read
    float mUnk1520;                  // +0x1520, never read
    float mUnk1524;                  // +0x1524, never read
    float mUnk1528;                  // +0x1528, never read
    float mUnk152C;                  // +0x152C, never read
    float mUnk1530;                  // +0x1530, never read
    int mUnk1534[11];                // +0x1534, never used
    atn::MindowsScopePtr mFolder;    // +0x1560, debug folder "Quadruped"
    int mDebugDisp;                  // +0x1564, set to 0 by the constructor and no other access; the text "DebugDisp"
};

#endif  // QUADRUPEDTASK_H
