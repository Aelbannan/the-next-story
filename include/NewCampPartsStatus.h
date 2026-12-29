#pragma once
#ifndef NEWCAMPPARTSSTATUS_H
#define NEWCAMPPARTSSTATUS_H

#include "NewCampPartsBase.h"
#include "atn/static_vector.h"

class TutorialTask;

namespace atn {
class D2A_Task;
class D3Anime;
class D3AnimeInstance;
}  // namespace atn

// sizeof 0x600. Creator 0x805268CC, constructor 0x80526930, destructor 0x80526BC0, vtable 0x80793698.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class NewCampPartsStatus : public NewCampPartsBase {
public:
    enum { PART_NUM = 8, MEMBER_NUM = 7, SKILL_NUM = 10 };

    // Indices of mParts that are used by number.
    enum { PART_NEXT = 3, PART_PAGE = 4, PART_PREVIOUS = 5 };

    // Values of mState.
    enum State {
        STATE_MEMBER = 0,   // a member is chosen
        STATE_SKILL = 1,    // a skill is chosen
        STATE_TUTORIAL = 2  // the tutorial of the skill is shown
    };

    // Layouts of one member, sizeof 0x8. The name is descriptive.
    struct Page {
        Page() : mAnime(0), mAnimeInstance(0) {}

        atn::D3Anime* mAnime;                  // +0x00, /data/d2anime/status_base.d2a
        atn::D3AnimeInstance* mAnimeInstance;  // +0x04, /data/d2anime/camp_status.d2a
    };

    // One line of the list, sizeof 0x10. The name is descriptive.
    struct SkillLine {
        int mNo;               // +0x00, number of the line
        int mTutorial;         // +0x04, for db::GetTutorialInfo, -1 if there is none
        int mIsTension;        // +0x08, 1 for the skill of the tension, which has its own place in the layout
        const wchar_t* mHelp;  // +0x0C
    };

    // One member of the party, sizeof 0xAC. The name is descriptive.
    struct Member {
        int mNo;                                        // +0x00
        int mPlayerType;                                // +0x04
        atn::static_vector<SkillLine, SKILL_NUM> mSkills;  // +0x08
    };

    static NewCampPartsStatus* SetTask(NewCampTask* parent);  // 0x805268CC

    explicit NewCampPartsStatus(NewCampTask* parent);
    virtual ~NewCampPartsStatus();                     // slot 0, 0x80526BC0
    virtual void Execute();                            // slot 2, 0x80526CC0
    virtual void Draw();                               // slot 3, 0x80526D98
    virtual void SetMap(MapTask* map);                 // slot 5, 0x80526C20
    virtual void SetupLayouts();                       // slot 6, 0x80527414
    virtual void Open();                               // slot 7, 0x805275EC
    virtual void Close();                              // slot 8, 0x8052770C
    virtual void ExecutePage();                        // slot 9, 0x805277C4
    virtual void EnterPage();                          // slot 10, 0x80527920
    virtual void SetLayoutVisible(int visible);        // slot 13, 0x80528DFC
    virtual void SetMindows(atn::MindowsFolder* parent);  // slot 14, 0x80528ED8
    virtual void ResetFrameOn();                       // slot 16, 0x80528FEC
    virtual int IsLoading();                           // slot 17, 0x80526C18

    void SetMemberTexts();  // 0x8052793C, name descriptive: sets the texts and the skills of all members
    // Adds a skill to the list of a member if the character has learned it.
    // 0x80528314, name descriptive
    void AddSkill(atn::D2A_Task* task, CharaStatus* status, int skill, int* num, Member* member, int tutorial);
    // Add the lines that the members get when the leader has learned db::SKILL_GROWTH_COMMAND_MODE: power hit for
    // Elza and Quark, power chain for Seiren.
    void AddPowerHitSkill(atn::D2A_Task* task, int* num, Member* member);  // 0x80528458, name descriptive
    void AddPowerChainSkill(atn::D2A_Task* task, int* num, Member* member);  // 0x80528578, name descriptive
    void UpdateMemberCursor();  // 0x80528698, name descriptive: chooses another member
    void SetState(int state);   // 0x805288C0, name descriptive
    void UpdateMember();        // 0x805289AC, name descriptive: STATE_MEMBER
    void UpdateSkill();         // 0x80528A94, name descriptive: STATE_SKILL
    void PlaceMembers();        // 0x80528BF4, name descriptive: places the layouts of the members

    Page mPages[MEMBER_NUM];                      // +0xD4, the layouts of the members
    atn::D2A_Task* mStatusSelect;                 // +0x10C, /data/d2anime/status_select.d2a
    float mArrow;                                 // +0x110, the arrows after a change of the member
    int mLastState;                               // +0x114, State before the last change
    int mMemberIndex;                             // +0x118, chosen member
    atn::static_vector<Member, MEMBER_NUM> mMembers;  // +0x11C, the party
    float mMoveRate;                              // +0x5D4, moves the parts after a change of the member
    int mSkillIndex;                              // +0x5D8, chosen skill
    TutorialTask* mTutorialTask;                  // +0x5DC, 0x80526B9C: TutorialTask of the page
    int mTutorialWaitFrame;                       // +0x5E0, frames until the state changes after the tutorial
    atn::Vector3 mPartsOffset;                    // +0x5E4, offset of all parts, approaches sOptionOffset
    atn::Vector3 mMoveOffset;                     // +0x5F0, debug label "MoveOffset"
    unsigned char mUnk5FC[0x4];                   // +0x5FC, never used
};

#endif  // NEWCAMPPARTSSTATUS_H
