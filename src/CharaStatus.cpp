#include "CharaStatus.h"

#include "AIManager.h"
#include "ApplySkill.h"
#include "Arms.h"
#include "BattleTask.h"
#include "Protector.h"
#include "CharaTask.h"
#include "Config.h"
#include "GameTask.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "SkillEffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "db/Database.h"

#include <macros.h>

#include <math.h>
#include <stdlib.h>

// Random bonus of the level of an enemy: limit of the percentage and bonus. The name is descriptive.
static const int sLevelRates[6][2] = {{30, 0}, {50, 1}, {70, 2}, {80, 3}, {90, 4}, {100, 5}};

// Level that a character is shown with, by the progress of the story. The names are descriptive.
struct LevelEntry {
    int mCharaId;  // +0x00
    int mLevel0;   // +0x04, until GLOBAL_FLAG_SECOND_PLAYTHROUGH is set
    int mLevel1;   // +0x08, after that
};

// The nine ids below 700000 are cave cougars, the others bosses of the multiplayer mode: Kraken, the last cocoon,
// Nebirous, Muruu, Atar and Mitra (chara_id_table_xx.u16).
static const LevelEntry sLevels[15] = {
    {201845, 30, 70}, {201842, 35, 75}, {201846, 40, 80}, {202207, 30, 70}, {202208, 35, 75},
    {202209, 40, 80}, {202306, 40, 80}, {207101, 40, 80}, {207102, 35, 75}, {700104, 20, 20},
    {700101, 38, 38}, {700103, 65, 65}, {700102, 77, 77}, {700100, 99, 99}, {700107, 90, 90},
};

static inline const LevelEntry* FindLevelEntry(int charaId) {
    for (int i = 0; i < 15; i++) {
        if (charaId == sLevels[i].mCharaId) {
            return &sLevels[i];
        }
    }
    return 0;
}

// 0x8012AE50
CharaStatusBase::CharaStatusBase() {
    memset(this, 0, sizeof(*this));
}

// 0x8012AFE8
CharaStatusBase::~CharaStatusBase() {}

// 0x8012B028
int CharaStatus::GetRestExp() {
    return (int)(50.0f * (float)pow((float)MIN(69, mNakedParam.mLv), 2.0)) - mGrowth.mExp;
}

// 0x8012B0B0
CharaStatus::CharaStatus()
    : mSkillImmuneCondition(0), mUnk248(0), mOwner(0), mTensionTime(0.0f), mTensionTimeMax(0.0f), mTensionRate(1.0f),
      mLevelGuardCount(0), mDefenseDownRate(0.0f), mExplosion(0.0f), mHateAttLv(0), mHateAttTime(0.0f),
      mHateAttRest(0.0f) {
    memset(mConditionTimes, 0, sizeof(mConditionTimes));
}

// 0x8012B3A8
CharaStatus::~CharaStatus() {}

// 0x8012B3E8
void CharaStatus::CalcNakedParam() {
    if (mOwner == 0 || mOwner->GetParam() == 0) {
        return;
    }
    mNakedParam = *mOwner->GetParam();
    mNakedParam.SetParamFlag(mOwner->mMissingMotionFlags);
    const db::ChapterTable* chapter = GameTask::Order() != 0 ? GameTask::Order()->mChapterTable : 0;
    int addLevel = 0;
    int addAttack = 0;
    if (Config::instance_->GetPlayerConfig().mLevelCorrection != 0 && mOwner->IsEnemy() && chapter != 0 &&
        db::GetGrowthCurve(mOwner->GetParam()->mGrowthCurveId) != 0) {
        if (mOwner->IsBoss() == 1 || mOwner->GetParam()->CheckParamFlag(CharaParamBase::FLAG_BOSS_LEVEL)) {
            addLevel = chapter->mAddLevel *
                           Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mLevelMulBoss +
                       0.2f;
            addLevel += Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mLevelAddBoss;
            addAttack = MAX(0, (addLevel - 70) * 20 + 1000);
        } else {
            addLevel =
                chapter->mAddLevel * Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mLevelMul + 0.2f;
            addLevel += Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mLevelAdd;
            addLevel = MIN(addLevel, MAX(chapter->mAddLevel, 60));
        }
    }
    if (GameTask::Order() != 0 && mOwner->IsEnemy()) {
        addLevel += GameTask::instance_->GetDungeonLevel(true);
    }
    int curveId = mOwner->GetParam()->mGrowthCurveId;
    int level = addLevel + mNakedParam.mLv;
    int growLevel = mGrowth.mLv;
    CalcLevelParam(&mNakedParam, growLevel + level, mLevelOffset - (CheckCondition(COND_LEVEL_DOWN) ? 3 : 0), curveId);
    mNakedParam.mMaxHP += (int)mGrowth.mMaxHP;
    mNakedParam.mAtk += mGrowth.mAtk + addAttack;
    mNakedParam.mMAtk += mGrowth.mMAtk + addAttack;
    mNakedParam.mDef += mGrowth.mDef;
    mNakedParam.mMDef += mGrowth.mMDef;
    mNakedParam.mAgi += mGrowth.mAgi;
    if (Config::instance_->GetPlayerConfig().mLevelCorrection != 0 && mOwner->IsEnemy() && chapter != 0 &&
        db::GetGrowthCurve(mOwner->GetParam()->mGrowthCurveId) == 0) {
        mNakedParam.mMaxHP =
            mNakedParam.mMaxHP * Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mHPMul + 0.2f;
        mNakedParam.mMaxHP += Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mHPAdd;
        mNakedParam.mAtk *= Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mAttack;
        mNakedParam.mAtk += Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mAttackAdd;
        mNakedParam.mMAtk *= Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mAttack;
        mNakedParam.mMAtk += Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mAttackAdd;
    }
    SetPlayerSkills();
}

inline int CharaStatus::GetBuffNum(int type) {
    int count = 0;
    for (unsigned int i = 0; i < mBuffSPs.size(); i++) {
        const db::wp::BuffSP& buff = mBuffSPs[i];
        if (buff.mSP->mType == type) {
            count++;
        }
    }
    return count;
}

inline void CharaStatus::UpdateWeaponCondition() {
    if (mOwner == 0) {
        return;
    }
    mCondition &= ~COND_CURSE;
    mPermanentCondition &= ~COND_CURSE;
    for (unsigned int i = 0; i < mOwner->GetArmsList().size(); i++) {
        if (mOwner->GetArmsList()[i]->GetParam()->mIsCursed != 0) {
            SetCondition(COND_CURSE, 1);
            return;
        }
    }
}

// 0x8012B988
void CharaStatus::CalcBaseParam() {
    if (mOwner == 0 || mOwner->GetParam() == 0) {
        return;
    }
    mBaseParam = mNakedParam;
    mBaseParam.mLv = MAX(1, mBaseParam.mLv + mLevelOffset - (CheckCondition(COND_LEVEL_DOWN) ? 3 : 0));
    if (mOwner->IsEnemy() && (Config::instance_->mGameOver.mEasyModeType == 2 ||
                               db::GetGrowthCurve(mOwner->GetParam()->mGrowthCurveId) == 0) &&
        GameTask::Order() != 0) {
        int retryNum = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_RETRY_NUM);
        if (retryNum > 0) {
            float rate = MAX(0.1f, 1.0f - 0.2f * retryNum);
            mBaseParam.mMaxHP *= rate;
            mBaseParam.mAtk *= rate;
            mBaseParam.mMAtk *= rate;
        }
    }
    if (mOwner != 0 && mOwner->IsEnemy() && mOwner->GetParam()->mGrowthCurveId >= 0) {
        mBaseParam.mLevelAdd += mLevelAdd;
    }
    int type = db::GetPlayerTypeFromCharaId(mOwner->GetCharaId());
    const Arms* arms = mOwner->GetMainArms();
    if (type == 3) {
        const Arms* subArms = mOwner->mSubArms;
        if (arms != 0 && subArms != 0) {
            AddMeanParam(&mBaseParam, arms->GetParam(), subArms->GetParam());
        }
    } else if (arms != 0) {
        AddParam(&mBaseParam, arms->GetParam());
    }
    if (!MP::IsVersusBattle()) {
        for (int i = 0; i < 5; i++) {
            const Protector* equipment = mOwner->GetProtector(i);
            if (equipment != 0) {
                AddParam(&mBaseParam, equipment->GetEquipParam());
            }
        }
    }
    float addHPRecovery = 0.0f;
    float addDef = 0.0f;
    float addAtk = 0.0f;
    float addMAtk = 0.0f;
    float addMDef = 0.0f;
    addHPRecovery += 0.005f * GetBuffNum(db::wp::SP_TYPE_REGENE);
    addDef += mBaseParam.mDef * CalcBuffSPTotal(db::wp::SP_TYPE_ENEMY_DEF, -1) / 100.0f;
    addDef += mBaseParam.mDef * CalcBuffSPTotal(db::wp::SP_TYPE_P_DEF, -1) / 100.0f;
    addDef += mBaseParam.mDef * CalcBuffSPTotal(db::wp::SP_TYPE_DEFMDEFUP, -1) / 100.0f;
    addMDef += mBaseParam.mMDef * CalcBuffSPTotal(db::wp::SP_TYPE_ENEMY_MDEF, -1) / 100.0f;
    addMDef += mBaseParam.mMDef * CalcBuffSPTotal(db::wp::SP_TYPE_P_MDEF, -1) / 100.0f;
    addMDef += mBaseParam.mMDef * CalcBuffSPTotal(db::wp::SP_TYPE_DEFMDEFUP, -1) / 100.0f;
    addAtk += mBaseParam.mAtk * CalcBuffSPTotal(db::wp::SP_TYPE_POWUP, -1) / 100.0f;
    addAtk += mBaseParam.mAtk * CalcBuffSPTotal(db::wp::SP_TYPE_P_POWUP, -1) / 100.0f;
    addMAtk += mBaseParam.mMAtk * CalcBuffSPTotal(db::wp::SP_TYPE_POWUP, -1) / 100.0f;
    addMAtk += mBaseParam.mMAtk * CalcBuffSPTotal(db::wp::SP_TYPE_P_POWUP, -1) / 100.0f;
    float rate = 1.0f - GetHPRate();
    rate *= rate;
    addAtk += mBaseParam.mAtk * rate * GetBuffNum(db::wp::SP_TYPE_FLESH_CUT);
    mBaseParam.mMaxHP += (int)(mBaseParam.mMaxHP * CalcBuffSPTotal(db::wp::SP_TYPE_HPMAX, -1) / 100.0f);
    mBaseParam.mHPRecovery += addHPRecovery;
    mBaseParam.mDef = MAX(mBaseParam.mDef + addDef, 1.0f);
    mBaseParam.mAtk = MAX(mBaseParam.mAtk + addAtk, 1.0f);
    mBaseParam.mMDef = MAX(mBaseParam.mMDef + addMDef, 1.0f);
    mBaseParam.mMAtk = MAX(mBaseParam.mMAtk + addMAtk, 1.0f);
    if (!mOwner->IsEnemy()) {
        mBaseParam.mMaxHP = MIN(mBaseParam.mMaxHP, 99999);
        mBaseParam.mDef = MIN(mBaseParam.mDef, 9999.0f);
        mBaseParam.mAtk = MIN(mBaseParam.mAtk, 9999.0f);
        mBaseParam.mMDef = MIN(mBaseParam.mMDef, 9999.0f);
        mBaseParam.mMAtk = MIN(mBaseParam.mMAtk, 9999.0f);
        mBaseParam.mAgi = MIN(mBaseParam.mAgi, 9999);
    }
    if (FindBuffSP(db::wp::SP_TYPE_LIFEMAX) != 0) {
        mBaseParam.mMaxLife = MIN(MAX(mBaseParam.mMaxLife + CalcBuffSPTotal(db::wp::SP_TYPE_LIFEMAX, -1), 1), 5);
        mLife = MIN(mLife, mBaseParam.mMaxLife);
    }
    if (IsDefenseDown()) {
        mBaseParam.mDef -= mBaseParam.mDef * mDefenseDownRate;
        mBaseParam.mMDef -= mBaseParam.mMDef * mDefenseDownRate;
    }
    mHP = MIN(mHP, mBaseParam.mMaxHP);
    mSkillFlags = 0;
    UpdateWeaponCondition();
}

