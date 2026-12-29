#include "AI/Script/CharaAi.h"

#include "AI/Script/ScriptLibrary.h"

#include "MemoryTag.h"
#include "std/basic_string.h"
#include "std/map.h"

#include <stdlib.h>

int SelectArmsArcherAttack01();  // 0x8001FB08, name descriptive
int SelectArmsArcherGuard01();  // 0x800209F0, name descriptive
int SelectArmsEmArcherAttack02();  // 0x80023C84, name descriptive
int SelectActionEmScout();  // 0x80024BC0, name descriptive: next state of AI_em_scout after an order
int SelectArmsEmType103();  // 0x800281A0, name descriptive
int SelectArmsEmType104();  // 0x80028D00, name descriptive
int UpdateNearModeEmType105();  // 0x80029500, name descriptive: mVar[1] tells whether the target is nearer than mVar[2]
int SelectActionEmType106();  // 0x80029B68, name descriptive: next state of AI_em_type106
int SelectArmsFrArcherPick01();  // 0x8002AD40, name descriptive
int SelectNextWarpPoint();  // 0x80030494, name descriptive: the next of mVar[1] to mVar[9] goes to mVar[10]
int UpdateNearModeJackal01();  // 0x800314B0, name descriptive: for AI_jackal01, see there
int SelectGuardAction();  // 0x800384DC, name descriptive: heal circle, guard stance or wait of AI_quark01
int UseSkillOrAttack();  // 0x8003BEB0, name descriptive: a skill in mVar[7] percent of the cases, else a melee attack
int HideOrShoot();  // 0x8003CDB0, name descriptive: takes cover, or shoots
int HideOrWait(CharaTask* chara);  // 0x8003D084, name descriptive: would take cover, or wait; always -1
int UseHealCircle(int moveHp, int waitHp);  // 0x8003D298, name descriptive: 10 goes to a heal circle, 1 waits in it
int HideOrCast();  // 0x8003D3F8, name descriptive: takes cover, or uses magic
int HideOrBattleMove();  // 0x8003D6E8, name descriptive: takes cover, or moves around the target
int HideOrApproach();  // 0x8003DBA4, name descriptive: takes cover, or goes to the target

ScriptInput gScriptInput;
ScriptOutput gScriptOutput;
ScriptCharas gScriptCharas;

ScriptInput* GetScriptInput() { return &gScriptInput; }

ScriptOutput* GetScriptOutput() { return &gScriptOutput; }

ScriptCharas* GetScriptCharas() { return &gScriptCharas; }

// The scripts by name, made by CreateScripts.
typedef std::map<std::string, AI::Script::CharaAi*> ScriptMap;

ScriptMap gScripts;

// Small steps the scripts share. They are inlined everywhere, so their names are
// descriptions and not the original ones.

inline void Order(int command, ScriptArg a = 0, ScriptArg b = 0, ScriptArg c = 0, ScriptArg d = 0) {
    StartScriptAction(command, a, b, c, d);
}

inline int Change(int state) {
    gScriptOutput.mChanged = 1;
    return state;
}

inline void ShowText(const char* text) { SetDebugText(gScriptInput.mSelf, text); }

// 1, the state of the waiting, as long as the script is not in the battle mode, else -1.
inline int CheckBattleMode() {
    if (gScriptOutput.mBattleMode >= 1) {
        return -1;
    }
    return Change(1);
}

inline int HasTarget() { return gScriptInput.mTargetDistance < 9999.0f; }

inline int Random(int mean, int width) {
    int min = mean - width / 2;
    int max = mean + width / 2;
    if (max - min > 0) {
        min += rand() % (max - min);
    }
    return min;
}

inline int HideFrame() { return Random(gScriptInput.mHideFrameMean, gScriptInput.mHideFrameWidth); }

inline int BattleMoveWait() { return Random(gScriptInput.mBattleMoveWaitMean, gScriptInput.mBattleMoveWaitWidth); }

inline int Distance(CharaTask* a, CharaTask* b) {
    if (!a || !b) {
        return 0;
    }
    return (int)GetCharaDistance(a, b);
}

inline int PointDistance(int point, CharaTask* chara) {
    if (point <= 0 || chara == 0) {
        return 0;
    }
    return (int)GetPointDistance(point, chara);
}

inline int SelectHidePoint() {
    int point;
    if (HasTarget() && (point = FindHidePointForScript(gScriptInput.mSelf)) > 0) {
        gScriptInput.mHidePoint = point;
        return 1;
    }
    return 0;
}

inline int SelectHidePointToTarget() {
    int point;
    if (HasTarget() && (point = FindHidePointToTarget(gScriptInput.mSelf)) > 0) {
        gScriptInput.mHidePoint = point;
        return 1;
    }
    return 0;
}

inline int SelectHidePointBeside() {
    int point;
    if (HasTarget() && (point = FindHidePointBeside(gScriptInput.mSelf)) > 0) {
        gScriptInput.mHidePoint = point;
        return 1;
    }
    return 0;
}

inline int SelectHidePointAway() {
    int point;
    if (HasTarget() && (point = FindHidePointAway(gScriptInput.mSelf)) > 0) {
        gScriptInput.mHidePoint = point;
        return 1;
    }
    return 0;
}

// Does the skill with this number act on the character? The numbers start at 1, 0 is the first one too.
inline int HasSkillEffect(CharaTask* chara, int number) {
    if (number == 0) {
        return IsCharaInSkillEffect(chara, 0);
    }
    return IsCharaInSkillEffect(chara, number - 1);
}

inline void Approach(CharaTask* chara, int distance = 0) {
    if (!chara) {
        return;
    }
    if (distance) {
        StartScriptAction(SCRIPT_COMMAND_MOVE_TO_CHARA, chara, distance, 0, 0);
    } else {
        StartScriptAction(SCRIPT_COMMAND_MOVE_TO_CHARA, chara, 30, 0, 0);
    }
}

inline void Follow(CharaTask* chara, int distance = 0) {
    if (!chara) {
        return;
    }
    if (distance) {
        StartScriptAction(SCRIPT_COMMAND_MOVE_TO_CHARA_ROT, chara, distance, 0, 0);
    } else {
        StartScriptAction(SCRIPT_COMMAND_MOVE_TO_CHARA_ROT, chara, 30, 0, 0);
    }
}

inline void BattleMove(CharaTask* chara) { Order(SCRIPT_COMMAND_BATTLE_MOVE, chara); }

inline void Accompany(CharaTask* chara, int range) {
    StartScriptAction(SCRIPT_COMMAND_TRACK_CHARA, chara, range, 0, 0);
}

inline void Slash() { Order(SCRIPT_COMMAND_MELEE_ATTACK, 1); }

inline void Shoot(int count) { Order(SCRIPT_COMMAND_RANGED_ATTACK, count); }

inline void GuardPoint(int point, int range) { Order(SCRIPT_COMMAND_GUARD_POINT, point, range); }

inline void MoveToPoint(int point, int range) { Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, point, range); }

inline void Guard(int range) { Order(SCRIPT_COMMAND_GUARD_STANCE, range); }

inline int FindEscapePoint() {
    atn::Vector3 position = gScriptInput.mPosition;
    int found = FindNearMovePoint(&position, 0);
    int point = FindMovePointForScript(gScriptInput.mSelf, found, 120.0f, 100.0f, 1, 9999.0f, -1);
    if (point <= 0) {
        point = FindMovePointForScript(gScriptInput.mSelf, found, -1.0f, 0.0f, 1, 9999.0f, -1);
        if (point <= 0) {
            point = found;
        }
    }
    return point;
}

inline void Escape() { Order(SCRIPT_COMMAND_MOVE_TO_MOVE_POINT, FindEscapePoint()); }

inline int Wander() {
    int isDone = gScriptInput.mOrderDone;
    if (isDone) {
        Escape();
        return 3;
    }
    return -1;
}

inline int SetFound(CharaTask** list) {
    if (list[0]) {
        gScriptCharas.mFound = list[0];
        return 1;
    }
    gScriptCharas.mFound = 0;
    return 0;
}

inline int FindWeakest() {
    CharaTask** list = gScriptCharas.mList;
    KeepActive(list);
    KeepByRate(0, 0, list);
    return SetFound(list);
}

inline int FindFirst() {
    CharaTask** list = gScriptCharas.mList;
    KeepActive(list);
    KeepLeaders(list);
    return SetFound(list);
}

inline int GetLowestHp() {
    CharaTask** list = gScriptCharas.mList;
    KeepActive(list);
    KeepByRate(0, 0, list);
    return GetTotalHpRate(list);
}

inline int FindInjuredAlly() {
    ListAllies(gScriptCharas.mList);
    return FindWeakest();
}

inline int FindLeader() {
    ListTeamMembers(gScriptCharas.mList);
    return FindFirst();
}

inline int GetAllyHp() {
    ListAllies(gScriptCharas.mList);
    return GetLowestHp();
}

// Is there a heal circle for the character: 1 it stands in one, 10 it stands outside, -1 there is none.
inline int CheckHealCircle(CharaTask* chara) {
    if (CountCharaRecoverCircles(chara) > 0) {
        if (IsCharaOutOfRecoverCircles(chara)) {
            return Change(10);
        }
        return Change(1);
    }
    return -1;
}

inline int Stop() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

inline int Move() {
    if (gScriptInput.mOrderDone) {
        return Change(6);
    }
    return -1;
}

inline int Wait() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, Random(gScriptInput.mHideFrameMean, gScriptInput.mHideFrameWidth));
        return Change(7);
    }
    return -1;
}

inline int AttackOrStop() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_RANGED_ATTACK, 1);
            return Change(9);
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

inline int BattleMoveOrStop() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

inline int CastOrStop() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_USE_SKILL, 0);
            return Change(9);
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

inline int BattleMoveOrWait() {
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
        return Change(5);
    }
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, Random(gScriptInput.mHideFrameMean, gScriptInput.mHideFrameWidth));
        return Change(7);
    }
    return -1;
}

inline int BattleMoveAfterWait() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget,
              Random(gScriptInput.mBattleMoveWaitMean, gScriptInput.mBattleMoveWaitWidth));
        return Change(5);
    }
    return -1;
}

inline int Combo() {
    if (gScriptInput.mTargetDistance > gScriptInput.mNearRange * 2) {
        return Change(6);
    }
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
        return Change(8);
    }
    return -1;
}

inline int ApproachOrAttack() {
    if (gScriptInput.mOrderDone) {
        if (gScriptInput.mTargetDistance > GetWeaponRange(gScriptInput.mSelf)) {
            Approach(gScriptInput.mTarget);
            return Change(6);
        }
        Order(SCRIPT_COMMAND_RANGED_ATTACK, 1);
        return Change(9);
    }
    return -1;
}

inline int ApproachOrCast() {
    if (gScriptInput.mOrderDone) {
        if (gScriptInput.mTargetDistance > gScriptInput.mBattleMoveRange2) {
            Approach(gScriptInput.mTarget);
            return Change(6);
        }
        Order(SCRIPT_COMMAND_USE_SKILL, 0);
        return Change(9);
    }
    return -1;
}

inline int TripleShot() {
    if (gScriptInput.mOrderDone && HasTarget()) {
        Order(SCRIPT_COMMAND_RANGED_ATTACK, 3);
        return Change(9);
    }
    return -1;
}

inline int SecondMagic(CharaTask* chara) {
    if (HasSkillInSlot(chara, 1)) {
        if (IsCharaInSkillEffect(chara, 1)) {
            return -1;
        }
        if (HasEnoughMp(chara, 1)) {
            return Change(9);
        }
        return -1;
    }
    return -1;
}

// Carries out what HideOrWait says: 4 goes to the hide point, 1 waits, -1 nothing.
inline int StartHideOrWait(CharaTask* chara) {
    int state = HideOrWait(chara);
    if (state == 4) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        return Change(4);
    }
    if (state == 1) {
        Order(SCRIPT_COMMAND_WAIT, 15);
        return Change(1);
    }
    return -1;
}

namespace AI {
namespace Script {

class AI_archer_attack01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_archer_guard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_arganan01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_buffer_attackstable01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State09();
    virtual int StateCommon();
};

class AI_buffer_guard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_buffer_guard02 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_buffer_pointguard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_em_archer_attack02 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_em_bridge_archer : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_em_monster_attack01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State06();
    virtual int State08();
    virtual int StateCommon();
};

class AI_em_scout : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State05();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_em_sword_attack01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int StateCommon();
};

class AI_em_sword_attack02 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int StateCommon();
};

class AI_em_sword_pointguard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State06();
    virtual int State08();
    virtual int StateCommon();
};

class AI_em_type003 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State08();
    virtual int StateCommon();
};

class AI_em_type010 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State08();
    virtual int StateCommon();
};

class AI_em_type102 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_em_type103 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_em_type104 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_em_type105 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_em_type106 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State05();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_fr_archer_pick01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_fr_buffer_pick01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_fr_follow_player : public CharaAi {
public:
    virtual int State00();
    virtual int State03();
    virtual int State06();
};

class AI_fr_magic_pick01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_fr_magic_pick02 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_fr_runaway : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State04();
    virtual int State07();
    virtual int StateCommon();
};

class AI_fr_sword_attack01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int StateCommon();
};

class AI_fr_sword_pick01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int StateCommon();
};

class AI_fr_sword_pointguard : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State08();
    virtual int StateCommon();
};

class AI_fr_sword_pointguard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State06();
    virtual int State08();
    virtual int StateCommon();
};

class AI_fr_type005 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State08();
    virtual int StateCommon();
};

class AI_fr_warppointescape : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int StateCommon();
};

class AI_jackal01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State09();
    virtual int StateCommon();
};

class AI_magic_attack01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_magic_attack01_2 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_magic_attack02 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_magic_attackstable01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State09();
    virtual int StateCommon();
};

class AI_magic_cure01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_magic_guard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_magic_guard01_2 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_magic_guard02 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State06();
    virtual int State07();
    virtual int State09();
    virtual int StateCommon();
};

class AI_np_approach : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State06();
    virtual int State11();
};

class AI_np_approach_plus : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State06();
    virtual int State11();
};

class AI_np_follow_player : public CharaAi {
public:
    virtual int State00();
    virtual int State03();
    virtual int State06();
};

class AI_np_tagger_random : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
};

class AI_np_type001 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
};

class AI_np_type002 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State06();
};

class AI_np_type003 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State03();
    virtual int State06();
};

class AI_np_type004 : public CharaAi {
public:
    virtual int State00();
    virtual int State03();
    virtual int State06();
};

class AI_np_type005 : public CharaAi {
public:
    virtual int State00();
    virtual int State03();
    virtual int State06();
};

class AI_np_wait_reaction : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State11();
};

class AI_np_wait_reaction_minus : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State11();
};

class AI_np_wait_reaction_minus2 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State11();
};

class AI_np_wait_reaction_plus : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State11();
};

class AI_quark01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State12();
    virtual int State13();
    virtual int StateCommon();
};

class AI_quark02 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int StateCommon();
};

class AI_silence_guard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State07();
    virtual int StateCommon();
};

class AI_sword_guard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State04();
    virtual int State05();
    virtual int State06();
    virtual int State07();
    virtual int State08();
    virtual int State12();
    virtual int StateCommon();
};

class AI_sword_leaderguard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State06();
    virtual int State08();
    virtual int StateCommon();
};

class AI_sword_leaderguard02 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State06();
    virtual int State08();
    virtual int StateCommon();
};

class AI_sword_leaderguard03 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State06();
    virtual int State08();
    virtual int StateCommon();
};

class AI_sword_pointguard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State05();
    virtual int State06();
    virtual int State08();
    virtual int StateCommon();
};

class AI_return_guard01 : public CharaAi {
public:
    virtual int State00();
    virtual int State01();
    virtual int State13();
    virtual int StateCommon();
};

}  // namespace Script
}  // namespace AI

