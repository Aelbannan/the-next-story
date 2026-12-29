// Functions that the AI scripts call. The name of the file is descriptive.
#include "AI/Script/ScriptLibrary.h"

#include "AI/Script/CharaAi.h"
#include "AIManager.h"
#include "ApplySkill.h"
#include "Arms.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "Config.h"
#include "GameScene.h"
#include "GameTask.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SkillEffectManager.h"
#include "TeamAIManager.h"
#include "atn/MatrixUtil.h"
#include "db/CharaParam.h"
#include "db/EquipParam.h"
#include "db/MapTable.h"
#include "db/Skill.h"

#include <float.h>
#include <macros.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { LIST_MAX = 16 };

// The inlined functions of this file have descriptive names.

// Moves the characters of a list to its start.
inline void PackList(CharaTask** list) {
    for (int i = 0; i < LIST_MAX; i++) {
        if (list[i] == 0) {
            for (int j = i + 1; j < LIST_MAX; j++) {
                if (list[j] != 0) {
                    list[i] = list[j];
                    list[j] = 0;
                    break;
                }
            }
            if (list[i] == 0) {
                break;
            }
        }
    }
}

inline int GetRate(int kind, const CharaTask* chara) {
    int rate = -1;
    switch (kind) {
        case 0:
            rate = 100.0f * (chara->mStatus.mHP / chara->mStatus.GetMaxHP());
            break;
        case 1:
            rate = 100.0f * (chara->mStatus.mMP / chara->mStatus.mBaseParam.mMaxMP);
            break;
    }
    return rate;
}

int GetScriptGlobalFlag(int flag) {
    if (GameTask::instance_ != 0) {
        return GameTask::instance_->GetGlobalFlag(flag);
    }
    return 0;
}

void ListTeamMembers(CharaTask** list) {
    int i = 0;
    for (; i < gScriptTeam->mMemberNum && i < LIST_MAX; i++) {
        list[i] = gScriptTeam->GetMember(i);
    }
    for (; i < LIST_MAX; i++) {
        list[i] = 0;
    }
}

void ListAllies(CharaTask** list) {
    CharaTask* self = gScriptChara;
    int num = 0;
    const BattleTask::HateStruct* hate = BattleTask::instance_->mHate;
    for (int i = 0; i < BattleTask::instance_->mCharaNum; i++) {
        CharaTask* chara = hate[i].mChara;
        if (chara != 0 && chara->IsRunning() && self->IsSameSide(chara, 1)) {
            if (self->GetAIData()->mAreaID > 0 && chara->GetAIData()->mAreaID > 0 &&
                self->GetAIData()->mAreaID != chara->GetAIData()->mAreaID) {
                continue;
            }
            list[num] = chara;
            num++;
            if (num >= LIST_MAX) {
                break;
            }
        }
    }
    for (; num < LIST_MAX; num++) {
        list[num] = 0;
    }
}

void KeepActive(CharaTask** list) {
    for (int i = 0; i < LIST_MAX; i++) {
        CharaTask*& chara = list[i];
        if (chara == 0 || !chara->IsLiving()) {
            chara = 0;
        }
    }
    PackList(list);
}

void KeepLeaders(CharaTask** list) {
    for (int i = 0; i < LIST_MAX; i++) {
        bool isLeader = false;
        if (gScriptChara != 0 && !gScriptChara->GetStatus()->CheckCondition(CharaStatus::COND_HATE)) {
            const atn::SimpleArray<TeamAI>& teams = TeamAIManager::instance_->GetTeams();
            for (int j = 0; j < (int)teams.size(); j++) {
                if (list[i] == teams[j].GetLeader()) {
                    isLeader = true;
                    break;
                }
            }
        }
        if (!isLeader) {
            list[i] = 0;
        }
    }
    PackList(list);
}

void KeepByRate(int kind, int order, CharaTask** list) {
    int found = -1;
    switch (order) {
        case 0: {
            int min = 99999;
            for (int i = 0; i < LIST_MAX; i++) {
                if (list[i] != 0 && GetRate(kind, list[i]) < min) {
                    found = i;
                    min = GetRate(kind, list[i]);
                }
            }
            break;
        }
        case 1: {
            int max = 0;
            for (int i = 0; i < LIST_MAX; i++) {
                if (list[i] != 0 && GetRate(kind, list[i]) > max) {
                    found = i;
                    max = GetRate(kind, list[i]);
                }
            }
            break;
        }
    }
    if (found >= 0) {
        for (int i = 0; i < LIST_MAX; i++) {
            if (i != found) {
                list[i] = 0;
            }
        }
    }
    PackList(list);
}