// 0x8012C6D4
void CharaStatus::CalcLevelParam(CharaParamBase* param, int level, int levelOffset, int curveId) {
    param->mLv = MAX(1, level);
    int curveLevel = MAX(1, level + levelOffset);
    if (mOwner == 0 || !mOwner->IsEnemy()) {
        param->mLv = MIN(99, MAX(1, level));
        curveLevel = MIN(99, MAX(1, level + levelOffset));
    }
    if (MP::Manager2::instance_ == 0 && mOwner != 0 && mOwner->IsEnemy()) {
        if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) == 0) {
            param->mLv = MIN(69, MAX(1, level));
            curveLevel = MIN(69, MAX(1, level + levelOffset));
        } else {
            param->mLv = MIN(999, MAX(1, level));
            curveLevel = MIN(999, MAX(1, level + levelOffset));
        }
    }
    db::GrowthCurve* curve = db::GetGrowthCurve(curveId);
    if (curve == 0) {
        return;
    }
    if (MP::Manager2::instance_ != 0) {
        int limit = 60;
        if (mOwner != 0 && mOwner->IsEnemy()) {
            limit = 120;
        }
        if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) > 0) {
            limit = 120;
        }
        int over = MAX(0, curveLevel - limit);
        curveLevel = MIN(curveLevel, limit);
        param->mMaxHP = MAX(1, (int)curve->mMaxHP.Calculate(curveLevel)) + over * 50;
        param->mAtk = MAX(1.0f, curve->mAtk.Calculate(curveLevel)) + over * 3;
        param->mDef = MAX(1.0f, curve->mDef.Calculate(curveLevel)) + over * 3;
        param->mMAtk = MAX(1.0f, curve->mMAtk.Calculate(curveLevel)) + over * 3;
        param->mMDef = MAX(1.0f, curve->mMDef.Calculate(curveLevel)) + over * 3;
        param->mAgi = MAX(1, (int)curve->mAgi.Calculate(curveLevel)) + over * 3;
    } else {
        param->mMaxHP = MAX(1, (int)curve->mMaxHP.Calculate(curveLevel));
        param->mAtk = MAX(1.0f, curve->mAtk.Calculate(curveLevel));
        param->mDef = MAX(1.0f, curve->mDef.Calculate(curveLevel));
        param->mMAtk = MAX(1.0f, curve->mMAtk.Calculate(curveLevel));
        param->mMDef = MAX(1.0f, curve->mMDef.Calculate(curveLevel));
        param->mAgi = MAX(1, (int)curve->mAgi.Calculate(curveLevel));
    }
}


// 0x8012CE4C
void CharaStatus::UpdateLevelSkills(int playerType) {
    const PlayerSkillParam* param = GetPlayerSkillParam(playerType, mNakedParam.mLv);
    if (param == 0) {
        return;
    }
    for (int i = 0; i < 128; i++) {
        bool enable = true;
        if (GameTask::Order() != 0) {
            switch (i) {
                case db::SKILL_GROWTH_GATHERING:
                case db::SKILL_GROWTH_CURE:
                    if (playerType == db::PLAYER_TYPE_QUARK) {
                        if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) == 0) {
                            enable = false;
                        }
                    } else if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_GATHERING_OFF) > 0) {
                        enable = false;
                    }
                    break;
                case db::SKILL_GROWTH_COMMAND_MODE:
                    if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_COMMAND_MODE_OFF) > 0) {
                        enable = false;
                    }
                    break;
                case db::SKILL_GROWTH_GATHERING_BURST_1:
                    if (playerType == db::PLAYER_TYPE_QUARK) {
                        if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) == 0) {
                            enable = false;
                        }
                    } else if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_GATHERING_BURST_OFF) > 0) {
                        enable = false;
                    }
                    break;
                case db::SKILL_GROWTH_GATHERING_BURST_2:
                case db::SKILL_GROWTH_GATHERING_BURST_3:
                    if (playerType == db::PLAYER_TYPE_QUARK &&
                        GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) == 0) {
                        enable = false;
                    }
                    break;
                case 2:
                    if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_GUARD_COUNTER_OFF) > 0) {
                        enable = false;
                    }
                    break;
                case 14:
                case 16:
                    if ((playerType == db::PLAYER_TYPE_QUARK || playerType == db::PLAYER_TYPE_SEIREN) &&
                        GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) == 0 &&
                        Config::instance_->mIsDemo == 0) {
                        enable = false;
                    }
                    break;
            }
        }
        if (enable && param->mLearned[i] != 0) {
            if (!IsLearnedSkill(i, 0)) {
                LearnSkill(i);
            }
        }
        if (!enable || param->mLearned[i] == 0) {
            if (IsLearnedSkill(i, 0)) {
                ClearLearned(i);
            }
        }
    }
}

// 0x8012D180
void CharaStatus::SetPlayerSkills() {
    int type = db::GetPlayerTypeFromCharaId(mOwner->GetCharaId());
    if (0 > type || type >= 7) {
        return;
    }
    const PlayerSkillParam* param = GetPlayerSkillParam(type, mNakedParam.mLv);
    if (param == 0) {
        return;
    }
    if (MP::Manager2::instance_ != 0) {
        return;
    }
    UpdateLevelSkills(type);
    int ids[PlayerSkillParam::SKILL_NUM];
    const db::Skill* skills[PlayerSkillParam::SKILL_NUM];
    AiTarget* targets[PlayerSkillParam::SKILL_NUM];
    for (int i = 0; i < PlayerSkillParam::SKILL_NUM; i++) {
        ids[i] = GetSkillIdFromGrowthId(param->mSkills[i]);
        skills[i] = GetSkillFromGrowthId(param->mSkills[i]);
        targets[i] =
            AIManager::Instance() != 0 && skills[i] != 0 ? AIManager::Instance()->FindTarget(mOwner, skills[i]) : 0;
    }
    for (int i = 0; i < 4; i++) {
        SetSkillPack(i, SkillPack(0));
    }
    switch (type) {
        case db::PLAYER_TYPE_ELZA:
            SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_ATTACK_1]));
            SetSkillPack(3, SkillPack(ids[PlayerSkillParam::SKILL_TENSION_MAX]));
            break;
        case db::PLAYER_TYPE_KANAN:
            if (targets[PlayerSkillParam::SKILL_AI_RECOVER] == 0) {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_ATTACK_1]));
            } else {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_RECOVER]));
            }
            if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_KANAN_SUMMON) == 1) {
                SetSkillPack(3, SkillPack(db::SKILL_ID_ANCIENT_SUMMON));
            } else {
                SetSkillPack(3, SkillPack(ids[PlayerSkillParam::SKILL_TENSION_MAX]));
            }
            break;
        case db::PLAYER_TYPE_QUARK:
        case db::PLAYER_TYPE_SEIREN:
            if (targets[PlayerSkillParam::SKILL_AI_BUFFER] != 0) {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_BUFFER]));
            }
            SetSkillPack(3, SkillPack(ids[PlayerSkillParam::SKILL_TENSION_MAX]));
            break;
        case db::PLAYER_TYPE_YURIS:
            if (targets[PlayerSkillParam::SKILL_AI_BUFFER] == 0) {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_ATTACK_1]));
            } else {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_BUFFER]));
            }
            if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_YURIS_BIG_BANG) == 1) {
                SetSkillPack(3, SkillPack(db::SKILL_ID_BIG_BANG));
            } else {
                SetSkillPack(3, SkillPack(ids[PlayerSkillParam::SKILL_TENSION_MAX]));
            }
            break;
        case db::PLAYER_TYPE_JACKAL:
            if (targets[PlayerSkillParam::SKILL_AI_BUFFER] == 0) {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_ATTACK_1]));
            } else {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_BUFFER]));
            }
            SetSkillPack(3, SkillPack(ids[PlayerSkillParam::SKILL_TENSION_MAX]));
            break;
        case db::PLAYER_TYPE_MANAMIA:
            if (targets[PlayerSkillParam::SKILL_AI_ATTACK_1] == 0) {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_RECOVER]));
            } else {
                SetSkillPack(0, SkillPack(ids[PlayerSkillParam::SKILL_AI_ATTACK_1]));
            }
            SetSkillPack(3, SkillPack(ids[PlayerSkillParam::SKILL_TENSION_MAX]));
            break;
    }
}