void CreateScripts() {
    gScripts.insert(ScriptMap::value_type("archer_attack01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_archer_attack01));
    gScripts.insert(ScriptMap::value_type("archer_guard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_archer_guard01));
    gScripts.insert(ScriptMap::value_type("arganan01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_arganan01));
    gScripts.insert(ScriptMap::value_type("buffer_attackstable01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_buffer_attackstable01));
    gScripts.insert(ScriptMap::value_type("buffer_guard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_buffer_guard01));
    gScripts.insert(ScriptMap::value_type("buffer_guard02", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_buffer_guard02));
    gScripts.insert(ScriptMap::value_type("buffer_pointguard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_buffer_pointguard01));
    gScripts.insert(ScriptMap::value_type("em_archer_attack02", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_archer_attack02));
    gScripts.insert(ScriptMap::value_type("em_bridge_archer", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_bridge_archer));
    gScripts.insert(ScriptMap::value_type("em_monster_attack01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_monster_attack01));
    gScripts.insert(ScriptMap::value_type("em_scout", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_scout));
    gScripts.insert(ScriptMap::value_type("em_sword_attack01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_sword_attack01));
    gScripts.insert(ScriptMap::value_type("em_sword_attack02", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_sword_attack02));
    gScripts.insert(ScriptMap::value_type("em_sword_pointguard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_sword_pointguard01));
    gScripts.insert(ScriptMap::value_type("em_type003", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_type003));
    gScripts.insert(ScriptMap::value_type("em_type010", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_type010));
    gScripts.insert(ScriptMap::value_type("em_type102", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_type102));
    gScripts.insert(ScriptMap::value_type("em_type103", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_type103));
    gScripts.insert(ScriptMap::value_type("em_type104", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_type104));
    gScripts.insert(ScriptMap::value_type("em_type105", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_type105));
    gScripts.insert(ScriptMap::value_type("em_type106", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_em_type106));
    gScripts.insert(ScriptMap::value_type("fr_archer_pick01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_archer_pick01));
    gScripts.insert(ScriptMap::value_type("fr_buffer_pick01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_buffer_pick01));
    gScripts.insert(ScriptMap::value_type("fr_follow_player", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_follow_player));
    gScripts.insert(ScriptMap::value_type("fr_magic_pick01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_magic_pick01));
    gScripts.insert(ScriptMap::value_type("fr_magic_pick02", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_magic_pick02));
    gScripts.insert(ScriptMap::value_type("fr_runaway", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_runaway));
    gScripts.insert(ScriptMap::value_type("fr_sword_attack01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_sword_attack01));
    gScripts.insert(ScriptMap::value_type("fr_sword_pick01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_sword_pick01));
    gScripts.insert(ScriptMap::value_type("fr_sword_pointguard", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_sword_pointguard));
    gScripts.insert(ScriptMap::value_type("fr_sword_pointguard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_sword_pointguard01));
    gScripts.insert(ScriptMap::value_type("fr_type005", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_type005));
    gScripts.insert(ScriptMap::value_type("fr_warppointescape", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_fr_warppointescape));
    gScripts.insert(ScriptMap::value_type("jackal01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_jackal01));
    gScripts.insert(ScriptMap::value_type("magic_attack01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_magic_attack01));
    gScripts.insert(ScriptMap::value_type("magic_attack01_2", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_magic_attack01_2));
    gScripts.insert(ScriptMap::value_type("magic_attack02", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_magic_attack02));
    gScripts.insert(ScriptMap::value_type("magic_attackstable01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_magic_attackstable01));
    gScripts.insert(ScriptMap::value_type("magic_cure01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_magic_cure01));
    gScripts.insert(ScriptMap::value_type("magic_guard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_magic_guard01));
    gScripts.insert(ScriptMap::value_type("magic_guard01_2", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_magic_guard01_2));
    gScripts.insert(ScriptMap::value_type("magic_guard02", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_magic_guard02));
    gScripts.insert(ScriptMap::value_type("np_approach", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_approach));
    gScripts.insert(ScriptMap::value_type("np_approach_plus", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_approach_plus));
    gScripts.insert(ScriptMap::value_type("np_follow_player", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_follow_player));
    gScripts.insert(ScriptMap::value_type("np_tagger_random", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_tagger_random));
    gScripts.insert(ScriptMap::value_type("np_type001", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_type001));
    gScripts.insert(ScriptMap::value_type("np_type002", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_type002));
    gScripts.insert(ScriptMap::value_type("np_type003", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_type003));
    gScripts.insert(ScriptMap::value_type("np_type004", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_type004));
    gScripts.insert(ScriptMap::value_type("np_type005", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_type005));
    gScripts.insert(ScriptMap::value_type("np_wait_reaction", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_wait_reaction));
    gScripts.insert(ScriptMap::value_type("np_wait_reaction_minus", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_wait_reaction_minus));
    gScripts.insert(ScriptMap::value_type("np_wait_reaction_minus2", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_wait_reaction_minus2));
    gScripts.insert(ScriptMap::value_type("np_wait_reaction_plus", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_np_wait_reaction_plus));
    gScripts.insert(ScriptMap::value_type("quark01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_quark01));
    gScripts.insert(ScriptMap::value_type("quark02", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_quark02));
    gScripts.insert(ScriptMap::value_type("silence_guard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_silence_guard01));
    gScripts.insert(ScriptMap::value_type("sword_guard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_sword_guard01));
    gScripts.insert(ScriptMap::value_type("sword_leaderguard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_sword_leaderguard01));
    gScripts.insert(ScriptMap::value_type("sword_leaderguard02", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_sword_leaderguard02));
    gScripts.insert(ScriptMap::value_type("sword_leaderguard03", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_sword_leaderguard03));
    gScripts.insert(ScriptMap::value_type("sword_pointguard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_sword_pointguard01));
    gScripts.insert(ScriptMap::value_type("return_guard01", new (MEMORY_TAG_3, "", "", 0) AI::Script::AI_return_guard01));
}

void DeleteScripts() {
    for (ScriptMap::const_iterator it = gScripts.begin(); it != gScripts.end(); ++it) {
        delete it->second;
    }
    gScripts.clear();
}

AI::Script::CharaAi* FindScript(const char* name) {
    ScriptMap::iterator it = gScripts.find(name);
    if (it != gScripts.end()) {
        return it->second;
    }
    return 0;
}

int RunScriptState(AI::Script::CharaAi* ai, int state) {
    switch (state) {
    case 0:
        return ai->State00();
    case 1:
        return ai->State01();
    case 2:
        return ai->State02();
    case 3:
        return ai->State03();
    case 4:
        return ai->State04();
    case 5:
        return ai->State05();
    case 6:
        return ai->State06();
    case 7:
        return ai->State07();
    case 8:
        return ai->State08();
    case 9:
        return ai->State09();
    case 10:
        return ai->State10();
    case 11:
        return ai->State11();
    case 12:
        return ai->State12();
    case 13:
        return ai->State13();
    case 14:
        return ai->StateCommon();
    default:
        return -1;
    }
}

using namespace AI::Script;

int AI_archer_attack01::State00() {
    int state = 1;
    gScriptOutput.mVar[2] = gScriptInput.mNearRange;
    gScriptOutput.mVar[3] = 90;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_archer_attack01::State06() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = AttackOrStop();
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 9) {
                return Change(9);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        if (state == 1) {
            return Change(1);
        }
        if (state == 9) {
            return Change(9);
        }
        return -1;
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (state == 6) {
        if (gScriptInput.mStateTime < gScriptOutput.mVar[3]) {
            return -1;
        }
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
        return Change(5);
    }
    return -1;
}

int AI_archer_attack01::State04() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = Wait();
        if (state == 7) {
            return Change(7);
        }
        return -1;
    }
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_archer_attack01::State07() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = ApproachOrAttack();
        if (state == 9) {
            return Change(9);
        }
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            if (next == 9) {
                return Change(9);
            }
            return -1;
        }
        return -1;
    }
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_archer_attack01::StateCommon() {
    int state = SelectArmsArcherAttack01();
    if (state == 0) {
        return Change(0);
    }
    state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_archer_attack01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[1] == 0) {
            int next = HideOrShoot();
            if (next == 6) {
                return Change(6);
            }
            if (next == 9) {
                return Change(9);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_archer_attack01::State05() {
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_archer_attack01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_archer_attack01::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int SelectArmsArcherAttack01() {
    int state;
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mTargetDistance < gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 1;
            gScriptOutput.mArmsNo = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    } else {
        if (gScriptInput.mTargetDistance >= gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 0;
            gScriptOutput.mArmsNo = 0;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    }
    return state;
}

int AI_archer_guard01::State00() {
    int state = 1;
    gScriptOutput.mVar[2] = gScriptInput.mNearRange;
    gScriptOutput.mVar[3] = 90;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 100;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_archer_guard01::State06() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        return Change(1);
    }
    if (circle == 10) {
        return Change(1);
    }
    if (gScriptOutput.mVar[1] == 0) {
        int state = AttackOrStop();
        if (state == 9) {
            return Change(9);
        }
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 9) {
                return Change(9);
            }
            if (next == 6) {
                return -1;
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        if (state == 1) {
            return Change(1);
        }
        return -1;
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (state == 6) {
        if (gScriptInput.mStateTime < gScriptOutput.mVar[3]) {
            return -1;
        }
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
        return Change(5);
    }
    return -1;
}

int AI_archer_guard01::State04() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = Wait();
        if (state == 7) {
            return Change(7);
        }
        return -1;
    }
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_archer_guard01::State07() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        return Change(1);
    }
    if (circle == 10) {
        return Change(1);
    }
    if (gScriptOutput.mVar[1] == 0) {
        int state = ApproachOrAttack();
        if (state == 9) {
            return Change(9);
        }
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_archer_guard01::StateCommon() {
    int state = SelectArmsArcherGuard01();
    if (state == 0) {
        return Change(0);
    }
    state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_archer_guard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 1) {
                return Change(1);
            }
            if (circle == 10) {
                return Change(1);
            }
            if (gScriptOutput.mVar[1] == 0) {
                int next = HideOrShoot();
                if (next == 6) {
                    return Change(6);
                }
                if (next == 4) {
                    return Change(4);
                }
                return -1;
            }
            int next = HideOrApproach();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_archer_guard01::State05() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        return Change(1);
    }
    if (circle == 1) {
        return Change(1);
    }
    int state = Combo();
    if (state == 8) {
        return Change(8);
    }
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_archer_guard01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_archer_guard01::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int SelectArmsArcherGuard01() {
    int state;
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mTargetDistance < gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 1;
            gScriptOutput.mArmsNo = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    } else {
        if (gScriptInput.mTargetDistance >= gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 0;
            gScriptOutput.mArmsNo = 0;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    }
    return state;
}

int AI_arganan01::State00() {
    int state = 1;
    gScriptOutput.mVar[4] = 80;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_arganan01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            if (IsCharaOutOfAiArea(gScriptInput.mSelf)) {
                Order(SCRIPT_COMMAND_MOVE_TO_BASE_AREA, 0);
                gScriptOutput.mChanged = 1;
                SetScriptFlag(gScriptInput.mSelf, 1);
                return 6;
            }
            if (gScriptInput.mHpPercent > gScriptOutput.mVar[4]) {
                if (IsCharaHiding(gScriptInput.mSelf)) {
                    Order(SCRIPT_COMMAND_WAIT, 30);
                    return Change(1);
                }
                if (SelectHidePoint()) {
                    Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                    return Change(4);
                }
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (HasSkillEffect(gScriptInput.mSelf, gScriptOutput.mVar[1] + 1)) {
                return -1;
            }
            Order(SCRIPT_COMMAND_USE_SKILL, gScriptOutput.mVar[1], gScriptInput.mSelf);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1]++;
            if (HasSkillInSlot(gScriptInput.mSelf, gScriptOutput.mVar[1])) {
                return 9;
            }
            gScriptOutput.mVar[1] = 0;
            return 9;
        }
        return -1;
    }
    return -1;
}

int AI_arganan01::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_arganan01::State07() {
    if (IsCharaOutOfAiArea(gScriptInput.mSelf)) {
        Order(SCRIPT_COMMAND_MOVE_TO_BASE_AREA, 0);
        gScriptOutput.mChanged = 1;
        SetScriptFlag(gScriptInput.mSelf, 1);
        return 6;
    }
    int state = Stop();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_arganan01::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_arganan01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_arganan01::State06() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_attackstable01::State00() {
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 80;
    gScriptOutput.mChanged = 1;
    Order(SCRIPT_COMMAND_WAIT, 0);
    return 1;
}

int AI_buffer_attackstable01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            if (HasSkillEffect(gScriptInput.mSelf, gScriptOutput.mVar[1] + 1)) {
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (HasEnoughMp(gScriptInput.mSelf, gScriptOutput.mVar[1])) {
                Order(SCRIPT_COMMAND_USE_SKILL, gScriptOutput.mVar[1], gScriptInput.mSelf);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[1]++;
                if (HasSkillInSlot(gScriptInput.mSelf, gScriptOutput.mVar[1])) {
                    return 9;
                }
                gScriptOutput.mVar[1] = 0;
                return 9;
            }
            Order(SCRIPT_COMMAND_WAIT, 30);
            return Change(1);
        }
        return -1;
    }
    return -1;
}

int AI_buffer_attackstable01::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_attackstable01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_guard01::State00() {
    int state = 1;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 80;
    gScriptOutput.mChanged = 1;
    Order(SCRIPT_COMMAND_WAIT, 0);
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_buffer_guard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            if (IsCharaOutOfAiArea(gScriptInput.mSelf)) {
                Order(SCRIPT_COMMAND_MOVE_TO_BASE_AREA, 0);
                gScriptOutput.mChanged = 1;
                SetScriptFlag(gScriptInput.mSelf, 1);
                return 6;
            }
            if (HasSkillEffect(gScriptInput.mSelf, gScriptOutput.mVar[1] + 1)) {
                int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
                if (circle == 1) {
                    return Change(1);
                }
                if (circle == 10) {
                    return Change(1);
                }
                if (IsCharaHiding(gScriptInput.mSelf)) {
                    Order(SCRIPT_COMMAND_WAIT, 30);
                    return Change(1);
                }
                if (SelectHidePoint()) {
                    Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                    return Change(4);
                }
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (HasEnoughMp(gScriptInput.mSelf, gScriptOutput.mVar[1])) {
                Order(SCRIPT_COMMAND_USE_SKILL, gScriptOutput.mVar[1], gScriptInput.mSelf);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[1]++;
                if (HasSkillInSlot(gScriptInput.mSelf, gScriptOutput.mVar[1])) {
                    return 9;
                }
                gScriptOutput.mVar[1] = 0;
                return 9;
            }
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 1) {
                return Change(1);
            }
            if (circle == 10) {
                return Change(1);
            }
            if (IsCharaHiding(gScriptInput.mSelf)) {
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (SelectHidePoint()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
            Order(SCRIPT_COMMAND_WAIT, 30);
            return Change(1);
        }
        return -1;
    }
    return -1;
}

int AI_buffer_guard01::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_buffer_guard01::State07() {
    if (IsCharaOutOfAiArea(gScriptInput.mSelf)) {
        Order(SCRIPT_COMMAND_MOVE_TO_BASE_AREA, 0);
        gScriptOutput.mChanged = 1;
        SetScriptFlag(gScriptInput.mSelf, 1);
        return 6;
    }
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        return Change(1);
    }
    if (circle == 10) {
        return Change(1);
    }
    int state = Stop();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_buffer_guard01::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_guard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_guard01::State06() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_guard02::State00() {
    int state = 1;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 80;
    gScriptOutput.mChanged = 1;
    Order(SCRIPT_COMMAND_WAIT, 0);
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_buffer_guard02::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            if (IsCharaOutOfAiArea(gScriptInput.mSelf)) {
                Order(SCRIPT_COMMAND_MOVE_TO_BASE_AREA, 0);
                gScriptOutput.mChanged = 1;
                SetScriptFlag(gScriptInput.mSelf, 1);
                return 6;
            }
            if (gScriptOutput.mVar[1] > 0) {
                if (!IsCharaInSkillEffect(gScriptInput.mSelf, 0)) {
                    gScriptOutput.mVar[1] = 0;
                    gScriptOutput.mChanged = 1;
                }
            }
            if (HasSkillEffect(gScriptInput.mSelf, gScriptOutput.mVar[1] + 1)) {
                int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
                if (circle == 1) {
                    return Change(1);
                }
                if (circle == 10) {
                    return Change(1);
                }
                if (IsCharaHiding(gScriptInput.mSelf)) {
                    Order(SCRIPT_COMMAND_WAIT, 30);
                    return Change(1);
                }
                if (SelectHidePoint()) {
                    Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                    return Change(4);
                }
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (HasEnoughMp(gScriptInput.mSelf, gScriptOutput.mVar[1])) {
                Order(SCRIPT_COMMAND_USE_SKILL, gScriptOutput.mVar[1], gScriptInput.mSelf);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[1]++;
                if (HasSkillInSlot(gScriptInput.mSelf, gScriptOutput.mVar[1])) {
                    return 9;
                }
                gScriptOutput.mVar[1] = 0;
                return 9;
            }
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 1) {
                return Change(1);
            }
            if (circle == 10) {
                return Change(1);
            }
            if (IsCharaHiding(gScriptInput.mSelf)) {
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (SelectHidePoint()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
            Order(SCRIPT_COMMAND_WAIT, 30);
            return Change(1);
        }
        return -1;
    }
    return -1;
}

int AI_buffer_guard02::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_buffer_guard02::State07() {
    if (IsCharaOutOfAiArea(gScriptInput.mSelf)) {
        Order(SCRIPT_COMMAND_MOVE_TO_BASE_AREA, 0);
        gScriptOutput.mChanged = 1;
        SetScriptFlag(gScriptInput.mSelf, 1);
        return 6;
    }
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        return Change(1);
    }
    if (circle == 10) {
        return Change(1);
    }
    int state = Stop();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_buffer_guard02::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_guard02::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_guard02::State06() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_buffer_pointguard01::State00() {
    gScriptOutput.mVar[1] = gScriptInput.mParam[1];
    gScriptOutput.mVar[2] = gScriptInput.mParam[2];
    gScriptOutput.mVar[3] = gScriptInput.mParam[3];
    gScriptOutput.mVar[4] = gScriptInput.mParam[4];
    gScriptOutput.mVar[15] = 0;
    return Change(1);
}

int AI_buffer_pointguard01::State01() {
    if (CheckBattleMode() == 1) {
        if (gScriptOutput.mVar[15] == 0) {
            return -1;
        }
        gScriptOutput.mVar[15] = 0;
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_WAIT, 0);
        return 1;
    }
    if (HasEnoughMp(gScriptInput.mSelf, 0)) {
        if (IsCharaInSkillEffect(gScriptInput.mSelf, 0)) {
            if (PointDistance(gScriptOutput.mVar[1], gScriptInput.mTarget) < gScriptOutput.mVar[2]) {
                gScriptOutput.mArmsNo = 1;
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[15] = 0;
                Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
                return 5;
            }
            if (gScriptOutput.mVar[15] == 0) {
                gScriptOutput.mVar[15] = 1;
                gScriptOutput.mChanged = 1;
                Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[1], gScriptOutput.mVar[2]);
                return 1;
            }
            return -1;
        }
        if (gScriptOutput.mVar[10] <= 0) {
            Order(SCRIPT_COMMAND_USE_SKILL, 0, gScriptInput.mSelf);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[10] = gScriptOutput.mVar[3];
            return 9;
        }
        if (PointDistance(gScriptOutput.mVar[1], gScriptInput.mTarget) < gScriptOutput.mVar[2]) {
            gScriptOutput.mArmsNo = 1;
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[15] = 0;
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
            return 5;
        }
        if (gScriptOutput.mVar[15] == 0) {
            gScriptOutput.mVar[15] = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[1], gScriptOutput.mVar[2]);
            return 1;
        }
        return -1;
    }
    if (PointDistance(gScriptOutput.mVar[1], gScriptInput.mTarget) < gScriptOutput.mVar[2]) {
        gScriptOutput.mArmsNo = 1;
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[15] = 0;
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
        return 5;
    }
    if (gScriptOutput.mVar[15] == 0) {
        gScriptOutput.mVar[15] = 1;
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[1], gScriptOutput.mVar[2]);
        return 1;
    }
    return -1;
}

int AI_buffer_pointguard01::State09() {
    if (gScriptInput.mOrderDone) {
        return Change(1);
    }
    return -1;
}

int AI_buffer_pointguard01::State05() {
    if (PointDistance(gScriptOutput.mVar[1], gScriptInput.mTarget) < gScriptOutput.mVar[2]) {
        if (IsCharaInSkillEffect(gScriptInput.mSelf, 0)) {
            if (gScriptInput.mOrderDone && gScriptOutput.mVar[4] == 1) {
                if (CanCharaAct(gScriptInput.mTarget)) {
                    Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                    return Change(8);
                }
                return Change(1);
            }
            return -1;
        }
        if (gScriptOutput.mVar[10] <= 0) {
            gScriptOutput.mArmsNo = 0;
            return Change(1);
        }
        if (gScriptInput.mOrderDone && gScriptOutput.mVar[4] == 1) {
            if (CanCharaAct(gScriptInput.mTarget)) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                return Change(8);
            }
            return Change(1);
        }
        return -1;
    }
    gScriptOutput.mArmsNo = 0;
    gScriptOutput.mChanged = 1;
    if (gScriptOutput.mVar[15] == 0) {
        gScriptOutput.mVar[15] = 1;
        Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[1], gScriptOutput.mVar[2]);
        return 1;
    }
    return 1;
}

int AI_buffer_pointguard01::StateCommon() {
    if (gScriptOutput.mVar[10] > 0) {
        if (IsCharaInSkillEffect(gScriptInput.mSelf, 0)) {
            int state = CheckBattleMode();
            if (state == 1) {
                return Change(1);
            }
            return -1;
        }
        gScriptOutput.mVar[10]--;
        gScriptOutput.mChanged = 1;
        if (CheckBattleMode() == 1) {
            return 1;
        }
        return -1;
    }
    int state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_buffer_pointguard01::State08() {
    if (gScriptInput.mOrderDone) {
        return Change(1);
    }
    return -1;
}

int AI_em_archer_attack02::State00() {
    gScriptOutput.mVar[2] = 30;
    gScriptOutput.mVar[3] = 90;
    gScriptOutput.mVar[4] = gScriptInput.mParam[1];
    return Change(1);
}

int AI_em_archer_attack02::State06() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = AttackOrStop();
        if (state == 1) {
            return Change(1);
        }
        if (state == 9) {
            return Change(9);
        }
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 4) {
                return Change(4);
            }
            if (next == 9) {
                return Change(9);
            }
            return -1;
        }
        return -1;
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (state == 6) {
        if (gScriptInput.mStateTime < gScriptOutput.mVar[3]) {
            return -1;
        }
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
        return Change(5);
    }
    return -1;
}

int AI_em_archer_attack02::State04() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = Wait();
        if (state == 7) {
            return Change(7);
        }
        return -1;
    }
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_em_archer_attack02::State07() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = ApproachOrAttack();
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 6) {
                return Change(6);
            }
            if (next == 9) {
                return Change(9);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        if (state == 9) {
            return Change(9);
        }
        return -1;
    }
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_archer_attack02::StateCommon() {
    int state = SelectArmsEmArcherAttack02();
    if (state == 0) {
        return Change(0);
    }
    state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_em_archer_attack02::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[5] == 0) {
            MoveToPoint(gScriptOutput.mVar[4], 20);
            gScriptOutput.mVar[5] = 1;
            return Change(3);
        }
        if (gScriptOutput.mVar[1] == 0) {
            int next = HideOrShoot();
            if (next == 4) {
                return Change(4);
            }
            if (next == 9) {
                return Change(9);
            }
            if (next == 6) {
                return Change(6);
            }
            return -1;
        }
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_em_archer_attack02::State05() {
    int state = Combo();
    if (state == 8) {
        return Change(8);
    }
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_em_archer_attack02::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_archer_attack02::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_em_archer_attack02::State03() {
    if (gScriptInput.mOrderDone) {
        return Change(7);
    }
    return -1;
}

int SelectArmsEmArcherAttack02() {
    int state;
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mTargetDistance < gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 1;
            gScriptOutput.mArmsNo = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    } else {
        if (gScriptInput.mTargetDistance >= gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 0;
            gScriptOutput.mArmsNo = 0;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    }
    return state;
}

int AI_em_bridge_archer::State00() {
    gScriptOutput.mVar[1] = gScriptInput.mParam[1];
    gScriptOutput.mVar[2] = gScriptInput.mParam[2];
    return Change(1);
}

int AI_em_bridge_archer::State09() {
    if (gScriptInput.mOrderDone) {
        if (HasTarget()) {
            Shoot(gScriptOutput.mVar[1]);
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_bridge_archer::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (SelectHidePoint()) {
        State04();
        return Change(9);
    }
    Order(SCRIPT_COMMAND_WAIT, gScriptOutput.mVar[2]);
    return Change(9);
}

int AI_em_bridge_archer::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_em_bridge_archer::State04() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, gScriptOutput.mVar[2]);
        return Change(9);
    }
    return -1;
}

int AI_em_bridge_archer::State07() {
    if (gScriptInput.mOrderDone) {
        return Change(1);
    }
    return -1;
}

int AI_em_monster_attack01::State00() {
    gScriptOutput.mVar[2] = 15;
    return Change(1);
}

int AI_em_monster_attack01::State05() {
    int state = Combo();
    if (state == 6) {
        Approach(gScriptInput.mTarget);
        return Change(6);
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_em_monster_attack01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_monster_attack01::State06() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, gScriptOutput.mVar[2]);
            return Change(5);
        }
        if (gScriptInput.mStateTime < gScriptOutput.mVar[1]) {
            if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, gScriptOutput.mVar[2]);
                return Change(5);
            }
            return -1;
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int AI_em_monster_attack01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_em_monster_attack01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        Approach(gScriptInput.mTarget);
        return Change(6);
    }
    return -1;
}

// Text of the states that look for a point to hide. Always inlined, but not declared so: its text comes before the ones
// of AI_em_scout in the string pool (0x8072FF60 + 992). The name is descriptive.
void ShowNoHidePoint() { ShowText("隠れるポイント未発見"); }

int AI_em_scout::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        int state = SelectActionEmScout();
        if (state == 3) {
            return Change(3);
        }
        if (state == 7) {
            return Change(7);
        }
        if (state == 5) {
            return Change(5);
        }
        if (state == 8) {
            return Change(8);
        }
        if (state == 1) {
            return Change(1);
        }
        return -1;
    }
    return -1;
}

int AI_em_scout::State00() {
    gScriptOutput.mVar[1] = gScriptInput.mParam[1];
    gScriptOutput.mVar[2] = gScriptInput.mParam[2];
    gScriptOutput.mVar[3] = gScriptInput.mParam[3];
    gScriptOutput.mVar[4] = 0;
    gScriptOutput.mVar[5] = 0;
    gScriptOutput.mVar[6] = 0;
    return Change(1);
}

int AI_em_scout::StateCommon() {
    gScriptOutput.mVar[10] = Distance(gScriptInput.mSelf, gScriptInput.mTarget);
    gScriptOutput.mChanged = 1;
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return 1;
    }
    return -1;
}

int AI_em_scout::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_RANGED_ATTACK, 1);
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[4] = 2;
        return 1;
    }
    ShowText("まだ隠れられていない");
    gScriptOutput.mChanged = 1;
    return -1;
}

int AI_em_scout::State07() {
    if (SelectHidePoint()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[4] = 1;
        return 9;
    }
    ShowNoHidePoint();
    gScriptOutput.mChanged = 1;
    Order(SCRIPT_COMMAND_RANGED_ATTACK, 1);
    gScriptOutput.mVar[4] = 3;
    return 1;
}

int AI_em_scout::State08() {
    Order(SCRIPT_COMMAND_MOTION, "CH_PSN_MEET04C");
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[4] = 5;
    return 1;
}

int AI_em_scout::State03() {
    Order(SCRIPT_COMMAND_MOVE_TO_MOVE_POINT, FindEscapePoint());
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[5] = 1;
    return 1;
}

int AI_em_scout::State05() {
    Order(SCRIPT_COMMAND_USE_SKILL, 0, gScriptInput.mTarget);
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[4] = 6;
    return 1;
}

int SelectActionEmScout() {
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[11]++;
    if (gScriptOutput.mVar[5] >= 1) {
        gScriptOutput.mVar[5]++;
        if (gScriptOutput.mVar[5] >= 90) {
            gScriptOutput.mVar[5] = 0;
            return 1;
        }
        return 1;
    }
    gScriptOutput.mVar[12]++;
    if (gScriptOutput.mVar[4] >= 1) {
        if (gScriptInput.mOrderDone) {
            gScriptOutput.mVar[13]++;
            if (gScriptOutput.mVar[4] < 5) {
                gScriptOutput.mVar[4] = 0;
                gScriptOutput.mVar[6] = rand() % 8 + 1;
                if (gScriptOutput.mVar[6] <= 4) {
                    return 3;
                }
                return 5;
            }
            gScriptOutput.mVar[4] = 0;
            if (Distance(gScriptInput.mSelf, gScriptInput.mTarget) <= gScriptOutput.mVar[2]) {
                return 7;
            }
            return 3;
        }
        return 1;
    }
    if (Distance(gScriptInput.mSelf, gScriptInput.mTarget) <= gScriptOutput.mVar[2]) {
        return 7;
    }
    return 3;
}

int AI_em_sword_attack01::State00() {
    int state = 1;
    gScriptOutput.mVar[1] = 90;
    gScriptOutput.mVar[2] = 15;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_em_sword_attack01::State07() {
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_sword_attack01::State04() {
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, gScriptOutput.mVar[2]);
        return Change(5);
    }
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, HideFrame());
        return Change(7);
    }
    return -1;
}

int AI_em_sword_attack01::State05() {
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_em_sword_attack01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_sword_attack01::State06() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, gScriptOutput.mVar[2]);
            return Change(5);
        }
        if (gScriptInput.mStateTime < gScriptOutput.mVar[1]) {
            if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, gScriptOutput.mVar[2]);
                return Change(5);
            }
            return -1;
        }
        if (gScriptInput.mTargetDistance > gScriptInput.mMiddleRange) {
            if (SelectHidePointToTarget()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int AI_em_sword_attack01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_em_sword_attack01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_sword_attack02::State00() {
    int state = 1;
    gScriptOutput.mVar[1] = 90;
    gScriptOutput.mVar[2] = 15;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_em_sword_attack02::State07() {
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_sword_attack02::State04() {
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, gScriptOutput.mVar[2]);
        return Change(5);
    }
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, HideFrame());
        return Change(7);
    }
    return -1;
}

int AI_em_sword_attack02::State05() {
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        if (rand() % 2 == 0) {
            if (HasSkillInSlot(gScriptInput.mSelf, gScriptOutput.mVar[10])) {
                if (HasEnoughMp(gScriptInput.mSelf, gScriptOutput.mVar[10])) {
                    Order(SCRIPT_COMMAND_USE_SKILL, gScriptOutput.mVar[10], gScriptInput.mTarget);
                    gScriptOutput.mChanged = 1;
                    gScriptOutput.mVar[10]++;
                    if (HasSkillInSlot(gScriptInput.mSelf, gScriptOutput.mVar[10])) {
                        return 8;
                    }
                    gScriptOutput.mVar[10] = 0;
                    return 8;
                }
                return Change(8);
            }
            return Change(8);
        }
        return Change(8);
    }
    return -1;
}

int AI_em_sword_attack02::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_sword_attack02::State06() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, gScriptOutput.mVar[2]);
            return Change(5);
        }
        if (gScriptInput.mStateTime < gScriptOutput.mVar[1]) {
            if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, gScriptOutput.mVar[2]);
                return Change(5);
            }
            return -1;
        }
        if (gScriptInput.mTargetDistance > gScriptInput.mMiddleRange) {
            if (SelectHidePointToTarget()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int AI_em_sword_attack02::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_em_sword_attack02::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_sword_pointguard01::State00() {
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = gScriptInput.mParam[3];
    gScriptOutput.mVar[5] = gScriptInput.mParam[4];
    gScriptOutput.mGlobalVar[5] = gScriptInput.mParam[5];
    gScriptOutput.mVar[10] = 0;
    return Change(1);
}

int AI_em_sword_pointguard01::State05() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[1] == 4) {
            int state = Combo();
            if (state == 6) {
                Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
                return Change(6);
            }
            if (state == 8) {
                return Change(8);
            }
            return -1;
        }
        if (PointDistance(gScriptOutput.mGlobalVar[5], gScriptInput.mSelf) >= gScriptOutput.mVar[4]) {
            gScriptOutput.mVar[1] = 0;
            return Change(1);
        }
        if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.5f * gScriptInput.mNearRange) {
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
            return 8;
        }
        if (gScriptOutput.mVar[10] <= 0) {
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
            return 8;
        }
        gScriptOutput.mVar[10]--;
        return Change(-1);
    }
    gScriptOutput.mVar[1] = 0;
    return Change(1);
}

int AI_em_sword_pointguard01::State08() {
    if (PointDistance(gScriptOutput.mGlobalVar[5], gScriptInput.mSelf) >= gScriptOutput.mVar[4]) {
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_sword_pointguard01::State06() {
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
        return Change(5);
    }
    return -1;
}

int AI_em_sword_pointguard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_em_sword_pointguard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptOutput.mVar[20] == 0) {
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
        if (gScriptOutput.mVar[20] - gScriptInput.mHpPercent > 0) {
            gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
            gScriptOutput.mVar[1] = 3;
        }
    } else if (gScriptOutput.mVar[20] - gScriptInput.mHpPercent > 0) {
        gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[1] = 3;
    }
    if (gScriptOutput.mVar[1] == 0) {
        gScriptOutput.mVar[1] = 1;
        return Change(-1);
    }
    if (gScriptOutput.mVar[1] == 1) {
        Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mGlobalVar[5], gScriptOutput.mVar[2]);
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[1] = 2;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 2) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            if (PointDistance(gScriptOutput.mGlobalVar[5], gScriptInput.mTarget) < gScriptOutput.mVar[3]) {
                gScriptOutput.mVar[1] = 3;
                gScriptOutput.mChanged = 1;
                Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
                return 5;
            }
            if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.75 * gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[1] = 3;
                gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                return 8;
            }
            return -1;
        }
        return -1;
    }
    if (gScriptOutput.mVar[1] == 3) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_em_type003::State00() {
    gScriptOutput.mVar[1] = 40;
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mChanged = 1;
    GuardPoint(gScriptOutput.mVar[2], 10);
    return 1;
}

int AI_em_type003::State05() {
    if (PointDistance(gScriptOutput.mVar[2], gScriptInput.mTarget) > gScriptOutput.mVar[1]) {
        GuardPoint(gScriptOutput.mVar[2], 10);
        return Change(1);
    }
    if (gScriptInput.mOrderDone) {
        if (CheckScriptFlag(gScriptInput.mSelf, 2)) {
            return -1;
        }
        Slash();
        return Change(8);
    }
    return -1;
}

int AI_em_type003::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_type003::StateCommon() {
    if (CheckBattleMode() == 1) {
        GuardPoint(gScriptOutput.mVar[2], 10);
        return Change(1);
    }
    return -1;
}

int AI_em_type003::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        if (PointDistance(gScriptOutput.mVar[2], gScriptInput.mTarget) < gScriptOutput.mVar[1]) {
            BattleMove(gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    return -1;
}

int AI_em_type010::State00() {
    gScriptOutput.mVar[1] = 40;
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = 0;
    gScriptOutput.mVar[5] = gScriptInput.mParam[3];
    gScriptOutput.mChanged = 1;
    GuardPoint(gScriptOutput.mVar[2], 10);
    return 1;
}

int AI_em_type010::State01() {
    if (gScriptOutput.mVar[4] == 1) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[3], 5);
            return Change(-1);
        }
        return -1;
    }
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        if (PointDistance(gScriptOutput.mVar[2], gScriptInput.mTarget) < gScriptOutput.mVar[1]) {
            BattleMove(gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    return -1;
}

int AI_em_type010::State05() {
    if (PointDistance(gScriptOutput.mVar[2], gScriptInput.mTarget) > gScriptOutput.mVar[1]) {
        GuardPoint(gScriptOutput.mVar[2], 10);
        return Change(1);
    }
    if (gScriptInput.mOrderDone) {
        if (CheckScriptFlag(gScriptInput.mSelf, 2)) {
            return -1;
        }
        Slash();
        return Change(8);
    }
    return -1;
}

int AI_em_type010::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_type010::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    if (gScriptOutput.mVar[4] == 1) {
        if (gScriptInput.mHpPercent == 100) {
            gScriptOutput.mVar[4] = 0;
            gScriptOutput.mChanged = 1;
            GuardPoint(gScriptOutput.mVar[2], 10);
            return 1;
        }
        return Change(1);
    }
    if (gScriptInput.mHpPercent < gScriptOutput.mVar[5]) {
        gScriptOutput.mVar[4] = 1;
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, gScriptOutput.mVar[3], 5);
        return 1;
    }
    return -1;
}

int AI_em_type102::State00() {
    return Change(1);
}

int AI_em_type102::State09() {
    if (gScriptInput.mOrderDone) {
        if (HasTarget()) {
            Shoot(10);
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_type102::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (SelectHidePoint()) {
        State04();
        return Change(9);
    }
    return -1;
}

int AI_em_type102::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_em_type102::State04() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 210);
        return Change(9);
    }
    return -1;
}

int AI_em_type102::State07() {
    if (gScriptInput.mOrderDone) {
        return Change(1);
    }
    return -1;
}

int AI_em_type103::State09() {
    if (gScriptInput.mOrderDone) {
        if (HasTarget()) {
            Shoot(3);
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_type103::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        if (gScriptOutput.mVar[1] == 0) {
            if (SelectHidePointBeside()) {
                State04();
                return Change(9);
            }
            if (SelectHidePoint()) {
                State04();
                return Change(9);
            }
            return -1;
        }
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_em_type103::State04() {
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_WAIT, 180);
            return Change(9);
        }
        return -1;
    }
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_em_type103::StateCommon() {
    int state = SelectArmsEmType103();
    if (state == 0) {
        return Change(0);
    }
    state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_em_type103::State06() {
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_WAIT, 150);
            return Change(9);
        }
        return -1;
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 6) {
        if (gScriptInput.mStateTime < gScriptOutput.mVar[3]) {
            return -1;
        }
        if (SelectHidePointToTarget()) {
            State04();
            return Change(4);
        }
        return -1;
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        BattleMove(gScriptInput.mTarget);
        return Change(5);
    }
    return -1;
}

int AI_em_type103::State05() {
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_em_type103::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_type103::State07() {
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_WAIT, 180);
            return Change(9);
        }
        return -1;
    }
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_em_type103::State00() {
    gScriptOutput.mVar[2] = 30;
    gScriptOutput.mVar[3] = 90;
    return Change(1);
}

int SelectArmsEmType103() {
    int state;
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mTargetDistance < gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 1;
            gScriptOutput.mArmsNo = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    } else {
        if (gScriptInput.mTargetDistance > gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 0;
            gScriptOutput.mArmsNo = 0;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    }
    return state;
}

int AI_em_type104::State09() {
    if (gScriptInput.mOrderDone) {
        if (HasTarget()) {
            Shoot(3);
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_em_type104::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        if (gScriptOutput.mVar[1] == 0) {
            if (SelectHidePoint()) {
                State04();
                return Change(9);
            }
            return -1;
        }
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_em_type104::State04() {
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_WAIT, 90);
            return Change(9);
        }
        return -1;
    }
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_em_type104::StateCommon() {
    int state = SelectArmsEmType104();
    if (state == 0) {
        return Change(0);
    }
    state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_em_type104::State06() {
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_WAIT, 90);
            return Change(9);
        }
        return -1;
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 6) {
        if (gScriptInput.mStateTime < gScriptOutput.mVar[3]) {
            return -1;
        }
        if (SelectHidePointToTarget()) {
            State04();
            return Change(4);
        }
        return -1;
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        BattleMove(gScriptInput.mTarget);
        return Change(5);
    }
    return -1;
}

int AI_em_type104::State05() {
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_em_type104::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_em_type104::State07() {
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_WAIT, 90);
            return Change(9);
        }
        return -1;
    }
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_em_type104::State00() {
    gScriptOutput.mVar[2] = 30;
    gScriptOutput.mVar[3] = 90;
    return Change(1);
}

int SelectArmsEmType104() {
    int state;
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mTargetDistance < gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 1;
            gScriptOutput.mArmsNo = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    } else {
        if (gScriptInput.mTargetDistance > gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 0;
            gScriptOutput.mArmsNo = 0;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    }
    return state;
}

int AI_em_type105::State00() {
    gScriptOutput.mVar[2] = gScriptInput.mNearRange;
    gScriptOutput.mVar[3] = 0;
    return Change(1);
}

int AI_em_type105::State06() {
    if (gScriptOutput.mVar[1] == 0) {
        return Change(9);
    }
    int state = TripleShot();
    if (state == 9) {
        return Change(9);
    }
    return -1;
}

int AI_em_type105::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_em_type105::State07() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = ApproachOrAttack();
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            if (next == 9) {
                return Change(9);
            }
            return -1;
        }
        if (state == 9) {
            return Change(9);
        }
        return -1;
    }
    int state = TripleShot();
    if (state == 9) {
        return Change(9);
    }
    return -1;
}

