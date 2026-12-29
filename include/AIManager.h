#ifndef AIMANAGER_H
#define AIMANAGER_H

#include "GameScene.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "std/vector.h"

#include <boost/function.hpp>

class CharaTask;
class EnemyTask;
class NpcTask;
class PlayerTask;
struct SkillEffect;

namespace db {
struct Skill;
}

// Name from RTTI (vtable 0x80775B18). sizeof 0x34: stride of the arrays in AIManager's constructor (0x80014564).
// The names of the members are descriptive, unless a comment says something else.
class AiTarget {
public:
    // Values of mType, names descriptive from GetPosition. 1 never appears.
    enum { TYPE_CHARA = 0, TYPE_SKILL_EFFECT = 2, TYPE_POSITION = 3, TYPE_NONE = 4 };
    AiTarget() { Clear(); }        // 0x800147F0
    virtual ~AiTarget() {}         // 0x8001482C

    void Clear();  // 0x8003E918, name descriptive
    atn::Vector3 GetPosition() const;  // 0x8003E950, name descriptive: position of the target

    // From 0x8003E918, which sets the initial values, and the loop at 0x80257420.
    CharaTask* mOwner;  // +0x04, the character that has the target (0x800185CC)
    int mType;          // +0x08, TYPE_
    union {
        CharaTask* mChara;          // +0x0C
        SkillEffect* mSkillEffect;  // the target of mMagicCircleTarget (0x80018A30)
    };
    atn::Vector3 mPosition;    // +0x10, not cleared
    atn::Vector3 mOffset;      // +0x1C
    const db::Skill* mSkill;   // +0x28, compared in AIManager::FindTarget
    int mBonusHateLevel;       // +0x2C, BattleTask adds (this + 1) * 200 to the hate; only cleared
    int mTime;                 // +0x30, frames until it is dropped, or -1 (0x80018900)
};

// Layout from the constructor 0x80014564 and the destructor 0x8001486C.
// The names of the members are descriptive, unless a comment says something else.
class AIManager : public atn::Task {
public:
    // Values of mDebugKind. Names from the texts "[TPC]", "[Enemy]" and so on.
    enum {
        DEBUG_KIND_TPC = 0, DEBUG_KIND_ENEMY = 1, DEBUG_KIND_FRIEND = 2, DEBUG_KIND_PLAYER = 3, DEBUG_KIND_NPC = 4
    };
    // Element of mUnk6C, a struct without a destructor (0x8001486C). The size and the members are not known.
    struct Unk6C {
        int mUnk00;  // never used
    };

    static AIManager* SetTask(atn::Task* parent);  // 0x800144FC; the name follows ChaseManager

    explicit AIManager(atn::Task* parent);
    virtual ~AIManager();
    virtual bool Query();
    virtual void Execute();  // 0x800149E4
    virtual void Draw();         // 0x80014A5C, the debug windows

    // Returns the instance; a call to it is visible in the load order of 0x80254F6C.
    static AIManager* Instance();

    static AIManager* instance_;  // 0x8087EE68, name descriptive as in the sister classes

    void StartScene();  // 0x80016888, name descriptive: starts the characters of a scene
    // 0x80016A94, name descriptive: moves a character to a random MovePoint: one for which the
    // function is true, or without a function one of its area
    void WarpToRandomPoint(CharaTask* chara, boost::function<bool(const gs::MovePoint&)> function);
    // 0x80016C10, name descriptive: number of a random MovePoint, -1 without one. The area counts only without
    // a function
    int GetRandomMovePoint(int area, boost::function<bool(const gs::MovePoint&)> function);
    void ClearTargets();  // 0x80016FB4, name descriptive: drops all targets, mTeam is 0 for players, 1 for enemies
    void ResetTargets();  // 0x80017060, only calls ClearTargets: when the map changes, name descriptive

    int ExecuteScript(CharaTask* chara);  // 0x80017064, name descriptive: runs the script of a character
    int RunBattleScript(CharaTask* chara);  // 0x80017128, name descriptive: runs it once
    // 0x8001794C, name descriptive: the same for the people of a town, every fourth frame
    int RunTownScript(CharaTask* chara);
    int GetUpdateGroup() const { return mUpdateGroup; }  // inlined in CharaTask::UseFrontObject, descriptive name
    // 0x80017E90, name descriptive: adds a lot of hate
    void AddMaxHate(const CharaTask* chara, const CharaTask* target);
    // 0x80017EB0, name descriptive: sets the gimmick of a character
    void SetAimGimmick(CharaTask* chara, int gimmickId, int no);
    // 0x80017F18, name descriptive: center of the nearest part of its base area, 0 without one
    int FindBaseArea(const CharaTask* chara, atn::Vector3* position);
    // 0x80018078, name descriptive: is it outside of its base area
    int IsOutOfAiArea(const CharaTask* chara);
    // Nearest recover circle that acts on the character: its position and its radius. 0 without one.
    // 0x80018240, name descriptive
    int FindNearestRecoverCircle(const CharaTask* chara, atn::Vector3* position, float* radius);

