#pragma once
#ifndef CHARAAIDATA_H
#define CHARAAIDATA_H

#include "TeamAIManager.h"
#include "CharaPointMove.h"
#include "gs/ScenePoint.h"

class BattleCharaTask;
class CharaTask;
class GimmickCommon;
struct SkillEffect;
struct SkillPack;

// How far an enemy has noticed the player before a fight, sizeof 0x24 (PickTask). The name is in LastWorld_tools.rso,
// assigned by elimination; the option "pick=" sets it (0x800EBF1C). The area and radius names are the debug labels the
// menu code gives these fields. The names of the members are descriptive, unless a comment says something else.
struct PickData {
    // Bits of mFlags. Names descriptive: the first makes it walk slowly, the second is tested by IsSafe.
    enum { FLAG_SLOW_WALK = 1, FLAG_SAFE = 2, FLAG_FOUND_SAFE = 0x4 };
    // Values of mState and mShownState. Names descriptive, from SetState.
    enum {
        STATE_NONE = 0,
        STATE_FOUND = 1,        // it fights, or is hit
        STATE_WATCH = 2,
        STATE_NOTICE = 3,       // it has seen something and looks around
        STATE_APPROACH = 4,     // it walks to the player
        STATE_LOOK_AROUND = 5,
        STATE_RETURN = 6        // back to its path or its place
    };
    PickData()
        : mState(STATE_NONE),
          mShownState(STATE_NONE),
          mSightFrame(0),
          mFoundFrame(0),
          mApproachCount(0),
          mWarpPointId(0),
          mSafeAreaId(0),
          mUnsafeAreaId(0),
          mDetectRadius(0.0f),
          mWarnRadius(0.0f),
          mSightRadius(0.0f),
          mFlags(0) {}

    void SetState(BattleCharaTask* chara, int state);  // 0x8011CD84, name descriptive: starts a state
    unsigned int GetFlags() const { return mFlags; }  // inlined in PickData::SetState; the name is descriptive
    int IsSlowWalk() const { return mFlags & FLAG_SLOW_WALK; }  // weak function in the game, name descriptive
    // Counts the frames in which the player was seen. Inlined in PickTask::Execute, the name is descriptive. The result
    // is inferred: its caller does not read it, but the game keeps the branch that "return false" leaves.
    bool CountUp(BattleCharaTask* chara, bool isNear) {
        mFoundFrame++;
        if (mFoundFrame < 45 && !isNear) {
            return false;
        }
        SetState(chara, STATE_FOUND);
        return true;
    }
    bool IsSafe() const { return (mFlags & FLAG_SAFE) == FLAG_SAFE; }  // inline in PickTask::Execute, name descriptive
    bool HasState() const;     // 0x8011D1FC, name descriptive
    bool IsNotSearching() const;  // 0x8011D21C, name descriptive: in STATE_FOUND or STATE_NONE

    signed char mState;       // +0x00, STATE_
    signed char mShownState;  // +0x01, mState at the last check of PickTask or set by a script: the mark over the enemy
    short mSightFrame;        // +0x02, frames that it has seen the player
    short mFoundFrame;        // +0x04, frames that the player was spotted (CountUp), then since STATE_FOUND
    short mApproachCount;     // +0x06, times that it started to walk to the player (STATE_APPROACH)
    int mWarpPointId;         // +0x08
    int mSafeAreaId;          // +0x0C
    int mUnsafeAreaId;        // +0x10
    float mDetectRadius;      // +0x14
    float mWarnRadius;        // +0x18
    float mSightRadius;       // +0x1C
    unsigned int mFlags;      // +0x20
};