int AI_em_type105::StateCommon() {
    int state = UpdateNearModeEmType105();
    if (state == 0) {
        return Change(0);
    }
    state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_em_type105::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[1] == 0) {
            int next = HideOrShoot();
            if (next == 4) {
                return Change(4);
            }
            if (next == 6) {
                return Change(6);
            }
            if (next == 9) {
                return Change(9);
            }
            return -1;
        }
        int state = TripleShot();
        if (state == 9) {
            return Change(9);
        }
        return -1;
    }
    return -1;
}

int AI_em_type105::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int UpdateNearModeEmType105() {
    int state;
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mTargetDistance < gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    } else {
        if (gScriptInput.mTargetDistance > gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 0;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    }
    return state;
}

int AI_em_type106::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        int state = SelectActionEmType106();
        if (state == 3) {
            return Change(3);
        }
        if (state == 7) {
            return Change(7);
        }
        if (state == 5) {
            return Change(5);
        }
        if (state == 8) {
            return Change(8);
        }
        if (state == 1) {
            return Change(1);
        }
        return -1;
    }
    return -1;
}

int AI_em_type106::State00() {
    gScriptOutput.mVar[1] = gScriptInput.mParam[1];
    gScriptOutput.mVar[2] = gScriptInput.mParam[2];
    gScriptOutput.mVar[3] = gScriptInput.mParam[3];
    gScriptOutput.mVar[4] = 0;
    gScriptOutput.mVar[5] = 0;
    gScriptOutput.mVar[6] = 0;
    return Change(1);
}