// 0x8012D628
void CharaStatus::AddParam(BattleParam* param, const BattleParam* add) {
    if (add == 0) {
        return;
    }
    param->mAtk += add->mAtk;
    param->mMAtk += add->mMAtk;
    param->mDef += add->mDef;
    param->mMDef += add->mMDef;
    param->mGuardDefRate *= add->mGuardDefRate;
    param->mGuardMDefRate *= add->mGuardMDefRate;
    param->mRange += add->mRange;
    param->mSpread += add->mSpread;
    param->mShotMax += add->mShotMax;
    param->mReloadTime += add->mReloadTime;
    param->mCriticalRate += add->mCriticalRate;
    param->mPhysicalAvoidRate += add->mPhysicalAvoidRate;
    param->mKnockBackPower += add->mKnockBackPower;
    param->mKnockBackResist += add->mKnockBackResist;
}

// 0x8012D714
void CharaStatus::AddMeanParam(BattleParam* param, const BattleParam* a, const BattleParam* b) {
    if (a == 0 || b == 0) {
        return;
    }
    param->mAtk += (a->mAtk + b->mAtk) / 2.0f;
    param->mMAtk += (a->mMAtk + b->mMAtk) / 2.0f;
    param->mDef += (a->mDef + b->mDef) / 2.0f;
    param->mMDef += (a->mMDef + b->mMDef) / 2.0f;
    param->mGuardDefRate *= (a->mGuardDefRate + b->mGuardDefRate) / 2.0f;
    param->mGuardMDefRate *= (a->mGuardMDefRate + b->mGuardMDefRate) / 2.0f;
    param->mRange += (a->mRange + b->mRange) / 2.0f;
    param->mSpread += (a->mSpread + b->mSpread) / 2.0f;
    param->mShotMax += (a->mShotMax + b->mShotMax) / 2;
    param->mReloadTime += (a->mReloadTime + b->mReloadTime) / 2;
    param->mCriticalRate += (a->mCriticalRate + b->mCriticalRate) / 2.0f;
    param->mPhysicalAvoidRate += (a->mPhysicalAvoidRate + b->mPhysicalAvoidRate) / 2.0f;
    param->mKnockBackPower += (a->mKnockBackPower + b->mKnockBackPower) / 2;
    param->mKnockBackResist += (a->mKnockBackResist + b->mKnockBackResist) / 2;
}

// 0x8012D8B8
void CharaStatus::ResetHpMp() {
    mHP = mBaseParam.mMaxHP;
    if (mOwner != 0 && mOwner->IsPlayer()) {
        mMP = 0.0f;
    } else {
        mMP = mBaseParam.mMaxMP;
    }
    ClearCondition(0xFFFFFFFF);
    if (mOwner != 0) {
        mOwner->ClearConditionEffect();
    }
    mLevelGuardCount = CalcBuffSPTotal(db::wp::SP_TYPE_LVGUARD, -1);
    mDefenseDownRate = 0.0f;
    mShownHP = mHP;
    mSkillFlags = 0;
}

inline int CharaStatus::GetSlowStage() const {
    int stage = mHateAttLv;
    if (CheckCondition(COND_SLOW)) {
        stage += 3;
    } else if (CheckCondition(COND_WEAK_SLOW)) {
        stage += 2;
    }
    if (CheckCondition(COND_GATHERING_SLOW)) {
        stage += 4;
    }
    return stage;
}

// 0x8012DB04
float CharaStatus::GetMotionSpeedRate() const {
    int stage = GetSlowStage();
    float speed = 1.0f - 0.1f * stage;
    if ((mImmuneCondition & COND_SLOW) == 0 && (mImmuneCondition & COND_GATHERING_SLOW) == 0) {
        if (CheckCondition(COND_HATE) && mHateAttTime < 180.0f) {
            speed = MIN(MAX(speed - 0.6f * (180.0f - mHateAttTime) / 180.0f, 0.05f), 1.0f);
        }
        if (CheckCondition(COND_HATE) && mOwner != 0) {
            if (mOwner->mAIData.GetTarget() != 0 &&
                mOwner->mAIData.GetTarget()->mStatus.FindBuffSP(db::wp::SP_TYPE_GATHERINGSLOW) != 0) {
                int rate = mOwner->mAIData.GetTarget()->mStatus.CalcBuffSPTotal(db::wp::SP_TYPE_GATHERINGSLOW, -1);
                speed = MIN(MAX(speed - 0.1f * rate / 100.0f, 0.05f), 1.0f);
            }
        }
    }
    if (CheckCondition(COND_STOP)) {
        speed = 0.05f;
    }
    return speed;
}

// 0x8012DD70
void CharaStatus::SetDead() {
    if (CheckCondition(COND_DEAD)) {
        return;
    }
    mHP = 0.0f;
    if (CheckCondition(COND_SHADE)) {
        mOwner->EndShade();
    }
    if (CheckCondition(COND_CHARM)) {
        mOwner->EndCharm();
    }
    if (CheckCondition(COND_STONE)) {
        mOwner->EndStone();
    }
    ClearCondition(0xFFFFFFFF);
    mCondition |= COND_DEAD;
    if (mLevelGuardCount <= 0 && mLife > 0) {
        mLife--;
    }
    mDefenseDownRate = 0.0f;
    mHateAttLv = 0;
    mHateAttTime = 0.0f;
    mHateAttRest = 0.0f;
}

// 0x8012DF7C
void CharaStatus::ApplyDamage(int damage, unsigned int condition, const db::SkillBase* skill) {
    int recover = 0;
    int isInstant = 0;
    int isPermanent = 0;
    int show = 0;
    int time = 0;
    if (skill != 0) {
        recover = skill->mType == db::Skill::TYPE_RECOVER;
        time = skill->mCondition.mTime;
        isInstant = (skill->mFlags & db::Skill::FLAG_INSTANT_CONDITION) == db::Skill::FLAG_INSTANT_CONDITION;
        isPermanent = (skill->mFlags & db::Skill::FLAG_PERMANENT_CONDITION) == db::Skill::FLAG_PERMANENT_CONDITION;
        show = (skill->mFlags & db::Skill::FLAG_NO_CONDITION_POPUP) != db::Skill::FLAG_NO_CONDITION_POPUP;
    }
    if (!CheckCondition(COND_INVINCIBLE) || (skill != 0 && IsHealMagic(skill))) {
        if (!recover && (condition & COND_DEAD) == COND_DEAD && isInstant) {
            mHP = 0.0f;
        } else {
            mHP -= damage;
        }
        ClampHpMp();
        if (mHP <= 0.0f) {
            SetDead();
            return;
        }
    }
    int change = SetConditionChange(condition, time, recover, damage, isInstant, isPermanent, show);
    if (change != 0 && mOwner != 0 && GameTask::Order() != 0 && GameTask::Order()->IsBattle() &&
        BattleTask::Order() != 0) {
        if (change > 0) {
            if (mOwner->IsEnemy()) {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_BAD_CONDITION, mOwner, 0, 0);
            } else {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_FRIEND_BAD_CONDITION, mOwner, 0, 0);
            }
        } else if (change < 0) {
            if (mOwner->IsEnemy()) {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_BAD_CONDITION_REGIST, mOwner, 0, 0);
            } else {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_FRIEND_BAD_CONDITION_REGIST, mOwner, 0, 0);
            }
        }
    }
}

inline void CharaStatus::AddSkillParam(const db::SkillBase* skill) {
    float magic;
    float attack;
    magic = attack = skill->mStatusChange.mRates[0] / 100.0f;
    if ((skill->mFlags & db::Skill::FLAG_POWERFUL) == db::Skill::FLAG_POWERFUL) {
        attack = 0.0f;
    }
    if ((skill->mFlags & db::Skill::FLAG_NO_MAGIC_RATE) == db::Skill::FLAG_NO_MAGIC_RATE) {
        magic = 0.0f;
    }
    mBaseParam.mAtk += mBaseParam.mAtk * attack;
    mBaseParam.mMAtk += mBaseParam.mMAtk * magic;
    float defense = skill->mStatusChange.mRates[1] / 100.0f;
    mBaseParam.mDef += mBaseParam.mDef * defense;
    mBaseParam.mMDef += mBaseParam.mMDef * defense;
    mSkillFlags |= skill->mFlags;
}

