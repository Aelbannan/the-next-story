#ifndef AI_SCRIPT_SCRIPTLIBRARY_H
#define AI_SCRIPT_SCRIPTLIBRARY_H

#include "TeamAIManager.h"
#include "GlobalFlag.h"
#include "atn/Vector3.h"

class CharaTask;

// Functions that the AI scripts call (src/AI/Script/ScriptContext.cpp and src/AI/Script/ScriptLibrary.cpp). None of the
// original names is known, and neither is that of this header.

// Argument of an order: one word holding a number, a character or a string.
// The type name is descriptive.
class ScriptArg {
public:
    // Clears the whole union first: 0 is also given for a missing character or text, and pointers can be longer than int.
    ScriptArg(int value) : mText(0) { mInt = value; }
    ScriptArg(CharaTask* chara) : mChara(chara) {}
    ScriptArg(const char* text) : mText(text) {}

    // Inlined in StartScriptAction, the names are descriptive.
    int GetInt() const { return mInt; }
    float GetFloat() const { return mInt; }
    CharaTask* GetChara() const { return mChara; }
    const char* GetText() const { return mText; }

private:
    union {
        int mInt;
        CharaTask* mChara;
        const char* mText;
    };
};

// Commands of StartScriptAction. Names after the function of CharaAIData that each one calls.
enum {
    SCRIPT_COMMAND_WAIT = 0, SCRIPT_COMMAND_MOVE_TO_MOVE_POINT = 1, SCRIPT_COMMAND_MOVE_TO_HIDE_POINT = 2,
    SCRIPT_COMMAND_MOVE_TO_CHARA = 3, SCRIPT_COMMAND_BATTLE_MOVE = 4, SCRIPT_COMMAND_MELEE_ATTACK = 5,
    SCRIPT_COMMAND_RANGED_ATTACK = 6, SCRIPT_COMMAND_USE_SKILL = 7, SCRIPT_COMMAND_GUARD_POINT = 8,
    SCRIPT_COMMAND_GUARD_CHARA = 9, SCRIPT_COMMAND_DIVE = 10, SCRIPT_COMMAND_WARP = 11,
    SCRIPT_COMMAND_MOVE_TO_WARP_POINT = 12, SCRIPT_COMMAND_TRACK_CHARA = 13, SCRIPT_COMMAND_MOVE_TO_HEAL_CIRCLE = 14,
    SCRIPT_COMMAND_GUARD_HEAL_CIRCLE = 15, SCRIPT_COMMAND_MOVE_TO_BASE_AREA = 16, SCRIPT_COMMAND_GUARD_STANCE = 17,
    SCRIPT_COMMAND_MOVE_TO_CHARA_ROT = 18, SCRIPT_COMMAND_RETURN_TO_SET_POINT = 19, SCRIPT_COMMAND_MOTION = 20,
    SCRIPT_COMMAND_MOTION_2 = 21, SCRIPT_COMMAND_MOTION_3 = 22
};

extern CharaTask* gScriptChara;            // the character whose script runs
extern TeamAIManager::Team* gScriptTeam;   // its team

void SetScriptChara(CharaTask* chara);  // 0x800142C4, name descriptive
void SetScriptTeam(TeamAIManager::Team* team);  // 0x800142CC, name descriptive
// Frames that are added to a waiting time while the character is slow or fast, for a friend and for an enemy.
int GetSlowTimeFriend(const CharaTask* chara);  // 0x800142D4, name descriptive
int GetSlowTimeEnemy(const CharaTask* chara);  // 0x800143E8, name descriptive

int GetScriptGlobalFlag(int flag);  // 0x8001A444, name descriptive: global flag of GameTask

// Lists of 16 characters; the unused places at the end are 0.
void ListTeamMembers(CharaTask** list);                   // 0x8001A464, name descriptive
// 0x8001A510, name descriptive: the characters on the same side and in the same area
void ListAllies(CharaTask** list);
void KeepActive(CharaTask** list);                        // 0x8001A65C, name descriptive: keeps those that can act
void KeepLeaders(CharaTask** list);                       // 0x8001A788, name descriptive: keeps the leaders of teams
// 0x8001A8A4, name descriptive: keeps the one with the lowest (0) or highest (1) HP (0) or MP (1)
void KeepByRate(int kind, int order, CharaTask** list);
// 0x8001AC54, name descriptive: HP of all of them together in percent
int GetTotalHpRate(CharaTask** list);