int AI_em_type106::StateCommon() {
    gScriptOutput.mVar[10] = Distance(gScriptInput.mSelf, gScriptInput.mTarget);
    gScriptOutput.mChanged = 1;
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return 1;
    }
    return -1;
}

int AI_em_type106::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_RANGED_ATTACK, 2);
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[4] = 2;
        return 1;
    }
    ShowText("まだ隠れられていない");
    gScriptOutput.mChanged = 1;
    return -1;
}

int AI_em_type106::State07() {
    if (SelectHidePoint()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[4] = 1;
        return 9;
    }
    ShowNoHidePoint();
    gScriptOutput.mChanged = 1;
    Order(SCRIPT_COMMAND_RANGED_ATTACK, 2);
    gScriptOutput.mVar[4] = 3;
    return 1;
}

int AI_em_type106::State08() {
    Order(SCRIPT_COMMAND_MOTION, "CH_PSN_MEET04C");
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[4] = 5;
    return 1;
}

int AI_em_type106::State03() {
    Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, gScriptOutput.mVar[1], 5);
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[5] = 1;
    return 1;
}

int AI_em_type106::State05() {
    Order(SCRIPT_COMMAND_USE_SKILL, 0, gScriptInput.mSelf);
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[4] = 6;
    return 1;
}

int SelectActionEmType106() {
    if (gScriptOutput.mVar[5] >= 1) {
        gScriptOutput.mVar[5]++;
        gScriptOutput.mChanged = 1;
        if (gScriptOutput.mVar[5] >= 80) {
            gScriptOutput.mVar[5] = 0;
            return 1;
        }
        return 1;
    }
    if (gScriptOutput.mVar[4] >= 1) {
        if (gScriptInput.mOrderDone) {
            if (gScriptOutput.mVar[4] < 5) {
                gScriptOutput.mVar[4] = 0;
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[6] = rand() % 8 + 1;
                if (gScriptOutput.mVar[6] <= 6) {
                    return 3;
                }
                return 8;
            }
            gScriptOutput.mVar[4] = 0;
            gScriptOutput.mChanged = 1;
            if (Distance(gScriptInput.mSelf, gScriptInput.mTarget) <= gScriptOutput.mVar[2]) {
                return 7;
            }
            return 3;
        }
        return Change(1);
    }
    if (Distance(gScriptInput.mSelf, gScriptInput.mTarget) <= gScriptOutput.mVar[2]) {
        return Change(7);
    }
    return Change(3);
}