// 0x8012E244
void CharaStatus::ApplyBufferedSkill(const db::SkillBase* skill) {
    if (mOwner != 0 && mOwner->GetRemote()) {
        AddSkillParam(skill);
        return;
    }
    if (skill->mStatusChange.mRates[2] < 0.0f) {
        if (mOwner->GetParam()->CheckParamFlag(CharaParamBase::FLAG_RESIST_CIRCLE)) {
            mBaseParam.mHPRecovery -= 0.0001f;
        } else if (GetStrongestResistance(skill->mAttributes, this, 0) <= 0.0f) {
            mBaseParam.mHPRecovery += skill->mStatusChange.mRates[2] / 100.0f;
        }
    } else {
        mBaseParam.mHPRecovery += skill->mStatusChange.mRates[2] / 100.0f;
    }
    mBaseParam.mMPRecovery += skill->mStatusChange.mRates[3] / 100.0f;
    AddSkillParam(skill);
    int recover = 0;
    if (IsHealMagic(skill)) {
        recover = 1;
    }
    SetConditionChange(skill->mCondition.mFlags, skill->mCondition.mTime, recover, 0,
                       (skill->mFlags & db::Skill::FLAG_INSTANT_CONDITION) == db::Skill::FLAG_INSTANT_CONDITION,
                       (skill->mFlags & db::Skill::FLAG_PERMANENT_CONDITION) == db::Skill::FLAG_PERMANENT_CONDITION,
                       (skill->mFlags & db::Skill::FLAG_NO_CONDITION_POPUP) != db::Skill::FLAG_NO_CONDITION_POPUP);
}

// 0x8012E534
bool CharaStatus::IsInvincible() const {
    return (mCondition & COND_INVINCIBLE) != 0;
}

// CTRL_SUB_CHARGE and CTRL_SUB_CHARGE_ATTACK keep the MP from rising. Inlined in CharaStatus::Update,
// the name is descriptive.
static inline bool IsFree(const CharaTask* chara) {
    bool free = true;
    if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
        switch (chara->GetCtrlModeSub()) {
            case CharaTask::CTRL_SUB_CHARGE:
            case CharaTask::CTRL_SUB_CHARGE_ATTACK:
                free = false;
                break;
        }
    }
    return free;
}

// 0x8012E540
void CharaStatus::Update() {
    if (!CheckCondition(COND_INVINCIBLE) && (mCondition & COND_DEAD) != COND_DEAD && mOwner != 0 &&
        !mOwner->GetRemote()) {
        mHP += mBaseParam.mMaxHP * mBaseParam.mHPRecovery / 30.0f;
        if (mHP < 1.0f) {
            CharaTask* attacker = 0;
            const atn::static_vector<CharaTask::BufferedSkill, 8>& skills = mOwner->mBufferedSkills;
            for (const CharaTask::BufferedSkill* p = skills.begin(); p != skills.end(); p++) {
                if (IsMagicCircle(p->mSkill) && p->mSkill->mStatusChange.mRates[2] < 0.0f &&
                    (p->mSkill->mFlags & db::Skill::FLAG_POWERFUL) == db::Skill::FLAG_POWERFUL) {
                    attacker = p->mChara;
                    break;
                }
            }
            if (attacker != 0 && BattleTask::Order() != 0) {
                unsigned char old = 0;
                if (MP::Manager2::instance_ != 0) {
                    old = MP::Manager2::instance_->mIsOwnDamage;
                    if (!old) {
                        MP::Manager2::instance_->SetOwnDamage(1);
                    }
                }
                BattleTask::instance_->ExecDeadDamage(attacker, mOwner, -mOwner->GetDirection());
                if (MP::Manager2::instance_ != 0) {
                    MP::Manager2::instance_->SetOwnDamage(old);
                }
            } else {
                mHP = 1.0f;
            }
        } else {
            mHP = MIN(mHP, mBaseParam.mMaxHP);
        }
    }
    if (!CheckCondition(COND_DEAD) && !CheckCondition(COND_NO_SKILL_GAUGE)) {
        if (mOwner != 0 && mOwner->IsPlayer()) {
            if (mOwner->GetAIData()->mBattleMode != 0 && IsFree(mOwner)) {
                float rate = BattleTask::Order() != 0 ? BattleTask::instance_->GetPlayerMPRecoveryRate(mOwner) : 1.0f;
                if (FindBuffSP(db::wp::SP_TYPE_GAUGE_REC_UP) != 0) {
                    rate *= 1.0f + CalcBuffSPTotal(db::wp::SP_TYPE_GAUGE_REC_UP, -1) / 100.0f;
                }
                mMP += rate * (mBaseParam.mMaxMP * mBaseParam.mMPRecovery / 30.0f);
            }
        } else {
            mMP += mBaseParam.mMaxMP * mBaseParam.mMPRecovery / 30.0f;
        }
        if (mMP > mBaseParam.mMaxMP) {
            mMP = mBaseParam.mMaxMP;
        }
        if (mMP < 0.0f) {
            mMP = 0.0f;
        }
    }
    for (int i = 0; i < 32; i++) {
        int bit = 1 << i;
        if (CheckCondition(bit) && mConditionTimes[i] > 0) {
            mConditionTimes[i]--;
            if (mOwner != 0 && mOwner->IsPlayer()) {
                if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE) &&
                    (bit & COND_PARALYSIS) == bit) {
                    mConditionTimes[i] -= 4;
                }
                mConditionTimes[i] = MAX(mConditionTimes[i], 0);
            }
            if (mConditionTimes[i] == 0) {
                ClearCondition(1 << i);
                if ((bit & COND_POISON) == bit) {
                    atn::Vector3 direction(0.0f, 0.0f, -0.001f);
                    direction.Transform(atn::RotMatrixY(mOwner->GetRotation().y));
                    mOwner->SetDead();
                    mOwner->StartKnockdown(direction, -1, 0);
                } else if ((bit & (1 << 31)) == bit) {
                    mOwner->StartBombDead();
                } else if ((bit & COND_PARALYSIS) == bit) {
                    mOwner->StartRestoreParalyzed();
                } else if ((bit & COND_WEAK_POISON) == bit) {
                    mOwner->EndWeakPoison();
                } else if ((bit & COND_CONFUSION) == bit) {
                    mOwner->EndConfusion();
                } else if ((bit & COND_BETOBETO) == bit) {
                    mOwner->EndBetobeto();
                } else if ((bit & COND_SILENCE) == bit) {
                    mOwner->EndSilence();
                } else if ((bit & COND_CHARM) == bit) {
                    mOwner->EndCharm();
                } else if ((bit & COND_GUARD_BREAK) == bit) {
                    mOwner->EndGuardBreak();
                    mDefenseDownRate = 0.0f;
                } else if ((bit & COND_LEVEL_DOWN) == bit) {
                    mOwner->EndLevelDown();
                } else if ((bit & COND_SLIP) == bit) {
                    if (BattleTask::Order() != 0) {
                        BattleTask::Order()->StopSlipEfp(mOwner->GetModel());
                    }
                }
            }
            if ((bit & COND_WEAK_POISON) == bit && mConditionTimes[i] % 90 == 0) {
                Battle::ApplyResult result;
                result.mKind = Battle::ApplyResult::KIND_HIT;
                result.mAmount = MAX(mBaseParam.mMaxHP / 20, 1);
                if (mHP <= result.mAmount) {
                    result.mAmount = mHP - 1.0f;
                }
                if (result.mAmount > 0) {
                    if (BattleTask::Order() != 0) {
                        BattleTask::Order()->PopupDamage(result, mOwner->GetPopupDefaultPos(), 0, mOwner, 0, 0);
                    }
                    if (mOwner == 0 || !mOwner->GetRemote()) {
                        ApplyDamage(result.mAmount, 0, 0);
                    }
                }
            }
        }
    }
    if (SkillEffectManager::GetInstance() != 0 && !SkillEffectManager::GetInstance()->IsPausedTask() &&
        !SkillEffectManager::GetInstance()->IsFreezeTask() && HasTensionTime() &&
        !(mOwner->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
          mOwner->GetCtrlModeSub() == CharaTask::CTRL_SUB_OVERDRIVE)) {
        mTensionTime -= atn::RenderConfig::instance_->GetFrameStep();
    }
    db::wp::BuffSP* buff = mBuffSPs.begin();
    while (buff != mBuffSPs.end()) {
        if (buff->mCount == 0) {
            mBuffSPs.erase(buff);
        } else if (buff->mCount > 0) {
            buff->mCount--;
            buff++;
        } else {
            buff++;
        }
    }
    if (CheckCondition(COND_HATE)) {
        mHateAttTime += atn::RenderConfig::instance_->GetFrameStep();
    } else if (mHateAttLv > 0) {
        mHateAttRest -= atn::RenderConfig::instance_->GetFrameStep();
        if (mHateAttRest < 0.0f) {
            mHateAttLv = 0;
        }
    }
    mShownHP += MIN(0.005f * mHP, mHP - mShownHP);
}

// 0x8012F034
void CharaStatus::AddTension(float rate) {
    static const float sRates[5] = {0.6f, 0.8f, 1.0f, 1.2f, 1.4f};
    if (mOwner->IsMainChara()) {
        if (GetCharaSkill(mOwner, PlayerSkillParam::SKILL_TENSION_MAX) == 0) {
            return;
        }
    } else if (mSkillPacks[3].mSkillIds[0] <= 0) {
        return;
    }
    float before = mTension;
    rate *= mTensionRate;
    rate *= 1.0f + CalcBuffSPTotal(db::wp::SP_TYPE_TENSIONUP, -1) / 100.0f;
    if (mOwner != 0 && mOwner->GetCharaId() == db::CHARA_ID_ELZA) {
        rate *= sRates[MIN(4, mGrowth.mEffectValues[0])];
    }
    mTension += rate;
    if (before < 1.0f && mTension >= 1.0f) {
        mOwner->PlayTensionMaxEfp();
    }
}

