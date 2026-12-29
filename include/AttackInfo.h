#pragma once
#ifndef ATTACKINFO_H
#define ATTACKINFO_H

#include "atn/Vector3.h"

class CharaTask;

namespace db {
struct Skill;
}

namespace Battle {

// A damage or a recovery, shown by BattleTask::PopupDamage, sizeof 0x20. AttackInfo has one, which its constructor sets
// before 0x800E2A24 clears the whole object (0x804F2B8C). The type name is in LastWorld_tools.rso
// (ApplySkillChara__6BattleFPQ26Battle11ApplyResult...), the member names are descriptive.
struct ApplyResult {
    // Values of mKind. Names descriptive, from ApplySkillMain and the functions Damaged of the enemies. 2 is not used.
    enum {
        KIND_NONE = 0,
        KIND_HIT = 1,
        KIND_BLOCKED = 3,           // no effect at all
        KIND_RESISTED = 4,          // the attribute of the skill does less
        KIND_STRONGLY_RESISTED = 5
    };
    ApplyResult()
        : mKind(KIND_NONE), mAmount(0), mUnk08(0), mLevelChange(0), mComboCount(0), mElement(-1), mDefeated(0),
          mGuardBroken(0), mWeaponSPUsedUp(0), mNoDamageCleared(0) {
        mWeaknessAttribute = -1;
    }

    // Does the kind change the HP?
    bool IsDamage() const { return mKind == KIND_HIT || mKind == KIND_RESISTED || mKind == KIND_STRONGLY_RESISTED; }

    // Inlined in 0x800E2A24; the name is descriptive.
    void Clear() {
        mKind = KIND_NONE;
        mAmount = 0;
        mUnk08 = 0;
        mLevelChange = 0;
        mComboCount = 0;
        mElement = -1;
        mDefeated = 0;
        mGuardBroken = 0;
        mWeaponSPUsedUp = 0;
        mNoDamageCleared = 0;
        mWeaknessAttribute = -1;
    }

    int mKind;                    // +0x00
    int mAmount;                  // +0x04, negative for a recovery
    int mUnk08;                   // +0x08, always 0; another value would show the popup of the hit
    int mLevelChange;             // +0x0C
    int mComboCount;              // +0x10, a copy of CharaTask::mComboCount in one place
    int mElement;                 // +0x14, db::SkillBase::ELEMENT_ of the hit, initially -1
    int mWeaknessAttribute;       // +0x18, ELEMENT_ of the hit that the target is weak against, -1 for none
    unsigned int mDefeated : 1;   // +0x1C, tested by CharaTask::ApplyDamage, StartHitReaction and Em314Ivy::DamagedSub
    unsigned int mGuardBroken : 1;  // the hit broke the guard; this and the next two are tested by 0x80151448
    unsigned int mWeaponSPUsedUp : 1;  // the last weapon SP of the attacker was used
    unsigned int mNoDamageCleared : 1;  // FLAG_NO_DAMAGE was taken away from the hit
    unsigned int mUnk1C_0F : 28;  // never used
};

}  // namespace Battle