int AI_fr_archer_pick01::State00() {
    int state = 1;
    gScriptOutput.mVar[2] = gScriptInput.mNearRange;
    gScriptOutput.mVar[3] = 90;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_fr_archer_pick01::State06() {
    int hide = StartHideOrWait(gScriptInput.mTarget);
    if (hide == 1) {
        return Change(1);
    }
    if (hide == 4) {
        return Change(4);
    }
    if (gScriptOutput.mVar[1] == 0) {
        int state = AttackOrStop();
        if (state == 9) {
            return Change(9);
        }
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 9) {
                return Change(9);
            }
            if (next == 6) {
                return -1;
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        if (state == 1) {
            return Change(1);
        }
        return -1;
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (state == 6) {
        if (gScriptInput.mStateTime < gScriptOutput.mVar[3]) {
            return -1;
        }
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
        return Change(5);
    }
    return -1;
}

int AI_fr_archer_pick01::State04() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = Wait();
        if (state == 7) {
            return Change(7);
        }
        return -1;
    }
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_fr_archer_pick01::State07() {
    int hide = StartHideOrWait(gScriptInput.mTarget);
    if (hide == 1) {
        return Change(1);
    }
    if (hide == 4) {
        return Change(4);
    }
    if (gScriptOutput.mVar[1] == 0) {
        int state = ApproachOrAttack();
        if (state == 9) {
            return Change(9);
        }
        if (state == 6) {
            int next = HideOrShoot();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_fr_archer_pick01::StateCommon() {
    int state = SelectArmsFrArcherPick01();
    if (state == 0) {
        return Change(0);
    }
    state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_fr_archer_pick01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int hide = StartHideOrWait(gScriptInput.mTarget);
            if (hide == 1) {
                return Change(1);
            }
            if (hide == 4) {
                return Change(4);
            }
            if (gScriptOutput.mVar[1] == 0) {
                int next = HideOrShoot();
                if (next == 6) {
                    return Change(6);
                }
                if (next == 4) {
                    return Change(4);
                }
                return -1;
            }
            int next = HideOrApproach();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_fr_archer_pick01::State05() {
    int hide = StartHideOrWait(gScriptInput.mTarget);
    if (hide == 4) {
        return Change(4);
    }
    if (hide == 1) {
        return Change(1);
    }
    int state = Combo();
    if (state == 8) {
        return Change(8);
    }
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_fr_archer_pick01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_fr_archer_pick01::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int SelectArmsFrArcherPick01() {
    int state;
    if (gScriptOutput.mVar[1] == 0) {
        if (gScriptInput.mTargetDistance < gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 1;
            gScriptOutput.mArmsNo = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    } else {
        if (gScriptInput.mTargetDistance >= gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[1] = 0;
            gScriptOutput.mArmsNo = 0;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            state = 0;
        } else {
            state = -1;
        }
    }
    return state;
}

int AI_fr_buffer_pick01::State00() {
    gScriptOutput.mChara[1] = 0;
    return Change(1);
}

int AI_fr_buffer_pick01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            if (IsCharaInSkillEffect(gScriptInput.mSelf, 0)) {
                return -1;
            }
            if (CanCharaAct(gScriptOutput.mChara[1])) {
                int hide = StartHideOrWait(gScriptOutput.mChara[1]);
                if (hide == 4) {
                    return Change(4);
                }
                if (hide == 1) {
                    return Change(1);
                }
                Approach(gScriptOutput.mChara[1]);
                return Change(6);
            }
            if (GetAllyHp() < 90) {
                if (FindInjuredAlly()) {
                    gScriptOutput.mChara[1] = gScriptCharas.mFound;
                    gScriptOutput.mChanged = 1;
                    return -1;
                }
                if (IsCharaHiding(gScriptInput.mSelf)) {
                    Order(SCRIPT_COMMAND_WAIT, 30);
                    return Change(1);
                }
                if (SelectHidePoint()) {
                    Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                    return Change(4);
                }
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (IsCharaHiding(gScriptInput.mSelf)) {
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (SelectHidePoint()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
            Order(SCRIPT_COMMAND_WAIT, 30);
            return Change(1);
        }
        return -1;
    }
    return -1;
}

int AI_fr_buffer_pick01::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_fr_buffer_pick01::State07() {
    int state = Stop();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_fr_buffer_pick01::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_fr_buffer_pick01::State06() {
    if (CanCharaAct(gScriptOutput.mChara[1])) {
        int hide = StartHideOrWait(gScriptOutput.mChara[1]);
        if (hide == 1) {
            return Change(1);
        }
        if (hide == 4) {
            return Change(4);
        }
        if (IsInSlotRange(gScriptInput.mSelf, 0, gScriptOutput.mChara[1])) {
            if (HasEnoughMp(gScriptInput.mSelf, 0)) {
                Order(SCRIPT_COMMAND_USE_SKILL, 0, gScriptOutput.mChara[1]);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mChara[1] = 0;
                return 9;
            }
            return -1;
        }
        if (gScriptInput.mOrderDone) {
            Approach(gScriptOutput.mChara[1]);
            return Change(6);
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int AI_fr_buffer_pick01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_fr_follow_player::State00() {
    gScriptOutput.mVar[1] = gScriptInput.mParam[1];
    gScriptOutput.mVar[2] = 1;
    gScriptOutput.mChanged = 1;
    Order(SCRIPT_COMMAND_WAIT, gScriptInput.mParam[2]);
    return 3;
}

int AI_fr_follow_player::State03() {
    Order(SCRIPT_COMMAND_TRACK_CHARA, gScriptCharas.mPlayer, gScriptOutput.mVar[1]);
    return Change(6);
}

int AI_fr_follow_player::State06() {
    int state = -1;
    if (gScriptInput.mOrderDone) {
        if (Distance(gScriptCharas.mPlayer, gScriptInput.mSelf) > 1.2f * gScriptInput.mParam[1]) {
            state = Change(3);
        }
    }
    return state;
}

int AI_fr_magic_pick01::State00() {
    if (IsCharaHiding(gScriptInput.mSelf)) {
        return Change(7);
    }
    return Change(1);
}

int AI_fr_magic_pick01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int hide = StartHideOrWait(gScriptInput.mTarget);
            if (hide == 1) {
                return Change(1);
            }
            if (hide == 4) {
                return Change(4);
            }
            int next = HideOrCast();
            if (next == 9) {
                return Change(9);
            }
            if (next == 4) {
                return Change(4);
            }
            if (next == 6) {
                return Change(6);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_fr_magic_pick01::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_fr_magic_pick01::State07() {
    int hide = StartHideOrWait(gScriptInput.mTarget);
    if (hide == 4) {
        return Change(4);
    }
    if (hide == 1) {
        return Change(1);
    }
    int state = ApproachOrCast();
    if (state == 9) {
        return Change(9);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        if (next == 9) {
            return Change(9);
        }
        return -1;
    }
    return -1;
}

int AI_fr_magic_pick01::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_fr_magic_pick01::State06() {
    int hide = StartHideOrWait(gScriptInput.mTarget);
    if (hide == 4) {
        return Change(4);
    }
    if (hide == 1) {
        return Change(1);
    }
    int state = CastOrStop();
    if (state == 6) {
        int next = HideOrCast();
        if (next == 9) {
            return Change(9);
        }
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 9) {
        return Change(9);
    }
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_fr_magic_pick01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_fr_magic_pick02::State00() {
    int state = 1;
    gScriptOutput.mVar[1] = 0;
    gScriptOutput.mVar[2] = 70;
    gScriptOutput.mChara[1] = 0;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_fr_magic_pick02::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (gScriptOutput.mVar[1] == 0) {
            if (CanCharaAct(gScriptInput.mTarget)) {
                int hide = StartHideOrWait(gScriptInput.mTarget);
                if (hide == 4) {
                    return Change(4);
                }
                if (hide == 1) {
                    return Change(1);
                }
                int next = HideOrCast();
                if (next == 6) {
                    return Change(6);
                }
                if (next == 9) {
                    return Change(9);
                }
                if (next == 4) {
                    return Change(4);
                }
                return -1;
            }
            return -1;
        }
        if (IsCharaInSkillEffect(gScriptInput.mSelf, 0)) {
            return -1;
        }
        int hide = StartHideOrWait(gScriptOutput.mChara[1]);
        if (hide == 1) {
            return Change(1);
        }
        if (hide == 4) {
            return Change(4);
        }
        Approach(gScriptOutput.mChara[1]);
        return Change(6);
    }
    return -1;
}

int AI_fr_magic_pick02::State09() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = Wait();
        if (state == 7) {
            return Change(7);
        }
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[1] = 0;
        gScriptOutput.mChara[1] = 0;
        return 1;
    }
    return -1;
}

int AI_fr_magic_pick02::State06() {
    if (gScriptOutput.mVar[1] == 0) {
        int hide = StartHideOrWait(gScriptInput.mTarget);
        if (hide == 4) {
            return Change(4);
        }
        if (hide == 1) {
            return Change(1);
        }
        int state = CastOrStop();
        if (state == 9) {
            return Change(9);
        }
        if (state == 1) {
            return Change(1);
        }
        if (state == 6) {
            int next = HideOrCast();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            if (next == 9) {
                return Change(9);
            }
            return -1;
        }
        return -1;
    }
    if (CanCharaAct(gScriptOutput.mChara[1])) {
        int hide = StartHideOrWait(gScriptOutput.mChara[1]);
        if (hide == 1) {
            return Change(1);
        }
        if (hide == 4) {
            return Change(4);
        }
        // BUG: this tests the slot 0, but uses the slot 1.
        if (IsInSlotRange(gScriptInput.mSelf, 0, gScriptOutput.mChara[1])) {
            if (HasEnoughMp(gScriptInput.mSelf, 0)) {
                Order(SCRIPT_COMMAND_USE_SKILL, 1, gScriptOutput.mChara[1]);
                return Change(9);
            }
            return -1;
        }
        if (gScriptInput.mOrderDone) {
            Approach(gScriptOutput.mChara[1]);
            return Change(6);
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int AI_fr_magic_pick02::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_fr_magic_pick02::State07() {
    if (gScriptOutput.mVar[1] == 0) {
        int hide = StartHideOrWait(gScriptInput.mTarget);
        if (hide == 4) {
            return Change(4);
        }
        if (hide == 1) {
            return Change(1);
        }
        int state = ApproachOrCast();
        if (state == 9) {
            return Change(9);
        }
        if (state == 6) {
            int next = HideOrCast();
            if (next == 4) {
                return Change(4);
            }
            if (next == 9) {
                return Change(9);
            }
            if (next == 6) {
                return Change(6);
            }
            return -1;
        }
        return -1;
    }
    int hide = StartHideOrWait(gScriptOutput.mChara[1]);
    if (hide == 1) {
        return Change(1);
    }
    if (hide == 4) {
        return Change(4);
    }
    int state = Stop();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_fr_magic_pick02::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    if (CanCharaAct(gScriptOutput.mChara[1])) {
        return -1;
    }
    if (FindInjuredAlly()) {
        if (GetCharaHpRate(gScriptCharas.mFound) < gScriptOutput.mVar[2]) {
            gScriptOutput.mChara[1] = gScriptCharas.mFound;
            gScriptOutput.mVar[1] = 1;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_WAIT, 0);
            return 1;
        }
        return -1;
    }
    return -1;
}

int AI_fr_runaway::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        if (Distance(gScriptInput.mSelf, gScriptInput.mTarget) < 200) {
            return Change(3);
        }
        return Change(7);
    }
    return -1;
}

int AI_fr_runaway::State00() {
    gScriptOutput.mVar[1] = gScriptInput.mParam[1];
    gScriptOutput.mVar[2] = gScriptInput.mParam[2];
    gScriptOutput.mVar[3] = gScriptInput.mParam[3];
    gScriptOutput.mVar[4] = 0;
    gScriptOutput.mVar[5] = 0;
    return Change(1);
}

int AI_fr_runaway::StateCommon() {
    gScriptOutput.mVar[9] = Distance(gScriptInput.mSelf, gScriptInput.mTarget);
    gScriptOutput.mChanged = 1;
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return 1;
    }
    return -1;
}

int AI_fr_runaway::State07() {
    if (SelectHidePointToTarget()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        return Change(4);
    }
    ShowNoHidePoint();
    return Change(1);
}

int AI_fr_runaway::State03() {
    Order(SCRIPT_COMMAND_MOVE_TO_MOVE_POINT, FindEscapePoint());
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[5] = 1;
    return 4;
}

int AI_fr_runaway::State04() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, HideFrame());
        return Change(1);
    }
    return -1;
}

int AI_fr_sword_attack01::State00() {
    int state = 1;
    gScriptOutput.mVar[1] = 90;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_fr_sword_attack01::State07() {
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_fr_sword_attack01::State04() {
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_fr_sword_attack01::State05() {
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_fr_sword_attack01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_fr_sword_attack01::State06() {
    int state = BattleMoveOrStop();
    if (state == 1) {
        return Change(1);
    }
    if (state == 5) {
        return Change(5);
    }
    if (gScriptInput.mStateTime < gScriptOutput.mVar[1]) {
        if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance > gScriptInput.mMiddleRange) {
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
    }
    return -1;
}

int AI_fr_sword_attack01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_fr_sword_attack01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_fr_sword_pick01::State00() {
    int state = 1;
    gScriptOutput.mVar[1] = 90;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_fr_sword_pick01::State07() {
    int state = Move();
    if (state == 6) {
        int hide = StartHideOrWait(gScriptInput.mTarget);
        if (hide == 4) {
            return Change(4);
        }
        if (hide == 1) {
            return Change(1);
        }
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_fr_sword_pick01::State04() {
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_fr_sword_pick01::State05() {
    int hide = StartHideOrWait(gScriptInput.mTarget);
    if (hide == 1) {
        return Change(1);
    }
    if (hide == 4) {
        return Change(4);
    }
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_fr_sword_pick01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_fr_sword_pick01::State06() {
    int hide = StartHideOrWait(gScriptInput.mTarget);
    if (hide == 4) {
        return Change(4);
    }
    if (hide == 1) {
        return Change(1);
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mStateTime < gScriptOutput.mVar[1]) {
        if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance > gScriptInput.mMiddleRange) {
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
    }
    return -1;
}

int AI_fr_sword_pick01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_fr_sword_pick01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            if (gScriptInput.mTargetDistance < gScriptInput.mFarRange) {
                int hide = StartHideOrWait(gScriptInput.mTarget);
                if (hide == 1) {
                    return Change(1);
                }
                if (hide == 4) {
                    return Change(4);
                }
                int next = HideOrApproach();
                if (next == 6) {
                    return Change(6);
                }
                if (next == 4) {
                    return Change(4);
                }
                return -1;
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_fr_sword_pointguard::State00() {
    gScriptOutput.mVar[1] = 60;
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mChanged = 1;
    GuardPoint(gScriptOutput.mVar[2], 30);
    return 1;
}

int AI_fr_sword_pointguard::State05() {
    if (PointDistance(gScriptOutput.mVar[2], gScriptInput.mTarget) > gScriptOutput.mVar[1]) {
        GuardPoint(gScriptOutput.mVar[2], 10);
        return Change(1);
    }
    if (gScriptInput.mOrderDone) {
        if (CheckScriptFlag(gScriptInput.mSelf, 2)) {
            return -1;
        }
        Slash();
        return Change(8);
    }
    return -1;
}

int AI_fr_sword_pointguard::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_fr_sword_pointguard::StateCommon() {
    if (CheckBattleMode() == 1) {
        GuardPoint(gScriptOutput.mVar[2], 10);
        return Change(1);
    }
    return -1;
}

int AI_fr_sword_pointguard::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        if (PointDistance(gScriptOutput.mVar[2], gScriptInput.mTarget) < gScriptOutput.mVar[1]) {
            BattleMove(gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    return -1;
}

int AI_fr_sword_pointguard01::State00() {
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = gScriptInput.mParam[3];
    gScriptOutput.mVar[5] = gScriptInput.mParam[4];
    gScriptOutput.mGlobalVar[5] = gScriptInput.mParam[5];
    gScriptOutput.mVar[10] = 0;
    return Change(1);
}

int AI_fr_sword_pointguard01::State05() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[1] == 4) {
            int state = Combo();
            if (state == 6) {
                Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
                return Change(6);
            }
            if (state == 8) {
                return Change(8);
            }
            return -1;
        }
        if (PointDistance(gScriptOutput.mGlobalVar[5], gScriptInput.mSelf) >= gScriptOutput.mVar[4]) {
            gScriptOutput.mVar[1] = 0;
            return Change(1);
        }
        if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.5f * gScriptInput.mNearRange) {
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
            return 8;
        }
        if (gScriptOutput.mVar[10] <= 0) {
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
            return 8;
        }
        gScriptOutput.mVar[10]--;
        return Change(-1);
    }
    gScriptOutput.mVar[1] = 0;
    return Change(1);
}

int AI_fr_sword_pointguard01::State08() {
    if (PointDistance(gScriptOutput.mGlobalVar[5], gScriptInput.mSelf) >= gScriptOutput.mVar[4]) {
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_fr_sword_pointguard01::State06() {
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
        return Change(5);
    }
    return -1;
}

int AI_fr_sword_pointguard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_fr_sword_pointguard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptOutput.mVar[20] == 0) {
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
        if (gScriptOutput.mVar[20] - gScriptInput.mHpPercent > 0) {
            gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
            gScriptOutput.mVar[1] = 3;
        }
    } else if (gScriptOutput.mVar[20] - gScriptInput.mHpPercent > 0) {
        gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[1] = 3;
    }
    if (gScriptOutput.mVar[1] == 0) {
        gScriptOutput.mVar[1] = 1;
        return Change(-1);
    }
    if (gScriptOutput.mVar[1] == 1) {
        Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mGlobalVar[5], gScriptOutput.mVar[2]);
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[1] = 2;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 2) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            if (PointDistance(gScriptOutput.mGlobalVar[5], gScriptInput.mTarget) < gScriptOutput.mVar[3]) {
                gScriptOutput.mVar[1] = 3;
                gScriptOutput.mChanged = 1;
                Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
                return 5;
            }
            if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.75 * gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[1] = 3;
                gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                return 8;
            }
            return -1;
        }
        return -1;
    }
    if (gScriptOutput.mVar[1] == 3) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_fr_type005::State00() {
    gScriptOutput.mVar[1] = 10001;
    gScriptOutput.mVar[2] = 50;
    gScriptOutput.mChanged = 1;
    Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[1], gScriptOutput.mVar[2]);
    return 1;
}

int AI_fr_type005::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (PointDistance(gScriptOutput.mVar[1], gScriptInput.mTarget) < gScriptOutput.mVar[2]) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    return -1;
}

int AI_fr_type005::State08() {
    if (PointDistance(gScriptOutput.mVar[1], gScriptInput.mSelf) < gScriptOutput.mVar[2]) {
        int state = BattleMoveAfterWait();
        if (state == 5) {
            return Change(5);
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[1], gScriptOutput.mVar[2]);
    return Change(1);
}

int AI_fr_type005::State05() {
    if (PointDistance(gScriptOutput.mVar[1], gScriptInput.mTarget) < gScriptOutput.mVar[2]) {
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            return Change(8);
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[1], gScriptOutput.mVar[2]);
    return Change(1);
}

int AI_fr_type005::StateCommon() {
    int state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_fr_warppointescape::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (HasTarget()) {
        int state = SelectNextWarpPoint();
        if (state == 3) {
            return Change(3);
        }
        return -1;
    }
    return -1;
}

int AI_fr_warppointescape::State00() {
    gScriptOutput.mVar[1] = gScriptInput.mParam[1];
    gScriptOutput.mVar[2] = gScriptInput.mParam[2];
    gScriptOutput.mVar[3] = gScriptInput.mParam[3];
    gScriptOutput.mVar[4] = gScriptInput.mParam[4];
    gScriptOutput.mVar[5] = gScriptInput.mParam[5];
    gScriptOutput.mVar[6] = gScriptInput.mParam[6];
    gScriptOutput.mVar[7] = gScriptInput.mParam[7];
    gScriptOutput.mVar[8] = gScriptInput.mParam[8];
    gScriptOutput.mVar[9] = gScriptInput.mParam[9];
    gScriptOutput.mVar[10] = 0;
    return Change(1);
}

int AI_fr_warppointescape::StateCommon() {
    gScriptOutput.mVar[15] = Distance(gScriptInput.mSelf, gScriptInput.mTarget);
    gScriptOutput.mChanged = 1;
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return 1;
    }
    return -1;
}

int AI_fr_warppointescape::State03() {
    Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, gScriptOutput.mVar[10], 10);
    gScriptOutput.mChanged = 1;
    gScriptOutput.mVar[11]++;
    return 6;
}

int AI_fr_warppointescape::State06() {
    if (gScriptInput.mOrderDone) {
        if (gScriptOutput.mVar[15] >= 200) {
            return Change(7);
        }
        return Change(1);
    }
    return -1;
}

int AI_fr_warppointescape::State07() {
    if (SelectHidePoint()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        gScriptOutput.mChanged = 1;
        ShowText("どこかに隠れる");
        return 4;
    }
    return -1;
}

int AI_fr_warppointescape::State04() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, HideFrame());
        gScriptOutput.mChanged = 1;
        ShowText("隠れて待機");
        return 1;
    }
    return -1;
}

int SelectNextWarpPoint() {
    if (gScriptInput.mOrderDone) {
        if (gScriptOutput.mVar[11] < 1 && gScriptOutput.mVar[1]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[1];
            return Change(3);
        }
        if (gScriptOutput.mVar[11] < 2 && gScriptOutput.mVar[2]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[2];
            return Change(3);
        }
        if (gScriptOutput.mVar[11] < 3 && gScriptOutput.mVar[3]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[3];
            return Change(3);
        }
        if (gScriptOutput.mVar[11] < 4 && gScriptOutput.mVar[4]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[4];
            return Change(3);
        }
        if (gScriptOutput.mVar[11] < 5 && gScriptOutput.mVar[5]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
            return Change(3);
        }
        if (gScriptOutput.mVar[11] < 6 && gScriptOutput.mVar[6]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[6];
            return Change(3);
        }
        if (gScriptOutput.mVar[11] < 7 && gScriptOutput.mVar[7]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[7];
            return Change(3);
        }
        if (gScriptOutput.mVar[11] < 8 && gScriptOutput.mVar[8]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[8];
            return Change(3);
        }
        if (gScriptOutput.mVar[11] < 9 && gScriptOutput.mVar[9]) {
            gScriptOutput.mVar[10] = gScriptOutput.mVar[9];
            return Change(3);
        }
        gScriptOutput.mVar[10] = gScriptOutput.mVar[1];
        gScriptOutput.mVar[11] = 0;
        return Change(3);
    }
    return -1;
}

int AI_jackal01::State00() {
    int state = 1;
    gScriptOutput.mVar[2] = gScriptInput.mNearRange;
    gScriptOutput.mVar[3] = 90;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 100;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_jackal01::State06() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        return Change(1);
    }
    if (circle == 10) {
        return Change(1);
    }
    if (gScriptOutput.mVar[1] == 0) {
        int state = ApproachOrCast();
        if (state == 6) {
            int next = HideOrCast();
            if (next == 4) {
                return Change(4);
            }
            if (next == 6) {
                return Change(6);
            }
            if (next == 9) {
                return Change(9);
            }
            return -1;
        }
        if (state == 9) {
            return Change(9);
        }
        return -1;
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (state == 6) {
        if (gScriptInput.mStateTime < gScriptOutput.mVar[3]) {
            return -1;
        }
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
        return Change(5);
    }
    return -1;
}

int AI_jackal01::State04() {
    if (gScriptOutput.mVar[1] == 0) {
        int state = Wait();
        if (state == 7) {
            return Change(7);
        }
        return -1;
    }
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_jackal01::State07() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        return Change(1);
    }
    if (circle == 10) {
        return Change(1);
    }
    if (gScriptOutput.mVar[1] == 0) {
        int state = ApproachOrCast();
        if (state == 9) {
            return Change(9);
        }
        if (state == 6) {
            int next = HideOrCast();
            if (next == 6) {
                return Change(6);
            }
            if (next == 9) {
                return Change(9);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    int state = Move();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_jackal01::StateCommon() {
    int state = UpdateNearModeJackal01();
    if (state == 0) {
        return Change(0);
    }
    state = CheckBattleMode();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_jackal01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 1) {
                return Change(1);
            }
            if (circle == 10) {
                return Change(1);
            }
            if (gScriptOutput.mVar[1] == 0) {
                int next = HideOrCast();
                if (next == 6) {
                    return Change(6);
                }
                if (next == 9) {
                    return Change(9);
                }
                if (next == 4) {
                    return Change(4);
                }
                return -1;
            }
            int next = HideOrApproach();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_jackal01::State05() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        return Change(1);
    }
    if (circle == 1) {
        return Change(1);
    }
    int state = Combo();
    if (state == 8) {
        return Change(8);
    }
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_jackal01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_jackal01::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

// Like UpdateNearModeEmType105, but far as well while it holds back or the player attracts the hate.
int UpdateNearModeJackal01() {
    if (gScriptOutput.mVar[1] == 0) {
        if (!IsHoldingBack(gScriptInput.mSelf) && !IsPlayerAttractHate(gScriptInput.mSelf)) {
            if (gScriptInput.mTargetDistance < gScriptOutput.mVar[2]) {
                gScriptOutput.mVar[1] = 1;
                gScriptOutput.mChanged = 1;
                Order(SCRIPT_COMMAND_WAIT, 0);
                return 0;
            }
            return -1;
        }
        return -1;
    }
    if (IsHoldingBack(gScriptInput.mSelf) || IsPlayerAttractHate(gScriptInput.mSelf)) {
        gScriptOutput.mVar[1] = 0;
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_WAIT, 0);
        return 0;
    }
    if (gScriptInput.mTargetDistance >= gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1] = 0;
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_WAIT, 0);
        return 0;
    }
    return -1;
}

int AI_magic_attack01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        int next = HideOrCast();
        if (next == 9) {
            return Change(9);
        }
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_magic_attack01::State00() {
    if (IsCharaHiding(gScriptInput.mSelf)) {
        return Change(7);
    }
    return Change(1);
}

int AI_magic_attack01::State06() {
    int state = CastOrStop();
    if (state == 1) {
        return Change(1);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 4) {
            return Change(4);
        }
        if (next == 9) {
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 9) {
        return Change(9);
    }
    return -1;
}

int AI_magic_attack01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_magic_attack01::State07() {
    int state = ApproachOrCast();
    if (state == 6) {
        int next = HideOrCast();
        if (next == 9) {
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    if (state == 9) {
        return Change(9);
    }
    return -1;
}

int AI_magic_attack01::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_attack01::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_attack01_2::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        int next = HideOrCast();
        if (next == 9) {
            Order(SCRIPT_COMMAND_USE_SKILL, 1);
            return Change(9);
        }
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_magic_attack01_2::State00() {
    if (IsCharaHiding(gScriptInput.mSelf)) {
        return Change(7);
    }
    return Change(1);
}

int AI_magic_attack01_2::State06() {
    int state = CastOrStop();
    if (state == 1) {
        return Change(1);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 4) {
            return Change(4);
        }
        if (next == 9) {
            Order(SCRIPT_COMMAND_USE_SKILL, 1);
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 9) {
        Order(SCRIPT_COMMAND_USE_SKILL, 1);
        return Change(9);
    }
    return -1;
}

int AI_magic_attack01_2::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_magic_attack01_2::State07() {
    int state = ApproachOrCast();
    if (state == 6) {
        int next = HideOrCast();
        if (next == 9) {
            Order(SCRIPT_COMMAND_USE_SKILL, 1);
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    if (state == 9) {
        Order(SCRIPT_COMMAND_USE_SKILL, 1);
        return Change(9);
    }
    return -1;
}

int AI_magic_attack01_2::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_attack01_2::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_attack02::State00() {
    int state = 1;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_magic_attack02::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            if (SecondMagic(gScriptInput.mSelf) == 9) {
                if (gScriptInput.mHasTargetGimmick) {
                    int next = HideOrCast();
                    if (next == 6) {
                        return Change(6);
                    }
                    if (next == 4) {
                        return Change(4);
                    }
                    if (next == 9) {
                        return Change(9);
                    }
                    return -1;
                }
                Order(SCRIPT_COMMAND_USE_SKILL, 1, gScriptInput.mSelf);
                return Change(9);
            }
            int next = HideOrCast();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            if (next == 9) {
                return Change(9);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_magic_attack02::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_attack02::State06() {
    int state = CastOrStop();
    if (state == 9) {
        return Change(9);
    }
    if (state == 1) {
        return Change(1);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 9) {
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_magic_attack02::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_attack02::State07() {
    if (SecondMagic(gScriptInput.mSelf) == 9) {
        if (gScriptInput.mHasTargetGimmick) {
            int state = ApproachOrCast();
            if (state == 9) {
                return Change(9);
            }
            if (state == 6) {
                int next = HideOrCast();
                if (next == 4) {
                    return Change(4);
                }
                if (next == 6) {
                    return Change(6);
                }
                if (next == 9) {
                    return Change(9);
                }
                return -1;
            }
            return -1;
        }
        Order(SCRIPT_COMMAND_USE_SKILL, 1, gScriptInput.mSelf);
        return Change(9);
    }
    int state = ApproachOrCast();
    if (state == 9) {
        return Change(9);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        if (next == 9) {
            return Change(9);
        }
        return -1;
    }
    return -1;
}

int AI_magic_attack02::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_magic_attackstable01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mTargetDistance < gScriptInput.mBattleMoveRange2) {
            if (HasEnoughMp(gScriptInput.mSelf, 0)) {
                Order(SCRIPT_COMMAND_USE_SKILL, 0);
                return Change(9);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_magic_attackstable01::State00() {
    return Change(1);
}

int AI_magic_attackstable01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_magic_attackstable01::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 15);
        return Change(1);
    }
    return -1;
}

int AI_magic_cure01::State00() {
    gScriptOutput.mChara[1] = 0;
    return Change(1);
}

int AI_magic_cure01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (IsCharaInSkillEffect(gScriptInput.mSelf, 0)) {
            return -1;
        }
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            Approach(gScriptOutput.mChara[1]);
            return Change(6);
        }
        if (GetAllyHp() < 90) {
            if (FindInjuredAlly()) {
                gScriptOutput.mChara[1] = gScriptCharas.mFound;
                gScriptOutput.mChanged = 1;
                return -1;
            }
            if (IsCharaHiding(gScriptInput.mSelf)) {
                Order(SCRIPT_COMMAND_WAIT, 30);
                return Change(1);
            }
            if (SelectHidePoint()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
            Order(SCRIPT_COMMAND_WAIT, 30);
            return Change(1);
        }
        if (IsCharaHiding(gScriptInput.mSelf)) {
            Order(SCRIPT_COMMAND_WAIT, 30);
            return Change(1);
        }
        if (SelectHidePoint()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        Order(SCRIPT_COMMAND_WAIT, 30);
        return Change(1);
    }
    return -1;
}

int AI_magic_cure01::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_cure01::State07() {
    int state = Stop();
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_magic_cure01::State09() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_magic_cure01::State06() {
    if (CanCharaAct(gScriptOutput.mChara[1])) {
        if (IsInSlotRange(gScriptInput.mSelf, 0, gScriptOutput.mChara[1])) {
            if (HasEnoughMp(gScriptInput.mSelf, 0)) {
                Order(SCRIPT_COMMAND_USE_SKILL, 0, gScriptOutput.mChara[1]);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mChara[1] = 0;
                return 9;
            }
            return -1;
        }
        if (gScriptInput.mOrderDone) {
            Approach(gScriptOutput.mChara[1]);
            return Change(6);
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int AI_magic_cure01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_magic_guard01::State00() {
    int state = 1;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 100;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_magic_guard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 1) {
                return Change(1);
            }
            if (circle == 10) {
                return Change(1);
            }
            int next = HideOrCast();
            if (next == 9) {
                return Change(9);
            }
            if (next == 4) {
                return Change(4);
            }
            if (next == 6) {
                return Change(6);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_magic_guard01::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_guard01::State07() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        return Change(1);
    }
    if (circle == 1) {
        return Change(1);
    }
    int state = ApproachOrCast();
    if (state == 9) {
        return Change(9);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        if (next == 9) {
            return Change(9);
        }
        return -1;
    }
    return -1;
}

int AI_magic_guard01::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_guard01::State06() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        return Change(1);
    }
    if (circle == 1) {
        return Change(1);
    }
    int state = CastOrStop();
    if (state == 6) {
        int next = HideOrCast();
        if (next == 9) {
            return Change(9);
        }
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 9) {
        return Change(9);
    }
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_magic_guard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_magic_guard01_2::State00() {
    int state = 1;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 100;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_magic_guard01_2::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 10) {
                return Change(1);
            }
            if (circle == 1) {
                return Change(1);
            }
            int next = HideOrCast();
            if (next == 9) {
                Order(SCRIPT_COMMAND_USE_SKILL, 1);
                return Change(9);
            }
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_magic_guard01_2::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_guard01_2::State07() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        return Change(1);
    }
    if (circle == 10) {
        return Change(1);
    }
    int state = ApproachOrCast();
    if (state == 9) {
        Order(SCRIPT_COMMAND_USE_SKILL, 1);
        return Change(9);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 4) {
            return Change(4);
        }
        if (next == 9) {
            Order(SCRIPT_COMMAND_USE_SKILL, 1);
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_magic_guard01_2::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_guard01_2::State06() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        return Change(1);
    }
    if (circle == 1) {
        return Change(1);
    }
    int state = CastOrStop();
    if (state == 9) {
        Order(SCRIPT_COMMAND_USE_SKILL, 1);
        return Change(9);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 9) {
            Order(SCRIPT_COMMAND_USE_SKILL, 1);
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_magic_guard01_2::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_magic_guard02::State00() {
    int state = 1;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 100;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_magic_guard02::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            if (SecondMagic(gScriptInput.mSelf) == 9) {
                if (gScriptInput.mHasTargetGimmick) {
                    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
                    if (circle == 10) {
                        return Change(1);
                    }
                    if (circle == 1) {
                        return Change(1);
                    }
                    int next = HideOrCast();
                    if (next == 9) {
                        return Change(9);
                    }
                    if (next == 6) {
                        return Change(6);
                    }
                    if (next == 4) {
                        return Change(4);
                    }
                    return -1;
                }
                Order(SCRIPT_COMMAND_USE_SKILL, 1, gScriptInput.mSelf);
                return Change(9);
            }
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 10) {
                return Change(1);
            }
            if (circle == 1) {
                return Change(1);
            }
            int next = HideOrCast();
            if (next == 9) {
                return Change(9);
            }
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_magic_guard02::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_guard02::State07() {
    if (SecondMagic(gScriptInput.mSelf) == 9) {
        if (gScriptInput.mHasTargetGimmick) {
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 1) {
                return Change(1);
            }
            if (circle == 10) {
                return Change(1);
            }
            int state = ApproachOrCast();
            if (state == 9) {
                return Change(9);
            }
            if (state == 6) {
                int next = HideOrCast();
                if (next == 4) {
                    return Change(4);
                }
                if (next == 9) {
                    return Change(9);
                }
                if (next == 6) {
                    return Change(6);
                }
                return -1;
            }
            return -1;
        }
        Order(SCRIPT_COMMAND_USE_SKILL, 1, gScriptInput.mSelf);
        return Change(9);
    }
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        return Change(1);
    }
    if (circle == 10) {
        return Change(1);
    }
    int state = ApproachOrCast();
    if (state == 9) {
        return Change(9);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 4) {
            return Change(4);
        }
        if (next == 9) {
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_magic_guard02::State09() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_magic_guard02::State06() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        return Change(1);
    }
    if (circle == 1) {
        return Change(1);
    }
    int state = CastOrStop();
    if (state == 9) {
        return Change(9);
    }
    if (state == 6) {
        int next = HideOrCast();
        if (next == 9) {
            return Change(9);
        }
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    if (state == 1) {
        return Change(1);
    }
    return -1;
}

int AI_magic_guard02::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_np_approach::State00() {
    gScriptOutput.mVar[1] = 75;
    gScriptOutput.mVar[2] = 75;
    gScriptOutput.mVar[3] = 100;
    gScriptOutput.mVar[4] = 10;
    gScriptOutput.mVar[5] = 0;
    gScriptOutput.mVar[6] = GetScriptMoveSpeed();
    gScriptOutput.mVar[7] = 300;
    return Change(1);
}

int AI_np_approach::State01() {
    int state = -1;
    if (gScriptOutput.mVar[1] < gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1]++;
        gScriptOutput.mChanged = 1;
    } else if (GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) >= gScriptOutput.mVar[5] &&
        Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        Follow(gScriptCharas.mPlayer, gScriptOutput.mVar[4]);
        state = Change(6);
        SetScriptMoveSpeed(80);
        gScriptOutput.mVar[1] = 0;
    }
    return state;
}

int AI_np_approach::State03() {
    int state = -1;
    if (gScriptInput.mOrderDone) {
        gScriptOutput.mVar[1] = 0;
        state = Change(1);
        Order(SCRIPT_COMMAND_WAIT, 1);
    }
    return state;
}

int AI_np_approach::State06() {
    int state = -1;
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3] + 20) {
        gScriptOutput.mVar[1]++;
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_WAIT, 1);
            PlayScriptMotion("CH_AI03", gScriptCharas.mPlayer);
            state = Change(11);
        }
    } else {
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_RETURN_TO_SET_POINT, gScriptOutput.mVar[4]);
        state = 3;
        SetScriptMoveSpeed(gScriptOutput.mVar[6]);
    }
    return state;
}

int AI_np_approach::State11() {
    int state;
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        gScriptOutput.mVar[1]++;
        Follow(gScriptCharas.mPlayer, gScriptOutput.mVar[4]);
        state = Change(6);
    } else {
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_RETURN_TO_SET_POINT, gScriptOutput.mVar[4]);
        state = 3;
        SetScriptMoveSpeed(gScriptOutput.mVar[6]);
    }
    return state;
}

