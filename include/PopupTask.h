#pragma once
#ifndef POPUPTASK_H
#define POPUPTASK_H

#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"

class CharaTask;

namespace atn {
class D2A_Task;
class Matrix3x4;
}  // namespace atn

class PopupTask;

// sizeof 0x17D8. Creator 0x8054A6EC, constructor 0x8054A754, destructor 0x8054A924, vtable 0x80794A84.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class PopupTask : public atn::Task {
public:
    // Indexes of mExp. Names from the files of the layouts, ui_exp_summon.d2a and so on.
    enum { EXP_NORMAL = 0, EXP_SUMMON = 1, EXP_BONUS = 2 };
    // Indexes of mSkill. Names from the files of the layouts, ui_weapon_skill.d2a and so on.
    enum { SKILL_WEAPON = 0, SKILL_HEADSHOT = 1, SKILL_STEAL = 2 };
    // Indexes of mDamage. Names from the files of the layouts, ui_damage_fire.d2a and so on.
    enum {
        DAMAGE_NORMAL = 0,    // ui_damage.d2a
        DAMAGE_GUARD = 1,
        DAMAGE_FIRE = 2,
        DAMAGE_ICE = 3,
        DAMAGE_HOLY = 4,
        DAMAGE_FOREST = 5,
        DAMAGE_STAR = 6,
        DAMAGE_DARK = 7,
        DAMAGE_MY = 8,        // ui_mydamage.d2a
        DAMAGE_MY_GUARD = 9,
        DAMAGE_HEAL = 10
    };
    // Values of PopupText::mSizeType. Names descriptive.
    enum { SIZE_LARGE = 0, SIZE_NORMAL = 1, SIZE_SMALL = 2 };
    // Values of the type of AddPopup and of PopupText::mType. Names descriptive, from the layouts of each type.
    enum {
        TYPE_DAMAGE = 0,
        TYPE_HEAL = 1,
        TYPE_EXP = 2,        // the value is an index of mExp
        TYPE_CONDITION = 3,
        TYPE_SLIP = 4,       // a condition, with an outline
        TYPE_SURROUND = 5,   // in the color mValue
        TYPE_BOOST = 6,
        TYPE_POWERED = 7,
        TYPE_SCORE = 8,      // shows the value
        TYPE_COUNT = 9       // a number that a gimmick counts
    };
    static PopupTask* GetInstance() { return instance_; }    // 0x8036635C, weak
    static PopupTask* SetTask(atn::Task* parent);  // 0x8054A6EC, creates and returns the instance

    static PopupTask* instance_;  // 0x8087F8A8, name descriptive as in the sister classes

    // A layout that several texts share. sizeof 0xC. The name is descriptive.
    struct Layout {
        int mUnk00;            // +0x00, never used
        atn::D2A_Task* mTask;  // +0x04, 0x8054A7C8
        int mUnk08;            // +0x08, never used
    };

    // sizeof 0xB4, constructor 0x8054A858, destructor 0x8054A8E4. The type name is descriptive.
    struct PopupText {
        PopupText()
            : mFrame(0), mEndFrame(0.0f), mDelayFrame(0.0f), mIsShortened(0), mType(PopupTask::TYPE_DAMAGE), mFlags(0),
              mLevelChange(0),
              mSizeType(PopupTask::SIZE_NORMAL), mPosition(0.0f, 0.0f, 0.0f), mScreenOfs(0.0f, 0.0f, 0.0f), mValue(0),
              mElement(-1),
              mElementColor(-1), mComboNum(0), mAttacker(0), mTarget(0), mCritical(0), mCombo(0), mSkill(0), mDamage(0),
              mExp(0), mBoost(0), mElementHit(0), mHeadshot(0), mNode(0) {}

        int mFrame;           // +0x00, 0x8054B0F4: frames since the text was added
        float mEndFrame;      // +0x04, 0x8054B1E0: mFrame at which the text is removed
        float mDelayFrame;    // +0x08, 0x8054B1E8: frame at which mDamage starts
        int mIsShortened;     // +0x0C, 0x8054B1F0: another text came at the same place: ends early
        int mType;            // +0x10, 0x8054B1F8: the type of AddPopup
        unsigned int mFlags;  // +0x14, 0x8054B200: flags, see AddPopup
        int mLevelChange;     // +0x18, change of the level: > 0 green, < 0 red; nothing sets it
        int mSizeType;        // +0x1C, 0x8054B210: PopupTask::SIZE_
        atn::static_string<32, wchar_t> mText;   // +0x20
        atn::Vector3 mPosition;  // +0x60, 0x8054B23C: position in the scene
        atn::Vector3 mScreenOfs;  // +0x6C, 0x8054B250: offset on the screen
        unsigned int mValue;  // +0x78, 0x8054B260: a number (8, 0x8054BDA8) or the color of the text (5, 0x8054BD10)
        int mElement;         // +0x7C, 0x8054B268: the element of AddPopup, db::SkillBase::ELEMENT_ or -1
        int mElementColor;    // +0x80, 0x8054B270: db::SkillBase::ELEMENT_, the color of mElementHit (0x8054C830)
        int mComboNum;        // +0x84, 0x8054B278: number of hits of the combo (0x8054C5EC)
        const CharaTask* mAttacker;  // +0x88, 0x8054B280: who hits (0x8054D9A0)
        const CharaTask* mTarget;  // +0x8C, 0x8054B288: who is hit
        // Layouts that belong to the text, null without them.
        Layout* mCritical;    // +0x90, 0x8054B128
        Layout* mCombo;       // +0x94, 0x8054B118
        Layout* mSkill;       // +0x98, 0x8054B138: weapon skill or steal
        Layout* mDamage;      // +0x9C, 0x8054B148
        Layout* mExp;         // +0xA0, 0x8054B158: experience
        Layout* mBoost;       // +0xA4, 0x8054B168: boost or power
        Layout* mElementHit;  // +0xA8, 0x8054B178
        Layout* mHeadshot;    // +0xAC, 0x8054B188
        const atn::Matrix3x4* mNode;   // +0xB0, 0x8054B2D0, node that the text follows
    };

    explicit PopupTask(atn::Task* parent);
    virtual ~PopupTask();        // slot 0, 0x8054A924
    virtual bool Query();        // slot 1, 0x8054B048
    virtual void Execute();  // slot 2, 0x8054B0A0
    virtual void Draw();         // slot 3, 0x8054B328

    void LoadLayouts();  // 0x8054A9AC, name descriptive
    void DeleteLayouts();  // 0x8054AF0C, name descriptive, deletes them
    // Adds a text of a type. flags select the layouts, combo is the number of hits, element 0 to 6 or -1.
    // 0x8054D798, name descriptive
    void AddPopup(int type, const wchar_t* text, const atn::Vector3& position, int value, unsigned int flags, int combo,
                  bool isLevelChanged, CharaTask* attacker, CharaTask* target, int sizeType, int element,
                  int elementColor);
    void PushPopup(PopupText& param);    // 0x8054E100, name descriptive, adds a popup of any kind
    void ClearTexts();               // 0x8054E520, name descriptive, removes all texts
    // 0x8054E52C, name descriptive, takes the layout of the combo from the texts of a target
    Layout* TakeComboLayout(const CharaTask* target, int combo);

