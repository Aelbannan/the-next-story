// What a skill or an item does to a character. The name of the file is descriptive; in the order of the files it is
// between AI/ and AreaEffConfig.cpp.
#include "ApplySkill.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Arms.h"
#include "BattleTask.h"
#include "CharaStatus.h"
#include "CharaTask.h"
#include "Config.h"
#include "EventHookList.h"
#include "GameCamera.h"
#include "GameTask.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MemoryTag.h"
#include "SkillEffectManager.h"
#include "BattleEffSe.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "boost/function.hpp"
#include "db/CharaParam.h"
#include "db/Growth.h"
#include "db/Item.h"
#include "db/Skill.h"

Battle::ApplyFactor Battle::gNullFactor;

static CharaStatus* sEmptyStatus;

// Used where there is no attacker. The name is descriptive.
static CharaStatus* GetEmptyStatus() {
    if (sEmptyStatus == 0) {
        sEmptyStatus = new (MEMORY_TAG_3, "", "", 0) CharaStatus;
    }
    return sEmptyStatus;
}

// 0x8003EA3C
int Battle::ApplySkillChara(ApplyResult* result, const db::Skill* skill, CharaTask* attacker, CharaTask* target,
                            unsigned int flags, ApplyFactor& factor, const atn::Vector3* position,
                            const atn::Vector3* rotation) {
    if (attacker != 0 && (flags & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED) {
        attacker->GetStatus()->RemoveWeaponSP(db::wp::SP_TYPE_PERFECT_GUARD, db::wp::SP_COND_GUARD);
        attacker->GetStatus()->RemoveWeaponSP(db::wp::SP_TYPE_HP_REC, db::wp::SP_COND_GUARD);
        if (attacker->GetStatus()->GetWeaponSPNum(-1, -1) <= 0) {
            flags &= ~AttackInfo::FLAG_WEAPON_SP;
            result->mWeaponSPUsedUp = 1;
        }
        if ((flags & AttackInfo::FLAG_NO_DAMAGE) == AttackInfo::FLAG_NO_DAMAGE) {
            flags &= ~AttackInfo::FLAG_NO_DAMAGE;
            result->mNoDamageCleared = 1;
        }
    }
    if (attacker != 0) {
        ApplySkill(result, skill, attacker->GetStatus(), target->GetStatus(), flags, &factor);
    } else {
        ApplySkill(result, skill, GetEmptyStatus(), target->GetStatus(), flags, &factor);
    }
    if (skill != 0 && result != 0 && result->IsDamage()) {
        if (BattleEffSe::GetLoopEfp(skill->mEffectId)) {
            atn::Vector3 effectPosition = position != 0 ? *position : target->GetPosition();
            atn::Vector3 effectRotation = rotation != 0 ? *rotation : target->GetRotation();
            float scale = attacker != 0 ? attacker->GetSkillScale() : 1.0f;
            SkillEffectManager::instance_->Play(skill, attacker, target, effectPosition, effectRotation, scale,
                                                0);
        }
        if (attacker != 0 && result->mAmount < 0) {
            attacker->GetStatus()->RemoveWeaponSP(db::wp::SP_TYPE_HP_REC, db::wp::SP_COND_GUARD);
            if (attacker->GetStatus()->GetWeaponSPNum(-1, -1) <= 0) {
                flags &= ~AttackInfo::FLAG_WEAPON_SP;
                result->mWeaponSPUsedUp = 1;
            }
        }
        if (attacker != 0 && target != 0 && IsDirectAttack(skill)) {
            CharaStatus* status = attacker->GetStatus();
            CharaStatus* targetStatus = target->GetStatus();
            if (status->FindWeaponSP(db::wp::SP_TYPE_MORALE_DOWN) != 0) {
                const db::wp::SP* sp = status->FindWeaponSP(db::wp::SP_TYPE_MORALE_DOWN);
                db::wp::BuffSP buff(sp, (unsigned int)attacker->GetMainArms(), attacker, 900, 0);
                targetStatus->AddBuffSP(buff, 1);
            }
            if (status->FindWeaponSP(db::wp::SP_TYPE_ENEMY_DEF) != 0) {
                const db::wp::SP* sp = status->FindWeaponSP(db::wp::SP_TYPE_ENEMY_DEF);
                db::wp::BuffSP buff(sp, (unsigned int)attacker->GetMainArms(), attacker, 900, 0);
                targetStatus->AddBuffSP(buff, 1);
            }
            if (status->FindWeaponSP(db::wp::SP_TYPE_ENEMY_MDEF) != 0) {
                const db::wp::SP* sp = status->FindWeaponSP(db::wp::SP_TYPE_ENEMY_MDEF);
                db::wp::BuffSP buff(sp, (unsigned int)attacker->GetMainArms(), attacker, 900, 0);
                targetStatus->AddBuffSP(buff, 1);
            }
            if (status->FindWeaponSP(db::wp::SP_TYPE_POWUP) != 0) {
                const db::wp::SP* sp = status->FindWeaponSP(db::wp::SP_TYPE_POWUP);
                db::wp::BuffSP buff(sp, (unsigned int)attacker->GetMainArms(), attacker, 300, 0);
                targetStatus->AddBuffSP(buff, 0);
            }
            if (status->FindWeaponSP(db::wp::SP_TYPE_GOLD) != 0) {
                const db::wp::SP* sp = status->FindWeaponSP(db::wp::SP_TYPE_GOLD);
                float money = (float)result->mAmount * sp->mValue / 100.0f;
                Inventory::instance_->SetMoney(money + Inventory::instance_->mMoney);
            }
        }
    }
    ApplySkillEvent event;
    event.mSkill = skill->mId;
    event.mFlags = flags;
    event.mAttacker = attacker;
    event.mTarget = target;
    event.mAttackPowerRate = factor.mAttackPowerRate;
    event.mDefeated = result->mDefeated;
    EventHookList::GetInstance()->Call(EventHookList::EVENT_SKILL_APPLIED, attacker, &event);
    return result->mKind;
}

// 0x8003F030
int Battle::ApplySkillGround(ApplyResult* result, const db::Skill* skill, CharaTask* attacker, atn::Vector3 position,
                             const atn::Vector3& rotation, unsigned int flags) {
    if (attacker != 0) {
        ApplySkill(result, skill, attacker->GetStatus(), GetEmptyStatus(), flags, &Battle::gNullFactor);
    } else {
        ApplySkill(result, skill, GetEmptyStatus(), GetEmptyStatus(), flags, &Battle::gNullFactor);
    }
    if (skill != 0 && result != 0 && result->IsDamage()) {
        BattleTask::instance_->PlayExplosion(attacker, skill, position, rotation, flags, 1,
                                             attacker != 0 ? attacker->GetSkillScale() : 1.0f);
    }
    return result->mKind;
}

// 0x8003F1E4
int ApplyItem(Battle::ApplyResult* result, const db::Item* item, CharaTask* attacker, CharaTask* target,
              unsigned int flags) {
    if (attacker != 0) {
        ApplySkill(result, item, attacker->GetStatus(), target->GetStatus(), flags, &Battle::gNullFactor);
    } else {
        ApplySkill(result, item, GetEmptyStatus(), target->GetStatus(), flags, &Battle::gNullFactor);
    }
    if (item != 0 && result != 0 && result->IsDamage() && BattleEffSe::GetLoopEfp(item->mEffectId)) {
        atn::Vector3 position = target->GetPosition();
        atn::Vector3 rotation = target->GetRotation();
        SkillEffectManager::instance_->Play(item, attacker, target, position, rotation, 1.0f,
                                            0);
    }
    ApplySkillEvent event;
    event.mSkill = item->mId;
    event.mFlags = flags;
    event.mAttacker = attacker;
    event.mTarget = target;
    event.mDefeated = result->mDefeated;
    EventHookList::GetInstance()->Call(EventHookList::EVENT_ITEM_APPLIED, attacker, &event);
    return result->mKind;
}

// 0x8003F440
bool HasEnoughMp(const CharaTask* chara, const SkillPack* pack) {
    float cost = 0.0f;
    bool empty = true;
    for (int i = 0; i < 2; i++) {
        if (pack->mSkillIds[i] > 0) {
            const db::Skill* skill = db::GetSkill(pack->mSkillIds[i]);
            if (skill != 0) {
                cost += skill->mMPCost;
                empty = false;
            }
        }
    }
    if (chara != 0 && chara->IsMainChara()) {
        empty = false;
        cost = 0.0f;
    }
    if (empty) {
        return false;
    }
    return chara->mStatus.mMP >= cost;
}

// Part of the damage for the attributes. Inlined, the name is descriptive.
static int CalcAttributeDamage(int damage, const float* values, const CharaStatus* target, int damageOnly) {
    return (int)(-1.0f * damage * GetStrongestResistance(values, target, damageOnly) * 0.5f);
}

// The attributes that are given by the flags. Inlined, the name is descriptive.
static void AddFlagAttributes(float* values, unsigned int flags) {
    float least = 1.0f;
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_FIRE) == AttackInfo::FLAG_ATTRIBUTE_FIRE) {
        values[db::SkillBase::ELEMENT_FIRE] = MAX(values[db::SkillBase::ELEMENT_FIRE], least);
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_ICE) == AttackInfo::FLAG_ATTRIBUTE_ICE) {
        values[db::SkillBase::ELEMENT_ICE] = MAX(values[db::SkillBase::ELEMENT_ICE], least);
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_HOLY) == AttackInfo::FLAG_ATTRIBUTE_HOLY) {
        values[db::SkillBase::ELEMENT_HOLY] = MAX(values[db::SkillBase::ELEMENT_HOLY], least);
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_FOREST) == AttackInfo::FLAG_ATTRIBUTE_FOREST) {
        values[db::SkillBase::ELEMENT_FOREST] = MAX(values[db::SkillBase::ELEMENT_FOREST], least);
    }
}