int AI_np_approach_plus::State00() {
    gScriptOutput.mVar[1] = 75;
    gScriptOutput.mVar[2] = 0;
    gScriptOutput.mVar[3] = 75;
    gScriptOutput.mVar[4] = 10;
    gScriptOutput.mVar[5] = 0;
    gScriptOutput.mVar[6] = GetScriptMoveSpeed();
    gScriptOutput.mVar[7] = 300;
    return Change(1);
}

int AI_np_approach_plus::State01() {
    int state = -1;
    if (gScriptOutput.mVar[1] < gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1]++;
        gScriptOutput.mChanged = 1;
    } else if (GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) >= gScriptOutput.mVar[5] &&
        Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        Follow(gScriptCharas.mPlayer, gScriptOutput.mVar[4]);
        state = Change(6);
        SetScriptMoveSpeed(50);
        gScriptOutput.mVar[1] = 0;
    }
    return state;
}

int AI_np_approach_plus::State03() {
    int state = -1;
    if (gScriptInput.mOrderDone) {
        gScriptOutput.mVar[1] = 0;
        state = Change(1);
        Order(SCRIPT_COMMAND_WAIT, 1);
    }
    return state;
}

int AI_np_approach_plus::State06() {
    int state = -1;
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3] + 20) {
        gScriptOutput.mVar[1]++;
        if (gScriptInput.mOrderDone) {
            Order(SCRIPT_COMMAND_WAIT, 1);
            PlayScriptMotion("CH_AI03", gScriptCharas.mPlayer);
            state = Change(11);
        }
    } else {
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_RETURN_TO_SET_POINT, gScriptOutput.mVar[4]);
        state = 3;
        SetScriptMoveSpeed(gScriptOutput.mVar[6]);
    }
    return state;
}

int AI_np_approach_plus::State11() {
    int state;
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        gScriptOutput.mVar[1]++;
        Follow(gScriptCharas.mPlayer, gScriptOutput.mVar[4]);
        state = Change(6);
    } else {
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_RETURN_TO_SET_POINT, gScriptOutput.mVar[4]);
        state = 3;
        SetScriptMoveSpeed(gScriptOutput.mVar[6]);
    }
    return state;
}

int AI_np_follow_player::State00() {
    gScriptOutput.mVar[1] = gScriptInput.mParam[1];
    gScriptOutput.mVar[2] = 1;
    gScriptOutput.mChanged = 1;
    Order(SCRIPT_COMMAND_WAIT, gScriptInput.mParam[2]);
    return 3;
}

int AI_np_follow_player::State03() {
    Order(SCRIPT_COMMAND_TRACK_CHARA, gScriptCharas.mPlayer, gScriptOutput.mVar[1]);
    return Change(6);
}

int AI_np_follow_player::State06() {
    return Change(3);
}

int AI_np_tagger_random::State00() {
    return Change(1);
}

int AI_np_tagger_random::State01() {
    gScriptOutput.mVar[1] = rand() % 3 + 1;
    gScriptOutput.mChanged = 1;
    if (gScriptOutput.mVar[1] == 1) {
        gScriptOutput.mVar[2] = gScriptInput.mParam[1];
        Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, gScriptOutput.mVar[2], 10);
        return 3;
    }
    if (gScriptOutput.mVar[1] == 2) {
        gScriptOutput.mVar[2] = gScriptInput.mParam[2];
        Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, gScriptOutput.mVar[2], 10);
        return 3;
    }
    if (gScriptOutput.mVar[1] == 3) {
        gScriptOutput.mVar[2] = gScriptInput.mParam[3];
        Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, gScriptOutput.mVar[2], 10);
        return 3;
    }
    gScriptOutput.mVar[2] = gScriptInput.mParam[4];
    Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, gScriptOutput.mVar[2], 10);
    return 3;
}

int AI_np_tagger_random::State03() {
    if (gScriptInput.mOrderDone) {
        return Change(1);
    }
    return -1;
}

int AI_np_type001::State00() {
    Escape();
    return Change(3);
}

int AI_np_type001::State03() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_WAIT, 90);
        return Change(1);
    }
    return -1;
}

int AI_np_type001::State01() {
    if (gScriptInput.mOrderDone) {
        Escape();
        return Change(3);
    }
    return -1;
}

int AI_np_type002::State00() {
    gScriptOutput.mVar[1] = rand() % 570 + 30;
    gScriptOutput.mVar[2] = 200;
    gScriptOutput.mVar[3] = 100;
    gScriptOutput.mVar[4] = 15;
    return Change(1);
}