// 0x8012F188
void CharaStatus::AddExplosion(float rate) {
    if (GameTask::Order() != 0 && !GameTask::Order()->IsBattle()) {
        return;
    }
    if (mOwner == 0 || !mOwner->GetAttractHate()) {
        return;
    }
    if (!IsLearnedSkill(db::SKILL_GROWTH_GATHERING_BURST_1, 0)) {
        return;
    }
    float max = 10.0f;
    if (!IsLearnedSkill(db::SKILL_GROWTH_GATHERING_BURST_3, 0)) {
        max = 5.0f;
        if (!IsLearnedSkill(db::SKILL_GROWTH_GATHERING_BURST_2, 0)) {
            max = 3.0f;
        }
    }
    int before = GetExplosionStage();
    float scale = 1.0f;
    if (mOwner->HasBufferedSkill(0, db::Skill::FLAG_HASTE)) {
        scale *= 1.5f;
    }
    mExplosion = MIN(MAX(mExplosion + rate * scale, 0.0f), max - 0.1f);
    int after = GetExplosionStage();
    if (before < after && after > 1 && BattleTask::Order() != 0) {
        BattleTask::instance_->StopExplosionLevelEfp(mOwner);
        BattleTask::instance_->PlayExplosionLevelEfp(mOwner, mOwner->GetModel(), after - 1);
    }
}

// 0x8012F3D8
int CharaStatus::GetExplosionStage() const {
    if (mOwner == 0 || !mOwner->GetAttractHate()) {
        return 0;
    }
    if (mExplosion < 0.0f) {
        return 0;
    }
    if (mExplosion < 3.0f) {
        return 1;
    }
    if (mExplosion < 5.0f) {
        return 2;
    }
    return 3;
}

// 0x8012F440
int CharaStatus::SetConditionChange(unsigned int condition, int time, int clear, int damage, int instant, int permanent,
                                    int show) {
    unsigned int before = mCondition;
    if (damage > 0) {
        ClearCondition(COND_SLEEP);
    }
    if (clear != 0) {
        if (permanent != 0 || (mPermanentCondition & condition) == 0) {
            ClearCondition(condition);
        } else {
            for (int i = 0; i < 32; i++) {
                unsigned int bit = 1 << i;
                if ((condition & bit) == bit && (mPermanentCondition & bit) != bit) {
                    ClearCondition(bit);
                }
            }
        }
    } else {
        SetCondition(condition, permanent);
    }
    int change = 0;
    unsigned int immune = mImmuneCondition | mSkillImmuneCondition;
    if ((before & COND_DEAD) == COND_DEAD && (mCondition & COND_DEAD) != COND_DEAD) {
        mOwner->SetTaskPause(0);
        mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
        if (mOwner->IsPlayer()) {
            mOwner->StartRevival(45);
        } else {
            mOwner->StartRevival(15);
        }
        if (mLevelGuardCount > 0) {
            mLevelGuardCount--;
        }
    }
    if ((before & COND_DEAD) != COND_DEAD && (mCondition & COND_DEAD) == COND_DEAD) {
        mCondition &= ~COND_DEAD;
        SetDead();
    }
    if ((before & COND_POISON) == COND_POISON && (mCondition & COND_POISON) != COND_POISON) {
        mOwner->EndPoison();
    } else if ((before & COND_POISON) != COND_POISON && (mCondition & COND_POISON) == COND_POISON) {
        if ((immune & COND_POISON) == 0 && mOwner->IsBoss() != 1) {
            if (instant != 0) {
                SetConditionWithTime(COND_POISON, 1, permanent);
            } else {
                SetConditionWithTime(COND_POISON, time > 0 ? time : 900, permanent);
            }
            mOwner->StartPoison();
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_POISON);
            }
            change = 1;
        } else {
            ClearCondition(COND_POISON);
            change = -1;
        }
    }
    if ((before & COND_WEAK_POISON) == COND_WEAK_POISON && (mCondition & COND_WEAK_POISON) != COND_WEAK_POISON) {
        mOwner->EndWeakPoison();
    } else if ((before & COND_WEAK_POISON) != COND_WEAK_POISON && (mCondition & COND_WEAK_POISON) == COND_WEAK_POISON) {
        if ((immune & (COND_POISON | COND_WEAK_POISON)) == 0) {
            SetConditionWithTime(COND_WEAK_POISON, time > 0 ? time : 900, permanent);
            mOwner->StartWeakPoison();
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_WEAK_POISON);
            }
            change = 1;
        } else {
            ClearCondition(COND_WEAK_POISON);
            change = -1;
        }
    }
    if ((before & COND_BETOBETO) == COND_BETOBETO && (mCondition & COND_BETOBETO) != COND_BETOBETO) {
        mOwner->EndBetobeto();
    } else if ((before & COND_BETOBETO) != COND_BETOBETO && (mCondition & COND_BETOBETO) == COND_BETOBETO) {
        if ((immune & COND_BETOBETO) == 0) {
            SetConditionWithTime(COND_BETOBETO, time > 0 ? time : 300, permanent);
            mOwner->StartBetobeto();
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_BETOBETO);
            }
            change = 1;
        } else {
            ClearCondition(COND_BETOBETO);
            change = -1;
        }
    }
    if ((before & COND_SHADE) == COND_SHADE && (mCondition & COND_SHADE) != COND_SHADE) {
        mOwner->EndShade();
    } else if ((before & COND_SHADE) != COND_SHADE && (mCondition & COND_SHADE) == COND_SHADE) {
        if ((immune & COND_SHADE) == 0 && (mCondition & COND_STONE) != COND_STONE &&
            (mCondition & COND_CHARM) != COND_CHARM &&
            (mCondition & COND_SLEEP) != COND_SLEEP && !mOwner->IsPlayer()) {
            if (mOwner->GetType() == CharaTask::TYPE_ENEMY) {
                mOwner->StartShade(0);
                change = 1;
            } else if (mOwner->IsPlayer() || mOwner->GetType() == CharaTask::TYPE_FRIEND) {
                mOwner->StartShade(1);
                change = 1;
            }
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_SHADE);
            }
        } else {
            ClearCondition(COND_SHADE);
            change = -1;
        }
    }
    if ((before & COND_STONE) == COND_STONE && (mCondition & COND_STONE) != COND_STONE) {
        mOwner->EndStone();
    } else if ((before & COND_STONE) != COND_STONE && (mCondition & COND_STONE) == COND_STONE) {
        if ((immune & COND_STONE) == 0) {
            if (instant != 0) {
                mOwner->StartStone(1);
            } else {
                mOwner->StartStoneTimer();
            }
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_STONE);
            }
            change = 1;
        } else {
            ClearCondition(COND_STONE);
            change = -1;
        }
    }
    if ((before & COND_PARALYSIS) == COND_PARALYSIS && (mCondition & COND_PARALYSIS) != COND_PARALYSIS) {
        mOwner->StartRestoreParalyzed();
    } else if (clear == 0 && (condition & COND_PARALYSIS) == COND_PARALYSIS) {
        if ((immune & COND_PARALYSIS) == 0 && (mCondition & COND_STONE) != COND_STONE &&
            (mCondition & COND_SHADE) != COND_SHADE &&
            (mCondition & COND_DIZZY) != COND_DIZZY &&
            (mCondition & COND_CHARM) != COND_CHARM && (mCondition & COND_SLEEP) != COND_SLEEP) {
            SetConditionWithTime(COND_PARALYSIS, time > 0 ? time : 150, permanent);
            if ((before & COND_PARALYSIS) != COND_PARALYSIS) {
                mOwner->StartParalyzed();
            }
            if ((before & COND_PARALYSIS) != COND_PARALYSIS && show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_PARALYSIS);
            }
            change = 1;
        } else {
            ClearCondition(COND_PARALYSIS);
            change = -1;
        }
    }
    if ((before & COND_CHARM) == COND_CHARM && (mCondition & COND_CHARM) != COND_CHARM) {
        mOwner->EndCharm();
    } else if ((before & COND_CHARM) != COND_CHARM && (mCondition & COND_CHARM) == COND_CHARM) {
        if ((immune & COND_CHARM) == 0 && (mCondition & COND_STONE) != COND_STONE &&
            (mCondition & COND_SHADE) != COND_SHADE &&
            (mCondition & COND_DIZZY) != COND_DIZZY && (mCondition & COND_PARALYSIS) != COND_PARALYSIS &&
            (mCondition & COND_SLEEP) != COND_SLEEP) {
            if (mOwner->IsEnemy()) {
                mOwner->StartCharm(0);
                change = 1;
            } else if (mOwner->IsPlayer() || mOwner->IsFriend()) {
                mOwner->StartCharm(1);
                change = 1;
            }
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_CHARM);
            }
        } else {
            ClearCondition(COND_CHARM);
            change = -1;
        }
    }
    if ((before & COND_SLEEP) == COND_SLEEP && (mCondition & COND_SLEEP) != COND_SLEEP) {
        if (mOwner->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            mOwner->GetCtrlModeSub() == CharaTask::CTRL_SUB_SLEEP) {
            mOwner->StartRestoreSleep();
        }
    } else if ((before & COND_SLEEP) != COND_SLEEP && (mCondition & COND_SLEEP) == COND_SLEEP) {
        if ((immune & COND_SLEEP) == 0) {
            mOwner->StartSleep();
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_SLEEP);
            }
            change = 1;
        } else {
            ClearCondition(COND_SLEEP);
            change = -1;
        }
    }
    if ((before & COND_DIZZY) == COND_DIZZY && (mCondition & COND_DIZZY) != COND_DIZZY) {
        mOwner->StartRestorePiyo();
    } else if ((before & COND_DIZZY) != COND_DIZZY && (mCondition & COND_DIZZY) == COND_DIZZY) {
        if ((immune & COND_DIZZY) == 0 && (mCondition & COND_STONE) != COND_STONE &&
            (mCondition & COND_SHADE) != COND_SHADE &&
            (mCondition & COND_CHARM) != COND_CHARM && (mCondition & COND_PARALYSIS) != COND_PARALYSIS &&
            (mCondition & COND_SLEEP) != COND_SLEEP) {
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_DIZZY);
            }
            change = 1;
        } else {
            ClearCondition(COND_DIZZY);
            change = -1;
        }
    }
    if ((before & COND_PSYCHO) == COND_PSYCHO && (mCondition & COND_PSYCHO) != COND_PSYCHO) {
    } else if ((before & COND_PSYCHO) != COND_PSYCHO && (mCondition & COND_PSYCHO) == COND_PSYCHO) {
        if ((immune & COND_PSYCHO) == 0) {
            change = 1;
        } else {
            ClearCondition(COND_PSYCHO);
            change = -1;
        }
    }
    if ((before & COND_SILENCE) == COND_SILENCE && (mCondition & COND_SILENCE) != COND_SILENCE) {
        mOwner->EndSilence();
    } else if ((before & COND_SILENCE) != COND_SILENCE && (mCondition & COND_SILENCE) == COND_SILENCE) {
        if ((immune & COND_SILENCE) == 0) {
            SetConditionWithTime(COND_SILENCE, time > 0 ? time : 600, permanent);
            mOwner->StartSilence();
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_SILENCE);
            }
            change = 1;
        } else {
            ClearCondition(COND_SILENCE);
            change = -1;
        }
    }
    if ((before & COND_CONFUSION) == COND_CONFUSION && (mCondition & COND_CONFUSION) != COND_CONFUSION) {
        mOwner->EndSilence();  // BUG: EndConfusion was meant
    } else if ((before & COND_CONFUSION) != COND_CONFUSION && (mCondition & COND_CONFUSION) == COND_CONFUSION) {
        if ((immune & COND_CONFUSION) == 0) {
            SetConditionWithTime(COND_CONFUSION, time > 0 ? time : 450, permanent);
            mOwner->StartConfusion();
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_CONFUSION);
            }
            change = 1;
        } else {
            ClearCondition(COND_CONFUSION);
            change = -1;
        }
    }
    if ((before & COND_SLOW) == COND_SLOW && (mCondition & COND_SLOW) != COND_SLOW) {
    } else if ((before & COND_SLOW) != COND_SLOW && (mCondition & COND_SLOW) == COND_SLOW) {
        if ((immune & COND_SLOW) == 0) {
            SetConditionWithTime(COND_SLOW, time > 0 ? time : 600, permanent);
            if (show != 0 &&
                ((before & COND_LEVEL_DOWN) == COND_LEVEL_DOWN || (mCondition & COND_LEVEL_DOWN) != COND_LEVEL_DOWN)) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_SLOW);
            }
            change = 1;
        } else {
            ClearCondition(COND_SLOW);
            change = -1;
        }
    }
    if ((before & COND_WEAK_SLOW) == COND_WEAK_SLOW && (mCondition & COND_WEAK_SLOW) != COND_WEAK_SLOW) {
    } else if ((before & COND_WEAK_SLOW) != COND_WEAK_SLOW && (mCondition & COND_WEAK_SLOW) == COND_WEAK_SLOW) {
        if ((immune & (COND_SLOW | COND_WEAK_SLOW)) == 0) {
            SetConditionWithTime(COND_WEAK_SLOW, time > 0 ? time : 600, permanent);
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_WEAK_SLOW);
            }
            change = 1;
        } else {
            ClearCondition(COND_WEAK_SLOW);
            change = -1;
        }
    }
    if ((before & COND_GUARD_BREAK) == COND_GUARD_BREAK && (mCondition & COND_GUARD_BREAK) != COND_GUARD_BREAK) {
        mOwner->EndGuardBreak();
    } else if ((before & COND_GUARD_BREAK) != COND_GUARD_BREAK && (mCondition & COND_GUARD_BREAK) == COND_GUARD_BREAK) {
        if ((immune & COND_GUARD_BREAK) == 0) {
            BattleTask::Order()->PlayDefenseDownStartEfp(mOwner, mOwner->GetModel());
            SetConditionWithTime(COND_GUARD_BREAK, time > 0 ? time : 600, permanent);
            mOwner->StartGuardBreak();
            if (permanent != 0) {
                mDefenseDownRate = 0.2f;
            } else {
                mDefenseDownRate = 0.1f;
            }
        } else {
            ClearCondition(COND_GUARD_BREAK);
            mDefenseDownRate = 0.0f;
        }
    }
    if ((before & COND_SHIELD_BREAK) == COND_SHIELD_BREAK && (mCondition & COND_SHIELD_BREAK) != COND_SHIELD_BREAK) {
    } else if ((before & COND_SHIELD_BREAK) != COND_SHIELD_BREAK &&
               (mCondition & COND_SHIELD_BREAK) == COND_SHIELD_BREAK) {
        if ((immune & COND_SHIELD_BREAK) == 0) {
            BattleTask::Order()->PlayDefenseDownStartEfp(mOwner, mOwner->GetModel());
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_SHIELD_BREAK);
            }
            SetConditionWithTime(COND_SHIELD_BREAK, -1, permanent);
            change = 1;
        } else {
            ClearCondition(COND_SHIELD_BREAK);
            change = -1;
        }
    }
    if ((before & COND_LEVEL_DOWN) == COND_LEVEL_DOWN && (mCondition & COND_LEVEL_DOWN) != COND_LEVEL_DOWN) {
        mOwner->EndLevelDown();
    } else if ((before & COND_LEVEL_DOWN) != COND_LEVEL_DOWN && (mCondition & COND_LEVEL_DOWN) == COND_LEVEL_DOWN) {
        if ((immune & COND_LEVEL_DOWN) == 0) {
            SetConditionWithTime(COND_LEVEL_DOWN, time > 0 ? time : 600, permanent);
            mOwner->StartLevelDown();
            if (show != 0 && ((before & COND_STOP) == COND_STOP || (mCondition & COND_STOP) != COND_STOP)) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_LEVEL_DOWN);
            }
            change = 1;
        } else {
            ClearCondition(COND_LEVEL_DOWN);
            change = -1;
        }
    }
    if ((before & COND_STOP) == COND_STOP && (mCondition & COND_STOP) != COND_STOP) {
    } else if ((before & COND_STOP) != COND_STOP && (mCondition & COND_STOP) == COND_STOP) {
        if ((immune & COND_STOP) == 0) {
            SetConditionWithTime(COND_STOP, time > 0 ? time : 240, permanent);
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_STOP);
            }
            change = 1;
        } else {
            ClearCondition(COND_STOP);
            change = -1;
        }
    }
    if ((before & COND_GATHERING_SLOW) == COND_GATHERING_SLOW &&
        (mCondition & COND_GATHERING_SLOW) != COND_GATHERING_SLOW) {
    } else if ((before & COND_GATHERING_SLOW) != COND_GATHERING_SLOW &&
               (mCondition & COND_GATHERING_SLOW) == COND_GATHERING_SLOW) {
        if ((immune & (COND_SLOW | COND_GATHERING_SLOW)) == 0) {
            SetConditionWithTime(COND_GATHERING_SLOW, time > 0 ? time : 600, permanent);
            if (show != 0 && ((before & COND_STOP) == COND_STOP || (mCondition & COND_STOP) != COND_STOP)) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_GATHERING_SLOW);
            }
            change = 1;
        } else {
            ClearCondition(COND_GATHERING_SLOW);
            change = -1;
        }
    }
    if ((before & COND_SLIP) == COND_SLIP && (mCondition & COND_SLIP) != COND_SLIP) {
        if (BattleTask::Order() != 0) {
            BattleTask::Order()->StopSlipEfp(mOwner->GetModel());
        }
    } else if ((before & COND_SLIP) != COND_SLIP && (mCondition & COND_SLIP) == COND_SLIP) {
        if ((immune & COND_SLIP) == 0) {
            if (BattleTask::Order() != 0) {
                BattleTask::Order()->PlaySlipEfp(mOwner->GetModel(), mOwner->GetModel(),
                                                 mOwner->GetConditionEffScale());
            }
            SetConditionWithTime(COND_SLIP, time > 0 ? time : 240, permanent);
            if (show != 0) {
                BattleTask::Order()->PopupCondition(mOwner->GetCapsuleCenter(), COND_SLIP);
            }
            change = 1;
        } else {
            ClearCondition(COND_SLIP);
            change = -1;
        }
    }
    if (mOwner != 0 && BattleTask::Order() != 0 && show != 0) {
        atn::Vector3 position;
        const atn::Matrix3x4* matrix = mOwner->GetModel()->GetNodeMatrix("spine1");
        if (matrix == 0) {
            matrix = mOwner->GetModel()->GetNodeMatrix("hips");
        }
        if (matrix != 0) {
            position = atn::GetTranslation(*matrix);
        } else {
            position = mOwner->GetPosition();
        }
        BattleTask::instance_->PlayConditionEffect(position, mOwner->GetRotation(), before, mCondition, mOwner);
    }
    return change;
}

