#pragma once
#ifndef GAMEEVENTSCRIPT_H
#define GAMEEVENTSCRIPT_H

#include <stdlib.h>

#include "GameScene.h"
#include "atn/ErrorMessage.h"
#include "GameTask.h"
#include "PlayerManager.h"
#include "atn/ColliBox.h"
#include "atn/Crc.h"
#include "atn/LH_Binary.h"
#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "gs/EventScript.h"
#include "std/basic_string.h"
#include "std/map.h"
#include "std/vector.h"

class CharaTask;

// sizeof 0x390. Creator 0x80393610, constructor 0x803936A4, destructor 0x80394320, vtable 0x8078B128.
// The names of the nested types except ExecResult and the function types are in LastWorld_tools.rso; its debug
// symbols have them in the order of the members here. The other member names are descriptive. The commands are
// described in GameEventScript.cpp.
class GameEventScript : public atn::Task {
public:
    // Types of a flag. Names from sFlagTypeNames ("L", "G").
    enum { FLAG_LOCAL = 0, FLAG_GLOBAL = 1 };
    // Where a value of a command comes from. Names from sValueTypeNames ("", "L", "G", "Rand").
    enum { VALUE_NUMBER = 0, VALUE_LOCAL_FLAG = 1, VALUE_GLOBAL_FLAG = 2, VALUE_RANDOM = 3 };
    // Head of a loaded script file.
    struct IdAddress {
        int mId;       // +0x00
        int mAddress;  // +0x04, position in the file
    };
    struct ScriptFile {
        int mUnk00;                // +0x00, never used
        int mCount;                // +0x04
        int mUnk08;                // +0x08, never used
        IdAddress mIdAddresses[1];  // +0x0C, mCount elements
    };

    // Active page of an event area or of a character, sizeof 0xC, constructor 0x80395794.
    struct EventPageInfo {
        enum {
            FLAG_ENTERED = 1,
            FLAG_ACTIVATED = 2,  // the model of the character has been made active
            FLAG_LEFT = 4,
            FLAG_INSIDE = 8,
            FLAG_NO_PAGE = 0x10,  // none of its pages is for the chapter, it is not updated
            FLAG_KEY = 0x20  // the key of the action would start it (0x8039AEB8)
        };

        EventPageInfo() : mPage(-1), mFlags(0), mSquareDistance(-1.0f) {}

        int mPage;            // +0x00, index in the list of pages, -1 for none
        unsigned int mFlags;  // +0x04
        // +0x08, square of the distance to the player for the action key, the smallest wins; -1 for a box or a
        // sphere, which wins against every character
        float mSquareDistance;
    };

    // Character that the script moves to a point, sizeof 0x14.
    struct PointMoveInfo {
        CharaTask* mChara;               // +0x00
        gs::EventScript* mPage;    // +0x04
        const gs::Command* mNext;        // +0x08, where the script goes on when the character has arrived
        int mTrigger;                    // +0x0C, value for mTriggerType
        int mId;                         // +0x10, value for mId
    };

    // State of the pages for the log, sizeof 0x18, constructor 0x803AB948.
    struct EventScriptState {
        EventScriptState();

        int mUnk00;    // +0x00, only set by the constructor
        int mTrigger;  // +0x04
        int mId;       // +0x08
        int mUnk0C;    // +0x0C, only set by the constructor
        int mOldPage;  // +0x10
        int mNewPage;  // +0x14
    };

    // What the scripts have done with the map parts of a name, sizeof 0x08. The type name is in LastWorld_tools.rso,
    // assigned by elimination; the others are descriptive.
    struct MapPartsInfo {
        enum {
            FLAG_VISIBLE = 1,  // last value of MapTask::SetPartsVisible, valid with the next bit
            FLAG_VISIBLE_SET = 2,
            FLAG_REFLECT = 4,  // last value of ATTRIBUTE_REFLECT, valid with the next bit
            FLAG_REFLECT_SET = 8
        };