int GetTotalHpRate(CharaTask** list) {
    float hp = 0.0f;
    float max = 0.0f;
    for (int i = 0; i < LIST_MAX; i++) {
        if (list[i] != 0) {
            hp += list[i]->GetStatus()->mHP;
            max += list[i]->GetStatus()->GetMaxHP();
        }
    }
    if (fabsf(max) < FLT_EPSILON) {
        return 0;
    }
    return 100.0f * (hp / max);
}

float GetCharaDistance(const CharaTask* a, const CharaTask* b) {
    float distance = 0.0f;
    if (a != 0 && b != 0) {
        distance = (a->GetPosition() - b->GetPosition()).GetLength();
    }
    return distance;
}

float GetPointDistance(int point, const CharaTask* chara) {
    float distance = 0.0f;
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    const gs::WarpPoint* warpPoint = scene != 0 ? scene->FindPoint(point) : 0;
    if (warpPoint != 0 && chara != 0) {
        distance = (chara->GetPosition() - warpPoint->mPosition).GetLength();
    }
    return distance;
}

CharaTask* GetNpcByNo(int no) {
    CharaTask* chara = 0;
    if (NpcManager::instance_ != 0) {
        chara = NpcManager::instance_->FindByScriptId(no);
    }
    return chara;
}

void StartScriptAction(int command, ScriptArg a, ScriptArg b, ScriptArg c, ScriptArg d) {
    CharaTask* self = gScriptChara;
    CharaAIData* data = self->GetAIData();
    float distance = -1.0f;  // its constant stands at 0x8088076C, before those of the first command
    switch (command) {
        case SCRIPT_COMMAND_WAIT: {
            int time = a.GetInt();
            if (self->IsFriend()) {
                time = MAX(time + GetSlowTimeFriend(self), 0);
            } else if (self->IsEnemy()) {
                time = MAX(time + GetSlowTimeEnemy(self), 0);
            }
            const CharaStatus* status = self->GetStatus();
            if (status->IsJobMagic() || status->IsJobHeal() || status->IsJobHealSecond()) {
                time += status->IsHateGathered() ? 60 : 0;
            }
            if (status->FindBuffSP(db::wp::SP_TYPE_MORALE_DOWN) != 0) {
                time = MAX((int)(1.5f * time), 60);
            }
            data->StartWait(self, time);
            break;
        }
        case SCRIPT_COMMAND_MOVE_TO_MOVE_POINT:
            data->StartMoveToMovePoint(self, a.GetInt());
            break;
        case SCRIPT_COMMAND_MOVE_TO_HIDE_POINT:
            data->StartMoveToHidePoint(self, a.GetInt());
            break;
        case SCRIPT_COMMAND_MOVE_TO_CHARA:
            data->StartMoveToChara(self, a.GetChara(), b.GetFloat());
            break;
        case SCRIPT_COMMAND_BATTLE_MOVE: {
            CharaTask* target = a.GetChara();
            int time = b.GetInt();
            if (target != 0 && target->mSurrounded) {
                time = time * Config::instance_->GetSurround().battleWaitRatio;
            }
            if (self->IsFriend()) {
                time = MAX(time + GetSlowTimeFriend(self), 0);
            } else if (self->IsEnemy()) {
                time = MAX(time + GetSlowTimeEnemy(self), 30);
            }
            if (self->GetStatus()->FindBuffSP(db::wp::SP_TYPE_MORALE_DOWN) != 0) {
                time = MAX((int)(1.5f * time), 60);
            }
            data->StartBattleMove(self, time);
            break;
        }
        case SCRIPT_COMMAND_MELEE_ATTACK:
            data->StartMeleeAttack(self);
            break;
        case SCRIPT_COMMAND_RANGED_ATTACK:
            data->StartRangedAttack(self, a.GetInt());
            break;
        case SCRIPT_COMMAND_USE_SKILL:
            data->StartUseSkillPack(self, a.GetInt(), b.GetChara());
            break;
        case SCRIPT_COMMAND_GUARD_POINT:
            data->StartGuardPoint(self, a.GetInt(), b.GetFloat());
            break;
        case SCRIPT_COMMAND_GUARD_CHARA:
            data->StartGuardChara(self, a.GetChara(), b.GetFloat());
            break;
        case SCRIPT_COMMAND_GUARD_HEAL_CIRCLE:
            data->StartGuardHealCircle(self);
            break;
        case SCRIPT_COMMAND_DIVE:
            data->StartDive(self);
            break;
        case SCRIPT_COMMAND_WARP:
            data->StartWarp(self, a.GetInt());
            break;
        case SCRIPT_COMMAND_MOVE_TO_WARP_POINT:
            data->StartMoveToWarpPoint(self, a.GetInt(), b.GetFloat());
            break;
        case SCRIPT_COMMAND_TRACK_CHARA:
            data->StartTrackChara(self, a.GetChara(), b.GetFloat());
            break;
        case SCRIPT_COMMAND_MOVE_TO_HEAL_CIRCLE:
            data->StartMoveToHealCircle(self);
            break;
        case SCRIPT_COMMAND_MOVE_TO_BASE_AREA:
            data->StartMoveToBaseArea(self);
            break;
        case SCRIPT_COMMAND_GUARD_STANCE:
            data->StartGuardStance(self, BattleTask::instance_->GetHelpTarget(self), a.GetFloat());
            break;
        case SCRIPT_COMMAND_MOTION:
            data->StartMotion(self, db::GetMotionIdFromMotionName(a.GetText()), b.GetInt());
            break;
        case SCRIPT_COMMAND_MOTION_2: {
            int motion0 = db::GetMotionIdFromMotionName(a.GetText());
            int motion1 = db::GetMotionIdFromMotionName(b.GetText());
            data->StartMotion(self, motion0, motion1, c.GetInt());
            break;
        }
        case SCRIPT_COMMAND_MOTION_3: {
            int motion0 = db::GetMotionIdFromMotionName(a.GetText());
            int motion1 = db::GetMotionIdFromMotionName(b.GetText());
            int motion2 = db::GetMotionIdFromMotionName(c.GetText());
            data->StartMotion(self, motion0, motion1, motion2, d.GetInt());
            break;
        }
        case SCRIPT_COMMAND_MOVE_TO_CHARA_ROT:
            distance = b.GetFloat();
            data->StartMoveToCharaRot(self, a.GetChara(), distance, atn::math::DegreeToRadian(c.GetFloat()));
            break;
        case SCRIPT_COMMAND_RETURN_TO_SET_POINT:
            data->StartReturnToSetPoint(self, a.GetFloat());
            break;
    }
}