// Every hit after the first one makes the skill stronger. Inlined, the name is descriptive.
static float GetHitRate(int num) {
    float rate = 1.0f;
    float step = 1.2f;
    float max = 2.0f;
    if (MP::Manager2::instance_ != 0) {
        step = 1.07f;
        max = 2.6f;
    } else if (Config::instance_->mCurrentLevel == Config::LEVEL_VERY_HARD) {
        max = 3.0f;
    }
    for (int i = 1; i < num; i++) {
        rate *= step;
    }
    return MIN(rate, max);
}

// 0x8003F538
int CalcDamage(const db::SkillBase* skill, CharaStatus* attacker, CharaStatus* target, unsigned int flags,
               const Battle::ApplyFactor* option) {
    int result = 0;
    if (skill != 0) {
        int damage = attacker->mBaseParam.mAtk * skill->mEffect.mAtkRate;
        damage += skill->mEffect.mDamage;
        damage += skill->mEffect.mDamageRand > 0 ? rand() % skill->mEffect.mDamageRand : 0;
        if ((flags & AttackInfo::FLAG_SURROUNDED) == AttackInfo::FLAG_SURROUNDED && attacker->mOwner != 0) {
            float ratio;
            if (attacker->mOwner->GetType() == CharaTask::TYPE_ENEMY) {
                ratio = Config::instance_->GetSurround().enemyDamageRatio;
            } else {
                ratio = Config::instance_->GetSurround().playerDamageRatio;
            }
            damage *= ratio;
        }
        if (!IsAbsorbed(skill, attacker, target, flags)) {
            damage *= GetHitRate(option->mComboCount);
        }
        if ((flags & AttackInfo::FLAG_DAMAGE_UP) == AttackInfo::FLAG_DAMAGE_UP) {
            damage = 1.5f * damage;
        }
        if (damage > 0 && target->mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_PHYSICAL_DAMAGE) &&
            (flags & AttackInfo::FLAG_FORCE) != AttackInfo::FLAG_FORCE) {
            damage = 0;
        }

        float magicRate = 1.0f;
        int magic = skill->mEffect.GetMAtkRate() * attacker->mBaseParam.mMAtk;
        magic += skill->mEffect.mMagicDamage;
        magic += skill->mEffect.mMagicDamageRand > 0 ? rand() % skill->mEffect.mMagicDamageRand : 0;
        if (magic > 0 && target->mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_MAGIC_DAMAGE) &&
            (flags & AttackInfo::FLAG_FORCE) != AttackInfo::FLAG_FORCE) {
            magic = 0;
        }

        int defense = target->mBaseParam.mDef * skill->mEffect.mDefRate;
        if (target->CheckCondition(CharaStatus::COND_SHIELD_BREAK)) {
            defense = 0.2f * defense;
        }
        if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED) {
            defense *= target->mBaseParam.mGuardDefRate;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_STRIKE_WEAPON) != 0) {
            defense = 0.5f * defense;
        }
        if ((flags & AttackInfo::FLAG_NO_DEFENSE) == AttackInfo::FLAG_NO_DEFENSE ||
            (option->mIsBoss == 0 && attacker->FindWeaponSP(db::wp::SP_TYPE_IGNORE_DEF) != 0)) {
            defense = 0;
        }
        int magicDefense = target->mBaseParam.mMDef * skill->mEffect.mMDefRate;
        if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED) {
            magicDefense *= target->mBaseParam.mGuardMDefRate;
        }
        if ((flags & AttackInfo::FLAG_NO_DEFENSE) == AttackInfo::FLAG_NO_DEFENSE) {
            magicDefense = 0;
        }

        int total = MAX(0, damage - defense) + MAX(0, (int)(magicRate * (magic - magicDefense) + 0.01f));
        const Config::PlayerConfig& config = Config::instance_->GetPlayer();
        total = MAX(total, (int)((damage + magic) * config.mAttackMinDamage));
        float rate = 0.8f * option->mAttackPowerRate + 0.2f;
        total = total * rate;
        damage = total * skill->mEffect.mDamageRate;

        if (MP::Manager2::instance_ == 0 && attacker->mOwner != 0 && target->mOwner != 0) {
            if ((config.mLvBonusType == 0 && attacker->mOwner->IsPlayer() &&
                 target->mOwner->IsEnemy()) ||
                (config.mLvBonusType == 1 && attacker->mOwner->IsPlayer() &&
                 target->mOwner->IsEnemy()) ||
                (config.mLvBonusType == 1 && attacker->mOwner->IsFriend() &&
                 target->mOwner->IsEnemy())) {
                int difference = attacker->mBaseParam.mLv - target->CalcLevel(0);
                damage *= Config::Order()->GetLvBonusDamage(MAX(-5, MIN(5, difference)));
            }
        }

        if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED) {
            if ((flags & AttackInfo::FLAG_MAGIC_GUARD) == AttackInfo::FLAG_MAGIC_GUARD) {
                damage *= Config::instance_->mGuard.mMagicNormalGuard;
            } else {
                damage /= 4;
                if (Config::instance_->mCurrentLevel == Config::LEVEL_VERY_HARD && target->mOwner != 0 &&
                    !target->mOwner->IsEnemy()) {
                    damage /= 2;
                }
            }
            if (target->FindBuffSP(db::wp::SP_TYPE_GUARDUP) != 0) {
                damage = damage * (100 - MIN(target->CalcBuffSPTotal(db::wp::SP_TYPE_GUARDUP, -1), 100)) / 100.0f;
            }
        }
        if (target->FindBuffSP(db::wp::SP_TYPE_BARRIERX) != 0) {
            // BUG: rate is not used, it was probably meant in the calculation of the damage below.
            int rate = target->CalcBuffSPTotal(db::wp::SP_TYPE_BARRIERX, -1);
            if ((flags & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED) {
                rate = target->CalcBuffSPTotal(db::wp::SP_TYPE_BARRIERX, db::wp::SP_COND_GUARD);
            }
            damage = damage * (100 - MIN(target->CalcBuffSPTotal(db::wp::SP_TYPE_BARRIERX, -1), 100)) / 100.0f;
        }
        if ((flags & AttackInfo::FLAG_CRITICAL) == AttackInfo::FLAG_CRITICAL) {
            damage *= 2;
        }
        if ((flags & AttackInfo::FLAG_BACK) == AttackInfo::FLAG_BACK) {
            damage = 1.1f * damage;
        }
        if ((flags & AttackInfo::FLAG_HEAD_SHOT) == AttackInfo::FLAG_HEAD_SHOT) {
            if (attacker->mOwner != 0 && attacker->mOwner->IsPlayer() &&
                skill->mId == db::SKILL_ID_ARROW) {
                damage *= config.mHeadShootDamage;
            } else {
                damage *= config.mHeadShootSubDamage;
            }
        }
        if ((flags & AttackInfo::FLAG_UNAWARE) == AttackInfo::FLAG_UNAWARE) {
            damage *= 2;
        }
        if ((flags & AttackInfo::FLAG_DIVING) == AttackInfo::FLAG_DIVING ||
            (flags & AttackInfo::FLAG_HIDDEN) == AttackInfo::FLAG_HIDDEN) {
            damage *= Config::instance_->mGuard.mDiveDamageRatio;
        }

        if (IsAbsorbed(skill, attacker, target, flags)) {
            float rate = -1.0f;
            if (MP::Manager2::instance_ != 0) {
                rate = -0.1f;
            }
            damage *= rate;
        } else {
            if ((flags & AttackInfo::FLAG_ATTRIBUTE_FIRE) == AttackInfo::FLAG_ATTRIBUTE_FIRE ||
                (flags & AttackInfo::FLAG_ATTRIBUTE_ICE) == AttackInfo::FLAG_ATTRIBUTE_ICE ||
                (flags & AttackInfo::FLAG_ATTRIBUTE_HOLY) == AttackInfo::FLAG_ATTRIBUTE_HOLY ||
                (flags & AttackInfo::FLAG_ATTRIBUTE_FOREST) == AttackInfo::FLAG_ATTRIBUTE_FOREST) {
                if ((flags & AttackInfo::FLAG_STRONG_ATTRIBUTE) == AttackInfo::FLAG_STRONG_ATTRIBUTE) {
                    damage = 1.2f * damage;
                } else {
                    damage = 1.1f * damage;
                }
            }
            if ((flags & AttackInfo::FLAG_NO_ATTRIBUTE) != AttackInfo::FLAG_NO_ATTRIBUTE) {
                damage += CalcAttributeDamage(damage, skill->mAttributes, target, 1);
                float values[db::SkillBase::ELEMENT_NUM];
                memset(values, 0, sizeof(values));
                AddWeaponAttributes(values, attacker, flags);
                damage += CalcAttributeDamage(damage, values, target, 1);
                memset(values, 0, sizeof(values));
                AddFlagAttributes(values, flags);
                damage += CalcAttributeDamage(damage, values, target, 1);
            }
        }

        if (attacker->FindWeaponSP(db::wp::SP_TYPE_DAMAGEX) != 0) {
            damage = damage * attacker->CalcWeaponSPTotal(db::wp::SP_TYPE_DAMAGEX, -1) / 10.0f;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_DAMAGE_ADD) != 0) {
            damage += attacker->CalcWeaponSPTotal(db::wp::SP_TYPE_DAMAGE_ADD, -1);
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_DIFFUSIONX) != 0 &&
            (skill->mFlags & db::Skill::FLAG_DIFFUSION) == db::Skill::FLAG_DIFFUSION) {
            int rate = attacker->CalcWeaponSPTotal(db::wp::SP_TYPE_DIFFUSIONX, -1);
            damage = damage * (1.0f + rate / 100.0f);
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_RATE_DAMAGE) != 0) {
            damage = target->mBaseParam.mMaxHP * attacker->CalcWeaponSPTotal(db::wp::SP_TYPE_RATE_DAMAGE, -1) / 100.0f;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_GO_EASY) != 0 && damage >= target->mHP) {
            damage -= damage - (int)target->mHP + 1;
        }
        damage += option->mExtraDamage / 10;
        result = damage * option->mDamageRate;
        if ((flags & AttackInfo::FLAG_GUARD_COUNTER) == AttackInfo::FLAG_GUARD_COUNTER) {
            result = 0;
        }
        if ((flags & AttackInfo::FLAG_NO_DAMAGE) == AttackInfo::FLAG_NO_DAMAGE) {
            result = 0;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_ZERO_DAMAGE) != 0) {
            result = 0;
        }
        result = MIN(result, 99999);
    }
    if (MP::Manager2::instance_ != 0) {
        if (MP::Manager2::instance_->GetPlayStep() != 0) {
            result = 0;
        } else if (target->mOwner != 0) {
            const MP::PlayerInfo* player = MP::Manager2::instance_->FindPlayerByChara(target->mOwner);
            if (player != 0 &&
                ((player->mProtectionFlags & CharaParamBase::FLAG_NO_PHYSICAL_DAMAGE) ||
                 (player->mProtectionFlags & CharaParamBase::FLAG_NO_MAGIC_DAMAGE))) {
                result = 0;
            }
        }
    }
    return result;
}