private:
    // Inlined in PopupTask::AddPopup, the names are descriptive. Null if the layout is not loaded.
    static Layout* GetLayout(Layout& layout) {
        if (layout.mTask == 0) {
            return 0;
        }
        return &layout;
    }
    Layout* GetSkillLayout(int no, const CharaTask* attacker, const CharaTask* target);
    Layout* GetCriticalLayout(const CharaTask* attacker, const CharaTask* target);
    Layout* GetBoostLayout();

    int mIsLoaded;                         // +0x48, 0x8054A790, 1 when the layouts are loaded
    atn::static_vector<PopupText, 32> mPopups;  // +0x4C, count and elements of 0xB4 bytes: the texts
    Layout mCombo;                         // +0x16D0, ui_combo
    Layout mCritical;                      // +0x16DC, ui_critical
    Layout mSkill[3];                      // +0x16E8, ui_weapon_skill, ui_headshot, ui_steal
    Layout mDamage[11];                    // +0x170C, ui_damage and the other kinds
    Layout mExp[3];                        // +0x1790, ui_exp, ui_exp_summon, ui_exp_bonus
    Layout mBoost;                         // +0x17B4, ui_boost
    Layout mPowered;                       // +0x17C0, ui_point_powered
    Layout mElement;                       // +0x17CC, ui_element_hit
};

#endif  // POPUPTASK_H