int GetScriptMoveSpeed() { return 100.0f * gScriptChara->GetMoveSpeed(); }

void SetScriptMoveSpeed(int speed) { gScriptChara->SetMoveSpeed(speed / 100.0f); }

void PlayScriptMotion(const char* name, const CharaTask* chara) {
    if (chara != 0) {
        const atn::Matrix3x4* matrix = chara->GetModel()->GetNodeMatrix("neck");
        gScriptChara->StartOneMotionTarget(db::GetMotionIdFromMotionName(name), matrix, 0);
    } else {
        gScriptChara->StartOneMotion(db::GetMotionIdFromMotionName(name), 0, 0, -1.0f, -1.0f);
    }
}

int FindNearMovePoint(const atn::Vector3* position, int areaId) {
    return GameTask::instance_->GetCurrentScene()->FindMovePoint(*position, 0, areaId, 0, -1.0f, 1);
}

int FindHidePointForScript(const CharaTask* chara) {
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    int edgeSide = 0;
    return AIManager::instance_->FindHidePoint(&position, &edgeSide, chara, atn::constant::VEC3_ZERO, 180.0f, 0);
}

int FindHidePointToTarget(const CharaTask* chara) {
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    int edgeSide = 0;
    atn::Vector3 target = chara->mAIData.mTarget != 0 ? chara->mAIData.mTarget->GetPosition() : chara->GetPosition();
    atn::Vector3 direction = target - chara->GetPosition();
    if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
        direction.Normalize();
    }
    return AIManager::instance_->FindHidePoint(&position, &edgeSide, chara, direction, 30.0f, 0);
}