// 0x80040434
void AddWeaponAttributes(float* values, CharaStatus* attacker, unsigned int flags) {
    if (attacker->FindWeaponSP(db::wp::SP_TYPE_ENCHANT_SWORD) != 0) {
        for (unsigned int i = 0; i < attacker->mSPs.size(); i++) {
            const db::wp::SP& sp = attacker->mSPs[i];
            if (sp.mType == db::wp::SP_TYPE_ENCHANT_SWORD) {
                switch (sp.mValue) {
                case CharaParam::ATTRIBUTE_ICE:
                    values[db::SkillBase::ELEMENT_ICE] = MAX(values[db::SkillBase::ELEMENT_ICE], 1.0f);
                    break;
                case CharaParam::ATTRIBUTE_FIRE:
                    values[db::SkillBase::ELEMENT_FIRE] = MAX(values[db::SkillBase::ELEMENT_FIRE], 1.0f);
                    break;
                case CharaParam::ATTRIBUTE_FOREST:
                    values[db::SkillBase::ELEMENT_FOREST] = MAX(values[db::SkillBase::ELEMENT_FOREST], 1.0f);
                    break;
                case CharaParam::ATTRIBUTE_HOLY:
                    values[db::SkillBase::ELEMENT_HOLY] = MAX(values[db::SkillBase::ELEMENT_HOLY], 1.0f);
                    break;
                case CharaParam::ATTRIBUTE_DARK:
                    values[db::SkillBase::ELEMENT_DARK] = MAX(values[db::SkillBase::ELEMENT_DARK], 1.0f);
                    break;
                case CharaParam::ATTRIBUTE_STAR:
                    values[db::SkillBase::ELEMENT_STAR] = MAX(values[db::SkillBase::ELEMENT_STAR], 1.0f);
                    break;
                }
            }
        }
    }
}

