#pragma once
#ifndef TACVIEW_H
#define TACVIEW_H

#include <string.h>

#include "AIManager.h"
#include "BattleCharaTask.h"
#include "Config.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

class BattleCharaTask;
class CharaTask;
struct SkillEffect;

namespace db {
struct Skill;
}  // namespace db

namespace atn {
class D2A_Task;
class D2A_TaskInstance;
}  // namespace atn

// View of the battlefield from above, in which the player gives commands. sizeof 0x16C8, vtable 0x807976EC.
// An address in the comment of a member names one access.
// The names of the members are descriptive, unless a comment says something else.
class TacView : public atn::Task {
public:
    // Values of mMode. Names descriptive.
    enum { MODE_COMMAND = 0, MODE_TARGET = 1, MODE_AREA = 4, MODE_CONFIRM = 5, MODE_NONE = 6 };
    // Selected target, sizeof 0xC. The type name is descriptive.
    struct Target {
        // Values of mType. Names descriptive, from the members that belong to them.
        enum {
            TYPE_CHARA = 0,
            TYPE_SKILL_EFFECT = 1,  // the area of a skill
            TYPE_NONE = 2
        };
        Target() : mType(TYPE_NONE), mChara(0), mSkillEffect(0) {}

        void Clear() {  // inlined at every use, descriptive
            mType = TYPE_NONE;
            mChara = 0;
            mSkillEffect = 0;
        }
        // Both are weak in the game, emitted behind their first user 0x805AA950.
        void SetChara(BattleCharaTask* chara) {  // 0x805AB1B4, name descriptive: targets a character
            mType = TYPE_CHARA;
            mChara = chara;
        }
        int GetType() const { return mType; }  // inlined in TacView::UpdateLayouts, descriptive
        bool IsValid() const { return mType != TYPE_NONE; }  // 0x805AB1C4, name descriptive: is there a target
        SkillEffect* GetSkillEffect() const { return mSkillEffect; }  // inlined in TacView::SelectTarget, descriptive
        atn::Vector3 GetPosition() const;  // 0x805AE13C, name descriptive
        // Inlined in TacView::SelectTarget.
        bool operator==(const Target& other) const {
            if (mType == TYPE_CHARA && other.mType == TYPE_CHARA) {
                return mChara == other.mChara;
            }
            if (mType == TYPE_SKILL_EFFECT && other.mType == TYPE_SKILL_EFFECT) {
                return true;
            }
            return false;
        }

        int mType;                  // +0x00, TYPE_
        BattleCharaTask* mChara;    // +0x04
        SkillEffect* mSkillEffect;  // +0x08
    };

    // Command for a character, sizeof 0x98. The arrays have one element for each of the four directions.
    // The type name is descriptive.
    struct Command {
        // Values of mKinds from PlayerSkillParam::SKILL_NUM on, the common commands; those before are
        // PlayerSkillParam::SKILL_. Names from the numbers of their texts, ID_BATTLE_POWERHIT to ID_BATTLE_ARCHER.
        enum {
            KIND_POWER_HIT = 6, KIND_POWER_CHAIN = 7, KIND_RETURN = 8, KIND_ESCAPE = 9, KIND_FIGHTER = 10,
            KIND_ARCHER = 11
        };
        Command() { Init(); }  // 0x805A7580

        void Init();  // 0x805AE18C, name descriptive: sets the initial values

        // Skill of the selected direction. Inlined in TacView::Execute, descriptive.
        const db::Skill* GetSkill() const { return mDirection >= 0 ? mSkills[mDirection] : 0; }