int FindHidePointBeside(const CharaTask* chara) {
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    int edgeSide = 0;
    atn::Vector3 target = chara->mAIData.mTarget != 0 ? chara->mAIData.mTarget->GetPosition() : chara->GetPosition();
    atn::Vector3 direction = target - chara->GetPosition();
    if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
        direction.Normalize();
    }
    atn::Vector3 side = atn::Vector3(0.0f, 1.0f, 0.0f).Cross(direction);
    float sign = 2.0f * (rand() % 2) - 1.0f;
    atn::Vector3 sideDirection;
    sideDirection = side * 2.0f * sign + direction;
    int point = AIManager::instance_->FindHidePoint(&position, &edgeSide, chara, sideDirection, 30.0f, 0);
    if (point == 0) {
        sideDirection = side * 2.0f * -sign + direction;
        point = AIManager::instance_->FindHidePoint(&position, &edgeSide, chara, sideDirection, 30.0f, 0);
    }
    return point;
}

int FindHidePointAway(const CharaTask* chara) {
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    int edgeSide = 0;
    atn::Vector3 target = chara->mAIData.mTarget != 0 ? chara->mAIData.mTarget->GetPosition() : chara->GetPosition();
    atn::Vector3 direction = target - chara->GetPosition();
    if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
        direction.Normalize();
    }
    return AIManager::instance_->FindHidePoint(&position, &edgeSide, chara, -direction, 60.0f, 0);
}

int FindMovePointForScript(const CharaTask* chara, int point, float angle, float minLength, int minWeight,
                           float maxLength, int flag) {
    if (angle < 0.0f) {
        angle = 360.0f;
    }
    return AIManager::instance_->FindMovePointInDirection(chara, angle, minLength, maxLength, minWeight, flag);
}

int CheckScriptFlag(const CharaTask* chara, int bit) {
    int result = 0;
    if (chara != 0 && bit >= 0) {
        unsigned int mask = 1 << bit;
        result = (chara->mAIData.mActionFlag & mask) == mask;
    }
    return result;
}

void SetScriptFlag(CharaTask* chara, int bit) {
    if (chara != 0 && bit >= 0) {
        chara->GetAIData()->mActionFlag |= 1 << bit;
    }
}

int IsInSlotRange(const CharaTask* chara, int slot, const CharaTask* target) {
    int result = 1;
    if (chara != 0 && target != 0 && slot < 4) {
        float distance = (target->GetPosition() - chara->GetPosition()).GetLength();
        const SkillPack& pack = chara->mStatus.mSkillPacks[slot];
        for (int i = 0; i < 2; i++) {
            int id = pack.mSkillIds[i];
            if (id > 0) {
                const db::Skill* skill = db::GetSkill(id);
                if (skill != 0) {
                    float range = skill->mType == db::Skill::TYPE_ATTACK
                                  ? skill->mEffect.mRange + chara->mStatus.mBaseParam.mRange
                                                    : skill->mEffect.mDistance;
                    if (distance >= 0.9f * range) {
                        result = 0;
                        break;
                    }
                }
            }
        }
    }
    return result;
}

int HasEnoughMp(const CharaTask* chara, int slot) {
    int result = 0;
    if (chara != 0 && slot < 4) {
        result = HasEnoughMp(chara, &chara->mStatus.mSkillPacks[slot]);
    }
    return result;
}

int IsCharaInSkillEffect(const CharaTask* chara, int slot) {
    int result = 0;
    if (chara != 0) {
        result = chara->IsInSkillEffect(slot);
    }
    return result;
}

int HasSkillInSlot(const CharaTask* chara, int slot) {
    int result = 0;
    if (chara != 0 && slot < 4) {
        int id = chara->mStatus.mSkillPacks[slot].mSkillIds[0];
        if (id > 0 && db::GetSkill(id) != 0) {
            result = 1;
        }
    }
    return result;
}

float GetWeaponRange(const CharaTask* chara) {
    float result = 0.0f;
    if (chara != 0 && chara->HasMainArms()) {
        const db::AITable* aiTable = chara->mAITable;
        if (aiTable != 0) {
            switch (chara->GetMainArms()->GetParam()->mCategory) {
                case ArmsParam::CATEGORY_SWORD:
                    result = aiTable->mBattleMoveRange;
                    break;
                case ArmsParam::CATEGORY_CROSSBOW:
                    result = aiTable->mBattleMoveRange1;
                    break;
                case ArmsParam::CATEGORY_MAGIC:
                    result = aiTable->mBattleMoveRange2;
                    break;
            }
            if (chara->IsFriend() && GameTask::instance_ != 0 &&
                GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_GATHERING_FAR) > 0) {
                if (chara->GetParam() != 0 && (chara->GetParam()->mJob == CharaParam::JOB_ARCHER ||
                                               chara->GetParam()->mJob == CharaParam::JOB_MAGIC)) {
                    result *= 3.0f;
                }
            }
        }
    }
    return result;
}