// 0x80040588
float GetStrongestResistance(const float* values, const CharaStatus* target, int damageOnly) {
    float best = 0.0f;
    int index = -1;
    for (int i = 0; i < db::SkillBase::ELEMENT_NUM; i++) {
        float value = values[i] * target->mBaseParam.mAttributeResists[i];
        if (fabsf(value) < FLT_EPSILON) {
            continue;
        }
        if (fabsf(best) < fabsf(value)) {
            best = value;
            index = i;
        }
    }
    if (index < 0) {
        return 0.0f;
    }
    if (damageOnly != 0 && best >= 0.0f) {
        return 0.0f;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) {
        best *= 2.0f;
    }
    return best;
}

// 0x80040664
int FindAttackAttribute(const db::SkillBase* skill, CharaStatus* attacker, const CharaStatus* target,
                        unsigned int flags) {
    if ((flags & AttackInfo::FLAG_NO_ATTRIBUTE) == AttackInfo::FLAG_NO_ATTRIBUTE) {
        return -1;
    }
    int index = -1;
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_FIRE) == AttackInfo::FLAG_ATTRIBUTE_FIRE) {
        index = db::SkillBase::ELEMENT_FIRE;
        if (target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_FIRE] < 0.0f) {
            return db::SkillBase::ELEMENT_FIRE;
        }
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_ICE) == AttackInfo::FLAG_ATTRIBUTE_ICE) {
        index = db::SkillBase::ELEMENT_ICE;
        if (target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_ICE] < 0.0f) {
            return db::SkillBase::ELEMENT_ICE;
        }
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_HOLY) == AttackInfo::FLAG_ATTRIBUTE_HOLY) {
        index = db::SkillBase::ELEMENT_HOLY;
        if (target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_HOLY] < 0.0f) {
            return db::SkillBase::ELEMENT_HOLY;
        }
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_FOREST) == AttackInfo::FLAG_ATTRIBUTE_FOREST) {
        index = db::SkillBase::ELEMENT_FOREST;
        if (target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_FOREST] < 0.0f) {
            return db::SkillBase::ELEMENT_FOREST;
        }
    }
    float values[db::SkillBase::ELEMENT_NUM];
    memcpy(values, skill->mAttributes, sizeof(values));
    AddWeaponAttributes(values, attacker, flags);
    float best = 0.0f;
    for (int i = 0; i < db::SkillBase::ELEMENT_NUM; i++) {
        float value = values[i] * target->mBaseParam.mAttributeResists[i];
        if (fabsf(value) < FLT_EPSILON) {
            continue;
        }
        if (best > value) {
            best = value;
            index = i;
        }
    }
    return index;
}