        unsigned int mNameCrc;  // +0x00, checksum of the name, 0 if the entry is free
        unsigned int mFlags;    // +0x04
    };

    // Where a command stores how the script goes on. The type name is descriptive.
    struct ExecResult {
        const gs::Command* mNext;        // +0x00, 0 at the end of the page
        int mWait;                       // +0x04, the script goes on in the next frame
    };
    typedef void (GameEventScript::*ExecFunc)(ExecResult& result, const gs::Command* command);

    GameEventScript(GameScene* scene, const char* name, int mapType, int mapSubId);
    void SetRecordLog(int record);  // not in the game, see the source
    virtual ~GameEventScript();  // slot 0, 0x80394320
    virtual bool Query();        // slot 1, 0x80394BA4
    virtual void Execute();  // slot 2, 0x80398704
    virtual void Draw();         // slot 3, 0x8039BC6C

    static GameEventScript* SetTask(GameScene* scene, const char* name, int mapType, int mapSubId);  // 0x80393610

    void CreateLists();  // 0x80394C68, name descriptive: makes the lists for the areas and the characters of the scene
    void CreateLogStates();          // makes the lists for the log
    void UpdateAllPages(int init);   // 0x80395848, name descriptive: updates the pages of all areas and characters
    // 0x80398530, name descriptive: is the page for the current chapter
    bool IsForChapter(const gs::EventScript* page) const;
    void StartBoxPages();            // 0x80399148, name descriptive
    void StartSpherePages();         // 0x80399734, name descriptive: starts the pages of the spheres
    void FindKeyBox();  // 0x8039AB10, name descriptive: looks for the box whose page the key of the action would start
    void FindKeySphere();            // 0x8039AF50, name descriptive: looks for the sphere
    void ShowBoxMarks();             // 0x8039B2BC, name descriptive
    void ShowSphereMarks();          // 0x8039B7B0, name descriptive: shows the marks of the spheres
    // 0x8039BDB4, name descriptive: adds the addresses of a file to mAddresses
    void AddAddresses(int index, const ScriptFile* file, unsigned int size);
    // 0x8039BF04, name descriptive: changes a flag
    bool ChangeFlag(int type, int index, int op, int valueType, int value);
    bool TestFlag(int type, int index, int op, int valueType, int value);  // 0x8039C7F0, name descriptive
    gs::EventScript* FindPage(int id);  // 0x8039CC24, name descriptive: page with this number, 0 if none
    // 0x8039CCB4, name descriptive: the command behind it
    const gs::Command* GetNextCommand(const gs::Command* command) const;
    bool IsMessage(const gs::Command* command);  // 0x8039CCD0, name descriptive: is it a message again
    bool ContinueCommand();  // the command that waited in the last frame; true if the page has ended
    // Runs the page from a command; false if it goes on in the next frame.
    bool RunPage(gs::EventScript* page, const gs::Command* command);  // 0x8039CF8C, name descriptive