// 0x8013310C
void CharaStatus::SetCondition(unsigned int condition, int permanent) {
    mCondition |= condition;
    if (permanent != 0) {
        mPermanentCondition |= condition;
    }
}

// 0x80133130
void CharaStatus::SetConditionWithTime(unsigned int condition, int time, int permanent) {
    SetCondition(condition, permanent);
    for (int i = 0; i < 32; i++) {
        if ((condition & (1 << i)) == (1 << i)) {
            mConditionTimes[i] = time;
        }
    }
}

// 0x8013322C
void CharaStatus::ClearCondition(unsigned int condition) {
    mCondition &= ~condition;
    mPermanentCondition &= ~condition;
    for (int i = 0; i < 32; i++) {
        if ((condition & (1 << i)) == (1 << i)) {
            mConditionTimes[i] = 0;
        }
    }
    UpdateWeaponCondition();
}

// 0x801333A4
int CharaStatus::GetConditionCount(unsigned int condition) const {
    for (int i = 0; i < 32; i++) {
        if ((condition & (1 << i)) == (1 << i)) {
            return mConditionTimes[i];
        }
    }
    return -1;
}

// 0x801333E4
void CharaStatus::ClampHpMp() {
    mHP = MIN(MAX(mHP, 0.0f), mBaseParam.mMaxHP);
    mMP = MIN(MAX(mMP, 0.0f), mBaseParam.mMaxMP);
}

