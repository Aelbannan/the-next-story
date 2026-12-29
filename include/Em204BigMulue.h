#pragma once
#ifndef EM204BIGMULUE_H
#define EM204BIGMULUE_H

#include "Event/CommonData.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliCapsule.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1AD0 (operator new before 0x805A5570). Constructor 0x802AC364, destructor 0x802B21FC, vtable 0x80785F0C.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em204BigMulue : public SpecialEnemyBase {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that update them and the words of the csv
    // file in the comments.
    enum {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_WAIT = 7,
        ACTION_MODE_TURN = 8,
        ACTION_MODE_WALK = 9,             // until the distance fits the attack
        ACTION_MODE_WALK_TO_CENTER = 10,  // GetWallCenter
        ACTION_MODE_BITE = 11,            // BiteID
        ACTION_MODE_BODY_PRESS = 12,      // PressID
        ACTION_MODE_STING = 13,           // ShootStings and TackleID
        ACTION_MODE_STAGGER = 14          // StaggerFrame, with the tumble (states 3 to 7)
    };
    // One capsule between two nodes, sizeof 0x1C, "Collision" in the text file. The name is the debug folder.
    struct PartsColli {
        Event::String mStartNode;  // +0x00
        Event::String mEndNode;    // +0x0C
        float mRadius;             // +0x18, multiplied with the collision radius
    };

    // One damage sphere at a node, sizeof 0x20, "DamageSphere" in the text file. The name is the debug folder.
    struct DamageColli {
        Event::String mNode;     // +0x00
        float mRadius;           // +0x0C, multiplied with the collision radius
        float mDamageSpeed;      // +0x10, column 「ダメージをくらう速度」 of db_em204_01_00.csv, never read
        atn::Vector3 mPosition;  // +0x14, position of the node (0x802ADC0C)
    };

    Em204BigMulue(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em204BigMulue();                             // slot 0  0x802B21FC
    virtual bool Query();                                 // slot 1  0x802AC590
    virtual void Execute();                               // slot 2  0x802AD930
    virtual void Draw();                                  // slot 3  0x802ADE54
    virtual void UpdateCollision();                       // slot 6  0x802AE674
    virtual void SetMindows(atn::MindowsFolder* parent);  // slot 10 0x802B1F2C
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802ADF34
    virtual void InitDamageSphere();                      // slot 18 0x802AE0B8
    virtual void UpdateDamageSphere();                    // slot 19 0x802AE558
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x802AEAC4
    virtual float GetConditionEffScale() const;           // slot 34 0x802B21F4
    virtual bool GetWallSlashTarget(atn::Vector3& target) const;  // slot 42 0x802B12C4
    // slot 43 0x802B12CC
    virtual boost::function<void(), std::allocator<void> > GetSpecialWallSlashFunc(CharaTask* chara);
    virtual void StartIdle();                             // slot 61 0x802AE070
    virtual void SetActionMode(int mode);                 // slot 62 0x802AEB08
    virtual void UpdateActionMode();                      // slot 63 0x802AF264
    virtual void UpdateAction();                          // slot 64 0x802AF7D8
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x802ADE58

    // Methods, by address. The names are descriptive.
    void ReadParameter(const char* text, unsigned int size);  // 0x802AC8E8, name descriptive: reads the text file
    // 0x802AE954, name descriptive: triggers the fragile objects that the enemy touches
    void BreakTouchedGimmicks();
    // 0x802B0430, name descriptive: 1: too far for the attack, -1: a wall is too near, 0: right
    int CheckAttackDistance(int mode, float* distance);
    // 0x802B07F0, name descriptive: walks to mWalkGoal; is it reached
    bool MoveToPoint(int radius);
    // 0x802B0D90, name descriptive: the centre between the walls; 0 if a wall is missing
    int GetWallCenter(atn::Vector3* center);
    // Turns to a position, or to the target if there is none; is the angle left above the limit (degrees).
    // 0x802B12D8, name descriptive
    bool TurnToPosition(const atn::Vector3* target, float rate, float limit, float maxStep);
    // 0x802B1744, name descriptive: starts a motion, 0: usual speed
    void StartMotion(int motionNo, int loop, float speed, float blendSpeed);
    // 0x802B17AC, name descriptive: moves the part of one frame straight ahead
    void MoveForward(float distance, float frame, float speed);
    void PlayActionEffect(int mode);                      // 0x802B19EC, name descriptive
    // 0x802B1B08, name descriptive: switches the capsules of the parts
    void SetPartsColliEnable(int enable);
    // 0x802B1B50, name descriptive: shoots a sting at every player
    void ShootStings(int fire);

    void UpdateDamageColliPosition();  // inlined, the name is descriptive
    bool ShootSting(const atn::Vector3& target);  // inlined, the name is descriptive
    int mIsHPLow;                    // +0x14D4, 0x802AC3D0: at most 40% of the maximum
    int mUnk14D8;                    // +0x14D8, 0x802AEB74, last argument of SetActionMode; never read
    int mNextActionState;            // +0x14DC, 0x802AC3DC, state in which the next action starts
    int mAfterWalkAction;            // +0x14E0, 0x802AC3E0, action that follows the walk
    int mExtraWaitFrame;             // +0x14E4, 0x802AC3E4, added to mWaitFrame
    bool mExecuted;              // +0x14E8, 0x802AC3E8, Execute ran once
    CharaTask* mTurnTarget;          // +0x14EC, 0x802AEC8C, target at the start of ACTION_MODE_TURN; never read
    unsigned char mUnk14F0[0xC];     // +0x14F0, never used
    float mAttackDistance;           // +0x14FC, debug label "AttackDistance"
    atn::Vector3 mWalkGoal;          // +0x1500, 0x802AEB84, position to walk to
    int mWalkDirection;              // +0x150C, 0x802AC3F0, 1: walks forward, -1: back, 0: turns
    int mWaitFrame;                  // +0x1510, debug label "WaitFrame"
    int mAttackChanceFrame;          // +0x1514, debug label "AttackChanceFrame"
    int mTumbleFrame;                // +0x1518, debug label "TumbleFrame"
    int mStaggerFrame;               // +0x151C, debug label "StaggerFrame"
    int mStingTime;                  // +0x1520, 0x802AC404
    float mBaseMotionSpeed;          // +0x1524, debug label "BaseMotionSpeed"
    float mBaseMotionBlendSpeed;     // +0x1528, debug label "BaseMotionBlendSpeed"
    const db::Skill* mBiteID;        // +0x152C, label "BiteID" of the text file
    const db::Skill* mPressID;       // +0x1530, label "PressID" of the text file
    const db::Skill* mWaveID;        // +0x1534, label "WaveID" of the text file
    const db::Skill* mTackleID;      // +0x1538, label "TackleID" of the text file
    const db::Skill* mCollisionID;   // +0x153C, label "CollisionID" of the text file
    const db::Skill* mStingID;       // +0x1540, label "StingID" of the text file
    const db::Skill* mWallSlashID;   // +0x1544, label "WallSlashID" of the text file
    int mAttackCount;                // +0x1548, 0x802AC410
    float mTumbleDamageRate;         // +0x154C, label "TumbleDamageRate" of the text file
    float mStaggerGauge;             // +0x1550, 0x802AC418: grows with each hit, less at low HP; above 5 it goes down
    int mDownAfterTackle;            // +0x1554, 0x802AC41C
    std::vector<PartsColli> mPartsColli;  // +0x1558
    atn::ColliCapsule mPartsCapsules[14];  // +0x1564, one for each element of mPartsColli
    std::vector<DamageColli> mDamageColli;  // +0x1A34
    bool mBreakGimmicks;               // +0x1A40, breaks the gimmicks that it touches, always true
    int mCollisionOnOff;               // +0x1A44, debug label "CollisionOnOff"
    atn::Vector3 mWallSlashPosition;   // +0x1A48, 0x802ADDA8: place of the player at the start of the wall slash
    atn::EfpFile mBodyPressEfp;        // +0x1A54, constructed at 0x802AC44C
    atn::EfpFile mSk008dEfp;           // +0x1A60, constructed at 0x802AC454
    atn::EffFile mSk002bEff;           // +0x1A6C, constructed at 0x802AC45C
    atn::EfpFile mUc011Efp;            // +0x1A78, constructed at 0x802AC464
    EventFlag mStaggerNotifyFlag;      // +0x1A84, label of the text file
    EventFlag mTumbleNotifyFlag;       // +0x1A8C, label of the text file
    float mBodyPressOffset;            // +0x1A94, debug label "BodyPressOffset"
    atn::MindowsScopePtr mMindows;     // +0x1A98, destroyed at 0x802B223C
    atn::MindowsFolder* mDebugFolder;  // +0x1A9C, 0x802AC49C
    int mDebugDisp;                    // +0x1AA0, debug label "DebugDisp"
    int mDebugLog;                     // +0x1AA4, debug label "DebugLog"
    atn::Vector3 mWallHitPosition;     // +0x1AA8, 0x802B07CC, result of the test in CheckAttackDistance; never read
    atn::Vector3 mWallSlashPos;        // +0x1AB4, debug label "WallSlashPos"
    unsigned char mUnk1AC0[0x4];       // +0x1AC0, never used
    atn::Vector3 mCenterPos;           // +0x1AC4, debug label "CenterPos"
};

#endif  // EM204BIGMULUE_H