float GetCharaDistance(const CharaTask* a, const CharaTask* b);  // 0x8001AD80, name descriptive
float GetPointDistance(int point, const CharaTask* chara);  // 0x8001ADE8, name descriptive: distance to a gs::WarpPoint
CharaTask* GetNpcByNo(int no);                              // 0x8001AEBC, name descriptive: the npc with this number
// 0x8001AEDC, name descriptive: starts an action of CharaAIData
void StartScriptAction(int command, ScriptArg a, ScriptArg b, ScriptArg c, ScriptArg d);
int GetScriptMoveSpeed();  // 0x8001B4A4, name descriptive: movement speed in percent
void SetScriptMoveSpeed(int speed);  // 0x8001B4CC, name descriptive
// 0x8001B508, name descriptive: plays a motion, at the neck of the other character
void PlayScriptMotion(const char* name, const CharaTask* chara);
// 0x8001B5B4, name descriptive: GameScene::FindMovePoint
int FindNearMovePoint(const atn::Vector3* position, int areaId);

// Each looks for a HidePoint: anywhere, towards the target, beside it and away from it.
int FindHidePointForScript(const CharaTask* chara);  // 0x8001B5DC, name descriptive
int FindHidePointToTarget(const CharaTask* chara);  // 0x8001B634, name descriptive
int FindHidePointBeside(const CharaTask* chara);  // 0x8001B714, name descriptive
int FindHidePointAway(const CharaTask* chara);  // 0x8001B984, name descriptive
// 0x8001BA88, name descriptive
int FindMovePointForScript(const CharaTask* chara, int point, float angle, float minLength, int minWeight,
                           float maxLength, int flag);

int CheckScriptFlag(const CharaTask* chara, int bit);  // 0x8001BAA4, name descriptive: bit of CharaAIData::mActionFlag
void SetScriptFlag(CharaTask* chara, int bit);  // 0x8001BADC, name descriptive
// 0x8001BB04, name descriptive: is the target near enough for the skills of the slot
int IsInSlotRange(const CharaTask* chara, int slot, const CharaTask* target);
int HasEnoughMp(const CharaTask* chara, int slot);  // 0x8001BC38, name descriptive
int IsCharaInSkillEffect(const CharaTask* chara, int slot);  // 0x8001BC80, name descriptive
int HasSkillInSlot(const CharaTask* chara, int slot);  // 0x8001BCB4, name descriptive: is there a skill
// 0x8001BD14, name descriptive: db::AITable::mBattleMoveRange, mBattleMoveRange1 and mBattleMoveRange2 for its weapon
float GetWeaponRange(const CharaTask* chara);
int CanCharaAct(const CharaTask* chara);            // 0x8001BE00, name descriptive
int IsNotFrozen(const CharaTask* chara);            // 0x8001BE90, name descriptive
int IsCharaHiding(const CharaTask* chara);  // 0x8001BEB0, name descriptive
int GetCharaHpRate(const CharaTask* chara);  // 0x8001BEE0, name descriptive: HP in percent
// 0x8001BF44, always 0. HideOrWait passes the character of the script twice, then that and its own argument;
// what it tested is unknown.
int fn_8001BF44(const CharaTask* chara, const CharaTask* other);
int IsCharaOutOfAiArea(const CharaTask* chara);  // 0x8001BF4C, name descriptive
int IsCharaOutOfRecoverCircles(const CharaTask* chara);  // 0x8001BF58, name descriptive: does it stand in none
// 0x8001BF64, name descriptive: number of the heal circles that may act on it
int CountCharaRecoverCircles(const CharaTask* chara);
int IsHoldingBack(const CharaTask* chara);  // 0x8001C01C, name descriptive: reads mHoldBack
int IsPlayerAttractHate(const CharaTask* chara);  // 0x8001C038, name descriptive
void SetDebugText(CharaTask* chara, const char* text);  // 0x8001C068, name descriptive: text for the debug window

void InitScriptState();              // 0x8001C088, name descriptive: copies the state for the script
void CreateScriptLibrary();          // 0x8001C1B4, name descriptive: makes the scripts
void DeleteScriptLibrary();          // 0x8001C1B8, name descriptive: deletes them
void fn_8001C1BC();  // 0x8001C1BC, empty; called by AIManager::StartScene
void RunScript(const char* name);  // 0x8001C1C0, name descriptive: runs the script with this name

#endif  // AI_SCRIPT_SCRIPTLIBRARY_H