    // Commands: ExecCom is run when the command is reached, WaitCom in every frame while it waits. The names are
    // descriptive: ExecCom follows the text ExecComAimGimmick of the log, the rest translates the names of the commands
    // (sCommandNames).
    void ExecComSetVariable(ExecResult& result, const gs::Command* command);               // 0
    void ExecComWait(ExecResult& result, const gs::Command* command);                      // 1
    void WaitComWait(ExecResult& result, const gs::Command* command);                      // 1, wait
    void ExecComFade(ExecResult& result, const gs::Command* command);                      // 2
    void ExecComWarp(ExecResult& result, const gs::Command* command);                      // 3
    void ExecComChangeMap(ExecResult& result, const gs::Command* command);                 // 4
    void WaitComChangeMap(ExecResult& result, const gs::Command* command);                 // 4, wait
    void ExecComGameOver(ExecResult& result, const gs::Command* command);                  // 5
    void WaitComGameOver(ExecResult& result, const gs::Command* command);                  // 5, wait
    void ExecComComment(ExecResult& result, const gs::Command* command);                   // 6
    void ExecComMessage(ExecResult& result, const gs::Command* command);                   // 7
    void WaitComMessage(ExecResult& result, const gs::Command* command);                   // 7, wait
    void ExecComChoice(ExecResult& result, const gs::Command* command);                    // 8
    void WaitComChoice(ExecResult& result, const gs::Command* command);                    // 8, wait
    void ExecComLabel(ExecResult& result, const gs::Command* command);                     // 9
    void ExecComJumpToLabel(ExecResult& result, const gs::Command* command);               // 10
    void ExecComBranch(ExecResult& result, const gs::Command* command);                    // 11
    void ExecComEndScript(ExecResult& result, const gs::Command* command);                 // 12
    void ExecComStartViewControl(ExecResult& result, const gs::Command* command);          // 13
    void ExecComEndViewControl(ExecResult& result, const gs::Command* command);            // 14
    void ExecComBranchGate(ExecResult& result, const gs::Command* command);                // 15
    void WaitComBranchGate(ExecResult& result, const gs::Command* command);                // 15, wait
    void ExecComMoveToPoint(ExecResult& result, const gs::Command* command);               // 16
    void ExecComChangeAI(ExecResult& result, const gs::Command* command);                  // 17
    void ExecComChangeChapter(ExecResult& result, const gs::Command* command);             // 18
    void ExecComGetCharaInfo(ExecResult& result, const gs::Command* command);              // 19
    void ExecComSetBattle(ExecResult& result, const gs::Command* command);                 // 20
    void ExecComControlGimmick(ExecResult& result, const gs::Command* command);            // 21
    void ExecComSetBattleArea(ExecResult& result, const gs::Command* command);             // 22
    void ExecComGetGimmickInfo(ExecResult& result, const gs::Command* command);            // 23
    void ExecComReplacePoint(ExecResult& result, const gs::Command* command);              // 24
    void ExecComSetCharaInfo(ExecResult& result, const gs::Command* command);              // 25
    void ExecComAimGimmick(ExecResult& result, const gs::Command* command);                // 26
    void ExecComAimChara(ExecResult& result, const gs::Command* command);                  // 27
    void ExecComMoveTeam(ExecResult& result, const gs::Command* command);                  // 28
    void ExecComHideTeam(ExecResult& result, const gs::Command* command);                  // 29
    void ExecComJoinTeam(ExecResult& result, const gs::Command* command);                  // 30
    void ExecComInitTeamAction(ExecResult& result, const gs::Command* command);            // 31
    void ExecComCompleteTeam(ExecResult& result, const gs::Command* command);              // 32
    void ExecComAimGimmickTeam(ExecResult& result, const gs::Command* command);            // 33
    void ExecComAimCharaTeam(ExecResult& result, const gs::Command* command);              // 34
    void ExecComGetTeamInfo(ExecResult& result, const gs::Command* command);               // 35
    void ExecComSetTeamInfo(ExecResult& result, const gs::Command* command);               // 36
    void ExecComStartStopEvent(ExecResult& result, const gs::Command* command);            // 37
    void WaitComStartStopEvent(ExecResult& result, const gs::Command* command);            // 37, wait
    void ExecComChangeBgm(ExecResult& result, const gs::Command* command);                 // 38
    void ExecComSetMotion(ExecResult& result, const gs::Command* command);                 // 39
    void WaitComSetMotion(ExecResult& result, const gs::Command* command);                 // 39, wait
    void ExecComGameClear(ExecResult& result, const gs::Command* command);                 // 40
    void WaitComGameClear(ExecResult& result, const gs::Command* command);                 // 40, wait
    void ExecComControlChara(ExecResult& result, const gs::Command* command);              // 41
    void WaitComControlChara(ExecResult& result, const gs::Command* command);              // 41, wait
    void ExecComSetMotionSet(ExecResult& result, const gs::Command* command);              // 42
    void ExecComShakeGround(ExecResult& result, const gs::Command* command);               // 43
    void WaitComShakeGround(ExecResult& result, const gs::Command* command);               // 43, wait
    void ExecComSetBattleState(ExecResult& result, const gs::Command* command);            // 44
    void WaitComSetBattleState(ExecResult& result, const gs::Command* command);            // 44, wait
    void ExecComTerrainInteraction(ExecResult& result, const gs::Command* command);        // 45
    void ExecComBirdView(ExecResult& result, const gs::Command* command);                  // 46
    void WaitComBirdView(ExecResult& result, const gs::Command* command);                  // 46, wait
    void ExecComChangeCamera(ExecResult& result, const gs::Command* command);              // 47
    void ExecComCheckPoint(ExecResult& result, const gs::Command* command);                // 48
    void ExecComGetCharaAction(ExecResult& result, const gs::Command* command);            // 49
    void ExecComControlItem(ExecResult& result, const gs::Command* command);               // 50
    void ExecComFriendTactics(ExecResult& result, const gs::Command* command);             // 51
    void ExecComGetItemInfo(ExecResult& result, const gs::Command* command);               // 52
    void ExecComShakeCamera(ExecResult& result, const gs::Command* command);               // 53
    void ExecComOptionParts(ExecResult& result, const gs::Command* command);               // 54
    void ExecComPlayStopSe(ExecResult& result, const gs::Command* command);                // 55
    void ExecComCallTeam(ExecResult& result, const gs::Command* command);                  // 56
    void WaitComCallTeam(ExecResult& result, const gs::Command* command);                  // 56, wait
    void ExecComInvokeSkill(ExecResult& result, const gs::Command* command);               // 57
    void ExecComKnockOut(ExecResult& result, const gs::Command* command);                  // 58
    void ExecComSetBattleForce(ExecResult& result, const gs::Command* command);            // 59
    void ExecComChangePlayer(ExecResult& result, const gs::Command* command);              // 60
    void ExecComFollowTeam(ExecResult& result, const gs::Command* command);                // 61
    void ExecComSubtitle(ExecResult& result, const gs::Command* command);                  // 62
    void WaitComSubtitle(ExecResult& result, const gs::Command* command);                  // 62, wait
    void ExecComShowLog(ExecResult& result, const gs::Command* command);                   // 63
    void ExecComGetChaseInfo(ExecResult& result, const gs::Command* command);              // 64
    void ExecComSetChaseInfo(ExecResult& result, const gs::Command* command);              // 65
    void ExecComSetDrawing(ExecResult& result, const gs::Command* command);                // 66
    void ExecComControlPad(ExecResult& result, const gs::Command* command);                // 67
    void ExecComStartIf(ExecResult& result, const gs::Command* command);                   // 68
    void ExecComEndIf(ExecResult& result, const gs::Command* command);                     // 69
    void ExecComControlCamera(ExecResult& result, const gs::Command* command);             // 70
    void ExecComGetEventInfo(ExecResult& result, const gs::Command* command);              // 71
    void ExecComGetArenaInfo(ExecResult& result, const gs::Command* command);              // 72
    void ExecComSetArenaInfo(ExecResult& result, const gs::Command* command);              // 73
    void ExecComSetCrowd(ExecResult& result, const gs::Command* command);                  // 74
    void ExecComSetRadar(ExecResult& result, const gs::Command* command);                  // 75
    void ExecComSetMapParts(ExecResult& result, const gs::Command* command);               // 76
    void ExecComGetTreasureItem(ExecResult& result, const gs::Command* command);           // 77
    void ExecComSetTimer(ExecResult& result, const gs::Command* command);                  // 78
    void ExecComOperateGimmick(ExecResult& result, const gs::Command* command);            // 79
    void ExecComControlEquipment(ExecResult& result, const gs::Command* command);          // 80
    void ExecComGetCharaCondition(ExecResult& result, const gs::Command* command);         // 81
    void ExecComLookAtTarget(ExecResult& result, const gs::Command* command);              // 82
    void ExecComPairAction(ExecResult& result, const gs::Command* command);                // 83
    void ExecComResetCamera(ExecResult& result, const gs::Command* command);               // 84
    void ExecComSwimInSea(ExecResult& result, const gs::Command* command);                 // 85
    void ExecComShop(ExecResult& result, const gs::Command* command);                      // 86
    void WaitComShop(ExecResult& result, const gs::Command* command);                      // 86, wait
    void ExecComGetSongControl(ExecResult& result, const gs::Command* command);            // 87
    void ExecComSetSongControl(ExecResult& result, const gs::Command* command);            // 88
    void ExecComGetInventoryInfo(ExecResult& result, const gs::Command* command);          // 89
    void ExecComSetInventoryInfo(ExecResult& result, const gs::Command* command);          // 90
    void ExecComReplay(ExecResult& result, const gs::Command* command);                    // 91
    void ExecComDoorAction(ExecResult& result, const gs::Command* command);                // 92
    void WaitComDoorAction(ExecResult& result, const gs::Command* command);                // 92, wait
    void ExecComReturnToTitle(ExecResult& result, const gs::Command* command);             // 93
    void ExecComStartElevator(ExecResult& result, const gs::Command* command);             // 94
    void WaitComStartElevator(ExecResult& result, const gs::Command* command);             // 94, wait
    void ExecComEndElevator(ExecResult& result, const gs::Command* command);               // 95
    void WaitComEndElevator(ExecResult& result, const gs::Command* command);               // 95, wait
    void ExecComPrepareMapChange(ExecResult& result, const gs::Command* command);          // 96
    void WaitComPrepareMapChange(ExecResult& result, const gs::Command* command);          // 96, wait
    void ExecComTreasureAction(ExecResult& result, const gs::Command* command);            // 97
    void WaitComTreasureAction(ExecResult& result, const gs::Command* command);            // 97, wait
    int GetEventBoxId() const;  // descriptive name, inlined in GameEventScript::WaitComTreasureAction
    void ExecComConstrainModel(ExecResult& result, const gs::Command* command);            // 98
    void ExecComLoadChara(ExecResult& result, const gs::Command* command);                 // 99
    void ExecComReleaseChara(ExecResult& result, const gs::Command* command);              // 100
    void ExecComOpenMapLink(ExecResult& result, const gs::Command* command);               // 101
    void ExecComExp(ExecResult& result, const gs::Command* command);                       // 102
    void ExecComSetMapArea(ExecResult& result, const gs::Command* command);                // 103
    void ExecComShowMapName(ExecResult& result, const gs::Command* command);               // 104
    void ExecComStartChapterIf(ExecResult& result, const gs::Command* command);            // 105
    void ExecComSetPickInfo(ExecResult& result, const gs::Command* command);               // 106
    void ExecComShow2D(ExecResult& result, const gs::Command* command);                    // 107
    void ExecComSelectChara(ExecResult& result, const gs::Command* command);               // 108
    void WaitComSelectChara(ExecResult& result, const gs::Command* command);               // 108, wait
    void ExecComOpenSave(ExecResult& result, const gs::Command* command);                  // 109
    void WaitComOpenSave(ExecResult& result, const gs::Command* command);                  // 109, wait
    void ExecComReturnToTown(ExecResult& result, const gs::Command* command);              // 110
    void WaitComReturnToTown(ExecResult& result, const gs::Command* command);              // 110, wait