// 0x801334CC
int CharaStatus::GetNextLevelExp(int level) {
    if (level >= 99) {
        return 0;
    }
    return 50.0f * powf(MIN(69, level), 2.0f);
}

// 0x8013354C
int CharaStatus::AddExp(int exp, CharaGrowth* growth) {
    int oldLevel = mNakedParam.mLv;
    if (oldLevel >= 99) {
        return 0;
    }
    exp += (int)(exp * CalcBuffSPTotal(db::wp::SP_TYPE_XPUP, -1) / 100.0f);
    int num = 0;
    int next = GetNextLevelExp(oldLevel);
    mGrowth.mTotalExp += exp;
    mGrowth.mExp += exp;
    while (mGrowth.mExp >= next) {
        if (mNakedParam.mLv >= 99) {
            break;
        }
        mNakedParam.mLv++;
        mGrowth.mLv += 1.0f;
        mGrowth.mExp -= next;
        next = GetNextLevelExp(mNakedParam.mLv);
        num++;
    }
    if (num > 0) {
        CalcNakedParam();
    }
    if (num > 0) {
        CharaParam before;
        CalcLevelParam(&before, oldLevel, 0, mOwner->GetParam()->mGrowthCurveId);
        CharaParam after;
        CalcLevelParam(&after, mNakedParam.mLv, 0, mOwner->GetParam()->mGrowthCurveId);
        growth->mLv = after.mLv - before.mLv;
        growth->mMaxHP = after.mMaxHP - before.mMaxHP;
        growth->mAtk = after.mAtk - before.mAtk;
        growth->mDef = after.mDef - before.mDef;
        growth->mMAtk = after.mMAtk - before.mMAtk;
        growth->mMDef = after.mMDef - before.mMDef;
        growth->mAgi = after.mAgi - before.mAgi;
    }
    return num;
}

// 0x80133B30
void CharaStatus::SetLevelOffset(int levelOffset) {
    bool higher = levelOffset > mLevelOffset;
    mLevelOffset = levelOffset;
    CalcNakedParam();
    CalcBaseParam();
    if (!higher) {
        mHP = MIN(mHP, mBaseParam.mMaxHP);
    }
}

// 0x80133BD8
int CharaStatus::CalcLevel(int useTableInMp) const {
    int level = mBaseParam.mLv;
    if (GameTask::Order() != 0 && GameTask::Order()->mChapterTable != 0) {
        level = GameTask::Order()->mChapterTable->mLevel;
        level += mBaseParam.mLevelAdd;
        level += GameTask::Order()->GetDungeonLevel(true);
    }
    if (db::GetGrowthCurve(mOwner->GetParam()->mGrowthCurveId) != 0) {
        if (mOwner->IsBoss() == 1 || mOwner->GetParam()->CheckParamFlag(CharaParamBase::FLAG_BOSS_LEVEL)) {
            level += Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mLevelAddBoss;
        } else {
            level += Config::instance_->mDifficulty[Config::instance_->mCurrentLevel].mLevelAdd;
        }
    }
    level += (int)mGrowth.mLv;
    if (MP::Manager2::instance_ == 0 || useTableInMp != 0) {
        const LevelEntry* entry = FindLevelEntry(mOwner->GetCharaId());
        if (entry != 0) {
            if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) == 0) {
                level = entry->mLevel0;
            } else {
                level = entry->mLevel1;
            }
        }
    }
    if (MP::Manager2::instance_ == 0 && mOwner != 0 && mOwner->IsEnemy()) {
        if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) == 0) {
            level = MIN(69, MAX(1, level));
        } else {
            level = MIN(999, MAX(1, level));
        }
    }
    return MAX(1, level);
}

// 0x80133E24
void CharaStatus::RemoveWeaponSP(int type, int condition) {
    db::wp::SP* sp = mSPs.begin();
    while (sp != mSPs.end()) {
        if ((condition < 0 || sp->mCondition == condition) && (type < 0 || sp->mType == type)) {
            mSPs.erase(sp);
        } else {
            sp++;
        }
    }
}

// 0x80133EE8
db::wp::SP* CharaStatus::FindWeaponSP(int type) {
    for (unsigned int i = 0; i < mSPs.size(); i++) {
        db::wp::SP& sp = mSPs[i];
        if (sp.mType == type) {
            return &sp;
        }
    }
    return 0;
}

// 0x80133F18
int CharaStatus::CalcWeaponSPTotal(int type, int condition) const {
    int sum = 0;
    for (unsigned int i = 0; i < mSPs.size(); i++) {
        const db::wp::SP& sp = mSPs[i];
        if ((type < 0 || sp.mType == type) && (condition < 0 || sp.mCondition == condition)) {
            sum += sp.mValue;
        }
    }
    return sum;
}

// 0x80133F6C
int CharaStatus::GetWeaponSPNum(int type, int condition) const {
    int count = 0;
    for (unsigned int i = 0; i < mSPs.size(); i++) {
        const db::wp::SP& sp = mSPs[i];
        if ((type < 0 || sp.mType == type) && (condition < 0 || sp.mCondition == condition)) {
            count++;
        }
    }
    return count;
}

// Element of mBuffSPs with this type and mSource or null (inlined, the name is descriptive).
inline db::wp::BuffSP* CharaStatus::FindBuff(int type, unsigned int source) {
    for (unsigned int i = 0; i < mBuffSPs.size(); i++) {
        db::wp::BuffSP& buff = mBuffSPs[i];
        if (buff.mSP->mType == type && buff.mSource == source) {
            return &buff;
        }
    }
    return 0;
}

// 0x80133FBC
void CharaStatus::AddBuffSP(const db::wp::BuffSP& buff, int merge) {
    if (merge != 0) {
        db::wp::BuffSP* found = FindBuff(buff.mSP->mType, buff.mSource);
        if (found != 0) {
            found->mCount = buff.mCount;
            return;
        }
    }
    if (!mBuffSPs.full()) {
        mBuffSPs.push_back(buff);
    }
}

// 0x8013407C
void CharaStatus::ClearBuffSP() {
    if (mOwner == 0) {
        return;
    }
    db::wp::BuffSP* buff = mBuffSPs.begin();
    while (buff != mBuffSPs.end()) {
        if (buff->mOwner == mOwner) {
            mBuffSPs.erase(buff);
        } else {
            buff++;
        }
    }
}

// 0x80134134
const db::wp::BuffSP* CharaStatus::FindBuffSP(int type) const {
    for (unsigned int i = 0; i < mBuffSPs.size(); i++) {
        const db::wp::BuffSP& buff = mBuffSPs[i];
        if (buff.mSP->mType == type) {
            return &buff;
        }
    }
    return 0;
}

// 0x80134168
int CharaStatus::CalcBuffSPTotal(int type, int condition) const {
    int sum = 0;
    for (unsigned int i = 0; i < mBuffSPs.size(); i++) {
        const db::wp::BuffSP& buff = mBuffSPs[i];
        if (buff.mSP->mType == type && (condition < 0 || buff.mSP->mCondition == condition)) {
            sum += buff.mSP->mValue;
        }
    }
    return sum;
}

// 0x801341B8
int CharaStatus::CalcBuffSPRateTotal(int type, int condition) const {
    int sum = 0;
    for (unsigned int i = 0; i < mBuffSPs.size(); i++) {
        const db::wp::BuffSP& buff = mBuffSPs[i];
        if (buff.mSP->mType == type && (condition < 0 || buff.mSP->mCondition == condition)) {
            sum += buff.mSP->mRate;
        }
    }
    return sum;
}

// 0x80134208
bool CharaStatus::IsJobFighter() const {
    return mOwner->GetParam()->mJob == CharaParam::JOB_FIGHTER || mOwner->GetParam()->mJob == CharaParam::JOB_NONE;
}

// 0x80134234
bool CharaStatus::IsJobDoubleSword() const {
    return mOwner->GetParam()->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD;
}

// 0x80134250
bool CharaStatus::IsJobArcher() const {
    return mOwner->GetParam()->mJob == CharaParam::JOB_ARCHER;
}

// 0x80134270
bool CharaStatus::IsJobMagic() const {
    return mOwner->GetParam()->mJob == CharaParam::JOB_MAGIC;
}

// 0x80134290
bool CharaStatus::IsJobHeal() const {
    return mOwner->GetParam()->mJob == CharaParam::JOB_HEAL;
}

// 0x801342B0
bool CharaStatus::IsJobHealSecond() const {
    return mOwner->GetParam()->mJob == CharaParam::JOB_HEAL;
}