int AI_np_type002::State01() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_MOVE_TO_MOVE_POINT, FindEscapePoint());
        return Change(3);
    }
    return -1;
}

int AI_np_type002::State03() {
    if (gScriptOutput.mVar[1] < gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1]++;
        gScriptOutput.mChanged = 1;
        return Wander();
    }
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        gScriptOutput.mVar[1] = 0;
        gScriptOutput.mChanged = 1;
        Approach(gScriptCharas.mPlayer, gScriptOutput.mVar[4]);
        return 6;
    }
    gScriptOutput.mVar[1] -= 90;
    gScriptOutput.mChanged = 1;
    return Wander();
}

int AI_np_type002::State06() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_MOTION, "CH_ITA01");
        return Change(1);
    }
    return -1;
}

int AI_np_type003::State00() {
    gScriptOutput.mVar[1] = rand() % 570 + 30;
    gScriptOutput.mVar[2] = 200;
    gScriptOutput.mVar[3] = 100;
    gScriptOutput.mVar[4] = 15;
    gScriptOutput.mVar[5] = 0;
    gScriptOutput.mVar[6] = 300;
    return Change(1);
}

int AI_np_type003::State01() {
    if (gScriptInput.mOrderDone) {
        Order(SCRIPT_COMMAND_MOVE_TO_MOVE_POINT, FindEscapePoint());
        return Change(3);
    }
    return -1;
}

int AI_np_type003::State03() {
    if (gScriptOutput.mVar[1] < gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1]++;
        gScriptOutput.mChanged = 1;
        return Wander();
    }
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        gScriptOutput.mVar[1] = 0;
        gScriptOutput.mChanged = 1;
        Order(SCRIPT_COMMAND_TRACK_CHARA, gScriptCharas.mPlayer, gScriptOutput.mVar[4]);
        return 6;
    }
    gScriptOutput.mVar[1] -= 90;
    gScriptOutput.mChanged = 1;
    return Wander();
}

int AI_np_type003::State06() {
    gScriptOutput.mVar[5]++;
    gScriptOutput.mChanged = 1;
    if (gScriptOutput.mVar[5] < gScriptOutput.mVar[6]) {
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 5);
    return 1;
}

int AI_np_type004::State00() {
    gScriptOutput.mVar[1] = 0;
    return Change(3);
}

int AI_np_type004::State03() {
    Accompany(GetNpcByNo(18), gScriptOutput.mVar[1]);
    return Change(6);
}

int AI_np_type004::State06() {
    return Change(3);
}

int AI_np_type005::State03() {
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[2]) {
        Order(SCRIPT_COMMAND_TRACK_CHARA, gScriptCharas.mPlayer, gScriptOutput.mVar[1]);
        return Change(6);
    }
    return -1;
}

int AI_np_type005::State06() {
    if (PointDistance(2, gScriptInput.mSelf) > gScriptOutput.mVar[3]) {
        Order(SCRIPT_COMMAND_MOVE_TO_WARP_POINT, 2, 10);
        return Change(3);
    }
    return -1;
}

int AI_np_type005::State00() {
    gScriptOutput.mVar[1] = 30;
    gScriptOutput.mVar[2] = 100;
    gScriptOutput.mVar[3] = 400;
    return Change(3);
}

int AI_np_wait_reaction::State00() {
    gScriptOutput.mVar[1] = 0;
    gScriptOutput.mVar[2] = 0;
    gScriptOutput.mVar[3] = 100;
    gScriptOutput.mVar[4] = 0;
    gScriptOutput.mVar[5] = 1;
    return Change(1);
}

int AI_np_wait_reaction::State01() {
    int state = -1;
    if (gScriptOutput.mVar[1] < gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1]++;
        gScriptOutput.mChanged = 1;
    } else if (GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) >= gScriptOutput.mVar[5] &&
        Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        gScriptOutput.mVar[1] = 0;
        Order(SCRIPT_COMMAND_WAIT, 2);
        if (gScriptOutput.mVar[4] == 0) {
            PlayScriptMotion("CH_AI01", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 1;
        } else {
            PlayScriptMotion("CH_AI02", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 0;
        }
        state = Change(11);
    }
    return state;
}

int AI_np_wait_reaction::State11() {
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3] &&
        GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) >= gScriptOutput.mVar[5]) {
        Order(SCRIPT_COMMAND_WAIT, 2);
        if (gScriptOutput.mVar[4] == 0) {
            PlayScriptMotion("CH_AI01", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 1;
        } else {
            PlayScriptMotion("CH_AI02", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 0;
        }
        return Change(11);
    }
    Order(SCRIPT_COMMAND_WAIT, 2);
    return Change(1);
}

int AI_np_wait_reaction_minus::State00() {
    gScriptOutput.mVar[1] = 0;
    gScriptOutput.mVar[2] = 0;
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = 0;
    gScriptOutput.mVar[5] = gScriptInput.mParam[1];
    return Change(1);
}

int AI_np_wait_reaction_minus::State01() {
    int state = -1;
    if (gScriptOutput.mVar[1] < gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1]++;
        gScriptOutput.mChanged = 1;
    } else if (GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) <= gScriptOutput.mVar[5] &&
        Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        gScriptOutput.mVar[1] = 0;
        Order(SCRIPT_COMMAND_MOTION, "CH_AI01");
        state = Change(11);
    }
    return state;
}

int AI_np_wait_reaction_minus::State11() {
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3] &&
        GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) <= gScriptOutput.mVar[5]) {
        Order(SCRIPT_COMMAND_MOTION, "CH_AI01");
        return Change(11);
    }
    Order(SCRIPT_COMMAND_WAIT, 2);
    return Change(1);
}

int AI_np_wait_reaction_minus2::State00() {
    gScriptOutput.mVar[1] = 0;
    gScriptOutput.mVar[2] = 0;
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = 0;
    gScriptOutput.mVar[5] = gScriptInput.mParam[1];
    return Change(1);
}

int AI_np_wait_reaction_minus2::State01() {
    int state = -1;
    if (gScriptOutput.mVar[1] < gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1]++;
        gScriptOutput.mChanged = 1;
    } else if (GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) <= gScriptOutput.mVar[5] &&
        Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        gScriptOutput.mVar[1] = 0;
        Order(SCRIPT_COMMAND_WAIT, 2);
        if (gScriptOutput.mVar[4] == 0) {
            PlayScriptMotion("CH_AI01", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 1;
        } else {
            PlayScriptMotion("CH_AI02", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 0;
        }
        state = Change(11);
    }
    return state;
}

int AI_np_wait_reaction_minus2::State11() {
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3] &&
        GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) <= gScriptOutput.mVar[5]) {
        Order(SCRIPT_COMMAND_WAIT, 2);
        if (gScriptOutput.mVar[4] == 0) {
            PlayScriptMotion("CH_AI01", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 1;
        } else {
            PlayScriptMotion("CH_AI02", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 0;
        }
        return Change(11);
    }
    Order(SCRIPT_COMMAND_WAIT, 2);
    Order(SCRIPT_COMMAND_RETURN_TO_SET_POINT, 10);
    return Change(1);
}

int AI_np_wait_reaction_plus::State00() {
    gScriptOutput.mVar[1] = 0;
    gScriptOutput.mVar[2] = 0;
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = 0;
    gScriptOutput.mVar[5] = gScriptInput.mParam[1];
    return Change(1);
}

int AI_np_wait_reaction_plus::State01() {
    int state = -1;
    if (gScriptOutput.mVar[1] < gScriptOutput.mVar[2]) {
        gScriptOutput.mVar[1]++;
        gScriptOutput.mChanged = 1;
    } else if (GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) >= gScriptOutput.mVar[5] &&
        Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3]) {
        gScriptOutput.mVar[1] = 0;
        Order(SCRIPT_COMMAND_WAIT, 2);
        if (gScriptOutput.mVar[4] == 0) {
            PlayScriptMotion("CH_AI01", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 1;
        } else {
            PlayScriptMotion("CH_AI02", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 0;
        }
        state = Change(11);
    }
    return state;
}

int AI_np_wait_reaction_plus::State11() {
    if (Distance(gScriptInput.mSelf, gScriptCharas.mPlayer) < gScriptOutput.mVar[3] &&
        GetScriptGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL) >= gScriptOutput.mVar[5]) {
        if (gScriptOutput.mVar[4] == 0) {
            PlayScriptMotion("CH_AI01", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 1;
        } else {
            PlayScriptMotion("CH_AI02", gScriptCharas.mPlayer);
            gScriptOutput.mVar[4] = 0;
        }
        return Change(11);
    }
    Order(SCRIPT_COMMAND_WAIT, 2);
    Order(SCRIPT_COMMAND_RETURN_TO_SET_POINT, 10);
    return Change(1);
}

int AI_quark01::State00() {
    int state = 1;
    gScriptOutput.mVar[1] = 240;
    gScriptOutput.mVar[4] = gScriptInput.mParam[1];
    gScriptOutput.mVar[5] = 100;
    gScriptOutput.mVar[2] = (int)(1.5f * gScriptInput.mNearRange);
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_quark01::State07() {
    int state = Move();
    if (state == 6) {
        int next = SelectGuardAction();
        if (next == 12) {
            return Change(12);
        }
        if (next == 13) {
            return Change(13);
        }
        if (next == 1) {
            return Change(1);
        }
        next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_quark01::State04() {
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_quark01::State05() {
    int next = SelectGuardAction();
    if (next == 12) {
        return Change(12);
    }
    if (next == 13) {
        return Change(13);
    }
    if (next == 1) {
        return Change(1);
    }
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_quark01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_quark01::State06() {
    int next = SelectGuardAction();
    if (next == 1) {
        return Change(1);
    }
    if (next == 12) {
        return Change(12);
    }
    if (next == 13) {
        return Change(13);
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mStateTime < gScriptOutput.mVar[1]) {
        if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance > gScriptInput.mMiddleRange) {
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
    }
    return -1;
}

int AI_quark01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_quark01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int next = SelectGuardAction();
            if (next == 1) {
                return Change(1);
            }
            if (next == 13) {
                return Change(13);
            }
            if (next == 12) {
                return Change(12);
            }
            next = HideOrApproach();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_quark01::State12() {
    if (gScriptInput.mHpPercent >= gScriptOutput.mVar[5]) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    if (CheckHealCircle(gScriptInput.mSelf) == 1) {
        if (gScriptInput.mStateTime >= 30) {
            if (gScriptInput.mTargetDistance <= gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                return Change(8);
            }
            return -1;
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int AI_quark01::State13() {
    if (IsHoldingBack(gScriptInput.mSelf)) {
        if (Distance(gScriptInput.mGuardTarget, gScriptInput.mSelf) < gScriptOutput.mVar[2]) {
            if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait() / 3);
                return Change(5);
            }
            return -1;
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int SelectGuardAction() {
    int state;
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        state = Change(1);
    } else if (circle == 1) {
        Order(SCRIPT_COMMAND_GUARD_HEAL_CIRCLE, 0);
        state = Change(12);
    } else if (IsHoldingBack(gScriptInput.mSelf) &&
               (!IsNotFrozen(gScriptInput.mGuardTarget) ||
                Distance(gScriptInput.mGuardTarget, gScriptInput.mSelf) >= 1.5 * gScriptOutput.mVar[2])) {
        Order(SCRIPT_COMMAND_GUARD_STANCE, gScriptOutput.mVar[2]);
        state = Change(13);
    } else {
        state = -1;
    }
    return state;
}

int AI_quark02::State00() {
    gScriptOutput.mVar[1] = 0;
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = gScriptInput.mParam[3];
    gScriptOutput.mVar[5] = gScriptInput.mParam[4];
    gScriptOutput.mVar[10] = 0;
    return Change(1);
}

int AI_quark02::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_quark02::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptOutput.mVar[1] == 0) {
        gScriptOutput.mChara[1] = gScriptInput.mSelf;
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[1] = 1;
        return -1;
    } else if (gScriptOutput.mVar[1] == 1) {
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            CharaTask* guardTarget = gScriptOutput.mChara[1];
            Order(SCRIPT_COMMAND_GUARD_CHARA, guardTarget, gScriptOutput.mVar[2]);
            gScriptInput.mGuardTarget = guardTarget;
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1] = 2;
            return -1;
        }
        gScriptOutput.mVar[1] = 4;
        gScriptOutput.mChanged = 1;
        return -1;
    } else if (gScriptOutput.mVar[1] == 2) {
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            CanCharaAct(gScriptInput.mTarget);
            return -1;
        }
        gScriptOutput.mVar[1] = 0;
        gScriptOutput.mChanged = 1;
        return -1;
    }
    return -1;
}

int AI_silence_guard01::State00() {
    int state = 1;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 100;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_silence_guard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 1) {
                return Change(1);
            }
            if (circle == 10) {
                return Change(1);
            }
            int next = HideOrBattleMove();
            if (next == 4) {
                return Change(4);
            }
            if (next == 5) {
                return Change(5);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_silence_guard01::State04() {
    int state = Wait();
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_silence_guard01::State07() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        return Change(1);
    }
    if (circle == 1) {
        return Change(1);
    }
    int state = Stop();
    if (state == 1) {
        int next = HideOrBattleMove();
        if (next == 5) {
            return Change(5);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_silence_guard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_silence_guard01::State05() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        Order(SCRIPT_COMMAND_GUARD_HEAL_CIRCLE, 0);
        return Change(12);
    }
    if (circle == 10) {
        return Change(1);
    }
    if (gScriptInput.mOrderDone) {
        int next = HideOrBattleMove();
        if (next == 4) {
            return Change(4);
        }
        if (next == 5) {
            return Change(5);
        }
        return -1;
    }
    return -1;
}

int AI_sword_guard01::State00() {
    gScriptOutput.mVar[1] = 90;
    gScriptOutput.mVar[4] = 60;
    gScriptOutput.mVar[5] = 100;
    int state = 1;
    gScriptOutput.mChanged = 1;
    if (IsCharaHiding(gScriptInput.mSelf)) {
        state = 7;
    }
    return state;
}

int AI_sword_guard01::State07() {
    int state = Move();
    if (state == 6) {
        int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
        if (circle == 10) {
            return Change(1);
        }
        if (circle == 1) {
            return Change(1);
        }
        int next = HideOrApproach();
        if (next == 6) {
            return Change(6);
        }
        if (next == 4) {
            return Change(4);
        }
        return -1;
    }
    return -1;
}

int AI_sword_guard01::State04() {
    int state = BattleMoveOrWait();
    if (state == 5) {
        return Change(5);
    }
    if (state == 7) {
        return Change(7);
    }
    return -1;
}

int AI_sword_guard01::State05() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 10) {
        return Change(1);
    }
    if (circle == 1) {
        Order(SCRIPT_COMMAND_GUARD_HEAL_CIRCLE, 0);
        return Change(12);
    }
    int state = Combo();
    if (state == 6) {
        int next = HideOrApproach();
        if (next == 4) {
            return Change(4);
        }
        if (next == 6) {
            return Change(6);
        }
        return -1;
    }
    if (state == 8) {
        return Change(8);
    }
    return -1;
}

int AI_sword_guard01::State08() {
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_sword_guard01::State06() {
    int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
    if (circle == 1) {
        Order(SCRIPT_COMMAND_GUARD_HEAL_CIRCLE, 0);
        return Change(12);
    }
    if (circle == 10) {
        return Change(1);
    }
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mStateTime < gScriptOutput.mVar[1]) {
        if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        return -1;
    }
    if (gScriptInput.mTargetDistance > gScriptInput.mMiddleRange) {
        if (SelectHidePointToTarget()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
    }
    return -1;
}

int AI_sword_guard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_sword_guard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            int circle = UseHealCircle(gScriptOutput.mVar[4], gScriptOutput.mVar[5]);
            if (circle == 1) {
                Order(SCRIPT_COMMAND_GUARD_HEAL_CIRCLE, 0);
                return Change(12);
            }
            if (circle == 10) {
                return Change(1);
            }
            int next = HideOrApproach();
            if (next == 6) {
                return Change(6);
            }
            if (next == 4) {
                return Change(4);
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

int AI_sword_guard01::State12() {
    if (gScriptInput.mHpPercent >= gScriptOutput.mVar[5]) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    if (CheckHealCircle(gScriptInput.mSelf) == 1) {
        if (gScriptInput.mStateTime >= 30) {
            if (gScriptInput.mTargetDistance <= gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                return Change(8);
            }
            return -1;
        }
        return -1;
    }
    Order(SCRIPT_COMMAND_WAIT, 0);
    return Change(1);
}

int AI_sword_leaderguard01::State00() {
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = gScriptInput.mParam[3];
    gScriptOutput.mVar[5] = gScriptInput.mParam[4];
    gScriptOutput.mVar[10] = 0;
    return Change(1);
}

int AI_sword_leaderguard01::State05() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[1] == 4) {
            int state = Combo();
            if (state == 6) {
                Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
                return Change(6);
            }
            if (state == 8) {
                return Change(8);
            }
            return -1;
        }
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            if (Distance(gScriptInput.mSelf, gScriptOutput.mChara[1]) >= gScriptOutput.mVar[4] &&
                gScriptInput.mStateTime > 30) {
                gScriptOutput.mVar[1] = 0;
                return Change(1);
            }
            if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.5f * gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                return 8;
            }
            if (gScriptOutput.mVar[10] <= 0) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                return 8;
            }
            gScriptOutput.mVar[10]--;
            return Change(-1);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    gScriptOutput.mVar[1] = 0;
    return Change(1);
}

int AI_sword_leaderguard01::State08() {
    if (Distance(gScriptInput.mSelf, gScriptOutput.mChara[1]) >= gScriptOutput.mVar[4]) {
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_sword_leaderguard01::State06() {
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
        return Change(5);
    }
    return -1;
}

int AI_sword_leaderguard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_sword_leaderguard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptOutput.mVar[1] == 0) {
        if (FindLeader()) {
            gScriptOutput.mChara[1] = gScriptCharas.mFound;
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1] = 1;
            return -1;
        }
        gScriptOutput.mVar[1] = 4;
        gScriptOutput.mChanged = 1;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 1) {
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            CharaTask* leader = gScriptOutput.mChara[1];
            Order(SCRIPT_COMMAND_GUARD_CHARA, leader, gScriptOutput.mVar[2]);
            gScriptInput.mGuardTarget = leader;
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1] = 2;
            return -1;
        }
        gScriptOutput.mVar[1] = 4;
        gScriptOutput.mChanged = 1;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 2) {
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            if (CanCharaAct(gScriptInput.mTarget)) {
                if (Distance(gScriptInput.mTarget, gScriptOutput.mChara[1]) < gScriptOutput.mVar[3] &&
                    gScriptInput.mStateTime > 30) {
                    gScriptOutput.mVar[1] = 3;
                    gScriptOutput.mChanged = 1;
                    Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
                    return 5;
                }
                if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.75 * gScriptInput.mNearRange) {
                    Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                    gScriptOutput.mChanged = 1;
                    gScriptOutput.mVar[1] = 3;
                    gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                    return 8;
                }
                return -1;
            }
            return -1;
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (gScriptOutput.mVar[1] == 3) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_sword_leaderguard02::State00() {
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = gScriptInput.mParam[3];
    gScriptOutput.mVar[5] = gScriptInput.mParam[4];
    gScriptOutput.mVar[10] = 0;
    return Change(1);
}