    // 0x8039F9A4, name descriptive: information about a character
    void GetCharaInfo(CharaTask* chara, const gs::Command* command);
    void SetCharaInfo(CharaTask* chara, const gs::Command* command);  // 0x8039FBFC, name descriptive: changes it
    void RemovePointMove(const CharaTask* chara);  // 0x803AB37C, name descriptive: removes it from mPointMoves
    // 0x803AB428, name descriptive: writes the changed pages to the log
    void WritePageLog(const atn::SimpleArray<EventScriptState>& states);
    // 0x803AB96C, name descriptive: writes a flag set from outside to the log
    void WriteFlagLog(int isGlobal, int index, int oldValue, int newValue);
    // 0x803ABFD4, name descriptive: removes it from mPointMoves, false if it is not there
    bool CancelPointMove(const CharaTask* chara);
    // Numbers of places and characters near the player that the camera can look at.
    int CountLookTargets();  // 0x803AC088, name descriptive
    int CountSeekTargets();  // 0x803AC230, name descriptive: sister of CountLookTargets for the button Seek
    // Does the camera point at the character. The line it looks along is stored if the pointer is not null.
    // 0x803AC3D8, name descriptive
    bool IsLookedAt(const CharaTask* chara, atn::Segment* result, int checkTime, float length);
    // 0x803AC708, name descriptive: does the camera point at a sphere that a shot treats as hostile
    bool IsCameraOnHostileSphere();
    // 0x803AC978, name descriptive: has the character a page that the camera can start
    bool HasLookPage(const CharaTask* chara);
    void EndStoppedEvent();              // 0x803ACD08, name descriptive: ends the event that is stopped
    // Does the sphere touch the box or the event sphere with this index; with linked also those that belong to it.
    bool IsTouchingBox(int index, const atn::Sphere& sphere, int linked);  // 0x803ACE18, name descriptive
    bool IsTouchingSphere(int index, const atn::Sphere& sphere, int linked);  // 0x803ACF88, name descriptive
    // 0x803ACD50, name descriptive: a condition has the type -2, the save data leaves it out
    bool IsUnsavedPage(int id);
    CharaTask* GetChara(int type, int id);  // 0x803AD05C, name descriptive: the character that a command names

