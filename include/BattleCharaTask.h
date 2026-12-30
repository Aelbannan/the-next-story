#pragma once
#ifndef BATTLE_CHARA_TASK_H
#define BATTLE_CHARA_TASK_H

#include "AttackInfo.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "Config.h"
#include "GameTask.h"
#include "atn/Vector3.h"

class GimmickCommon;
struct SkillEffect;

// Base of EnemyTask and PlayerTask. Constructor 0x800E2AF8, destructor 0x800E2D4C, vtable 0x80779B70 with 59 slots:
// slots 0 to 54 are those of CharaTask, 55 to 58 are new. The members are at +0x1424 to +0x14AC (they start in the
// tail padding of CharaTask), sizeof 0x14B0; the first member of a derived class is at +0x14AC.
class BattleCharaTask : public CharaTask {
public:
    // Values of mTargetMode. Names descriptive, from BattleTask and MP::Manager2. 2 is not used.
    enum {
        TARGET_MODE_NONE = 0,    // the character sets mTarget itself
        TARGET_MODE_AUTO = 1,    // BattleTask chooses mTarget
        TARGET_MODE_NETWORK = 3
    };
    // Name from LastWorld_tools.rso (the undefined symbols of its battle_chara_task functions). sizeof 0x1C.
    struct NextActionCommand {
        // Values of mCommand and mNextCommand. Names descriptive, from what Execute does. 3 and 4 have no code.
        enum {
            COMMAND_NONE = 0,
            COMMAND_BACK_STEP = 1,
            COMMAND_MOTION = 2,
            COMMAND_3 = 3,
            COMMAND_4 = 4,
            COMMAND_ATTRACT_HATE = 5,
            COMMAND_CHARGE_ATTACK = 6,
            COMMAND_SKILL_EFFECT = 7,
            COMMAND_PROVOKE = 8,
            COMMAND_FOLLOW_PLAYER = 9,
            COMMAND_SEIREN_ATTACK = 10,
            COMMAND_FINISH_MAGIC = 11,
            COMMAND_PICK_STATE = 12,     // PickData::SetState with mArgument
            COMMAND_CALL = 13,           // only Em005DoppelGanger
            COMMAND_SWAP_PLACE = 14      // only Em005DoppelGanger
        };
        NextActionCommand(int command = 0)  // with a command at 0x80252D6C and 0x802541A4
            : mCommand(command), mNextCommand(COMMAND_NONE), mDelay(0), mTime(150), mPosition(0.0f, 0.0f, 0.0f),
              mArgument(0) {}
        NextActionCommand(int command, int state)  // inlined in PickData::SetState
            : mCommand(command), mNextCommand(COMMAND_NONE), mDelay(0), mTime(150), mPosition(0.0f, 0.0f, 0.0f),
              mArgument(state) {}

        short mCommand;       // +0x00
        short mNextCommand;   // +0x02, command that follows
        int mDelay;           // +0x04
        int mTime;            // +0x08, initially 150
        atn::Vector3 mPosition;  // +0x0C
        int mArgument;        // +0x18, skill id, or the state of the pick (COMMAND_PICK_STATE)
    };

    BattleCharaTask(atn::Task* parent, int type, int charaId);  // 0x800E2AF8

    virtual ~BattleCharaTask();                          // slot 0  0x800E2D4C
    virtual bool Query();                                // slot 1  0x800E2DD4
    virtual void Execute() { ExecuteChara(); }       // slot 2  0x800EF3E8
    virtual void Draw();                                 // slot 3  0x800E41FC
    virtual void AnalyzePointUserData(const char* data, const GameScene* scene);  // slot 9  0x800EBF1C
    virtual void DamagedSub(AttackInfo& info);           // slot 14 0x800E854C
    virtual void SetDead();                              // slot 15 0x800E8630
    virtual bool GetMagicApplyPosRot(atn::Vector3& position, atn::Vector3& rotation);  // slot 39 0x800EE494
    virtual bool IsAboutToAttack();                      // slot 55 0x800EE4D8, slot 18 of mControl, name descriptive
    virtual void DamageReaction(AttackInfo& info);       // slot 56 0x800EAFD4, called by DamagedSub, name descriptive
    virtual void ControlDead();                          // slot 57 0x800EA9D4, name descriptive
    virtual void ControlDeadNpc();                       // slot 58 0x800EACEC, name descriptive: other characters