int CanCharaAct(const CharaTask* chara) {
    int result = 0;
    if (chara != 0) {
        result = chara->IsLiving();
    }
    return result;
}

int IsNotFrozen(const CharaTask* chara) {
    int result = 0;
    if (chara != 0) {
        result = !chara->IsFreezeTask();
    }
    return result;
}

int IsCharaHiding(const CharaTask* chara) {
    int result = 0;
    if (chara != 0) {
        result = chara->GetHide();
    }
    if (chara->GetCharaId() == db::CHARA_ID_KANAN_BALL_DRESS) {
        result = 1;
    }
    return result;
}

int GetCharaHpRate(const CharaTask* chara) {
    int result = 0;
    if (chara != 0 && chara->mStatus.GetMaxHP() > 0) {
        result = 100.0f * (chara->mStatus.mHP / chara->mStatus.GetMaxHP());
    }
    return result;
}

int fn_8001BF44(const CharaTask* chara, const CharaTask* other) { return 0; }

int IsCharaOutOfAiArea(const CharaTask* chara) { return AIManager::instance_->IsOutOfAiArea(chara); }

int IsCharaOutOfRecoverCircles(const CharaTask* chara) { return AIManager::instance_->IsOutOfRecoverCircles(chara); }

int CountCharaRecoverCircles(const CharaTask* chara) {
    int num = 0;
    for (unsigned int i = 0; i < 32; i++) {
        SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
        if (effect != 0 && effect->IsActive() && IsRecoverCircle(effect->mSkill) && effect->IsTarget(chara)) {
            num++;
        }
    }
    return num;
}

int IsHoldingBack(const CharaTask* chara) {
    int result = 0;
    if (chara != 0) {
        result = chara->mAIData.mHoldBack;
    }
    return result;
}

int IsPlayerAttractHate(const CharaTask* chara) {
    int result = 0;
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player != 0) {
        result = player->GetAttractHate();
    }
    return result;
}

void SetDebugText(CharaTask* chara, const char* text) {
    if (chara != 0 && text != 0) {
        strncpy(chara->GetAIData()->mComment, text, sizeof(chara->mAIData.mComment));
    }
}

void InitScriptState() {
    ScriptInput* input = GetScriptInput();
    ScriptOutput* output = GetScriptOutput();
    output->mChanged = 0;
    output->mState = input->mState;
    output->mHidePoint = input->mHidePoint;
    output->mArmsNo = input->mArmsNo;
    output->mBattleMode = input->mBattleMode;
    // The limits are unsigned, which keeps the loops from being unrolled completely;
    // that they are the sizes of the arrays is inferred.
    for (int i = 0; i < sizeof(output->mVar) / sizeof(output->mVar[0]); i++) {
        output->mVar[i] = input->mVar[i];
    }
    for (int i = 0; i < sizeof(output->mGlobalVar) / sizeof(output->mGlobalVar[0]); i++) {
        output->mGlobalVar[i] = input->mGlobalVar[i];
    }
    for (int i = 0; i < sizeof(output->mChara) / sizeof(output->mChara[0]); i++) {
        output->mChara[i] = input->mChara[i];
    }
    ScriptCharas* charas = GetScriptCharas();
    CharaTask* player = 0;
    if (PlayerManager::instance_ != 0) {
        player = PlayerManager::instance_->GetCharaTop();
    }
    charas->mPlayer = player;
    charas->mFound = 0;
}

void CreateScriptLibrary() { CreateScripts(); }

void DeleteScriptLibrary() { DeleteScripts(); }

void fn_8001C1BC() {}

void RunScript(const char* name) {
    InitScriptState();
    AI::Script::CharaAi* ai = FindScript(name);
    if (ai != 0) {
        ScriptInput* input = GetScriptInput();
        ScriptOutput* output = GetScriptOutput();
        if (input->mState != 0) {
            int state = RunScriptState(ai, 14);
            if (state >= 0) {
                input->mState = state;
                output->mState = state;
            }
        }
        int state = RunScriptState(ai, input->mState);
        if (state >= 0) {
            output->mState = state;
        }
    }
}