        BattleCharaTask* mChara;      // +0x00, character that acts
        CharaTask* mTarget;           // +0x04
        int mCurrentDirection;        // +0x08, direction of the current command of the character (GetAiTargetDirection)
        CharaTask* mLastSkillTarget;  // +0x0C, CharaTask::mSkillTarget before the command
        const db::Skill* mLastSkill;  // +0x10, CharaTask::mSkill before the command
        int mLastAiTargetTableNo;     // +0x14, CharaTask::GetAiTargetTableNo before the command
        AiTarget mLastAiTarget;       // +0x18, target of the AI before the command
        int mDirection;               // +0x4C, selected direction, -1 without one
        bool mCanSelect[4];           // +0x50, can it be selected, layout variable "canSelect"
        const db::Skill* mSkills[4];  // +0x54, skills of the directions
        int mKinds[4];                // +0x64, kind of the command: PlayerSkillParam::SKILL_ or KIND_
        int mSkillPackNos[4];         // +0x74, index in CharaStatus::mSkillPacks
        int mIconOn[4];               // +0x84, GameUI::COMMAND_ICON_ or -1, layout variable "iconOn"
        int mCanStart;                // +0x94
    };

    // Target that can be selected and the next one in each of the eight directions, sizeof 0x2C.
    // The type name is descriptive.
    struct TargetNode : public Target {
        TargetNode() { memset(this, 0, sizeof(*this)); }  // 0x805A7604

        TargetNode* mNext[8];  // +0x0C
    };

    // Layouts, sizeof 0x24. The type name is descriptive.
    struct CommandLayout {
        CommandLayout() { memset(this, 0, sizeof(*this)); }

        void SetSelected(atn::D2A_TaskInstance* arrow) {  // inlined, descriptive
            mSelected = arrow;
            mTimer = 0;
        }

        atn::D2A_Task* mSelect;                         // +0x00, /data/d2anime/ui_command_select.d2a
        atn::D2A_Task* mFace;                           // +0x04, /data/d2anime/ui_command_face.d2a
        atn::D2A_Task* mHpFlash;                        // +0x08, /data/d2anime/ui_command_hp_flash.d2a
        atn::D2A_TaskInstance* mArrows[4];              // +0x0C, /data/d2anime/ui_select_4_u.d2a, _l, _r and _d
        atn::D2A_TaskInstance* mSelected;               // +0x1C, one of mArrows
        int mTimer;                                     // +0x20, 0 to 15
    };

    // Command that is carried out, sizeof 0xC. The type name is descriptive.
    struct ActiveCommand {
        // Bits of mFlags. Names descriptive.
        enum { FLAG_NEW = 1, FLAG_STARTED = 2, FLAG_REMOVE = 4 };
        ActiveCommand() : mChara(0), mSkill(0), mFlags(0) {}
        ActiveCommand(const CharaTask* chara, const db::Skill* skill, unsigned int flags)
            : mChara(chara), mSkill(skill), mFlags(flags) {}

        const CharaTask* mChara;   // +0x00
        const db::Skill* mSkill;   // +0x04
        unsigned int mFlags;       // +0x08
    };

    // Area that is selected, sizeof 0x24, written as a whole at 0x801A3A10. The type name is descriptive.
    struct Area {
        // Values of mKind. Names descriptive, from SetCommand and Execute.
        enum { KIND_NONE = 0, KIND_AREA = 1, KIND_ENEMY = 2 };
        Area()
            : mKind(KIND_NONE), mPosition(0.0f, 0.0f, 0.0f), mRadius(-1.0f), mIsCommand(false), mIsWide(false) {}

        // Inlined in TacView::SetAreaTarget, which keeps the copy on the stack. Descriptive.
        Target GetTarget() const { return mTarget; }

        void Clear() {  // inlined in TacView::Close, descriptive
            mKind = KIND_NONE;
            mPosition.x = 0.0f;
            mPosition.y = 0.0f;
            mPosition.z = 0.0f;
            mRadius = -1.0f;
            mIsCommand = false;
            mIsWide = false;
            mTarget.Clear();
        }