    // 0x803957F0, name descriptive: clears FLAG_ACTIVATED of the character with this id
    void ClearNpcActivated(int id);
    // Are the conditions of the page true, or only those for global flags.
    bool IsPageTrue(const gs::EventScript* page, int onlyGlobal);  // 0x80398590, name descriptive

    // The number of the page that counts now, -1 if there is none. The name is descriptive.
    template <typename T>
    int GetPageNo(const T& place);
    // Has the place a page for the chapter. The name is descriptive.
    template <typename T>
    bool HasPage(const T& place);

    // The same for the characters of the three managers. The names are descriptive.
    template <typename Manager>
    void UpdatePages(const atn::SimpleArray<gs::NpcSetPoint>& points, atn::SimpleArray<EventPageInfo>& infos,
                     atn::SimpleArray<EventScriptState>& states, Manager* manager, int type, int init,
                     PlayerTask* player);
    template <typename Manager>
    void StartPages(Manager* manager, const atn::SimpleArray<gs::NpcSetPoint>& points,
                    atn::SimpleArray<EventPageInfo>& infos, int type);
    template <typename Manager>
    void FindKeyPage(Manager* manager, const atn::SimpleArray<gs::NpcSetPoint>& points,
                     atn::SimpleArray<EventPageInfo>& infos, int type);
    template <typename T>
    int CountCharas(const atn::SimpleArray<T>& points, atn::SimpleArray<EventPageInfo>& infos, int type,
                    PlayerTask* player, const atn::Vector3& position, int ignore, float length);
    template <typename T>
    int CountPlaces(const atn::SimpleArray<T>& places, atn::SimpleArray<EventPageInfo>& infos, PlayerTask* player,
                    const atn::Vector3& position, int ignore, float length);
    template <typename Manager>
    void ShowMarks(Manager* manager, const atn::SimpleArray<gs::NpcSetPoint>& points,
                   atn::SimpleArray<EventPageInfo>& infos, int type);