// 0x800407F4
int FindWeaknessAttribute(const db::SkillBase* skill, CharaStatus* attacker, const CharaStatus* target,
                          unsigned int flags) {
    int index = -1;
    if ((flags & AttackInfo::FLAG_NO_ATTRIBUTE) == AttackInfo::FLAG_NO_ATTRIBUTE) {
        return -1;
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_FIRE) == AttackInfo::FLAG_ATTRIBUTE_FIRE &&
        target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_FIRE] < 0.0f) {
        index = db::SkillBase::ELEMENT_FIRE;
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_ICE) == AttackInfo::FLAG_ATTRIBUTE_ICE &&
        target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_ICE] < 0.0f) {
        index = db::SkillBase::ELEMENT_ICE;
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_HOLY) == AttackInfo::FLAG_ATTRIBUTE_HOLY &&
        target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_HOLY] < 0.0f) {
        index = db::SkillBase::ELEMENT_HOLY;
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_FOREST) == AttackInfo::FLAG_ATTRIBUTE_FOREST &&
        target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_FOREST] < 0.0f) {
        index = db::SkillBase::ELEMENT_FOREST;
    }
    if (index >= 0) {
        return index;
    }
    float values[db::SkillBase::ELEMENT_NUM];
    memcpy(values, skill->mAttributes, sizeof(values));
    AddWeaponAttributes(values, attacker, flags);
    float best = 0.0f;
    for (int i = 0; i < db::SkillBase::ELEMENT_NUM; i++) {
        float value = values[i] * target->mBaseParam.mAttributeResists[i];
        if (fabsf(value) < FLT_EPSILON) {
            continue;
        }
        if (fabsf(best) < fabsf(value)) {
            best = value;
            index = i;
        }
    }
    if (best >= 0.0f) {
        return -1;
    }
    return index;
}