        int mKind;               // +0x00, KIND_ (0x805A9EA0)
        atn::Vector3 mPosition;  // +0x04, position (0x805A9C1C)
        float mRadius;           // +0x10
        bool mIsCommand;           // +0x14, 0x805A7290: of a command, not the wind of the player
        bool mIsWide;            // +0x15, 0x805A7294: the camera can be further away
        Target mTarget;          // +0x18, area below the pointer (TacView::SetAreaTarget)
    };

    static TacView* SetTask(atn::Task* parent);  // 0x805A70F4, the name follows ChaseManager

    explicit TacView(atn::Task* parent);
    virtual ~TacView();          // slot 0, 0x805A7650
    virtual bool Query();        // slot 1, 0x805A76E4
    virtual void Execute();  // slot 2, 0x805A7820
    virtual void Draw();         // slot 3, 0x805A96D4

    // 0x805A96D8, name descriptive: gives the command of a direction
    void SetCommand(BattleCharaTask* chara, int direction);
    // 0x805AA018, name descriptive: sets the target table of the AI for a kind of command
    void SetCommandAiTargetTable(CharaTask* chara, int kind);
    // 0x805AA394, name descriptive: direction of the current target table of the AI
    int GetAiTargetDirection(const BattleCharaTask* chara) const;
    // 0x805AA4CC, name descriptive: callback of a skill effect, bound at 0x80779AD8
    void EndProvoke(SkillEffect* effect);
    void Open();                                              // 0x805AA4E8, name descriptive: opens the view
    void Close();                                             // 0x805AA738, name descriptive: closes the view
    // 0x805AA828, name descriptive: always 0, so GameUI::UpdateTacViewCursor never shows its icon "RETURN?", "TARGET?" or
    // "ORDER?"
    int GetEventIconAction();
    // 0x805AA830, name descriptive: moves the position to mLastCameraPosition
    void MoveToLastCameraPosition(atn::Vector3& position);
    // Selects the target in the direction of move.
    // 0x805AA950, name descriptive
    void SelectTarget(const atn::Vector3& position, const atn::Vector3& move, int isLimited, int isForced);
    void ListTargets(int mode);  // 0x805AB82C, name descriptive: lists the targets of a mode
    void FindCommands();         // 0x805ABE78, name descriptive: finds the four commands of the selected character
    void UpdateLayouts();        // 0x805AC75C, name descriptive: updates the layouts

    // The same code twice: both clear mCommandCount and mActiveCommands. GameTask calls them where a battle starts and
    // where it ends; the names are descriptive.
    void StartBattle();  // 0x805ADC04
    void EndBattle();    // 0x805ADC14
    // 0x805ADC24, name descriptive: adds an element to mActiveCommands
    void AddCommand(const CharaTask* chara, const db::Skill* skill);
    // Is there an entry of mActiveCommands with this character and skill (0 is any); withNew: also a new one.
    bool HasCommand(const CharaTask* chara, const db::Skill* skill, int withNew) const;  // 0x805ADCC4, name descriptive
    // 0x805ADD40, name descriptive: skill of the entry of this character
    const db::Skill* GetCommandSkill(const CharaTask* chara) const;
    // 0x805ADD84, name descriptive: the character has started the skill
    void NotifySkillStart(CharaTask* chara, const db::Skill* skill);
    // Both remove the entries of a character, 0 is any.
    void UpdateActiveCommands(const CharaTask* chara);  // 0x805ADDD8, name descriptive
    void RemoveActiveCommands(const CharaTask* chara);  // 0x805ADF54, name descriptive
    void SetAreaTarget(SkillEffect* effect);  // 0x805AE038, name descriptive: stores the area below the pointer

    static TacView* GetInstance();                          // 0x803D7184, weak; the name is descriptive

    // The running task, null outside of battles.
    static TacView* instance_;  // 0x8087F9F8, name descriptive as in the sister classes
    const Target& GetTarget() const { return mTarget; }
    bool IsAreaSelected() const { return mIsMoved != 0 || mArea.mIsCommand; }  // inlined in 0x803DAB4C, descriptive
    int IsOpen() const { return mIsOpen; }         // 0x803D718C, weak
    const Area& GetArea() const { return mArea; }  // 0x803D7194, weak