    // 0x80018394, name descriptive: entry of mTargets that aims at the character
    AiTarget* FindTargetByChara(const CharaTask* chara);
    // 0x800183E0, name descriptive
    void AddTarget(CharaTask* chara, CharaTask* target, const db::Skill* skill, int time);
    void AddTarget(const AiTarget& target);  // 0x800184F4, name descriptive
    // Target of a character for a skill, 0 without one (0x800185B4, name descriptive).
    AiTarget* FindTarget(const CharaTask* chara, const db::Skill* skill);
    // 0x80018608, name descriptive: drops it, all of them without a skill
    void RemoveTarget(CharaTask* chara, const db::Skill* skill);
    void UpdateTargets();  // 0x80018834, name descriptive: each frame
    // Is the character in none of the recover circles that act on it (0x80018BAC, name descriptive)?
    int IsOutOfRecoverCircles(const CharaTask* chara);

    // Each looks for a MovePoint in a direction and returns its number, 0 or less if there is none. A flag that is not
    // negative allows only the points with this MovePoint::mFlag.
    // 0x80018C80, name descriptive
    int FindMovePointInDirection(const CharaTask* chara, float angle, float minLength, float maxLength, int minWeight,
                                 int flag);
    // 0x80018D5C, name descriptive
    int FindMovePointInDirection(const atn::Vector3& position, float rotationY, int areaId, float angle,
                                 float minLength, float maxLength, int baseAreaId, int minWeight, int flag,
                                 unsigned int colliMask, int checkWay);
    // 0x80019254, name descriptive
    int FindMovePointInDirection(int start, const atn::Vector3& position, float rotationY, int areaId, float angle,
                                 float minLength, float maxLength, int baseAreaId, int minWeight);
    // Looks for a HidePoint for the character; returns its number, 0 without one.
    // position and edgeSide as in 0x80019E88.
    int FindHidePoint(atn::Vector3* position, int* edgeSide, const CharaTask* chara, const atn::Vector3& direction,
                      float angle, int ignoreTarget);  // 0x800197A4, name descriptive
    // Position in front of the point no of GameScene::mHidePointList (0x80128744); connect is the edge of the point,
    // or 0 to look for the first one. position and edgeSide may be 0.
    // 0x80019E88, name descriptive
    int GetHidePosition(atn::Vector3* position, int* edgeSide, int no, const gs::HidePointConnectCenter* connect);

    // Inlined in BattleTask::Execute; the names are descriptive.
    int IsOffensiveWithTarget() const { return mOffensiveWithTarget; }
    int GetTargetNum() const { return mTargets.size(); }

    int mUnk48;                             // +0x48, only set by the constructor
    int mUnk4C;                             // +0x4C, only set by the constructor
    int mDebugMode;                         // +0x50, on/off value of the debug menu
    int mDrawHate;                          // +0x54, on/off value of the debug menu
    int mDrawGlobalVar;                     // +0x58, shows mGlobalVar
    atn::LH_Binary mUnk5C;                  // +0x5C, never used
    atn::LH_Binary mUnk64;                  // +0x64, never used
    std::vector<Unk6C> mUnk6C;              // +0x6C, a struct: numbers and pointers have one more base (std/vector.h);
                                            // never used
    // The character that the debug window shows, for each kind the present one (0x80015000).
    int mDebugKind;                         // +0x78, DEBUG_KIND_
    PlayerTask* mDebugPlayer;               // +0x7C
    PlayerTask* mDebugFriend;               // +0x80
    NpcTask* mDebugNpc;                     // +0x84, with NpcTask::mIsTpc 0
    NpcTask* mDebugTpc;                     // +0x88, with NpcTask::mIsTpc 1, text "[TPC]"
    EnemyTask* mDebugEnemy;                 // +0x8C
    int mUpdateGroup;                       // +0x90, 0 to 3, counts the frames
    float mStepTime;                        // +0x94, frame counter of the update groups
    int mStepNum;                           // +0x98, number of steps of this frame
    float mGlobalVar[16];                   // +0x9C, numbers of the scripts, "G01" to "G16", label "G%02d"
    int mUnkDC;                             // +0xDC, never read
    atn::static_vector<AiTarget, 16> mTargets;  // +0xE0, nothing adds one
    AiTarget mUnk424;                       // +0x424, counted down and cleared by UpdateTargets; nothing sets it
    AiTarget mMagicCircleTarget;            // +0x458, all players go to this magic circle and GameUI draws lines to it;
                                            // nothing sets it
    atn::static_vector<AiTarget, 16> mCharaTargets;  // +0x48C, targets of AddTarget, one for each owner
    int mAttackTargetFrame;                 // +0x7D0, debug menu number from -1 to 9999
    int mSupportTargetFrame;                // +0x7D4, debug menu number from -1 to 9999
    int mOffensiveWithTarget;               // +0x7D8, on/off value of the debug menu
    atn::MindowsScopePtr mFolder;           // +0x7DC
};

inline AIManager* AIManager::Instance() { return instance_; }

#endif  // AIMANAGER_H