// 0x80040994
bool IsAbsorbed(const db::SkillBase* skill, CharaStatus* attacker, const CharaStatus* target, unsigned int flags) {
    bool absorbed = false;
    bool notAbsorbed = false;
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_FIRE) == AttackInfo::FLAG_ATTRIBUTE_FIRE) {
        bool absorb = target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_FIRE] > 0.0f;
        if (absorb) {
            absorbed = true;
        }
        if (!absorb) {
            notAbsorbed = true;
        }
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_ICE) == AttackInfo::FLAG_ATTRIBUTE_ICE) {
        bool absorb = target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_ICE] > 0.0f;
        if (absorb) {
            absorbed = true;
        }
        if (!absorb) {
            notAbsorbed = true;
        }
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_HOLY) == AttackInfo::FLAG_ATTRIBUTE_HOLY) {
        bool absorb = target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_HOLY] > 0.0f;
        if (absorb) {
            absorbed = true;
        }
        if (!absorb) {
            notAbsorbed = true;
        }
    }
    if ((flags & AttackInfo::FLAG_ATTRIBUTE_FOREST) == AttackInfo::FLAG_ATTRIBUTE_FOREST) {
        bool absorb = target->mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_FOREST] > 0.0f;
        if (absorb) {
            absorbed = true;
        }
        if (!absorb) {
            notAbsorbed = true;
        }
    }
    if (notAbsorbed) {
        return false;
    }
    if (absorbed) {
        return true;
    }
    float skillValues[db::SkillBase::ELEMENT_NUM];
    memcpy(skillValues, skill->mAttributes, sizeof(skillValues));
    float values[db::SkillBase::ELEMENT_NUM];
    memcpy(values, skillValues, sizeof(values));
    AddWeaponAttributes(values, attacker, flags);
    return CalcAttributeDamage(10, values, target, 0) < 0;
}

// 0x80040B40
int ApplySkill(Battle::ApplyResult* result, const db::SkillBase* skill, CharaStatus* attacker, CharaStatus* target,
               unsigned int flags, const Battle::ApplyFactor* option) {
    return ApplySkillMain(result, skill, attacker, target, flags, option);
}