// One hit, passed to CharaTask::Damaged and DamagedSub. sizeof 0x98.
// The type name is in LastWorld_tools.rso (DamagedSub__9CharaTaskFR10AttackInfo); the member names are not.
struct AttackInfo {
    // Bits of mFlags, mIgnoreFlags and mResultFlags and of the parameter "flags" of the functions of ApplySkill.cpp.
    // Names descriptive from the damage formula and from the places that set them.
    enum {
        FLAG_HIDDEN = 0x1,                  // the target hides behind something
        FLAG_BARRIER_BROKEN = 0x2,          // the hit has ended the barrier of the target
        FLAG_STRONG_ATTRIBUTE = 0x4,        // with a weapon attribute: 1.2 times the damage in place of 1.1
        FLAG_GUARDED = 0x8,
        FLAG_BACK = 0x10,                   // from behind
        FLAG_AVOIDED = 0x20,                // no damage and no condition
        FLAG_SURROUNDED = 0x40,
        FLAG_CRITICAL = 0x80,
        FLAG_PROTECTED = 0x100,             // a skill or a barrier protects the target
        FLAG_STOLEN = 0x200,                // the hit has stolen an item
        FLAG_DIVING = 0x400,                // the target dives
        FLAG_NO_DEFENSE = 0x800,            // the defense does not count
        FLAG_UNAWARE = 0x1000,              // the target has not noticed the attacker
        FLAG_GUARD_COUNTER = 0x2000,        // guarded at the right moment: no damage and a counter
        FLAG_COUNTER_HIT = 0x4000,          // CharaTask::mIsGuardCounter of the attacker; for the popup
        FLAG_NO_DAMAGE = 0x8000,
        FLAG_FORCE = 0x10000,               // CharaParamBase::FLAG_NO_..._DAMAGE do not count
        FLAG_DAMAGE_UP = 0x20000,           // 1.5 times the damage, CharaTask::mCircleDamageUp
        FLAG_POPUP_ON_SCREEN = 0x40000,     // the text of the hit does not leave the screen
        FLAG_MAGIC_GUARD = 0x80000,         // guard against magic, with another rate
        FLAG_NO_ATTRIBUTE = 0x100000,
        FLAG_GUARD_BREAK = 0x200000,        // the hit has ended the guard (COND_GUARD_BREAK)
        FLAG_IGNORE_GUARD = 0x400000,
        FLAG_ATTRIBUTE_FIRE = 0x800000,     // the weapon has this attribute (mAttributes[0]); [1], [4], [3] below
        FLAG_ATTRIBUTE_ICE = 0x1000000,
        FLAG_WEAPON_SP = 0x2000000,         // a special property of the weapon was used
        FLAG_ATTRIBUTE_HOLY = 0x4000000,
        FLAG_ATTRIBUTE_FOREST = 0x8000000,
        FLAG_REMOTE = 0x10000000,           // the hit comes from another console
        FLAG_NO_EFFECT = 0x20000000,        // BattleTask::PlayExplosion plays no effect
        FLAG_SHIELD = 0x40000000,           // the shield of the target has taken the hit
        FLAG_HEAD_SHOT = 0x80000000         // Config::PlayerConfig::mHeadShootDamage
    };

    // Values of mKind, names descriptive from the four functions of BattleTask that fill the object.
    enum {
        KIND_ATTACK = 0,     // 0x800FC410
        KIND_BULLET = 1,     // 0x800FDB20
        KIND_EXPLOSION = 2,  // 0x800FCD24
        KIND_EFFECT = 3,     // 0x800FD658, also the damage of a dead character
        KIND_NONE = 4
    };

    // Values of mEffectKind, names descriptive from CharaTask::ApplyDamage and the effects of a hit in BattleTask.
    enum {
        EFFECT_KIND_HIT = 0,
        EFFECT_KIND_GUARDED = 1,
        EFFECT_KIND_AVOIDED = 2,
        EFFECT_KIND_NONE = 3
    };

    AttackInfo() { Clear(); }  // inlined in MP::OnEnemyHit

    // 0x800E2A24, name descriptive: sets the initial values; also used on an object that exists already (0x800FABE0)
    void Clear();

    CharaTask* mAttacker;       // +0x00, 0 if nobody attacked
    CharaTask* mTarget;         // +0x04, the character that is hit (BattleTask::ApplyHit)
    const db::Skill* mSkill;    // +0x08
    unsigned int mFlags;        // +0x0C, bit flags
    atn::Vector3 mForce;        // +0x10, set in 59 places
    atn::Vector3 mHitPosition;  // +0x1C, place of the hit
    atn::Vector3 mDirection;    // +0x28, direction: BattleCharaTask::DamagedSub scales it for the knock-back
    int mHitId;                 // +0x34, goes to CharaTask::DamageInfo +0x00 (CharaTask::StartHitReaction)
    int mTime;                  // +0x38, goes to CharaTask::DamageInfo +0x04
    int mArmsCategory;          // +0x3C, initially 3
    int mDamageSphereNo;        // +0x40, initially -1
    int mKind;                  // +0x44, initially 4
    int mIsGuarded;             // +0x48, the target has guarded the hit
    int mIsDamagePopupShown;    // +0x4C, initially 1
    unsigned int mIgnoreFlags;  // +0x50, bit flags; 0x40 is tested by CharaTask::ApplyDamage
    int mDamageMotion;          // +0x54, initially -1
    int mKnockdownMotion;       // +0x58, initially -1
    float mAttackPowerRate;     // +0x5C
    float mUnk60;               // +0x60, always 1, copied to ApplyFactor::mUnk08, which is never read
    Battle::ApplyResult mResult;     // +0x64
    int mEffectKind;            // +0x84, initially 3
    int mHitEffectType;         // +0x88, initially 2; often a copy of db::Skill +0xC4
    int mIsHateAdded;           // +0x8C, the hate of the hit is already counted
    int mIsPopupShown;          // +0x90, 0 or 1 where it is set
    unsigned int mResultFlags;  // +0x94, bit flags
};

#endif  // ATTACKINFO_H