// sizeof 0x2BC (CharaTask +0xC58 up to +0xF14), constructor 0x8011BD14.
// The class name is in LastWorld_tools.rso with CharaTask::GetAIData().
// The names of the members are descriptive, unless a comment says something else.
class CharaAIData {
public:
    // Bits of mActionFlag. Names descriptive; the scripts also set bits by their number.
    enum {
        ACTION_FLAG_NO_TARGET = 1,  // enemies do not choose it as a target
        ACTION_FLAG_BASE_AREA = 2,  // stays in the area mBaseAreaID
        ACTION_FLAG_NEAR_HIDE = 4   // may choose the hide point where it stands, until it moves to one
    };
    // Values of mState. Names from the texts of the debug window (sStateName in AIManager.cpp, in this order).
    enum {
        STATE_INIT,         // "初期状態"
        STATE_WAIT,         // "待機"
        STATE_WARP,         // "ワープ"
        STATE_POINT_MOVE,   // "ポイント移動"
        STATE_HIDE_MOVE,    // "隠れ移動"
        STATE_BATTLE_MOVE,  // "バトル移動"
        STATE_CHASE,        // "追跡"
        STATE_HIDE,         // "隠れる"
        STATE_NEAR_ATTACK,  // "近距離攻撃"
        STATE_FAR_ATTACK,   // "遠距離攻撃"
        STATE_ESCAPE,       // "逃げる"
        STATE_IDLING,       // "アイドリング"
        STATE_RECOVER,      // "回復"
        STATE_GUARD         // "防御体勢"
    };
    // Values of mActMode and mOldActMode. Names from the texts of the debug window (sActionName in AIManager.cpp),
    // in this order.
    enum {
        ACT_WAIT,                 // "待機"
        ACT_MOVE_TO_POINT,        // "目的地移動"
        ACT_MOVE_TO_HIDE,         // "隠れる移動"
        ACT_MOVE_TO_CHARA,        // "キャラ移動"
        ACT_BATTLE_MOVE,          // "バトル移動"
        ACT_NEAR_ATTACK,          // "近距離攻撃"
        ACT_FAR_ATTACK,           // "遠距離攻撃"
        ACT_SKILL,                // "スキル"
        ACT_GUARD_POINT,          // "ポイントガード"
        ACT_GUARD_CHARA,          // "キャラガード"
        ACT_DIVE,                 // "ダイブ"
        ACT_WARP,                 // "ワープ"
        ACT_MOVE_TO_WARP_POINT,   // "ワープポイント移動"
        ACT_CHASE_CHARA,          // "キャラ追跡"
        ACT_MOVE_TO_CIRCLE,       // "回復サークル移動"
        ACT_GUARD_CIRCLE,         // "回復サークルガード"
        ACT_MOVE_TO_BASE_AREA,    // "拠点エリア移動"
        ACT_GUARD,                // "防御体勢"
        ACT_MOVE_TO_CHARA_ROT,    // "キャラ移動+ROT"
        ACT_RETURN,               // "元の位置に戻る"
        ACT_MOTION_1,             // "1モーション"
        ACT_MOTION_2,             // "2モーション"
        ACT_MOTION_3              // "3モーション"
    };

    CharaAIData();

    // 0x802E974C, 0x802EE07C; the name is descriptive.
    bool HasTarget() const {
        bool result = true;
        if (mBattleMode == 0 || mTarget == 0) {
            result = false;
        }
        return result;
    }
    void ClearScriptData();  // 0x8011BE54, name descriptive: clears the tables from +0x140
    // 0x8011BEB8, name descriptive: no action and no destination; clearGimmick also drops the gimmick
    void ClearAction(int clearGimmick);
    // 0x8011BF3C, name descriptive: position of the gimmick or the target, (0, 0, 0) without one
    atn::Vector3 GetTargetPosition(int kind) const;
    void Clear();  // 0x8011BF94, name descriptive: drops everything
    void SetAction(int action);  // 0x8011C044, name descriptive

    // Starts an action: the first one is common to all, the others are the commands of the AI script (0x8001AEDC).
    void StartAction(CharaTask* chara, int action);  // 0x8011C074, name descriptive
    void StartWait(CharaTask* chara, int time);                    // 0x8011C2D4, name descriptive: ACT_WAIT
    // 0x8011C314, name descriptive: ACT_MOVE_TO_POINT, goes to a point of GameScene::mMovePointList
    void StartMoveToMovePoint(CharaTask* chara, int no);
    // 0x8011C378, name descriptive: ACT_MOVE_TO_HIDE, goes to a point of GameScene::mHidePointList
    void StartMoveToHidePoint(CharaTask* chara, int no);
    // 0x8011C3F4, name descriptive: ACT_MOVE_TO_CHARA, goes to a character
    void StartMoveToChara(CharaTask* chara, CharaTask* target, float distance);
    void StartBattleMove(CharaTask* chara, int time);              // 0x8011C46C, name descriptive: ACT_BATTLE_MOVE
    // 0x8011C4AC, name descriptive: ACT_NEAR_ATTACK, or ACT_SKILL with skill pack 3
    void StartMeleeAttack(CharaTask* chara);
    void StartRangedAttack(CharaTask* chara, int count);           // 0x8011C610, name descriptive: ACT_FAR_ATTACK
    // 0x8011C650, name descriptive: ACT_SKILL, uses a skill pack
    void StartUseSkillPack(CharaTask* chara, unsigned int no, CharaTask* target);
    // 0x8011C6C4, name descriptive: ACT_GUARD_POINT, a point of GameScene::mWarpPointList
    void StartGuardPoint(CharaTask* chara, int pointId, float distance);
    // 0x8011C7C0, name descriptive: ACT_GUARD_CHARA
    void StartGuardChara(CharaTask* chara, CharaTask* target, float distance);
    // 0x8011C850, name descriptive: ACT_GUARD_CIRCLE, about the nearest SkillEffect
    void StartGuardHealCircle(CharaTask* chara);
    void StartDive(CharaTask* chara);                              // 0x8011C8E4, name descriptive: ACT_DIVE
    void StartWarp(CharaTask* chara, int warpPointId);             // 0x8011C8EC, name descriptive: ACT_WARP
    // 0x8011C92C, name descriptive: ACT_MOVE_TO_WARP_POINT
    void StartMoveToWarpPoint(CharaTask* chara, int warpPointId, float distance);
    // 0x8011C97C, name descriptive: ACT_CHASE_CHARA, goes to a character
    void StartTrackChara(CharaTask* chara, CharaTask* target, float distance);
    void StartMoveToHealCircle(CharaTask* chara);                  // 0x8011C9F8, name descriptive: ACT_MOVE_TO_CIRCLE
    void StartMoveToBaseArea(CharaTask* chara);  // 0x8011CA00, name descriptive: ACT_MOVE_TO_BASE_AREA
    // 0x8011CA08, name descriptive: ACT_GUARD
    void StartGuardStance(CharaTask* chara, CharaTask* target, float distance);
    // 0x8011CA5C, name descriptive: ACT_MOVE_TO_CHARA_ROT
    void StartMoveToCharaRot(CharaTask* chara, CharaTask* target, float distance, float rotationY);
    // 0x8011CAE4, name descriptive: ACT_RETURN, back to the start point
    void StartReturnToSetPoint(CharaTask* chara, float distance);
    // 0x8011CC30, name descriptive: ACT_MOTION_1, one motion
    void StartMotion(CharaTask* chara, int motion, int loop);
    // 0x8011CCA0, name descriptive: ACT_MOTION_2, two motions
    void StartMotion(CharaTask* chara, int motion0, int motion1, int loop);
    // 0x8011CD1C, name descriptive: ACT_MOTION_3, three motions
    void StartMotion(CharaTask* chara, int motion0, int motion1, int motion2, int loop);