// 0x80040B44
int ApplySkillMain(Battle::ApplyResult* result, const db::SkillBase* skill, CharaStatus* attacker, CharaStatus* target,
                   unsigned int flags, const Battle::ApplyFactor* option) {
    result->mKind = Battle::ApplyResult::KIND_NONE;
    result->mAmount = 0;
    result->mUnk08 = 0;
    result->mDefeated = 0;
    int wasDead = target->IsDead();

    bool hit = rand() % 100 < skill->mSuccessRate;
    if ((flags & AttackInfo::FLAG_AVOIDED) == AttackInfo::FLAG_AVOIDED) {
        hit = false;
    }
    unsigned int condition = 0;
    if (hit) {
        condition = skill->mCondition.mFlags;
    }
    if ((skill->mFlags & db::Skill::FLAG_RANDOM_CONDITION) == db::Skill::FLAG_RANDOM_CONDITION) {
        // One of them at random.
        unsigned int conditions[32];
        unsigned int* next = conditions;
        int num = 0;
        unsigned int mask = skill->mCondition.mFlags;
        unsigned int bit;
        for (int i = 0; i < 32; i++) {
            bit = 1 << i;
            if ((mask & bit) == bit) {
                *next++ = bit;
                num++;
            }
        }
        // num would be 0 for a skill without conditions; no skill or item of the data files has the flag.
        condition = conditions[rand() % num];
    }
    if (target->mOwner != 0 && !target->IsInvincible()) {
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_DEATH) != 0) {
            condition |= CharaStatus::COND_DEAD;
            if (BattleTask::Order() != 0) {
                BattleTask::Order()->PopupCondition(target->mOwner->GetCapsuleCenter(), CharaStatus::COND_DEAD);
            }
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_CHARM) != 0) {
            condition |= CharaStatus::COND_CHARM;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_POISON_MILD) != 0) {
            condition |= CharaStatus::COND_WEAK_POISON;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_PARA) != 0) {
            condition |= CharaStatus::COND_PARALYSIS;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_POISON) != 0) {
            condition |= CharaStatus::COND_POISON;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_STONE) != 0) {
            condition |= CharaStatus::COND_STONE;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_SLEEP) != 0) {
            condition |= CharaStatus::COND_SLEEP;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_BETOBETO) != 0) {
            condition |= CharaStatus::COND_BETOBETO;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_SILENCE) != 0) {
            condition |= CharaStatus::COND_SILENCE;
        }
        if (attacker->FindWeaponSP(db::wp::SP_TYPE_FURAFURA) != 0 &&
            (flags & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED &&
            (flags & AttackInfo::FLAG_DIVING) != AttackInfo::FLAG_DIVING &&
            (flags & AttackInfo::FLAG_HIDDEN) != AttackInfo::FLAG_HIDDEN &&
            (flags & AttackInfo::FLAG_AVOIDED) != AttackInfo::FLAG_AVOIDED) {
            condition |= CharaStatus::COND_DIZZY;
        }
    }

    if (skill->mType == db::Skill::TYPE_RECOVER) {
        if (skill->mEffect.mLifeOrLevelNum != 0 &&
            (skill->mFlags & db::Skill::FLAG_POWERFUL) == db::Skill::FLAG_POWERFUL) {
            target->mLife = MIN(target->mLife + skill->mEffect.mLifeOrLevelNum, target->mBaseParam.mMaxLife);
        }
        int amount = skill->mEffect.mMagicDamage;
        amount += rand() % (skill->mEffect.mMagicDamageRand + 1) - skill->mEffect.mMagicDamageRand / 2;
        amount += (int)(attacker->mBaseParam.mMAtk * skill->mEffect.mMAtkRate);
        if (target->mOwner != 0 && !target->mOwner->GetRemote()) {
            target->ApplyDamage(-amount, condition, skill);
        }
        result->mAmount = -amount;
        result->mLevelChange = 0;
        result->mKind = Battle::ApplyResult::KIND_HIT;
    } else if (skill->mType == db::Skill::TYPE_SUPPORT) {
        result->mAmount = 0;
        result->mKind = Battle::ApplyResult::KIND_HIT;
    } else if (skill->mType == db::Skill::TYPE_ATTACK || skill->mType == db::Skill::TYPE_MAGIC) {
        int level = 0;
        if (skill->mEffect.mLifeOrLevelNum != 0) {
            level = MIN(skill->mEffect.mLifeOrLevelNum, target->mBaseParam.mLv - 1);
            target->SetLevelOffset(target->mLevelOffset - level);
        }
        int damage = CalcDamage(skill, attacker, target, flags, option);
        result->mElement = FindAttackAttribute(skill, attacker, target, flags);
        result->mWeaknessAttribute = FindWeaknessAttribute(skill, attacker, target, flags);
        // In the network game only the console that controls the target changes its HP.
        unsigned int own = 1;
        if (gNetManager != 0 && !gNetManager->IsOffline() && MP::Manager2::instance_ != 0) {
            own = MP::Manager2::instance_->mIsOwnDamage;
            if (own == 0 && target->mOwner != 0) {
                CharaTask* targetChara = target->mOwner;
                CharaTask* attackerChara = attacker->mOwner;
                MP::Manager2::instance_->FindPlayerByChara(attackerChara);  // the result is not used
                const MP::PlayerInfo* player = MP::Manager2::instance_->FindPlayerByChara(targetChara);
                if (MP::Manager2::instance_->GetMode() == MP::GAME_MODE_TEAM ||
                    MP::Manager2::instance_->GetMode() == MP::GAME_MODE_PLAYER) {
                    if (player != 0 && player->mValid == 1 &&
                        (player->mIsOwn == 1 || MP::Manager2::instance_->IsOwnComPlayer(player))) {
                        own = 1;
                    }
                } else {
                    MP::Manager2::instance_->FindEntryByChara(attackerChara);  // the result is not used
                    const MP::ListEntry* entry = MP::Manager2::instance_->FindEntryByChara(targetChara);
                    // Both branches are the same.
                    if (attackerChara != 0) {
                        if ((player != 0 && player->mValid == 1 &&
                             (player->mIsOwn == 1 || MP::Manager2::instance_->IsOwnComPlayer(player))) ||
                            (entry != 0 && entry->mIsLocal == 1)) {
                            own = 1;
                        }
                    } else {
                        if ((player != 0 && player->mValid == 1 &&
                             (player->mIsOwn == 1 || MP::Manager2::instance_->IsOwnComPlayer(player))) ||
                            (entry != 0 && entry->mIsLocal == 1)) {
                            own = 1;
                        }
                    }
                }
            }
        }
        if (own == 1) {
            target->ApplyDamage(damage, condition, skill);
        }
        result->mAmount = damage;
        result->mLevelChange = -level;

        float values[db::SkillBase::ELEMENT_NUM];
        memcpy(values, skill->mAttributes, sizeof(values));
        AddWeaponAttributes(values, attacker, flags);
        AddFlagAttributes(values, flags);
        int effect = CalcAttributeDamage(4, values, target, 0);
        if ((flags & AttackInfo::FLAG_NO_ATTRIBUTE) == AttackInfo::FLAG_NO_ATTRIBUTE) {
            effect = 0;
        }
        if (effect <= -2) {
            result->mKind = Battle::ApplyResult::KIND_STRONGLY_RESISTED;
            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_RESISTED_ELEMENT);
            }
        } else if (effect <= -1) {
            result->mKind = Battle::ApplyResult::KIND_RESISTED;
        } else if (effect >= 1) {
            result->mKind = Battle::ApplyResult::KIND_HIT;
            if (attacker->mOwner != 0 && attacker->mOwner->IsPlayer() &&
                GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_WEAK_ELEMENT);
            }
        } else {
            result->mKind = Battle::ApplyResult::KIND_HIT;
        }
        unsigned int resistance = target->mImmuneCondition | target->mSkillImmuneCondition;
        if ((condition & CharaStatus::COND_GUARD_BREAK) == CharaStatus::COND_GUARD_BREAK &&
            !(resistance & CharaStatus::COND_GUARD_BREAK)) {
            result->mGuardBroken = 1;
        }
    } else if (IsAreaMagic(skill)) {
        result->mAmount = 0;
        result->mKind = Battle::ApplyResult::KIND_HIT;
    }
    if (!wasDead && target->CheckCondition(CharaStatus::COND_DEAD)) {
        result->mDefeated = 1;
    }
    return result->mKind;
}