// 0x801342D0
void CharaStatus::ApplyDoping(const db::Item* item, int growthKind) {
    float value = 0.0f;
    int kind = item->mDoping.mKind;
    float add = item->mDoping.mValue;
    if (1 <= kind && kind <= 7) {
        value = add;
        kind = growthKind;
    } else if (8 <= kind && kind <= 10) {
        if (db::GetSkillGrowth(growthKind) != 0) {
            value = add;
        }
    } else if (kind == db::itm::DOPING_TYPE_ARROW_DAMAGE) {
        value = add;
    }
    int message = -1;
    switch (kind) {
        case db::itm::DOPING_TYPE_PATK:
            mGrowth.mAtk += value;
            mNakedParam.mAtk += value;
            mBaseParam.mAtk += value;
            message = BattleTask::LOG_EVENT_DOPING_ATK;
            break;
        case db::itm::DOPING_TYPE_PDEF:
            mGrowth.mDef += value;
            mNakedParam.mDef += value;
            mBaseParam.mDef += value;
            message = BattleTask::LOG_EVENT_DOPING_DEF;
            break;
        case db::itm::DOPING_TYPE_MATK:
            mGrowth.mMAtk += value;
            mNakedParam.mMAtk += value;
            mBaseParam.mMAtk += value;
            message = BattleTask::LOG_EVENT_DOPING_MATK;
            break;
        case db::itm::DOPING_TYPE_MDEF:
            mGrowth.mMDef += value;
            mNakedParam.mMDef += value;
            mBaseParam.mMDef += value;
            message = BattleTask::LOG_EVENT_DOPING_MDEF;
            break;
        case db::itm::DOPING_TYPE_SPD:
            mGrowth.mAgi += (int)value;
            mNakedParam.mAgi += (int)value;
            mBaseParam.mAgi += (int)value;
            message = BattleTask::LOG_EVENT_DOPING_AGI;
            break;
        case db::itm::DOPING_TYPE_HP:
            mGrowth.mMaxHP += value;
            mNakedParam.mMaxHP += (int)value;
            mBaseParam.mMaxHP += (int)value;
            message = BattleTask::LOG_EVENT_DOPING_HP;
            break;
        case db::itm::DOPING_TYPE_SKILL_HASTE:
            mGrowth.mEffectValues[0] += (int)value;
            message = BattleTask::LOG_EVENT_DOPING_SKILL_HASTE;
            break;
        case db::itm::DOPING_TYPE_SKILL_GATHERING:
            mGrowth.mEffectValues[1] += (int)value;
            message = BattleTask::LOG_EVENT_DOPING_SKILL_GATHERING;
            break;
        case db::itm::DOPING_TYPE_ARROW_DAMAGE:
            if (GameTask::Order() != 0) {
                int arrowDamage = (int)value;
                arrowDamage += GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ARROW_DAMAGE);
                GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_ARROW_DAMAGE, MIN(arrowDamage, 990), 0);
                message = BattleTask::LOG_EVENT_DOPING_ARROW_DAMAGE;
            }
            break;
    }
    if (BattleTask::Order() != 0 && message >= 0 && mOwner != 0) {
        BattleTask::instance_->AddLogEvent(message, mOwner, value, 0);
    }
    CalcNakedParam();
}

// 0x8013459C
void CharaStatus::SetRandomLevelAdd() {
    if (Config::instance_->GetPlayerConfig().mLvBonusEnemyRandOfs == 0) {
        return;
    }
    bool enable = false;
    if (GameTask::Order() != 0 && GameTask::Order()->mIsDungeonFinished != 0) {
        enable = true;
    }
    if (enable) {
        int value = rand() % 100;
        for (int i = 0; i < 6; i++) {
            if (value < sLevelRates[i][0]) {
                mLevelAdd = sLevelRates[i][1];
                break;
            }
        }
    } else {
        mLevelAdd = 0;
    }
}

// 0x80134674
void CharaStatus::LearnSkill(int no) {
    if (0 > no || no >= 128) {
        return;
    }
    if (!IsLearnedSkill(no, 0)) {
        mGrowth.LearnSkill(no);
    }
}

// 0x801346C8
bool CharaStatus::IsLearnedSkill(int no, int unused) const {
    if (0 > no || no >= 128) {
        return false;
    }
    int bit = 1 << (no % 32);
    return (mGrowth.mLearned[no / 32] & bit) == bit;
}

// 0x80134724
void CharaStatus::AddHateAttLv(int add) {
    mHateAttLv = MIN(MAX(mHateAttLv + add, 0), 4);
    mHateAttTime = 0.0f;
    if (mHateAttLv > 0) {
        mHateAttRest = 150.0f;
    }
}

// 0x80134774
void CharaStatus::SetHiddenArmor(int no, int on) {
    if (no < 0) {
        return;
    }
    if (no >= 4) {
        return;
    }
    if (on != 0) {
        mHiddenArmor |= 1 << no;
    } else {
        mHiddenArmor &= ~(1 << no);
    }
}

// 0x801347C8
bool CharaStatus::IsHiddenArmor(int no) const {
    if (0 <= no) {
        if (no < 4) {
            int bit = 1 << no;
            return (mHiddenArmor & bit) == bit;
        }
    }
    return false;
}

// 0x80134800
CharaParamBase CharaStatus::CalcEquipParam(int playerType, int kind0, int slot0, int number0, int kind1, int slot1,
                                           int number1) {
    CharaParamBase param;
    const CharaParam* base = GetCharaParamFromPlayerType(playerType);
    if (base == 0) {
        return param;
    }
    param = *base;
    CalcLevelParam(&param, param.mLv + (int)mGrowth.mLv, mLevelOffset - (CheckCondition(COND_LEVEL_DOWN) ? 3 : 0),
                   base->mGrowthCurveId);
    param.mMaxHP += (int)mGrowth.mMaxHP;
    param.mAtk += mGrowth.mAtk;
    param.mMAtk += mGrowth.mMAtk;
    param.mDef += mGrowth.mDef;
    param.mMDef += mGrowth.mMDef;
    param.mAgi += mGrowth.mAgi;
    param.mLv = MAX(1, param.mLv + mLevelOffset - (CheckCondition(COND_LEVEL_DOWN) ? 3 : 0));
    const PlayerEquipInfo& equipment = Inventory::instance_->GetEquipInfo(playerType);
    if (playerType == db::PLAYER_TYPE_SEIREN) {
        int weapon0 = equipment.mWeapon[0].mNumber;
        if (kind0 == 1 && slot0 == 0) {
            weapon0 = number0;
        }
        if (kind1 == 1 && slot1 == 0) {
            weapon0 = number1;
        }
        const ArmsParam* arms0 = GetArmsParam(0, weapon0);
        int weapon1 = equipment.mWeapon[1].mNumber;
        if (kind0 == 1 && slot0 == 1) {
            weapon1 = number0;
        }
        if (kind1 == 1 && slot1 == 1) {
            weapon1 = number1;
        }
        const ArmsParam* arms1 = GetArmsParam(0, weapon1);
        AddMeanParam(&param, arms0, arms1);
    } else {
        int weaponNo = equipment.mWeapon[0].mNumber;
        if (kind0 == 1 && slot0 == 0) {
            weaponNo = number0;
        }
        if (kind1 == 1 && slot1 == 0) {
            weaponNo = number1;
        }
        AddParam(&param, GetArmsParam(0, weaponNo));
    }
    if (!MP::IsVersusBattle()) {
        for (int i = 0; i < 4; i++) {
            int armorNo = equipment.mArmor[i].mNumber;
            if (kind0 == 2 && slot0 == i) {
                armorNo = number0;
            }
            if (kind1 == 2 && slot1 == i) {
                armorNo = number1;
            }
            AddParam(&param, db::GetEquipParam(i, armorNo));
        }
    }
    float maxHPRate = 0.0f;
    float defRate = 0.0f;
    float atkRate = 0.0f;
    float magicDefRate = 0.0f;
    float magicAtkRate = 0.0f;
    for (int i = 0; i < 2; i++) {
        if (i == 1 && playerType != db::PLAYER_TYPE_SEIREN) {
            break;
        }
        int weaponNo = equipment.mWeapon[i].mNumber;
        if (kind0 == 1 && slot0 == i) {
            weaponNo = number0;
        }
        if (kind1 == 1 && slot1 == i) {
            weaponNo = number1;
        }
        const ArmsParam* arms = GetArmsParam(0, weaponNo);
        if (arms != 0) {
            for (int j = 0; j < 2; j++) {
                const db::wp::SP& sp = arms->mSPs[j];
                if (sp.mType == db::wp::SP_TYPE_POWUP && sp.mCondition == db::wp::SP_COND_ANY) {
                    atkRate += 0.01f * sp.mValue;
                    magicAtkRate += 0.01f * sp.mValue;
                }
            }
        }
    }
    for (int i = 0; i < 4; i++) {
        int armorNo = equipment.mArmor[i].mNumber;
        if (kind0 == 2 && slot0 == i) {
            armorNo = number0;
        }
        if (kind1 == 2 && slot1 == i) {
            armorNo = number1;
        }
        const EquipParam* equip = db::GetEquipParam(i, armorNo);
        if (equip != 0) {
            for (int j = 0; j < 2; j++) {
                const db::wp::SP& sp = equip->mSPs[j];
                if (sp.mType == db::wp::SP_TYPE_DEFMDEFUP && sp.mCondition == db::wp::SP_COND_ANY) {
                    defRate += 0.01f * sp.mValue;
                    magicDefRate += 0.01f * sp.mValue;
                }
                if (sp.mType == db::wp::SP_TYPE_HPMAX && sp.mCondition == db::wp::SP_COND_ANY) {
                    maxHPRate += 0.01f * sp.mValue;
                }
            }
        }
    }
    defRate *= param.mDef;
    magicDefRate *= param.mMDef;
    atkRate *= param.mAtk;
    magicAtkRate *= param.mMAtk;
    param.mMaxHP += (int)(param.mMaxHP * maxHPRate);
    param.mMaxHP = MIN(MAX(param.mMaxHP, 1), 99999);
    param.mDef = MIN(MAX(param.mDef + defRate, 1.0f), 9999.0f);
    param.mAtk = MIN(MAX(param.mAtk + atkRate, 1.0f), 9999.0f);
    param.mMDef = MIN(MAX(param.mMDef + magicDefRate, 1.0f), 9999.0f);
    param.mMAtk = MIN(MAX(param.mMAtk + magicAtkRate, 1.0f), 9999.0f);
    param.mAgi = MIN(MAX(param.mAgi, 1.0f), 9999.0f);
    // These six have been limited above already.
    param.mMaxHP = MIN(param.mMaxHP, 99999);
    param.mDef = MIN(param.mDef, 9999.0f);
    param.mAtk = MIN(param.mAtk, 9999.0f);
    param.mMDef = MIN(param.mMDef, 9999.0f);
    param.mMAtk = MIN(param.mMAtk, 9999.0f);
    param.mAgi = MIN(param.mAgi, 9999);
    return param;
}