    // The names of the inline functions are descriptive.
    // The key of the action does not start a page now.
    static bool AreLookTargetsOff() {
        return GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_NO_LOOK_TARGETS) != 0;
    }
    bool IsKeyDisabled() const { return mKeyDisableFrames > 0 || AreLookTargetsOff(); }
    int IsKeyPressed() const;
    CharaTask* FindCharaOfType(int type, int id) const;
    PlayerTask* GetLeader() const {
        return mIsScriptIdSwapped != 0 ? PlayerManager::instance_->GetCharaTop()
                                       : PlayerManager::instance_->FindByCharaId(1);
    }
    int GetFlag(int type, int index) const {
        if (GameTask::instance_ == 0) {
            return 0;
        }
        return type == FLAG_GLOBAL ? GameTask::instance_->GetGlobalFlag(index)
                                   : GameTask::instance_->GetLocalFlag(index);
    }
    int GetValue(int type, int value) const {
        if (GameTask::instance_ == 0) {
            return 0;
        }
        if (type == VALUE_GLOBAL_FLAG) {
            return GameTask::instance_->GetGlobalFlag(value);
        } else if (type == VALUE_LOCAL_FLAG) {
            return GameTask::instance_->GetLocalFlag(value);
        } else if (type == VALUE_RANDOM) {
            return rand() % value + 1;
        }
        return value;
    }
    // The player cannot act while the bit is set. The names of the two are descriptive.
    static void LockPlayer() {
        PlayerTask* player = PlayerManager::Order() != 0 ? PlayerManager::Order()->GetCharaTop() : 0;
        if (player != 0) {
            player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
        }
    }
    static void UnlockPlayer() {
        PlayerTask* player = PlayerManager::Order() != 0 ? PlayerManager::Order()->GetCharaTop() : 0;
        if (player != 0) {
            player->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
        }
    }
    bool SetFlag(int type, int index, int value) {
        GameTask* game = GameTask::instance_;
        if (game == 0) {
            return false;
        }
        int log = mRecordLog;
        mRecordLog = 0;
        if (type == FLAG_GLOBAL) {
            game->SetGlobalFlag(index, value, 0);
        } else {
            game->SetLocalFlag(index, value);
        }
        mFlagChanged = 1;
        mRecordLog = log;
        return true;
    }
    const gs::Command* GetEnd(gs::EventScript* page) const {
        unsigned int count = page->GetCommandCount();
        const gs::Command* command = page->GetCommands();
        for (unsigned int i = 0; i < count; i++) {
            command = GetNextCommand(command);
        }
        return command;
    }
    // The COMMAND_END_IF of the block that a COMMAND_START_IF starts. Inlined in GameEventScript::ExecComStartIf and
    // ExecComStartChapterIf, the name is descriptive.
    const gs::Command* FindEnd(const gs::Command* command) const {
        const gs::Command* end = GetEnd(mCurrentPage);
        int depth = 0;
        command = GetNextCommand(command);
        while (command != end) {
            if (!command->IsSkipped()) {
                if (command->mId == gs::Command::COMMAND_START_IF) {
                    depth++;
                } else if (command->mId == gs::Command::COMMAND_END_IF) {
                    if (depth <= 0) {
                        break;
                    }
                    depth--;
                }
            }
            command = GetNextCommand(command);
        }
        return command;
    }
    const gs::Command* FindLabel(gs::EventScript* page, int label) const;
    void CloseMessage(const gs::Command* next);
    bool IsTrue(int id, const gs::EventBootCondition* condition) {
        if (condition->mType < 0) {
            return mStartedPages.find(id) == mStartedPages.end();
        }
        return TestFlag(condition->mType, condition->mIndex, condition->mOperator, condition->mValueType,
                        condition->mValue);
    }
    // Remembers a page that has a condition for that.
    void SetPageStarted(gs::EventScript* page);

    // Inlined in GameTextMessageWindow::Execute; the name is descriptive.
    const gs::Command* GetCurrentCommand() const { return mIsRunning != 0 ? mCommand : 0; }

    atn::LH_Binary mFiles[3];                          // +0x48, script of the map and additional ones
    int mPageCount;                                    // +0x60, of all files
    const ScriptFile* mFileData[3];                    // +0x64, buffers of mFiles
    const IdAddress* mFileAddresses[3];                // +0x70, tables of mFiles
    std::map<int, int> mAddresses;                     // +0x7C, number of a page and its position in the file
    GameScene* mScene;                                 // +0x88
    int mIsRunning;                                    // +0x8C, a page runs
    const gs::Command* mCommand;                       // +0x90, current command
    gs::EventScript* mCurrentPage;                     // +0x94
    CharaTask* mChara;                                 // +0x98, the character whose page runs
    int mTriggerType;                                  // +0x9C, what started the page, index of the names at 0x8074EFC8
    int mId;                                           // +0xA0, "ID:", number of the area or the character
    int mPage;                                         // +0xA4, "PAGE:", index of the page
    int mMessageShown;                                 // +0xA8
    const gs::Command* mAnswerCommand;                 // +0xAC, command after an answer
    int mFrame;                                        // +0xB0, frame counter
    int mWaitFrames;                                   // +0xB4, frames that the command has waited
    int mComStep;                                        // +0xB8, work value of the command, mostly its step
    int mComFrame;                                     // +0xBC, frames of the current command
    int mComWork0;                                        // +0xC0, work value of the command: a duration, a kind of jump
                                                       // or a saved flag
    int mComWork1;                                        // +0xC4, work value of the command: a label or a saved flag
    int mUnkC8;                                        // +0xC8, never used
    int mUnkCC;                                        // +0xCC, never used
    int mIsAIChanged;                                  // +0xD0
    int mLookPageId;                                   // +0xD4, -1 at first
    int mLookFrames;                                   // +0xD8
    int mIsScriptIdSwapped;                            // +0xDC, the first player is the leader, not the player 1
    int mKeyDisableFrames;                             // +0xE0, timer
    CharaTask* mAttentionChara;                        // +0xE4
    int mEventId;                                      // +0xE8, number of the event that runs
    int mUnkEC;                                        // +0xEC, only cleared
    int mFlagChanged;                                  // +0xF0, a flag was changed
    EventPageInfo* mKeyPageInfo;                       // +0xF4
    int mLookedPageId;                                 // +0xF8, the page of the character
                                                       // or sphere that the camera points at
    atn::SimpleArray<EventPageInfo> mBoxes;            // +0xFC
    atn::SimpleArray<atn::ColliBox> mColliBoxes;       // +0x104
    atn::SimpleArray<EventPageInfo> mSpheres;          // +0x10C
    atn::SimpleArray<EventPageInfo> mNpcs;             // +0x114
    atn::SimpleArray<EventPageInfo> mEnemies;          // +0x11C
    atn::SimpleArray<EventPageInfo> mFriends;          // +0x124
    std::vector<PointMoveInfo> mPointMoves;            // +0x12C
    // Inlined in GameSceneSaveData::LoadMap, the name is descriptive.
    std::map<int, bool>& GetPages() { return mStartedPages; }
    std::map<int, bool> mStartedPages;                 // +0x138, numbers of the pages that were run
    atn::SimpleArray<atn::SimpleVector<int> > mLinkedBoxes;    // +0x144, for each box the boxes that belong to it
    atn::SimpleArray<atn::SimpleVector<int> > mLinkedSpheres;  // +0x14C, the same for the spheres
    MapPartsInfo mMapPartsInfos[64];                   // +0x154, cleared by the constructor
    atn::SimpleArray<EventScriptState> mBoxStates;     // +0x354
    atn::SimpleArray<EventScriptState> mSphereStates;  // +0x35C
    atn::SimpleArray<EventScriptState> mNpcStates;     // +0x364, for mNpcs
    atn::SimpleArray<EventScriptState> mEnemyStates;   // +0x36C, for mEnemies
    atn::SimpleArray<EventScriptState> mFriendStates;  // +0x374, for mFriends
    int mRecordLog;                                    // +0x37C, write the log
    int mLastRunning;                                  // +0x380
    std::vector<std::string> mLog;                     // +0x384
};

// 0x803ABE54: is there no wall between the point and the surface of the sphere.
// 0x803ABE54, name descriptive
extern "C" bool IsSightClear(const atn::Vector3& start, const atn::Vector3& end, float radius);

#endif  // GAMEEVENTSCRIPT_H
