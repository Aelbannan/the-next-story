#pragma once
#ifndef TEAMAIMANAGER_H
#define TEAMAIMANAGER_H

#include "TeamAI.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"

namespace gs {
struct Command;
}

// Owner of the teams that enemies and allies act in. sizeof 0x98, created by TeamAIManager::SetTask with the
// constructor inlined, primary vtable 0x80797790.
class TeamAIManager : public atn::Task {
public:
    typedef TeamAI Team;  // one team

    static TeamAIManager* SetTask(atn::Task* parent);  // 0x805B3518, creates the instance when needed

    explicit TeamAIManager(atn::Task* parent);
    virtual ~TeamAIManager();    // slot 0, 0x805B342C
    virtual bool Query();        // slot 1, 0x805B3424
    virtual void Execute();  // slot 2, 0x805B3860
    virtual void Draw();         // slot 3, 0x805B41A8

    static void GetScriptName(char* name, int id);  // not in the game; the name is descriptive
    // 0x805B3658, name descriptive: creates teams for the current scene
    void CreateTeams();
    bool IsRootTeam(const TeamAI* team) const;              // 0x805B38A0, name descriptive: is it in the first list
    void AddMoveCommand(const gs::Command* command);        // 0x805B38B8, name descriptive: COMMAND_MOVE_TEAM
    void AddHideCommand(const gs::Command* command);        // 0x805B3A6C, name descriptive: COMMAND_HIDE_TEAM
    void AddFlagCommand(const gs::Command* command);        // 0x805B3C20, name descriptive: COMMAND_COMPLETE_TEAM
    void JoinTeam(const gs::Command* command);  // 0x805B3CE0, name descriptive: COMMAND_JOIN_TEAM, at once
    void ResetTeam(const gs::Command* command);             // 0x805B3E68, name descriptive: COMMAND_INIT_TEAM_ACTION
    void AddAimGimmickCommand(const gs::Command* command);  // 0x805B3F24, name descriptive: COMMAND_AIM_GIMMICK_TEAM
    void AddAimCharaCommand(const gs::Command* command);  // 0x805B3FD4, name descriptive: COMMAND_AIM_CHARA_TEAM
    // 0x805B40F8, name descriptive: COMMAND_SET_TEAM_INFO, at once
    void ExecSetInfoCommand(const gs::Command* command);
    TeamAI* FindTeam(int side, int id);                     // 0x805B4D94, name descriptive: finds a team by side and id
    const atn::SimpleArray<TeamAI>& GetTeams() const { return mTeams; }  // inlined in TeamAI::UpdateHate, descriptive

    static TeamAIManager* instance_;  // 0x8087FA00

    // Inlined in GameSceneSaveData::Save, the names are descriptive.
    unsigned int GetTeamNum() const { return mTeams.size(); }
    Team& GetTeam(unsigned int index) { return mTeams[index]; }
    const Team& GetTeam(unsigned int index) const { return mTeams[index]; }

private:
    // Makes a team the first child of a node, or of the list without one.
    // Inlined in TeamAIManager::CreateTeams and JoinTeam, the name is descriptive.
    void AddChild(TeamNode* team, TeamNode* parent) {
        if (parent == 0) {
            parent = &mRoot;
        }
        team->mParent = parent;
        team->mPrev = 0;
        team->mNext = parent->mFirstChild;
        if (parent->mFirstChild != 0) {
            parent->mFirstChild->mPrev = team;
        }
        parent->mFirstChild = team;
    }

    static int mUnk8087FA04;  // cleared by the constructor, never used

    atn::SimpleArray<TeamAI> mTeams;  // +0x48
    TeamNode mRoot;                   // +0x50: head of the list of the teams, one element without a team
    int mUnk60;                       // +0x60, only set by the constructor
    atn::MindowsScopePtr mMindows;  // +0x64
    int mDebugMode;                 // +0x68: menu entry "DebugMode"
    int mIndex;                     // +0x6C: used by Draw
    atn::LH_Binary mUnk70;          // +0x70, never used
    atn::LH_Binary mUnk78;          // +0x78, never used
    atn::LH_Binary mUnk80[3];       // +0x80, never used
};

#endif  // TEAMAIMANAGER_H
