#pragma once
#ifndef EM202FORESTSPIDER_H
#define EM202FORESTSPIDER_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1968 (operator new before 0x805A594C). Constructor 0x8027278C, destructor 0x80272E0C, vtable 0x807850E0.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em202ForestSpider : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6, ACTION_MODE_NORMAL_ATTACK = 7, ACTION_MODE_TACKLE = 8, ACTION_MODE_THREAD = 9,
        ACTION_MODE_PULL = 10, ACTION_MODE_SWALLOW = 11, ACTION_MODE_THREAD_CUT = 12, ACTION_MODE_REINFORCE = 13,
        ACTION_MODE_MOVE_REINFORCE = 14, ACTION_MODE_MOVE_THREAD = 15, ACTION_MODE_TURN = 16, ACTION_MODE_GUARDED = 17,
        ACTION_MODE_STOP = 18, ACTION_MODE_MOVE_SPIT_OUT = 19, ACTION_MODE_SPIT_OUT = 20
    };

    // A thread of the spider (the name is descriptive), sizeof 0xEC, constructor 0x80272C6C,
    // destructor 0x80272CF0 (both inline).
    struct Thread {
        Thread() : mActive(0), mHit(0), mFlightTimer(0), mIsTarget(0), mChara(0) {}

        int mActive;                  // +0x00, in use; its address is the owner given to the EffectManager
        int mHit;                     // +0x04, has it hit a character
        int mFlightTimer;             // +0x08, time left for the flight
        int mIsTarget;                // +0x0C, is the character the target
        atn::Vector3 mMove;           // +0x10, movement of one frame
        unsigned char mUnk1C[0xC];    // +0x1C, never used
        atn::Matrix3x4 mHeadMatrix;   // +0x28
        atn::Matrix3x4 mLineMatrix;   // +0x58
        CharaTask* mChara;            // +0x88, 0x8027A634
        atn::EfpFile mBs006aEfp;      // +0x8C
        atn::EffFile mBs006b01Eff;    // +0x98
        atn::EfpFile mBs006cEfp;      // +0xA4
        atn::EffFile mBs00901Eff;     // +0xB0
        atn::EffFile mBs01001Eff;     // +0xBC
        atn::EfpFile mBs011Efp;       // +0xC8
        atn::EfpFile mUc045Efp;       // +0xD4
        atn::EfpFile mBs011dEfp;      // +0xE0
    };

    Em202ForestSpider(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em202ForestSpider();                   // slot 0  0x80272E0C
    virtual bool Query();                           // slot 1  0x80272FB8
    virtual void Execute();                         // slot 2  0x80273970
    virtual void Draw();                            // slot 3  0x80273FE8
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x80274268
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x802744BC
    virtual void UpdateDamageSphere();              // slot 19 0x80274518
    virtual void StartGuarded(int noPush);          // slot 29 0x80274508
    virtual float GetConditionEffScale() const { return 5.0f; }  // slot 34 0x80279858
    virtual void ControlDead();                     // slot 57 0x80274F54
    // The names of slots 60 to 91 are descriptive.
    virtual void UpdateTarget();                    // slot 60 0x802745A0, new
    virtual void UpdateMove();                      // slot 61 0x802747D0, new
    virtual void SelectAction();                    // slot 62 0x80274CFC, new
    virtual void UpdateIdle();                      // slot 63 0x80274E7C, new
    virtual void UpdateAttack();                    // slot 64 0x80275094, new
    virtual void UpdateTackle();                    // slot 65 0x80275160, new
    virtual void UpdateThread();                    // slot 66 0x80275228, new
    virtual void UpdatePull();                      // slot 67 0x80275AFC, new
    virtual void UpdateSwallow();                   // slot 68 0x8027606C, new
    virtual void UpdateThreadCut();                 // slot 69 0x8027641C, new
    virtual void UpdateTurn();                      // slot 70 0x80276484, new
    virtual void UpdateReinforce();                 // slot 71 0x80276648, new
    virtual void UpdateMoveReinforce();             // slot 72 0x802766B8, new
    virtual void UpdateMoveThread();                // slot 73 0x802767B0, new
    virtual void UpdateGuardedAction();             // slot 74 0x80277A88, new
    virtual void UpdateStop();                      // slot 75 0x8027686C, new
    virtual void StartIdle();                       // slot 76 0x802768CC, new
    virtual void StartAttack();                     // slot 77 0x80276BF4, new
    virtual void StartTackle();                     // slot 78 0x80276B3C, new
    virtual void StartThread();                     // slot 79 0x80276CAC, new
    virtual void StartPull();                       // slot 80 0x80276E44, new
    virtual void StartSwallow();                    // slot 81 0x80276ECC, new
    virtual void StartThreadCut();                  // slot 82 0x802773F8, new
    virtual bool StartTurn(int mode);               // slot 83 0x80277478, new
    virtual void StartReinforce();                  // slot 84 0x802777CC, new
    virtual void StartMoveReinforce();              // slot 85 0x80277850, new
    virtual void StartMoveThread();                 // slot 86 0x802778B0, new
    virtual void StartDead();                       // slot 87 0x80276944, new
    virtual void StartGuardedAction();              // slot 88 0x80277AF0, new
    virtual void StartStop();                       // slot 89 0x80277968, new
    virtual const gs::WarpPoint* FindThreadPoint();  // slot 90 0x80278330, new
    virtual CharaTask* FindThreadTarget();          // slot 91 0x80276D58, new

    void ResetAction();  // 0x8027688C, name descriptive: starts an action: clears two counters, takes a hit id
    int IsCaught(const CharaTask* chara) const;  // 0x80277B84, name descriptive
    void PlayLegHits();  // 0x80277BC0, name descriptive
    // 0x80278218, name descriptive: middle of the player and the friends that are alive
    void GetPlayersCenter(atn::Vector3& result);
    // 0x80277DC4, name descriptive: lets the characters of mReinforceChara appear again
    void ReviveCharas();
    // 0x8027819C, name descriptive: is at most one character of mReinforceChara alive
    bool IsReinforceFew() const;
    int CanSeeChara(CharaTask* chara);  // 0x8027851C, name descriptive
    void HitThread(CharaTask* player, int index, int isTarget);  // inlined in UpdateThread, the name is descriptive
    void CreateThread(CharaTask* chara, int index, int isTarget);  // 0x80278634, name descriptive
    void EndThread(int index);  // 0x802790A0, name descriptive
    void EndAllThreads();  // 0x80279054, name descriptive
    void UpdateThreads();  // 0x80279280, name descriptive
    void CreateMindows();  // 0x802797DC, name descriptive

    std::vector<CharaTask*> mReinforceChara;  // +0x14B0, destroyed at 0x80272F78
    int mReinforceCenter;              // +0x14BC, "ReinforceCenter" in the file (0x80279E50)
    std::vector<const gs::WarpPoint*> mThreadPoint;  // +0x14C0, "ThreadPoint" in the file (0x80279ED4)
    const gs::WarpPoint* mGoalPoint;  // +0x14CC, 0x80277904
    CharaTask* mTurnTarget;                 // +0x14D0, 0x80277730
    CharaTask* mTarget;                     // +0x14D4, 0x80272824
    int mActionState;                       // +0x14D8, 0x802754BC
    int mActionTimer;                       // +0x14DC, 0x80272828
    int mThreadWait;                        // +0x14E0, 0x8027282C: frames until it uses the threads again
    int mAttackCount;                       // +0x14E4, 0x80272830: normal attacks and tackles
    int mAfterTurnAction;                   // +0x14E8, 0x80272834
    int mTurnProgress;                      // +0x14EC, 0x80272838
    float mTurnStartRotation;               // +0x14F0, 0x8027283C
    float mTurnEndRotation;                 // +0x14F4, 0x80272840
    int mIsFastMove;                        // +0x14F8, 0x80272844: on the way to a point, 2.5 times as fast
    int mReinforceTimer;                    // +0x14FC, 0x80272848
    int mLegHitTimer;                       // +0x1500, 0x8027284C
    float mAttackDist;                      // +0x1504, "AttackDist"
    int mAttackID;                          // +0x1508, "AttackID"
    int mTackleID;                          // +0x150C, "TackleID"
    float mStopDist;                        // +0x1510, "StopDist"
    float mGuardTheta;                      // +0x1514, "GuardTheta"
    int mAttackNum;                         // +0x1518, "AttackNum"
    int mUnk151C;                           // +0x151C, 0x80272868, only set by the constructor
    int mTackleNum;                         // +0x1520, "TackleNum"
    int mWaitTime;                          // +0x1524, "WaitTime"
    int mThreadCutStart;                    // +0x1528, 0x80272874: start value of mCanCutThreads
    int mReinforceCount;                    // +0x152C, "ReinforceCount"
    int mTargetMagicUser;                   // +0x1530, 0x8027287C: prefers a target that uses magic
    int mMagicHitCount;                     // +0x1534, 0x80272880
    Thread mThreads[4];                     // +0x1538, constructed at 0x80272884
    CharaTask* mThreadTarget;               // +0x18E8, 0x80272888
    CharaTask* mCaughtChara;                // +0x18EC, 0x80272890
    int mCanCutThreads;                     // +0x18F0, 0x80272894: the skill of the player can cut the threads
    atn::SoundHandle mUnk18F4;              // +0x18F4, constructed at 0x80272898, never used
    float mTurnStep;                        // +0x18F8, 0x802728A4
    float mPullSpeedMax;                    // +0x18FC, 0x80272938
    int mColliMask;                         // +0x1900, 0x8027293C
    int mCheckThreadCut;                    // +0x1904, 0x802728A8: one check for each skill of the player
    std::vector<CharaTask*> mCaughtCharas;  // +0x1908, destroyed at 0x80272EF4
    atn::EfpFile mBd003Efp;                 // +0x1914, constructed at 0x802728B8
    atn::EfpFile mUc007Efp;                 // +0x1920, constructed at 0x802728C0
    atn::EfpFile mSc00301bEfp;              // +0x192C, constructed at 0x802728C8
    atn::LH_Binary mParamFile;              // +0x1938, constructed at 0x802728D4
    atn::Color mBodyColor;                  // +0x1940, 0x8027290C
    atn::Color mModelColor;                 // +0x1950, set as one at 0x802798EC
    atn::MindowsScopePtr mMindows;          // +0x1960, destroyed at 0x80272E54
    int mDebugDisp;                         // +0x1964, debug label "DebugDisp"
};

#endif  // EM202FORESTSPIDER_H