    // The names are descriptive. The parameters are the registers read before they are written.
    void ExecuteChara();  // 0x800E2FE0, name descriptive: per-frame update; EnemyTask classes call it, too
    void UpdateAimTarget();  // 0x800E3F5C, name descriptive
    void DrawReticle();  // 0x800E426C, name descriptive
    int GetSkillPackNo() const { return mSkillPackNo; }  // the two are not in the game, where it is always 0
    void SetSkillPackNo(int no) { mSkillPackNo = no; }
    void ControlButtons(GameTask* task);  // 0x800E4278, name descriptive: the buttons that all weapons share
    void ExecActionMode();  // 0x800E589C, name descriptive
    void StartDiveByStick();  // 0x800E610C, name descriptive
    void ControlSwordButtons(GameTask* task, int helpAction, int helpHasPriority);  // 0x800E62AC, name descriptive
    // 0x800E70EC, name descriptive: the second argument is not used
    int CheckAttackButton(int checkOnly, int helpAction, int helpHasPriority);
    // 0x800E7214, name descriptive: looks for a target; returns whether there is one
    int FindLockOnTarget(BattleTask::LockOnPoint& point, int forNextAttack);
    // 0x800E73EC, name descriptive: the buttons that attack and aim
    bool ControlAttackButtons(GameTask* task, int helpAction, int helpHasPriority);
    // 0x800E7650, name descriptive: the buttons with a crossbow
    void ControlCrossbowButtons(GameTask* task, int helpAction, int helpHasPriority);
    void CheckAutoTensionSkill();  // 0x800E7BB0, name descriptive
    void CheckAttractHateButton();  // 0x800E7F04, name descriptive
    void ShootCrossbow();  // 0x800E8FB8, name descriptive
    // Starts a skill on a target or at a position, bonus is an ATTACK_BONUS_.
    // 0x800E8688, name descriptive
    void StartSkill(int skillId, int byButton, CharaTask* target, const atn::Vector3* position, int jumpKind,
                    int bonus);
    void ChantSelectedSkill();  // 0x800E9110, name descriptive
    // 0x800E932C, name descriptive: where a shot starts and its direction
    void CalcShotPosition(atn::Vector3& position, atn::Vector3& direction, int fromArms);
    void ExecActionModeNpc();  // 0x800E9ED8, name descriptive: ExecActionMode of the other characters
    void UpdateDeadTime();  // 0x800EAECC, name descriptive
    void AttackAITarget(int skillId);                    // 0x800EB270, name descriptive
    void Die();                                          // 0x800EB49C, only calls SetDead, name descriptive
    void ExecAiShoot();  // 0x800EB4AC, name descriptive
    void AddDefeatExp();  // 0x800EB7A0, name descriptive: experience shown and added when an enemy dies, 30 calls
    void ResetState();  // 0x800EBA5C, name descriptive
    // 0x800EBD00, name descriptive: loads the motions for the type of the next map, MapTask::MAP_TYPE_
    void LoadSceneMotions(int mapType, int oldMapType);
    // 0x800EBE84, name descriptive: not 0 while the motions are loading
    int IsLoadingSceneMotions();
    bool CanDrawHateLine();  // 0x800EE180, name descriptive
    // 0x800EE5AC, name descriptive: starts or stops the effect of a weapon
    void UpdateArmsEfp(Arms* arms);
    // 0x800EE640, name descriptive: is it able to act, on the same side and in the same AI area
    bool IsActiveFriend(const CharaTask* target) const;
    // 0x800EE794, name descriptive: goes into the area of a magic circle or to a player
    int MoveToMagicCircle(SkillEffect* effect);
    // 0x800EEFDC, name descriptive: may the number of its attackers be limited
    bool IsLimitAttackers();
    void NotifyDefeat();                                 // 0x800EE360, name descriptive: 28 calls

    // Weak functions in the game, the names are descriptive.
    void SetNextAction(const NextActionCommand& command) { mNextAction = command; }  // 0x801511C4
    void SetShowHateLine(int showHateLine) { mShowHateLine = showHateLine; }         // 0x800EC1F4
    int GetSpecialType() const { return mSpecialType; }                                      // 0x800F7FB4
    const atn::Vector3& GetHateLinePosition() const {                                         // 0x800F7FBC
        return mUseHateLinePosition ? mHateLinePosition : mColliCapsule.GetEnd();
    }
    float GetInfoDistanceRate() const { return mInfoDistanceRate; }      // 0x803D717C, weak
    // inlined in MP::Manager2::CreateGameTask, whose registers need it
    void SetIsComPlayer(int isComPlayer) { mIsComPlayer = isComPlayer; }
    int GetIsComPlayer() const { return mIsComPlayer; }  // 0x802A409C
    void SetTargetMode(int targetMode) { mTargetMode = targetMode; }                 // 0x80339F74
    // 0x800F7FF8
    float GetHateLineRadius() const { return mUseHateLinePosition ? mHateLineRadius : mCollisionRadius; }
    float GetInfoOffsetY() const { return mInfoOffsetY; }  // inlined in GameUI::SetHateMarkPosition