// 0x800413EC
int GetPlayerAttackBonus(int kind, const CharaTask* attacker, const CharaTask* target) {
    int result = ATTACK_BONUS_NONE;
    unsigned int type = attacker->GetParam()->mJobType;
    float levelRate = 0.1f * (attacker->mStatus.mBaseParam.mLv - target->mStatus.CalcLevel(0));
    float rate = MIN(0.5f, MAX(0.0f, levelRate));
    if (kind == 0 && (attacker->mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        rate += BattleTask::instance_->GetSpeedUpAttackBonus();
    }
    if (kind == 1 && Config::instance_->GetPlayerConfig().mCounterBonus == 0) {
        rate = 0.0f;
    }
    if (kind == 1) {
        if (attacker->mGuardFrame < 12 && Config::instance_->GetKeyInput().mGuardButtonFrame < 12) {
            rate = 1.0f;
        }
        if (attacker->HasBufferedSkill(db::SKILL_ID_FULL_COUNTER, 0)) {
            rate = 1.0f;
        }
        if (attacker->mStatus.FindBuffSP(db::wp::SP_TYPE_GUARD_COUNTER) != 0) {
            const db::wp::BuffSP* buff = attacker->mStatus.FindBuffSP(db::wp::SP_TYPE_GUARD_COUNTER);
            if (buff->mSP->mRate > rand() % 100) {
                rate = 1.0f;
            }
        }
    }
    int isWallBehindTarget = 0;
    if (kind == 0 && type <= 1) {
        atn::Vector3 direction = target->GetPosition() - attacker->GetPosition();
        direction.y = 0.0f;
        direction.Normalize();
        atn::Vector3 start = target->GetPosition();
        start.y += 10.0f;
        atn::ColliList* list = atn::ColliList::instance_;
        if (list->FindSegmentHit(0, start, start + direction * (target->GetCollisionRadius() + 8.0f),
                                 target->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            isWallBehindTarget = attacker->IsInFront(target);
            rate += target->IsBoss() == 1 || MP::Manager2::instance_ != 0 ? 0.05f : 0.3f;
        }
    }
    if (RANDOM_RATE() < rate) {
        switch (kind) {
        case 0:
            if (type <= 1) {
                if (isWallBehindTarget) {
                    result = ATTACK_BONUS_SIDE_WALL;
                } else if (attacker->IsInFront(target)) {
                    if (target->CanSwap(attacker) && rand() % 3 == 0 && MP::Manager2::instance_ == 0) {
                        result = ATTACK_BONUS_SWAP;
                    } else {
                        result = ATTACK_BONUS_MULTI;
                    }
                } else {
                    result = ATTACK_BONUS_STRONG;
                }
            } else {
                result = ATTACK_BONUS_STRONG;
            }
            break;
        case 1:
            if (type <= 2) {
                result = ATTACK_BONUS_GUARD_COUNTER;
            }
            break;
        case 2:
        case 3:
            result = ATTACK_BONUS_STRONG;
            break;
        }
    }
    return result;
}

// 0x800417E8
int GetEnemyAttackBonus(int kind, const CharaTask* attacker, const CharaTask* target) {
    int bonus = attacker->GetOverrideAttackBonus(kind, target);
    if (bonus >= 0) {
        return bonus;
    }
    int result = ATTACK_BONUS_NONE;
    float rate = 0.0f;
    unsigned int type = attacker->GetParam()->mJobType;
    if (kind == 0) {
        if (attacker->GetParam()->mStarNum > 0) {
            rate = MIN(attacker->GetParam()->mStarNum, 2) * 0.3f;
        }
        if (attacker->IsFriend() &&
            (attacker->mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
            rate += BattleTask::instance_->GetSpeedUpAttackBonus();
        }
    }
    if (kind == 1) {
        if (BattleTask::instance_ != 0 &&
            BattleTask::instance_->CheckAutoSkill(db::SKILL_GROWTH_GUARD_COUNTER_2, attacker, target)) {
            BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_FRIEND_GROWTH_SKILL, attacker,
                                               db::SKILL_GROWTH_GUARD_COUNTER_2, 0);
            rate = 1.0f;
        }
        if (attacker->mStatus.FindBuffSP(db::wp::SP_TYPE_GUARD_COUNTER) != 0) {
            const db::wp::BuffSP* buff = attacker->mStatus.FindBuffSP(db::wp::SP_TYPE_GUARD_COUNTER);
            if (rand() % 100 < buff->mSP->mRate) {
                rate = 1.0f;
            }
        }
        if (attacker->HasBufferedSkill(db::SKILL_ID_FULL_COUNTER, 0)) {
            rate = 1.0f;
        }
    }
    if (RANDOM_RATE() < rate) {
        switch (kind) {
        case 0:
            if (type <= 1) {
                result = ATTACK_BONUS_MULTI;
            }
            break;
        case 1:
            if (type <= 2) {
                result = ATTACK_BONUS_GUARD_COUNTER;
            }
            break;
        }
    }
    return result;
}

// 0x80041A28
int GetAttackBonus(int kind, const CharaTask* attacker, const CharaTask* target) {
    if (target == 0) {
        return ATTACK_BONUS_NONE;
    }
    if (attacker->IsPlayer()) {
        return GetPlayerAttackBonus(kind, attacker, target);
    } else {
        return GetEnemyAttackBonus(kind, attacker, target);
    }
}