int AI_sword_leaderguard02::State05() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[1] == 4) {
            int state = Combo();
            if (state == 6) {
                Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
                return Change(6);
            }
            if (state == 8) {
                return Change(8);
            }
            return -1;
        }
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            if (Distance(gScriptInput.mSelf, gScriptOutput.mChara[1]) >= gScriptOutput.mVar[4]) {
                gScriptOutput.mVar[1] = 0;
                return Change(1);
            }
            if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.5f * gScriptInput.mNearRange) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                return 8;
            }
            if (gScriptOutput.mVar[10] <= 0) {
                Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                return 8;
            }
            gScriptOutput.mVar[10]--;
            return Change(-1);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    gScriptOutput.mVar[1] = 0;
    return Change(1);
}

int AI_sword_leaderguard02::State08() {
    if (Distance(gScriptInput.mSelf, gScriptOutput.mChara[1]) >= gScriptOutput.mVar[4]) {
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_sword_leaderguard02::State06() {
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
        return Change(5);
    }
    return -1;
}

int AI_sword_leaderguard02::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_sword_leaderguard02::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptOutput.mVar[20] == 0) {
        gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
        gScriptOutput.mChanged = 1;
        if (gScriptOutput.mVar[20] - gScriptInput.mHpPercent > 0) {
            gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
            gScriptOutput.mVar[1] = 3;
        }
    } else if (gScriptOutput.mVar[20] - gScriptInput.mHpPercent > 0) {
        gScriptOutput.mVar[20] = gScriptInput.mHpPercent;
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[1] = 3;
    }
    if (gScriptOutput.mVar[1] == 0) {
        if (FindLeader()) {
            gScriptOutput.mChara[1] = gScriptCharas.mFound;
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1] = 1;
            return -1;
        }
        gScriptOutput.mVar[1] = 4;
        gScriptOutput.mChanged = 1;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 1) {
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            CharaTask* leader = gScriptOutput.mChara[1];
            Order(SCRIPT_COMMAND_GUARD_CHARA, leader, gScriptOutput.mVar[2]);
            gScriptInput.mGuardTarget = leader;
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1] = 2;
            return -1;
        }
        gScriptOutput.mVar[1] = 4;
        gScriptOutput.mChanged = 1;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 2) {
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            if (CanCharaAct(gScriptInput.mTarget)) {
                if (Distance(gScriptInput.mTarget, gScriptOutput.mChara[1]) < gScriptOutput.mVar[3]) {
                    gScriptOutput.mVar[1] = 3;
                    gScriptOutput.mChanged = 1;
                    Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
                    return 5;
                }
                if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.75 * gScriptInput.mNearRange) {
                    Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
                    gScriptOutput.mChanged = 1;
                    gScriptOutput.mVar[1] = 3;
                    gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                    return 8;
                }
                return -1;
            }
            return -1;
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (gScriptOutput.mVar[1] == 3) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_sword_leaderguard03::State00() {
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = gScriptInput.mParam[3];
    gScriptOutput.mVar[5] = gScriptInput.mParam[4];
    gScriptOutput.mVar[7] = gScriptInput.mParam[6];
    gScriptOutput.mVar[10] = 0;
    return Change(1);
}

int AI_sword_leaderguard03::State05() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[1] == 4) {
            int state = Combo();
            if (state == 6) {
                Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
                return Change(6);
            }
            if (state == 8) {
                int next = UseSkillOrAttack();
                if (next == 8) {
                    next = Change(8);
                }
                return next;
            }
            return -1;
        }
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            if (Distance(gScriptInput.mSelf, gScriptOutput.mChara[1]) >= gScriptOutput.mVar[4]) {
                gScriptOutput.mVar[1] = 0;
                return Change(1);
            }
            if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.5f * gScriptInput.mNearRange) {
                int next = UseSkillOrAttack();
                if (next == 8) {
                    gScriptOutput.mChanged = 1;
                    gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                    next = 8;
                }
                return next;
            }
            if (gScriptOutput.mVar[10] <= 0) {
                int next = UseSkillOrAttack();
                if (next == 8) {
                    gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                    next = Change(8);
                }
                return next;
            }
            gScriptOutput.mVar[10]--;
            return Change(-1);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    gScriptOutput.mVar[1] = 0;
    return Change(1);
}

int AI_sword_leaderguard03::State08() {
    if (Distance(gScriptInput.mSelf, gScriptOutput.mChara[1]) >= gScriptOutput.mVar[4]) {
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_sword_leaderguard03::State06() {
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
        return Change(5);
    }
    return -1;
}

int AI_sword_leaderguard03::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_sword_leaderguard03::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptOutput.mVar[1] == 0) {
        if (FindLeader()) {
            gScriptOutput.mChara[1] = gScriptCharas.mFound;
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1] = 1;
            return -1;
        }
        gScriptOutput.mVar[1] = 4;
        gScriptOutput.mChanged = 1;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 1) {
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            CharaTask* leader = gScriptOutput.mChara[1];
            Order(SCRIPT_COMMAND_GUARD_CHARA, leader, gScriptOutput.mVar[2]);
            gScriptInput.mGuardTarget = leader;
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1] = 2;
            return -1;
        }
        gScriptOutput.mVar[1] = 4;
        gScriptOutput.mChanged = 1;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 2) {
        if (CanCharaAct(gScriptOutput.mChara[1])) {
            if (CanCharaAct(gScriptInput.mTarget)) {
                if (Distance(gScriptInput.mTarget, gScriptOutput.mChara[1]) < gScriptOutput.mVar[3]) {
                    gScriptOutput.mVar[1] = 3;
                    gScriptOutput.mChanged = 1;
                    Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
                    return 5;
                }
                if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.75 * gScriptInput.mNearRange) {
                    gScriptOutput.mVar[1] = 3;
                    gScriptOutput.mChanged = 1;
                    int next = UseSkillOrAttack();
                    if (next == 8) {
                        gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
                        next = 8;
                    }
                    return next;
                }
                return -1;
            }
            return -1;
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (gScriptOutput.mVar[1] == 3) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int UseSkillOrAttack() {
    if (rand() % 99 < gScriptOutput.mVar[7]) {
        if (HasSkillInSlot(gScriptInput.mSelf, gScriptOutput.mVar[20])) {
            if (HasEnoughMp(gScriptInput.mSelf, gScriptOutput.mVar[20])) {
                Order(SCRIPT_COMMAND_USE_SKILL, gScriptOutput.mVar[20], gScriptInput.mTarget);
                gScriptOutput.mChanged = 1;
                gScriptOutput.mVar[20]++;
                if (HasSkillInSlot(gScriptInput.mSelf, gScriptOutput.mVar[20])) {
                    return 8;
                }
                gScriptOutput.mVar[20] = 0;
                return 8;
            }
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            return Change(8);
        }
        Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
        return Change(8);
    }
    Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
    return Change(8);
}

int AI_sword_pointguard01::State00() {
    gScriptOutput.mVar[2] = gScriptInput.mParam[1];
    gScriptOutput.mVar[3] = gScriptInput.mParam[2];
    gScriptOutput.mVar[4] = gScriptInput.mParam[3];
    gScriptOutput.mVar[5] = gScriptInput.mParam[4];
    gScriptOutput.mVar[6] = gScriptInput.mParam[5];
    gScriptOutput.mVar[10] = 0;
    return Change(1);
}

int AI_sword_pointguard01::State05() {
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptOutput.mVar[1] == 4) {
            int state = Combo();
            if (state == 6) {
                Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
                return Change(6);
            }
            if (state == 8) {
                return Change(8);
            }
            return -1;
        }
        if (PointDistance(gScriptOutput.mVar[6], gScriptInput.mSelf) >= gScriptOutput.mVar[4]) {
            gScriptOutput.mVar[1] = 0;
            return Change(1);
        }
        if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.5f * gScriptInput.mNearRange) {
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
            return 8;
        }
        if (gScriptOutput.mVar[10] <= 0) {
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
            return 8;
        }
        gScriptOutput.mVar[10]--;
        return Change(-1);
    }
    gScriptOutput.mVar[1] = 0;
    return Change(1);
}

int AI_sword_pointguard01::State08() {
    if (PointDistance(gScriptOutput.mVar[6], gScriptInput.mSelf) >= gScriptOutput.mVar[4]) {
        gScriptOutput.mVar[1] = 0;
        return Change(1);
    }
    int state = BattleMoveAfterWait();
    if (state == 5) {
        return Change(5);
    }
    return -1;
}

int AI_sword_pointguard01::State06() {
    int state = BattleMoveOrStop();
    if (state == 5) {
        return Change(5);
    }
    if (state == 1) {
        return Change(1);
    }
    if (gScriptInput.mTargetDistance < gScriptInput.mNearRange) {
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait());
        return Change(5);
    }
    return -1;
}

int AI_sword_pointguard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_sword_pointguard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptOutput.mVar[1] == 0) {
        gScriptOutput.mVar[1] = 1;
        return Change(-1);
    }
    if (gScriptOutput.mVar[1] == 1) {
        Order(SCRIPT_COMMAND_GUARD_POINT, gScriptOutput.mVar[6], gScriptOutput.mVar[2]);
        gScriptOutput.mChanged = 1;
        gScriptOutput.mVar[1] = 2;
        return -1;
    }
    if (gScriptOutput.mVar[1] == 2) {
        if (PointDistance(gScriptOutput.mVar[6], gScriptInput.mTarget) < gScriptOutput.mVar[3]) {
            gScriptOutput.mVar[1] = 3;
            gScriptOutput.mChanged = 1;
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return 5;
        }
        if (Distance(gScriptInput.mTarget, gScriptInput.mSelf) < 0.75 * gScriptInput.mNearRange) {
            Order(SCRIPT_COMMAND_MELEE_ATTACK, 1);
            gScriptOutput.mChanged = 1;
            gScriptOutput.mVar[1] = 3;
            gScriptOutput.mVar[10] = gScriptOutput.mVar[5];
            return 8;
        }
        return -1;
    }
    if (gScriptOutput.mVar[1] == 3) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget);
            return Change(5);
        }
        gScriptOutput.mVar[1] = 0;
        return Change(-1);
    }
    if (CanCharaAct(gScriptInput.mTarget)) {
        if (gScriptInput.mOrderDone) {
            Approach(gScriptInput.mTarget, (int)(0.8f * gScriptInput.mNearRange));
            return Change(6);
        }
        return -1;
    }
    return -1;
}

int AI_return_guard01::State00() {
    gScriptOutput.mVar[2] = (int)(1.5f * gScriptInput.mNearRange);
    return Change(1);
}

int AI_return_guard01::StateCommon() {
    if (CheckBattleMode() == 1) {
        Order(SCRIPT_COMMAND_WAIT, 0);
        return Change(1);
    }
    return -1;
}

int AI_return_guard01::State01() {
    if (CheckBattleMode() == 1) {
        return -1;
    }
    if (gScriptInput.mOrderDone) {
        if (CanCharaAct(gScriptInput.mTarget)) {
            Guard(gScriptOutput.mVar[2]);
            return Change(13);
        }
        return -1;
    }
    return -1;
}

int AI_return_guard01::State13() {
    return -1;
}

int HideOrShoot() {
    if (gScriptInput.mTargetDistance < GetWeaponRange(gScriptInput.mSelf)) {
        if (IsCharaHiding(gScriptInput.mSelf)) {
            Order(SCRIPT_COMMAND_RANGED_ATTACK, 1);
            return Change(9);
        }
        if (SelectHidePointBeside()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        if (SelectHidePoint()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        Order(SCRIPT_COMMAND_RANGED_ATTACK, 1);
        return Change(9);
    }
    if (SelectHidePointToTarget()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        return Change(4);
    }
    Approach(gScriptInput.mTarget);
    return Change(6);
}

int HideOrWait(CharaTask* chara) {
    int state;
    if (fn_8001BF44(gScriptInput.mSelf, gScriptInput.mSelf)) {
        if (SelectHidePoint()) {
            state = Change(4);
        } else if (SelectHidePointBeside()) {
            state = Change(4);
        } else {
            state = Change(1);
        }
    } else if (fn_8001BF44(gScriptInput.mSelf, chara)) {
        if (IsCharaHiding(gScriptInput.mSelf)) {
            state = Change(1);
        } else if (SelectHidePoint()) {
            state = Change(4);
        } else if (SelectHidePointBeside()) {
            state = Change(4);
        } else {
            state = Change(1);
        }
    } else {
        state = -1;
    }
    return state;
}

int UseHealCircle(int moveHp, int waitHp) {
    int state;
    int circle = CheckHealCircle(gScriptInput.mSelf);
    if (circle == 10) {
        if (gScriptInput.mHpPercent < moveHp) {
            Order(SCRIPT_COMMAND_MOVE_TO_HEAL_CIRCLE, 0);
            state = Change(10);
        } else {
            state = -1;
        }
    } else if (circle == 1) {
        if (gScriptInput.mHpPercent < waitHp) {
            Order(SCRIPT_COMMAND_WAIT, 15);
            state = Change(1);
        } else {
            state = -1;
        }
    } else {
        state = -1;
    }
    return state;
}

int HideOrCast() {
    if (gScriptInput.mTargetDistance < gScriptInput.mBattleMoveRange2) {
        if (IsCharaHiding(gScriptInput.mSelf)) {
            Order(SCRIPT_COMMAND_USE_SKILL, 0);
            return Change(9);
        }
        if (SelectHidePoint()) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            return Change(4);
        }
        Order(SCRIPT_COMMAND_USE_SKILL, 0);
        return Change(9);
    }
    if (SelectHidePointToTarget()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        return Change(4);
    }
    if (SelectHidePointBeside()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        return Change(4);
    }
    Approach(gScriptInput.mTarget);
    return Change(6);
}

int HideOrBattleMove() {
    if (gScriptInput.mTargetDistance < gScriptInput.mBattleMoveRange2) {
        if (gScriptInput.mTargetDistance >= gScriptInput.mNearRange * 2) {
            if (IsCharaHiding(gScriptInput.mSelf)) {
                return -1;
            }
            if (SelectHidePoint()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
            return -1;
        }
        if (gScriptInput.mTargetDistance >= gScriptInput.mNearRange) {
            if (SelectHidePointAway()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
            if (SelectHidePointBeside()) {
                Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
                return Change(4);
            }
            Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait() / 2);
            return Change(5);
        }
        Order(SCRIPT_COMMAND_BATTLE_MOVE, gScriptInput.mTarget, BattleMoveWait() / 2);
        return Change(5);
    }
    if (SelectHidePointToTarget()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        return Change(4);
    }
    if (SelectHidePointBeside()) {
        Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
        return Change(4);
    }
    return -1;
}

int HideOrApproach() {
    int state;
    if (gScriptInput.mTargetDistance < gScriptInput.mMiddleRange || IsCharaHiding(gScriptInput.mSelf)) {
        Approach(gScriptInput.mTarget);
        gScriptOutput.mChanged = 1;
        state = 6;
    } else {
        int found = SelectHidePointToTarget();
        if (found) {
            Order(SCRIPT_COMMAND_MOVE_TO_HIDE_POINT, gScriptInput.mHidePoint);
            gScriptOutput.mChanged = 1;
            state = 4;
        } else {
            Approach(gScriptInput.mTarget);
            gScriptOutput.mChanged = 1;
            state = 6;
        }
    }
    return state;
}