    // Inlined in BattleCharaTask::ExecActionMode and ExecActionModeNpc, the names are descriptive. The frame at which
    // the attack motion ends its hit, and the slower motion after a guarded attack.
    float GetAttackEndFrame() const {
        switch (mModel.GetMotionNo(0)) {
        case 344:
            return 15.0f;
        case 345:
            return 14.0f;
        case 346:
            return 16.0f;
        case 347:
            return 16.0f;
        case 362:
            return 32.0f;
        case 353:
            return 23.0f;
        default:
            return 14.0f;
        }
    }
    void UpdateAttackSpeed() {
        const Config::PlayerConfig& player = Config::instance_->GetPlayerConfig();
        float frame = GetAttackEndFrame();
        if (mAttackGuarded && player.mAttackGuardWait > 0.0f && mModel.GetMotionFrame(0) >= frame) {
            float rest = mModel.GetMotionEndFrame(0) - frame;
            float speed = rest / (rest + player.mAttackGuardWait);
            if ((mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
                speed *= BattleTask::instance_->GetSpeedUpMotionRate();
            }
            mModel.SetMotionSpeed(0, speed);
        }
    }

    // The names of the members are descriptive, except where the comment gives a text of the game.
    int mNextAttackTime;                   // +0x1424, timer
    CharaTask* mAttractChara;              // +0x1428, stored by ExecuteChara, read by CheckAttractHateButton
    int mUnk142C;                          // +0x142C, set to 0 by the constructor, only cleared
    int mAttractHateWait;                  // +0x1430, timer, starts at Config mCoolDownFrame
    int mDeadTime;                         // +0x1434, frames until the end after SetDead (30)
    GimmickCommon* mGimmick;               // +0x1438, from GimmickCommon::SetTask, deleted by the destructor
    int mHideSideWait;                     // +0x143C, frames until it may look out of the wall again
    CharaTask* mLastTarget;                // +0x1440, last target found by BattleCharaTask::FindLockOnTarget
    atn::Vector3 mNextAttackPosition;      // +0x1444, not set by the constructor
    int mReviveTime;                       // +0x1450, counter
    int mTargetMode;                       // +0x1454, TARGET_MODE_
    float mInfoDistanceRate;               // +0x1458, initially 1.0
    int mSkillPackNo;                      // +0x145C, index in CharaStatus::mSkillPacks
    int mUnk1460;                          // +0x1460, only cleared
    const gs::WarpPoint* mMagicPoint;  // +0x1464, option "magicPointId=" of the scene point (GameScene::FindPoint)
    int mUnk1468;                          // +0x1468, never used
    int mSpecialType;                      // +0x146C, id
    NextActionCommand mNextAction;         // +0x1470
    atn::Vector3 mHateLinePosition;        // +0x148C, starts as the start of mColliCapsule
    float mHateLineRadius;                 // +0x1498, starts as the radius of mColliCapsule
    float mInfoOffsetY;                    // +0x149C
    int mHideEndWait;                      // +0x14A0, frames without an event action after it left the wall
    int mTouchHelpWait;                    // +0x14A4, timer
    // +0x14A8, use mHateLinePosition and mHateLineRadius; set by QuadrupedTask (0x80566458)
    unsigned int mUseHateLinePosition : 1;
    unsigned int mHasNextAttack : 1;
    unsigned int mAttackGuarded : 1;
    unsigned int mUnk14A8_10 : 1;          // never used
    unsigned int mUnk14A8_08 : 1;  // never read
    unsigned int mShowHateLine : 1;        // read by CanDrawHateLine
    unsigned int mIsComPlayer : 1;  // multiplayer: a player that the computer controls
    unsigned int mUseAttackedSpecial : 1;  // GetAttackedSpecialType; set by Query: TYPE_ENEMY without a mSpecialType
    unsigned int mUnk14A9_FF : 24;         // never used
};

#endif  // BATTLE_CHARA_TASK_H
