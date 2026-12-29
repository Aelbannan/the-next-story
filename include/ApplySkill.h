#pragma once
#ifndef APPLYSKILL_H
#define APPLYSKILL_H

#include "AttackInfo.h"
#include "atn/Vector3.h"

class CharaStatus;
class CharaTask;
struct SkillPack;

namespace db {
struct Item;
struct Skill;
struct SkillBase;
}  // namespace db

namespace Battle {

// Factors for what a skill does, sizeof 0x18. The type name and that of gNullFactor are in LastWorld_tools.rso, the
// member names are descriptive.
struct ApplyFactor {
    ApplyFactor()
        : mComboCount(1), mAttackPowerRate(1.0f), mUnk08(1.0f), mExtraDamage(0), mDamageRate(1.0f), mIsBoss(0) {}

    int mComboCount;         // +0x00, number of hits: each one after the first makes the skill stronger
    float mAttackPowerRate;  // +0x04, 80 % of the damage depend on it
    float mUnk08;            // +0x08, never read
    int mExtraDamage;        // +0x0C, added to the damage, in tenths; GLOBAL_FLAG_ARROW_DAMAGE for db::SKILL_ID_ARROW
    float mDamageRate;       // +0x10, factor for the whole damage
    int mIsBoss;             // +0x14, 1: SP_TYPE_IGNORE_DEF of the weapon has no effect
};

extern ApplyFactor gNullFactor;  // 0x807C6B90: the values without a factor

}  // namespace Battle

// Parameter of EVENT_ITEM_APPLIED and EVENT_SKILL_APPLIED of the EventHookList, which follow each use on a character.
// sizeof 0x18. The name is descriptive.
struct ApplySkillEvent {
    CharaTask* mAttacker;    // +0x00
    CharaTask* mTarget;      // +0x04
    int mSkill;              // +0x08, id of the skill or of the item
    unsigned int mFlags;     // +0x0C
    int mDefeated;           // +0x10, Battle::ApplyResult::mDefeated
    float mAttackPowerRate;  // +0x14, Battle::ApplyFactor::mAttackPowerRate, not set for an item
};

// The parameter flags is the same everywhere: AttackInfo::FLAG_.
namespace Battle {

// The two names are in LastWorld_tools.rso.
// Does what a skill does to a character and returns ApplyResult::mKind. The target of a skill that restores something
// is a character as well. Without an attacker the values of an empty CharaStatus are used. 0x8003EA3C.
int ApplySkillChara(ApplyResult* result, const db::Skill* skill, CharaTask* attacker, CharaTask* target,
                    unsigned int flags, ApplyFactor& factor, const atn::Vector3* position,
                    const atn::Vector3* rotation);
// The same for a skill that explodes at a position. 0x8003F030.
int ApplySkillGround(ApplyResult* result, const db::Skill* skill, CharaTask* attacker, atn::Vector3 position,
                     const atn::Vector3& rotation, unsigned int flags);

}  // namespace Battle

// The same for an item.
int ApplyItem(Battle::ApplyResult* result, const db::Item* item, CharaTask* attacker, CharaTask* target,
              unsigned int flags);  // 0x8003F1E4, name descriptive
// 0x8003F440, name descriptive: has the character enough MP for the skills
bool HasEnoughMp(const CharaTask* chara, const SkillPack* pack);
// Damage without the change of the target.
int CalcDamage(const db::SkillBase* skill, CharaStatus* attacker, CharaStatus* target, unsigned int flags,
               const Battle::ApplyFactor* option);  // 0x8003F538, name descriptive

// Seven values, one for every attribute: what the weapon adds to those of a skill.
void AddWeaponAttributes(float* values, CharaStatus* attacker, unsigned int flags);  // 0x80040434, name descriptive
// Product with the resistance of the target that is the furthest from 0. With damageOnly 0 for a resistance.
// 0x80040588, name descriptive
float GetStrongestResistance(const float* values, const CharaStatus* target, int damageOnly);
// Index of the attribute that the hit shows: the one that the target is weak against, else that of the flags, or -1.
// 0x80040664, name descriptive
int FindAttackAttribute(const db::SkillBase* skill, CharaStatus* attacker, const CharaStatus* target,
                        unsigned int flags);
// The same only for a weakness of the target, otherwise -1.
// 0x800407F4, name descriptive
int FindWeaknessAttribute(const db::SkillBase* skill, CharaStatus* attacker, const CharaStatus* target,
                          unsigned int flags);
// Does the target absorb the skill?
// 0x80040994, name descriptive
bool IsAbsorbed(const db::SkillBase* skill, CharaStatus* attacker, const CharaStatus* target, unsigned int flags);

int ApplySkill(Battle::ApplyResult* result, const db::SkillBase* skill, CharaStatus* attacker, CharaStatus* target,
               unsigned int flags, const Battle::ApplyFactor* option);  // 0x80040B40, name descriptive
int ApplySkillMain(Battle::ApplyResult* result, const db::SkillBase* skill, CharaStatus* attacker, CharaStatus* target,
                   unsigned int flags, const Battle::ApplyFactor* option);  // 0x80040B44, name descriptive

// Bonus of an attack. Names descriptive, after what BattleCharaTask::StartSkill and CharaTask::Damaged do with it.
enum {
    ATTACK_BONUS_NONE = 0,
    ATTACK_BONUS_STRONG = 1,         // CharaTask::mIsStrongAttack; from behind, or with a weapon for the distance
    ATTACK_BONUS_MULTI = 2,          // CharaTask::StartMultiAttack; from the front
    ATTACK_BONUS_GUARD_COUNTER = 3,  // AttackInfo::FLAG_GUARD_COUNTER
    ATTACK_BONUS_SIDE_WALL = 4,      // CharaTask::StartSideWallAttack; there is a wall behind the target
    ATTACK_BONUS_SWAP = 5            // CharaTask::StartSwapAttack; needs CharaTask::CanSwap of the target
};

// The result is an ATTACK_BONUS_. kind 0 is an attack and 1 a counter-attack; 2 and 3 are never used.
// 0x800413EC, name descriptive: of a player character
int GetPlayerAttackBonus(int kind, const CharaTask* attacker, const CharaTask* target);
// 0x800417E8, name descriptive: of the others
int GetEnemyAttackBonus(int kind, const CharaTask* attacker, const CharaTask* target);
int GetAttackBonus(int kind, const CharaTask* attacker, const CharaTask* target);  // 0x80041A28, name descriptive

#endif  // APPLYSKILL_H