    // Inlined in BattleTask::UpdateTarget and BattleTask::HateStruct::CalcHate, the name is descriptive.
    CharaTask* GetLeader() const {
        if (mTeamAI != 0) {
            if (mTeamAI->mCharaTeam != 0) {
                return mTeamAI->mCharaTeam->mLeader;
            }
            return 0;
        }
        return 0;
    }

    int mState;                  // +0x00
    int mStateTimer;             // +0x04
    int mStartMovePoint;         // +0x08, number of the MovePoint at the start
    CharaPointMove mPointMove;   // +0x0C
    int mAreaID;                 // +0xB4
    int mBaseAreaID;             // +0xB8, second number of the label "AreaID %d / %d"
    int mTime;                   // +0xBC, timer
    int mBattleMode;             // +0xC0
    CharaTask* GetTarget() const { return mTarget; }  // inlined in CharaStatus::GetMotionSpeedRate, name descriptive
    CharaTask* mTarget;             // +0xC4
    CharaTask* mPrevTarget;         // +0xC8, previous mTarget
    CharaTask* mGuardTarget;        // +0xCC, its position is read
    GimmickCommon* mTargetGimmick;  // +0xD0, found by its id in the list of GimmickManager (0x80017EB0)
    TeamAI* mTeamAI;              // +0xD4, team that it belongs to
    unsigned int mActionFlag;    // +0xD8, bit flags
    SkillPack* mSkillPack;       // +0xDC, element of CharaStatus::mSkillPacks
    unsigned short mIsAssigned : 1;  // +0xE0, placed by the scene or taken by a spot; the crowd uses the others
    unsigned short mActEndFlg : 1;   // the action has failed or is over
    unsigned short mLoopMotion : 1;  // last argument of ACT_MOTION_1 to ACT_MOTION_3
    // a partner that waits until the player attracts the hate, has a target or the morale is high
    unsigned short mHoldBack : 1;
    unsigned short mDiveFromAttack : 1;  // dives aside when the target attacks
    unsigned short mDiveSide : 1;  // side of the next of these dives
    unsigned short mUnkE0_Rest : 10;  // not touched by the constructor, never used
    short mActMode;              // +0xE2, action
    short mOldActMode;           // +0xE4, previous mActMode
    short mActModeSub;           // +0xE6
    int mActFrame;               // +0xE8, frames in the present action
    int mActCount;               // +0xEC, number of motions in mMotionIds
    short mMotionIds[4];         // +0xF0, ids of motions, -1 for none
    atn::Vector3 mDestPosition;  // +0xF8, position to go to
    int mWarpPointId;            // +0x104, id of a gs::WarpPoint; not written by the constructor
    float mDistance;             // +0x108
    CharaTask* mActTarget;       // +0x10C, character of the present action
    SkillEffect* mTargetEffect;  // +0x110, the character goes to its position (CharaTask::CalcAIMovement)
    int mJob;                    // +0x114, copy of db::AITable::mJob
    int mTargetType;             // +0x118, copy of db::AITable::mTargetType
    PickData mPick;              // +0x11C
    float mVar[24];              // +0x140, zeroed as one 0x60-byte block, indexed floats, label "L%02d"
    CharaTask* mChara[4];        // +0x1A0, characters of the scripts (0x800176B4)
    char mComment[0x100];        // +0x1B0, comment of the script for the debug window (0x80016198)
    int mStuckCount;             // +0x2B0, counter
    int mDamageWait;             // +0x2B4, timer
    int mTargetEffectTime;       // +0x2B8, timer
};

#endif  // CHARAAIDATA_H