    // Both are inlined in GameCamera::ControlBirdView, the names are descriptive.
    BattleCharaTask* GetAreaChara() const { return mAreaChara; }
    int IsAreaCameraMoving() const { return mArea.mKind == TacView::Area::KIND_AREA && mCameraMoveRest > 0; }

private:
    // The next functions are inlined at every use, their names are descriptive.
    void SetMode(int mode) {
        if (mMode != mode) {
            ListTargets(mode);
        }
        mMode = mode;
        mMoveSe.Stop(15, 0);
    }
    void SelectTarget(int index) {
        if (index >= 0 && index < (int)mTargets.size()) {
            mTarget = mTargets[index];
        } else {
            mTarget.Clear();
        }
    }
    void SelectTarget(const CharaTask* chara) {
        mTarget.Clear();
        for (unsigned int i = 0; i < mTargets.size(); i++) {
            const TargetNode& target = mTargets[i];
            if (target.mType == TacView::Target::TYPE_CHARA && target.mChara == chara) {
                mTarget = target;
                break;
            }
        }
    }
    void NextCommand() {
        mCharaIndex++;
        SetMode(MODE_COMMAND);
        if (mCharaIndex < (int)mTargets.size()) {
            SelectTarget(mCharaIndex);
        } else {
            SetMode(MODE_CONFIRM);
        }
        mLayout.SetSelected(0);
    }
    // Inlined in TacView::Execute, descriptive.
    int GetCloseFrame() const { return mCloseFrame; }
    // Conditions that end the selection of an area with the different settings of the controller.
    bool IsAreaReleased() const {
        return !mArea.mIsCommand && !Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CHARGE);
    }
    bool IsAreaPressed() const {
        return mArea.mIsCommand && Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE);
    }
    void CancelCommand(BattleCharaTask* chara);

public:
    Target mTarget;                                         // +0x48
    Command mCommand;                                       // +0x54, current command
    atn::static_vector<Command, 16> mCommands;              // +0xEC
    int mIsOpen;                                            // +0xA70, is the view open
    int mIsReleaseWaited;                                   // +0xA74, wait until the directions are released
    int mMode;                                              // +0xA78, MODE_
    int mCloseFrame;                                        // +0xA7C, frames until the view is closed
    int mSelectWaitFrame;                                   // +0xA80, frames until the next target can be selected
    int mStepWaitFrame;                                     // +0xA84, frames until the next step
    atn::static_vector<TargetNode, 64> mTargets;            // +0xA88
    int mCharaIndex;                                        // +0x158C, index of the character in mTargets
    int mLineMode;                                          // +0x1590, 0 or 1, changed by a button
    int mCommandCount;                                      // +0x1594, 0x805A724C, commands in the battle, never read
    int mIsMoved;                                           // +0x1598, 0x805A7250: the camera has been moved
    atn::Vector3 mLastCameraPosition;                       // +0x159C, 0x805A7A48: goal of the
                                                            // camera before an area was chosen
    int mCameraMoveRest;                                    // +0x15A8, 0x805A7254: above 0
                                                            // while the camera moves to the area
    BattleCharaTask* mAreaChara;                            // +0x15AC, 0x805A7258: character
                                                            // around which the area was chosen
    CommandLayout mLayout;                                  // +0x15B0
    bool mSkillInfoShown;                                   // +0x15D4, 0x805A7278, never read
    Area mArea;                                             // +0x15D8, area that the command needs
    atn::static_vector<ActiveCommand, 16> mActiveCommands;  // +0x15FC, commands that are running
    atn::SoundHandle mMoveSe;                               // +0x16C0, constructed at 0x805A73A8: sound while the
                                                            // camera moves
};

inline TacView* TacView::GetInstance() { return instance_; }

#endif  // TACVIEW_H
