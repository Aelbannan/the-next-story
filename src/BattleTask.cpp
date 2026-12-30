#include "BattleTask.h"

#include <boost/bind.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utility>

#include "CoopPlayers.h"
#include "AIManager.h"
#include "ArenaTask.h"
#include "Arms.h"
#include "BattleCharaTask.h"
#include "CharaTask.h"
#include "Protector.h"
#include "Config.h"
#include "CrossbowMenuTask.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "EventHookList.h"
#include "FriendManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "HomeButtonMenu.h"
#include "Inventory.h"
#include "LogMessageTask.h"
#include "MapManager.h"
#include "MapTask.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PickTask.h"
#include "PlayerManager.h"
#include "PopupTask.h"
#include "PlayerTask.h"
#include "SetConfig.h"
#include "atn/ColliBase.h"
#include "SkillEffectManager.h"
#include "std/algorithm_more.h"
#include "TeamAIManager.h"
#include "TownTask.h"
#include "atn/ColliUtil.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/NodeChunk.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "chr/ControlBase.h"
#include "db/CharaParam.h"
#include "db/ColliAttrTable.h"
#include "db/ColorPalette.h"
#include "db/Database.h"
#include "db/EquipParam.h"
#include "db/Growth.h"
#include "db/Item.h"
#include "db/Skill.h"
#include "db/SpText.h"
#include "db/TreasureBoxParam.h"
#include "gmk/ScriptParam.h"
#include "macros.h"
#include "atn/MathConstant.h"
#include "BattleEffSe.h"
#include "Random.h"
#include "SpecialEnemyBase.h"

// The names of these constants are descriptive.
static const char* const UI_SEEK = "/data/d2anime/ui_seek.d2a";
static const char* const UI_SEEK_ARROW = "/data/d2anime/ui_seek_arow.d2a";
static const char* const ICON_DAMAGE = "/d2anime/res/icon_damage.texture";
static const char* const EFP_SP004A2 = "/effect/ef_sp004a2.efp";
static const char* const EFP_SP004D2 = "/effect/ef_sp004d2.efp";
static const char* const EFP_SP019A = "/effect/ef_sp019a.efp";
static const char* const EFP_SP019B = "/effect/ef_sp019b.efp";
static const char* const EFP_CM007 = "/effect/ef_cm007.efp";
static const char* const HATE_LINE_01A = "/effect/hateline/hate_line_01a.eff";
static const char* const HATE_LINE_01B = "/effect/hateline/hate_line_01b.eff";
static const char* const HATE_LINE_07A = "/effect/hateline/hate_line_07a.eff";
static const char* const HATE_LINE_07B = "/effect/hateline/hate_line_07b.eff";
static const char* const HATE_LINE_03A = "/effect/hateline/hate_line_03a.eff";
static const char* const HATE_LINE_03B = "/effect/hateline/hate_line_03b.eff";
static const char* const EFP_SP002A = "/effect/ef_sp002a.efp";
static const char* const EFP_SP010A = "/effect/ef_sp010a.efp";
static const char* const EFP_SP011A = "/effect/ef_sp011a.efp";
static const char* const EFP_SP012A = "/effect/ef_sp012a.efp";
static const char* const EFP_SP002D = "/effect/ef_sp002d.efp";
static const char* const EFP_SP002E = "/effect/ef_sp002e.efp";
static const char* const EFP_SP017A = "/effect/ef_sp017a.efp";
static const char* const EFP_SP017B = "/effect/ef_sp017b.efp";
static const char* const EFP_SP017C = "/effect/ef_sp017c.efp";
static const char* const EFF_UI001 = "/effect/hateline/ef_ui001.eff";
static const char* const EFP_SC003 = "effect/ef_sc003_01a.efp";
static const char* const EFP_SC004A = "effect/ef_sc004a.efp";
static const char* const EFP_SC005A = "effect/ef_sc005a.efp";
static const char* const EFP_SC035A = "effect/ef_sc035a.efp";
static const char* const EFP_SC010A = "effect/ef_sc010a.efp";
static const char* const EFP_SC012 = "effect/ef_sc012.efp";
static const char* const EFP_SC015 = "effect/ef_sc015.efp";
static const char* const EFP_SC030 = "effect/ef_sc030.efp";
static const char* const EFP_SC031 = "effect/ef_sc031.efp";
static const char* const EFP_SC038A = "ef_sc038a.efp";
static const char* const EFP_SC039 = "ef_sc039.efp";
static const char* const EFP_SPLASH[] = {"ef_cm015.efp", "ef_uc036.efp", "ef_cm020.efp"};
static const char* const EFP_BS007A = "ef_bs007a.efp";
static const char* const BETO_MODEL = "ef_neb01o.model";
static const char* const EFP_SC017 = "ef_sc017.efp";
static const char* const EFP_ARMS_USED_UP = "ef_cm008.efp";
static const char* const EFP_CM008 = "ef_cm008.efp";
static const char* const EFP_WS000[] = {"ef_ws000_00.efp", "ef_ws000_01.efp", "ef_ws000_02.efp", "ef_ws000_04.efp",
                                        "ef_ws000_05.efp", "ef_ws000_07.efp", "ef_ws000_14.efp"};
static const char* const EFF_CONDITION[] = {"ef_hm003c.eff", "ef_hm004c.eff", "ef_hm002c.eff"};
static const char* const EFP_SP017H = "ef_sp017h.efp";

// Lines of the log by their kind, BattleTask::LOG_EVENT_ (0x801092C8). Descriptive names.
struct LogLine {
    int mTextId;          // +0x00
    unsigned int mColor;  // +0x04
    int mFlags;           // +0x08, argument 2 of the LogMessageTask
};
static const LogLine LOG_LINES[] = {
    {0, 0xFFFFCCFF, 0},
    {ID_LOG_GET_ITEM, 0xFF7FFF7F, 0},
    {ID_LOG_GET_APPRAISE_ITEM, 0xFF7FFF7F, 0},
    {ID_LOG_GET_MONEY, 0xFF7FFF7F, 0},
    {ID_LOG_LOST_MONEY, 0xFF7FFF7F, 0},
    {ID_LOG_SURROUNDED, 0xFFFF7F7F, 0},
    {ID_LOG_ENEMY_DEAD, 0xFF7FFFFF, 0},
    {ID_LOG_FRIEND_DEAD, 0xFFFF7F7F, 1},
    {ID_LOG_ENEMY_BAD_CONDITION, 0xFF7FFFFF, 0},
    {ID_LOG_FRIEND_BAD_CONDITION, 0xFFFF7F7F, 0},
    {ID_LOG_ENEMY_BAD_CONDITION_REGIST, 0xFF7FFFFF, 0},
    {ID_LOG_FRIEND_BAD_CONDITION_REGIST, 0xFFFF7F7F, 0},
    {ID_LOG_ENEMY_SKILL, 0xFFFF7F7F, 0},
    {ID_LOG_FRIEND_SKILL, 0xFF7FFFFF, 0},
    {ID_LOG_FRIEND_SKILL, 0xFF7FFFFF, 0},
    {ID_LOG_CHECK_POINT, 0xFF7F7FFF, 0},
    {ID_LOG_GROWTH_LEVEL, 0xFFFFD700, 0},
    {ID_LOG_GROWTH_HP, 0xFFFFD700, 0},
    {ID_LOG_GROWTH_ATK, 0xFFFFD700, 0},
    {ID_LOG_GROWTH_DEF, 0xFFFFD700, 0},
    {ID_LOG_LEARN_SKILL, 0xFFFFD700, 0},
    {0, 0xFFFFD700, 0},
    {ID_LOG_REVIVE, 0xFF7FFF7F, 0},
    {ID_DOPING_HP, 0xFFFFD700, 0},
    {ID_DOPING_ATK, 0xFFFFD700, 0},
    {ID_DOPING_DEF, 0xFFFFD700, 0},
    {ID_DOPING_MATK, 0xFFFFD700, 0},
    {ID_DOPING_MDEF, 0xFFFFD700, 0},
    {ID_DOPING_AGI, 0xFFFFD700, 0},
    {ID_DOPING_SKILL_HASTE, 0xFFFFD700, 0},
    {ID_DOPING_SKILL_GATHERING, 0xFFFFD700, 0},
    {ID_DOPING_ARROW_DAMAGE, 0xFFFFD700, 0},
};

static const char* const SE_NAME[] = {
    "SE_UI001_008", "SE_UI001_009", "SE_BTCOM_002", "SE_BTCOM_002_2", "SE_BTCOM_002_3", "SE_BTCOM_004", "SE_BTCOM_005",
    "SE_BTCOM_110", "SE_BTCOM_114", "SE_BTCOM_120", "SE_BTCOM_121", "SE_BTCOM_122", "SE_BTCOM_123", "SE_BTCOM_124",
    "SE_BTCOM_125", "SE_BTCOM_126", "SE_PC010_004", "SE_BTCOM_015", "SE_BTCOM_015_2", "SE_BTCOM_015_3", "SE_BTCOM_140",
    "SE_SP005_001", "SE_UI001_019", "SE_BTCOM_090", "SE_BTCOM_095", "SE_BTCOM_040"};

// Characters without a head that can be hit, by the name of the table at CharaTask +0x60. Descriptive name.
static const char* const NO_HEAD_CHARA[] = {"em002_bs00_03", "em002_bs00_13", "np131_bs00_03",
                                            "np131_bs00_07", "np131_bs00_11", "np131_bs00_18"};

// Parameter of EVENT_EXPLOSION of the EventHookList. Descriptive name.
struct ExplodeParam {
    int mSkillId;            // +0x00
    atn::Vector3 mPosition;  // +0x04
    atn::Vector3 mRotation;  // +0x10
    int mUseOwnSkill;        // +0x1C, the effect is that of mSkillId, not that of its sub skill; never read
};


BattleTask* BattleTask::instance_;

// Is the sphere protected against the skill? Inlined in BattleTask::FindAttackHitSphere, FindExplodeHitSphere and
// FindBulletHitSphere; descriptive name.
static inline bool IsGuardSphere(int flags, const db::Skill* skill) {
    bool result = false;
    if (skill->mId == db::SKILL_ID_SLASH) {
        if ((flags & CharaTask::DamageSphere::FLAG_NO_SLASH) == CharaTask::DamageSphere::FLAG_NO_SLASH) {
            result = true;
        }
    } else {
        if (skill->mType == db::Skill::TYPE_MAGIC &&
            (flags & CharaTask::DamageSphere::FLAG_NO_MAGIC) == CharaTask::DamageSphere::FLAG_NO_MAGIC) {
            result = true;
        }
        if (skill->mType == db::Skill::TYPE_ATTACK &&
            (flags & CharaTask::DamageSphere::FLAG_NO_ATTACK) == CharaTask::DamageSphere::FLAG_NO_ATTACK) {
            result = true;
        }
    }
    return result;
}

// Weapon that the character attacks with, the second one in every other step of a combo. Descriptive name.
static inline const Arms* GetAttackArms(const CharaTask* chara) {
    if (chara == 0 || !chara->HasMainArms()) {
        return 0;
    }
    const Arms* arms = chara->GetMainArms();
    if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_ATTACK && chara->mSubArms != 0) {
        chr::ControlBase* control = chara->mControl.get();
        if (control != 0 && control->GetHitIndex() % 2 == 1) {
            arms = chara->mSubArms;
        }
    }
    return arms;
}

// Does the explosion of the skill hit gimmicks? Inlined in BattleTask::Explode; descriptive name.
static inline bool IsGimmickSkill(const db::Skill* skill) {
    bool result = true;
    int id = skill->mId;
    if ((id >= db::SKILL_ID_GATHERING_EXPLOSION_1 && id <= db::SKILL_ID_GATHERING_EXPLOSION_3) ||
        (id >= db::SKILL_ID_RED_GATHERING_EXPLOSION_1 && id <= db::SKILL_ID_RED_GATHERING_EXPLOSION_3)) {
        result = false;
    }
    return result;
}

inline bool BattleTask::SurroundInfo::IsEnemy() const {
    bool result;
    if (PlayerManager::instance_ != 0 && PlayerManager::instance_->GetCharaTop() != 0) {
        result = !mChara->IsSameSide(PlayerManager::instance_->GetCharaTop(), 1);
    } else {
        result = mChara->IsEnemy();
    }
    if (mChara->GetStatus()->CheckCondition(CharaStatus::COND_CHARM) ||
        mChara->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)) {
        result = !result;
    }
    return result;
}

// Force of a hit on a character with the effect FLAG_REFLECT_SHOTS. Inlined in BattleTask::ApplyAttackHit,
// ApplyExplodeHit and ApplyBulletHit; descriptive name.
static inline int GetReducedPower(const CharaTask* attacker, const CharaTask* target, int power) {
    if (attacker != 0 && target != 0 && target->HasBufferedSkill(0, db::Skill::FLAG_REFLECT_SHOTS)) {
        if (power <= 4) {
            power = MAX(power - 2, 0);
        } else {
            power = MAX(power - 1, 0);
        }
    }
    return power;
}

// Inlined in BattleTask::ApplyHit; descriptive name.
static inline bool IsNoHeadChara(const CharaTask* chara) {
    if (chara == 0) {
        return false;
    }
    const db::CharaIdTable* table = chara->GetCharaIdTable();
    if (table == 0) {
        return false;
    }
    for (int i = 0; i < 6; i++) {
        if (strcmp(table->mFileName, NO_HEAD_CHARA[i]) == 0) {
            return true;
        }
    }
    return false;
}

// Skills that count as a hit of the weapon. Inlined in BattleTask::ApplyHit; the name is a guess.
static inline bool IsWeaponSkill(const db::Skill* skill) {
    if (skill != 0 &&
        (skill->mId == db::SKILL_ID_THRUST_MURUU || skill->mId == db::SKILL_ID_THRUST_SPIDER ||
         skill->mId == db::SKILL_ID_THRUST_KRAKEN || skill->mId == db::SKILL_ID_THRUST_LAST_COCOON ||
         skill->mId == db::SKILL_ID_THRUST_GHOUL_HEAD)) {
        return true;
    }
    return false;
}

// 1 at the distance start and 0 at the distance end. Inlined in BattleTask::UpdateHate; descriptive name.
static inline float GetFalloff(float value, float start, float end) {
    value = MAX(0.0f, value - start);
    value = MIN(1.0f, value / (end - start));
    return 1.0f - value;
}

// Is there an enemy that can fight? Inlined in BattleTask::Execute; descriptive name.
static inline bool HasActiveEnemy() {
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (enemy->IsLiving() && !enemy->IsUntargetable()) {
            return true;
        }
    }
    return false;
}

namespace {

// Character in reach of an attack, sorted by distance (descriptive names).
struct AttackTarget {
    CharaTask* mChara;  // +0x00
    int mNo;            // +0x04, number of the damage sphere
    float mDistance;    // +0x08
    AttackTarget(CharaTask* chara, int no, float distance) : mChara(chara), mNo(no), mDistance(distance) {}

    bool operator<(const AttackTarget& other) const { return mDistance < other.mDistance; }
};

}  // namespace

// 0x800F13BC
BattleTask* BattleTask::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) BattleTask(parent);
    }
    return instance_;
}

// 0x800F1430
BattleTask::BattleTask(atn::Task* parent)
    : atn::Task(parent), mHitId(0), mReticleShown(0), mCharaNum(0), mUnk363B4(0), mUnk363B8(0), mHateAttRange(40),
      mDrawHateArrow(2), mDrawHateNumber(0), mIsHateLineWide(1), mDrawAllFriendHateLines(0), mMorale(0.0f),
      mMoraleDebugMode(0), mMoraleMax(120.0f), mMoraleDownSpeed(0.333f), mMoraleSwordAttack(80.0f),
      mMoraleCrossbowAttack(0.0f), mMoraleMagicAttack(80.0f), mMoraleDefeat(20.0f), mMoraleDamage(10.0f),
      mMoraleReplay(0.0f), mMoraleAttractHate(0.0f), mMoraleWaitMin(0.0f), mMoraleWaitMax(0.0f),
      mMoraleHateUpBoost(1.5f), mMoraleHateDownBoost(1.0f), mMoraleEnemyRatio(1.0f), mTensionAttack(0.006f),
      mTensionMagicAttack(0.01f), mTensionDefeat(0.05f), mTensionDamage(0.012f), mTensionBoss(0.005f), mUnk38C74(0),
      mUnk38C78(0.0f), mUnk38C7C(0.0f), mUnk38C80(0.0f), mUnk38C84(0.0f), mUnk38C88(0.0f), mUnk38C8C(1.0f),
      mDrawAttackLog(0), mReticleChara(0), mReticleGimmick(0), mReticleColli(0), mReticleOnGimmick(0), mHpUpAmount(0),
      mAimEffAlpha(0.1f), mAimEffState(AIM_EFF_NONE), mDrawPick(0), mFilesRequested(0), mSPAttacker(0), mDisableSP(0),
      mReticleBlur(4.0f), mReticleCenterLerp(0.1f), mReticleCenterOfs(6.0f) {
    SkillEffectManager::SetTask(this);
    PopupTask::SetTask(this);
    LogMessageTask::SetTask(this);
    PickTask::SetTask(this);
    LoadCommonResource();
    InitMindows();
    for (int i = 0; i < sizeof(mBetoModel) / sizeof(mBetoModel[0]); i++) {
        mBetoModel[i].mModel.LoadRequest(BETO_MODEL, 0);
        mBetoModel[i].mUsed = 0;
        mBetoModel[i].mChara = 0;
    }
    mReticleStick.Set(0.0f, 0.0f);
    mReticlePrevStick.Set(0.0f, 0.0f);
    mReticleCenterGoal.Set(0.0f, 0.0f);
    mReticleCenter.Set(0.0f, 0.0f);
    mArrowShown = 0;
    mArrowAlpha = 0.0f;
    mArrowDirection = atn::Vector3(0.0f, 0.0f, 1.0f);
    mArrowGoalDirection = atn::Vector3(0.0f, 0.0f, 1.0f);
    mAimEffColor = atn::Color(1.0f, 1.0f, 1.0f, 0.0f);
}

// 0x800F1F94
BattleTask::~BattleTask() {
    instance_ = 0;
}

// 0x800F26D4
bool BattleTask::Query() {
    bool result = true;
    if (!IsChildTaskAllQueried()) {
        result = false;
    }
    if (IsLoadingBattleResource()) {
        result = false;
    }
    if (IsLoadingCommonResource()) {
        result = false;
    }
    if (result) {
        mReticleTask->SetTaskPause(0);
        mReticleTask->SetLoop(0);
        mReticleTask->Freeze();
        if (mReticleArrowTask != 0) {
            mReticleArrowTask->SetTaskPause(0);
            mReticleArrowTask->SetLoop(1);
            mReticleArrowTask->Freeze();
        }
        mHpUpTask->SetTaskPause(0);
        mHpUpTask->SetLoop(0);
        mHpUpTask->Freeze();
        for (unsigned int i = 0; i < sizeof(mBetoModel) / sizeof(mBetoModel[0]); i++) {
            atn::ModelBase& model = mBetoModel[i].mModel;
            if (model.mLoadStep == 8) {
                model.SetNodeCallback(
                    boost::bind(&BetoModel::ScaleNode, &mBetoModel[i], _1, _2, _3));
                model.AddCallbackNode("head");
                model.AddCallbackNode("lefthand");
                model.AddCallbackNode("leftleg");
                model.AddCallbackNode("righthand");
                model.AddCallbackNode("rightleg");
                model.AddCallbackNode("spine1");
                model.AddCallbackNode("waist");
            }
        }
        SetTaskPause(1);
    }
    return result;
}

// 0x800F2C9C
void BattleTask::LoadBattleResource() {
    if (mFilesRequested != 0) {
        return;
    }
    mFilesRequested = 1;
    char name[256];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 7; j++) {
            if (i == 0) {
                sprintf(name, "/effect/hit/ef_hg%03d.eff\0", j);
            } else if (i == 1) {
                sprintf(name, "/effect/hit/ef_hs%03d.eff\0", j);
            } else {
                sprintf(name, "/effect/ef_hm001c.eff\0");
            }
            mHitEff[i][j].LoadRequest(name);
        }
    }
    for (int i = 0; i < 5; i++) {
        sprintf(name, "/effect/hit/ef_hs000_%02d.eff\0", i);
        mWeaponHitEff[i].LoadRequest(name);
        sprintf(name, "/effect/hit/ef_hs001_%02d.eff\0", i);
        mCriticalHitEff[i].LoadRequest(name);
    }
    for (int i = 0; i < 3; i++) {
        mConditionEndEff[i].LoadRequest(EFF_CONDITION[i]);
    }
    mConditionEndEfp.LoadRequest(EFP_SP017H);
    mGuardBreakEndEfp.LoadRequest("ef_bs072h.efp");
    mChargeEfp.LoadRequest(EFP_SP004A2);
    mChargeFullEfp.LoadRequest(EFP_SP004D2);
    mChantStartEfp.LoadRequest(EFP_SP019A);
    mChantEfp.LoadRequest(EFP_SP019B);
    mIconDamage.LoadRequest(ICON_DAMAGE);
    mVanishEfp.LoadRequest(EFP_CM007);
    mAttractHateChargeEfp.LoadRequest(EFP_SP002A);
    mAttractHateChargeEfp2.LoadRequest("ef_bu044a.efp");
    mAttractHateStartEfp[0].LoadRequest(EFP_SP010A);
    mAttractHateStartEfp[1].LoadRequest(EFP_SP011A);
    mAttractHateStartEfp[2].LoadRequest(EFP_SP012A);
    mAttractHateStartEfp2.LoadRequest("ef_bu044d.efp");
    mAttractHateEfp.LoadRequest(EFP_SP002D);
    mAttractHateEfp2.LoadRequest("ef_bu044b.efp");
    mAttractHateEndEfp.LoadRequest(EFP_SP002E);
    mAttractHateEndEfp2.LoadRequest("ef_bu044e.efp");
    mExplosionLevelEfp[0].LoadRequest(EFP_SP017A);
    mExplosionLevelEfp[1].LoadRequest(EFP_SP017B);
    mExplosionLevelEfp[2].LoadRequest(EFP_SP017C);
    mExplosionLevelEfp2[0].LoadRequest(EFP_SP017A);
    mExplosionLevelEfp2[1].LoadRequest(EFP_SP017B);
    mExplosionLevelEfp2[2].LoadRequest(EFP_SP017C);
    mParalyzedEfp.LoadRequest(EFP_SC003);
    mBetrayEfp.LoadRequest(EFP_SC004A);
    mBetrayEfp2.LoadRequest(EFP_SC004A);
    mStoneEfp.LoadRequest(EFP_SC005A);
    mPoisonEfp.LoadRequest(EFP_SC035A);
    mWeakPoisonEfp.LoadRequest(EFP_SC010A);
    mPiyoEfp.LoadRequest(EFP_SC012);
    mBetoEfp.LoadRequest(EFP_SC015);
    mSilenceEfp.LoadRequest(EFP_SC030);
    mGuardBreakEfp.LoadRequest(EFP_SC031);
    mSlipEfp.LoadRequest(EFP_SC038A);
    mSleepEfp.LoadRequest(EFP_SC039);
    mAimEff.LoadRequest(EFF_UI001);
    mWarpEfp.LoadRequest(EFP_BS007A);
    mHateEfp.LoadRequest("ef_uc067.efp");
    mTensionMaxEfp.LoadRequest(EFP_SC017);
    mArmsUsedUpEfp.LoadRequest(EFP_ARMS_USED_UP);
    mDefenseDownStartEfp.LoadRequest(EFP_CM008);
    for (int i = 0; i < 7; i++) {
        mAttackMotionEfp[i].LoadRequest(EFP_WS000[i]);
    }
    mSurroundEfp[0][0].LoadRequest("ef_ui018a.efp");
    mSurroundEfp[0][1].LoadRequest("ef_ui018b.efp");
    mSurroundEfp[0][2].LoadRequest("ef_ui018c.efp");
    mSurroundEfp[1][0].LoadRequest("ef_ui008a.efp");
    mSurroundEfp[1][1].LoadRequest("ef_ui008b.efp");
    mSurroundEfp[1][2].LoadRequest("ef_ui008c.efp");
    SkillEffectManager::instance_->LoadRequest();
}

// 0x800F3170
void BattleTask::ReleaseBattleResource() {
    if (mFilesRequested == 0) {
        return;
    }
    mFilesRequested = 0;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 7; j++) {
            mHitEff[i][j].Destroy();
        }
    }
    for (int i = 0; i < 5; i++) {
        mWeaponHitEff[i].Destroy();
        mCriticalHitEff[i].Destroy();
    }
    for (int i = 0; i < 3; i++) {
        mConditionEndEff[i].Destroy();
    }
    mConditionEndEfp.Destroy();
    mGuardBreakEndEfp.Destroy();
    mChargeEfp.Destroy();
    mChargeFullEfp.Destroy();
    mChantStartEfp.Destroy();
    mChantEfp.Destroy();
    mIconDamage.Release();
    mVanishEfp.Destroy();
    mAttractHateChargeEfp.Destroy();
    mAttractHateChargeEfp2.Destroy();
    for (int i = 0; i < 3; i++) {
        mAttractHateStartEfp[i].Destroy();
    }
    mAttractHateStartEfp2.Destroy();
    mAttractHateEfp.Destroy();
    mAttractHateEfp2.Destroy();
    mAttractHateEndEfp.Destroy();
    mAttractHateEndEfp2.Destroy();
    for (int i = 0; i < 3; i++) {
        mExplosionLevelEfp[i].Destroy();
        mExplosionLevelEfp2[i].Destroy();
    }
    mParalyzedEfp.Destroy();
    mPoisonEfp.Destroy();
    mWeakPoisonEfp.Destroy();
    mPiyoEfp.Destroy();
    mBetrayEfp.Destroy();
    mBetrayEfp2.Destroy();
    mStoneEfp.Destroy();
    mBetoEfp.Destroy();
    mSilenceEfp.Destroy();
    mGuardBreakEfp.Destroy();
    mSlipEfp.Destroy();
    mSleepEfp.Destroy();
    mAimEff.Destroy();
    mWarpEfp.Destroy();
    mHateEfp.Destroy();
    mTensionMaxEfp.Destroy();
    mArmsUsedUpEfp.Destroy();
    mDefenseDownStartEfp.Destroy();
    for (int i = 0; i < 7; i++) {
        mAttackMotionEfp[i].Destroy();
    }
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 3; j++) {
            mSurroundEfp[i][j].Destroy();
        }
    }
    SkillEffectManager::instance_->Release();
}

// 0x800F3490
bool BattleTask::IsLoadingBattleResource() {
    bool result = false;
    if (IsLoadingBattleEffSe()) {
        result = true;
    }
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 7; j++) {
            if (mHitEff[i][j].IsLoading()) {
                result = true;
            }
        }
    }
    for (int i = 0; i < 5; i++) {
        if (mWeaponHitEff[i].IsLoading()) {
            result = true;
        }
        if (mCriticalHitEff[i].IsLoading()) {
            result = true;
        }
    }
    for (int i = 0; i < 3; i++) {
        if (mConditionEndEff[i].IsLoading()) {
            result = true;
        }
    }
    if (mConditionEndEfp.IsLoading() || mGuardBreakEndEfp.IsLoading()) {
        result = true;
    }
    if (mChargeEfp.IsLoading()) {
        result = true;
    }
    if (mChargeFullEfp.IsLoading()) {
        result = true;
    }
    if (mChantStartEfp.IsLoading()) {
        result = true;
    }
    if (mChantEfp.IsLoading()) {
        result = true;
    }
    if (mIconDamage.IsLoading()) {
        result = true;
    }
    if (mVanishEfp.IsLoading()) {
        result = true;
    }
    if (mAttractHateChargeEfp.IsLoading() || mAttractHateChargeEfp2.IsLoading()) {
        result = true;
    }
    for (int i = 0; i < 3; i++) {
        if (mAttractHateStartEfp[i].IsLoading()) {
            result = true;
        }
    }
    if (mAttractHateStartEfp2.IsLoading()) {
        result = true;
    }
    if (mAttractHateEfp.IsLoading() || mAttractHateEndEfp.IsLoading()) {
        result = true;
    }
    if (mAttractHateEfp2.IsLoading() || mAttractHateEndEfp2.IsLoading()) {
        result = true;
    }
    for (int i = 0; i < 3; i++) {
        if (mExplosionLevelEfp[i].IsLoading() || mExplosionLevelEfp2[i].IsLoading()) {
            result = true;
        }
    }
    if (mParalyzedEfp.IsLoading() || mBetrayEfp.IsLoading() || mBetrayEfp2.IsLoading() || mStoneEfp.IsLoading() ||
        mPoisonEfp.IsLoading() || mWeakPoisonEfp.IsLoading() || mPiyoEfp.IsLoading() || mBetoEfp.IsLoading() ||
        mSilenceEfp.IsLoading() || mGuardBreakEfp.IsLoading() || mSlipEfp.IsLoading() || mSleepEfp.IsLoading()) {
        result = true;
    }
    if (mAimEff.IsLoading()) {
        result = true;
    }
    if (mWarpEfp.IsLoading()) {
        result = true;
    }
    if (mHateEfp.IsLoading()) {
        result = true;
    }
    if (mTensionMaxEfp.IsLoading()) {
        result = true;
    }
    if (mArmsUsedUpEfp.IsLoading()) {
        result = true;
    }
    if (mDefenseDownStartEfp.IsLoading()) {
        result = true;
    }
    for (int i = 0; i < 7; i++) {
        if (mAttackMotionEfp[i].IsLoading()) {
            result = true;
        }
    }
    for (int i = 0; i < sizeof(mBetoModel) / sizeof(mBetoModel[0]); i++) {
        if (mBetoModel[i].mModel.IsLoading()) {
            result = true;
        }
    }
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 3; j++) {
            if (mSurroundEfp[i][j].IsLoading()) {
                result = true;
            }
        }
    }
    if (SkillEffectManager::instance_->IsLoading()) {
        result = true;
    }
    return result;
}

// 0x800F39A4
void BattleTask::LoadCommonResource() {
    mHateLineEff.LoadRequest(HATE_LINE_01A, HATE_LINE_01B);
    mAttractHateLineEff.LoadRequest(HATE_LINE_07A, HATE_LINE_07B);
    mHateLineAttackEff.LoadRequest(HATE_LINE_03A, HATE_LINE_03B);
    mHateMove.LoadRequest("/battle/hatemove.texture");
    mReticleTask = atn::D2A_Task::SetTask(this, UI_SEEK, 0);
    mReticleTask->SetTaskPause(1);
    mReticleArrowTask = atn::D2A_Task::SetTask(this, UI_SEEK_ARROW, 0);
    mReticleArrowTask->SetTaskPause(1);
    mHpUpTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_hp_up.d2a", 0);
    mHpUpTask->SetTaskPause(1);
    for (int i = 0; i < 3; i++) {
        mSplashEfp[i].LoadRequest(EFP_SPLASH[i]);
    }
    mCurseEfp.LoadRequest("data/eff/ef_sc024.efp");
    for (int i = 0; i < sizeof(mProtectorEfp) / sizeof(mProtectorEfp[0]); i++) {
        char name[256];
        sprintf(name, "/data/efp/ef_%s.efp", GetEffectColorName(i));
        mProtectorEfp[i].LoadRequest(name);
    }
}

// 0x800F3B4C
bool BattleTask::IsLoadingCommonResource() {
    bool result = false;
    if (mHateLineEff.IsLoading() || mAttractHateLineEff.IsLoading()) {
        result = true;
    }
    if (mHateLineAttackEff.IsLoading()) {
        result = true;
    }
    if (mHateMove.IsLoading()) {
        result = true;
    }
    if (!mReticleTask->IsQueriedTask()) {
        result = true;
    }
    if (!mReticleArrowTask->IsQueriedTask()) {
        result = true;
    }
    if (!mHpUpTask->IsQueriedTask()) {
        result = true;
    }
    for (int i = 0; i < 3; i++) {
        if (mSplashEfp[i].IsLoading()) {
            result = true;
        }
    }
    if (mCurseEfp.IsLoading()) {
        result = true;
    }
    for (int i = 0; i < sizeof(mProtectorEfp) / sizeof(mProtectorEfp[0]); i++) {
        if (mProtectorEfp[i].IsLoading()) {
            result = true;
        }
    }
    return result;
}

// 0x800F3D28
void BattleTask::ClearBattle() {
    ClearBullets();
    ClearCharaData();
}

// Inlined in Execute, the names are descriptive.
inline void BattleTask::UpdateBullets() {
    for (unsigned int i = 0; i < BULLET_MAX; i++) {
        mBullet[i].ClearEnded();
        if (mBullet[i].IsUsed()) {
            mBullet[i].Execute();
        }
    }
    for (unsigned int i = 0; i < HOMING_BULLET_MAX; i++) {
        if (mHomingBullet[i].IsUsed()) {
            mHomingBullet[i].Execute();
        }
    }
}

inline void BattleTask::UpdateUnkCBAC() {
    for (std::pair<float, int>* it = mUnkCBAC.begin(); it != mUnkCBAC.end();) {
        it->second--;
        if (it->second <= 0) {
            mUnkCBAC.erase(it);
        } else {
            ++it;
        }
    }
}

// 0x800F3EF4
void BattleTask::Execute() {
    if (PlayerManager::instance_ == 0 || EnemyManager::instance_ == 0) {
        return;
    }
    mTargets.clear();
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    for (int i = 0; i < CHARA_MAX; i++) {
        mNewAttackerNum[i] = 0;
    }
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (!enemy->IsLiving() || enemy->IsUntargetable()) {
            continue;
        }
        bool added = false;
        float nearest = 1e16f;
        PlayerTask* target = 0;
        for (PlayerTask* chara = PlayerManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
            if (chara->IsLiving() && !chara->IsUntargetable()) {
                atn::Vector3 diff = chara->GetPosition() - enemy->GetPosition();
                if (!added) {
                    if (!enemy->IsSameSide(player, 1)) {
                        AddTarget(enemy);
                    }
                    added = true;
                }
                if (diff.GetSquareLength() < nearest) {
                    nearest = diff.GetSquareLength();
                    target = chara;
                }
            }
        }
        int index = GetCharaIndex(enemy);
        if (index >= 0) {
            mHate[index].mNearest = target;
        }
        UpdateAttackerNum(enemy);
        UpdateTarget(enemy);
        if (enemy->GetCtrlMode() != CharaTask::CONTROL_MODE_POINT_MOVE) {
            HateStruct& hate = mHate[GetCharaIndex(enemy)];
            if (player->GetHide()) {
                if (enemy->GetStatus()->CheckCondition(CharaStatus::COND_HATE) &&
                    hate.mKyoroTime <= 0 && !hate.mKyoroDone &&
                    hate.mChara->IsEnableKyoro()) {
                    hate.mKyoroDone = true;
                    if ((enemy->GetPosition() - player->GetPosition()).GetSquareLength() < 80.0f * 80.0f) {
                        hate.mKyoroTime = 150;
                        hate.mChara->StartLookAround(150);
                        atn::SE::Play(SE_NAME[22], 1.0f, 0, -1);
                    }
                }
            } else {
                hate.mKyoroDone = false;
            }
        }
        enemy->UpdateAiHideSide();
    }
    for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
        if (npc->IsLiving() && !npc->IsUntargetable()) {
            atn::Vector3 diff = player->GetPosition() - npc->GetPosition();
            if (diff.GetLength() < 150.0f && npc->mIsTpc != 0) {
                AddTarget(npc);
            }
        }
    }
    for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
        if (!chara->IsLiving() || chara->IsUntargetable()) {
            continue;
        }
        bool isNear = false;
        CharaTask* target = 0;
        float nearest = 1e16f;
        atn::Vector3 diff = player->GetPosition() - chara->GetPosition();
        if (diff.GetLength() < 150.0f) {
            if (!chara->IsSameSide(player, 1) ||
                player->GetStatus()->CheckCondition(CharaStatus::COND_FRIENDLY_FIRE) ||
                Config::Order()->mFriendlyFire != 0) {
                AddTarget(chara);
            }
            isNear = true;
        }
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy->IsLiving() && !enemy->IsUntargetable() && !enemy->IsSameSideType(chara->mType)) {
                atn::Vector3 diff = chara->GetPosition() - enemy->GetPosition();
                if (!isNear && diff.GetLength() < 150.0f) {
                    isNear = true;
                }
                if (diff.GetSquareLength() < nearest) {
                    nearest = diff.GetSquareLength();
                    target = enemy;
                }
            }
        }
        for (PlayerTask* other = FriendManager::instance_->GetFriendTop(); other != 0; other = other->GetNext()) {
            if (other->IsLiving() && !other->IsUntargetable() && !other->IsSameSideType(chara->mType)) {
                atn::Vector3 diff = chara->GetPosition() - other->GetPosition();
                if (diff.GetSquareLength() < nearest) {
                    nearest = diff.GetSquareLength();
                    target = other;
                }
            }
        }
        int index = GetCharaIndex(chara);
        if (index >= 0) {
            mHate[index].mNearest = target;
        }
        UpdateAttackerNum(chara);
        UpdateTarget(chara);
        if (Config::Order()->mEnableHoldBack != 0) {
            if (chara->IsMainChara()) {
                bool leaderAttractsHate = false;
                bool hasTarget = false;
                bool hasMorale = false;
                bool isFree = !GameTask::instance_->IsGatheringEnabled();
                if (chara->GetStatus()->CheckCondition(CharaStatus::COND_CONFUSION) ||
                    chara->GetStatus()->CheckCondition(CharaStatus::COND_SHADE) ||
                    chara->GetStatus()->CheckCondition(CharaStatus::COND_CHARM)) {
                    isFree = true;
                }
                if (Config::Order()->mIsDemo != 0) {
                    isFree = true;
                }
                PlayerTask* leader = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
                if (leader != 0 && leader->IsLiving() && chara->IsSameSide(leader, 1)) {
                    leaderAttractsHate = leader->GetAttractHate();
                }
                if (AIManager::instance_->IsOffensiveWithTarget() != 0) {
                    hasTarget = AIManager::instance_->GetTargetNum() != 0;
                }
                if (Config::Order()->mEnableMorale != 0) {
                    float morale = instance_->mMorale;
                    switch (db::GetPlayerTypeFromCharaId(chara->GetCharaId())) {
                    case db::PLAYER_TYPE_QUARK:
                        if (chara->GetAIData()->mHoldBack) {
                            hasMorale = morale >= 100.0f;
                        } else {
                            hasMorale = morale >= 50.0f;
                        }
                        break;
                    case db::PLAYER_TYPE_SEIREN:
                        if (chara->GetAIData()->mHoldBack) {
                            hasMorale = morale >= 50.0f;
                        } else {
                            hasMorale = morale >= 10.0f;
                        }
                        break;
                    case db::PLAYER_TYPE_JACKAL:
                        hasTarget = false;
                        if (chara->GetAIData()->mHoldBack) {
                            hasMorale = morale >= 80.0f;
                        } else {
                            hasMorale = morale >= 50.0f;
                        }
                        break;
                    }
                }
                if (isFree) {
                    chara->GetAIData()->mHoldBack = 0;
                } else {
                    chara->GetAIData()->mHoldBack = !leaderAttractsHate && !hasTarget && !hasMorale;
                }
                if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_FRIENDS_HOLD_BACK) == 1) {
                    chara->GetAIData()->mHoldBack = 1;
                }
            } else {
                chara->GetAIData()->mHoldBack = 0;
            }
        } else {
            chara->GetAIData()->mHoldBack = 0;
        }
        chara->UpdateAiHideSide();
    }
    UpdateAttackerNum(PlayerManager::instance_->GetCharaTop());
    if (PlayerManager::instance_->GetCharaTop()->GetCtrlMode() == CharaTask::CONTROL_MODE_AI) {
        UpdateTarget(PlayerManager::instance_->GetCharaTop());
        PlayerManager::instance_->GetCharaTop()->UpdateAiHideSide();
    }
    UpdateBullets();
    UpdateUnkCBAC();
    UpdateHate();
    UpdateHateLines(0);
    UpdateEnemyNotice();
    if (GameTask::instance_->IsBattle() && HasActiveEnemy()) {
        const PlayerTask* leader = PlayerManager::instance_->GetCharaTop();
        mMorale = MAX(mMorale - mMoraleDownSpeed * (leader->GetAttractHate() ? mMoraleHateDownBoost : 1.0f), 0.0f);
    }
    UpdateBattlePower();
    UpdateSituation();
    UpdateHelpData();
    UpdateAimEff();
    UpdateSurroundEffects();
    for (atn::static_deque<AttackLog, 32>::iterator it = mAttackLog.begin(); it != mAttackLog.end();) {
        it->mFrame++;
        if (it->mFrame >= 60) {
            it = mAttackLog.erase(it);
        } else {
            ++it;
        }
    }
    for (unsigned int i = 0; i < 8; i++) {
        if (mBetoModel[i].mChara != 0 && !mBetoModel[i].mChara->IsLiving()) {
            mBetoModel[i].mChara = 0;
            mBetoModel[i].mUsed = 0;
        }
        if (mBetoModel[i].mUsed != 0 && mBetoModel[i].mChara != 0) {
            mBetoModel[i].mModel.CopyMatrix(*mBetoModel[i].mChara->GetModel());
            mBetoModel[i].mModel.CalcMatrixStack(0, atn::ModelBase::NodeCallback());
        }
    }
}

// Moves the reticle and its arrow. Inlined in BattleTask::Draw, the name is descriptive.
void BattleTask::UpdateReticle() {
    atn::Vector3 direction;
    direction = mArrowGoalDirection;
    if (mReticleShown != 0) {
        mReticleTask->Melt();
        if (mReticleChara != 0 || mReticleGimmick != 0 || mReticleOnGimmick != 0) {
            mReticleTask->SetTimerStep(1.0f);
        } else {
            mReticleTask->SetTimerStep(-1.0f);
        }
        mReticleArrowTask->Melt();
        int showArrow = mArrowShown;
        if (mReticleChara != 0 || mReticleGimmick != 0 || mReticleOnGimmick != 0) {
            showArrow = 0;
        }
        if (showArrow) {
            mArrowAlpha = MIN(1.0f, 0.1f + mArrowAlpha);
        } else {
            mArrowAlpha = MAX(0.0f, mArrowAlpha - 0.1f);
            direction = atn::Vector3(0.0f, 0.0f, 1.0f);
        }
        mReticleArrowTask->GetVars().SetVariableFloat("arrowA", mArrowAlpha);
    } else {
        mReticleTask->SetTimer(0.0f);
        mReticleTask->Freeze();
        mReticleStick.Set(0.0f, 0.0f);
        mReticlePrevStick.Set(0.0f, 0.0f);
        mReticleCenterGoal.Set(0.0f, 0.0f);
        mReticleCenter.Set(0.0f, 0.0f);
        mReticleArrowTask->SetTimer(0.0f);
        mReticleArrowTask->Freeze();
        mArrowAlpha = 0.0f;
        direction = atn::Vector3(0.0f, 0.0f, 1.0f);
    }
    mArrowDirection = atn::Lerp(mArrowDirection, direction, 0.15f);
    float angle = 0.0f;
    if (!mArrowDirection.IsZero()) {
        angle = atn::RadToDeg(atn::GetRotationFromDirection(mArrowDirection).y);
    }
    mReticleTask->GetVars().SetVariableFloat("arrowRot", angle);
    mReticleArrowTask->GetVars().SetVariableFloat("arrowRot", angle);
    mReticleShown = 0;
    mArrowShown = 0;
}

void BattleTask::SwapReticle(Reticle& other) {
    std::swap(mReticleShown, other.mShown);
    std::swap(mReticleStick, other.mStick);
    std::swap(mReticlePrevStick, other.mPrevStick);
    std::swap(mReticleCenter, other.mCenter);
    std::swap(mReticleCenterGoal, other.mCenterGoal);
    std::swap(mArrowShown, other.mArrowShown);
    std::swap(mArrowAlpha, other.mArrowAlpha);
    std::swap(mArrowDirection, other.mArrowDirection);
    std::swap(mArrowGoalDirection, other.mArrowGoalDirection);
    std::swap(mReticleChara, other.mChara);
    std::swap(mReticleGimmick, other.mGimmick);
    std::swap(mReticleColli, other.mColli);
    std::swap(mReticleOnGimmick, other.mOnGimmick);
    std::swap(mReticleOnEnemy, other.mOnEnemy);
    std::swap(mReticleTimer, other.mTimer);
}

// The layouts are those of the first player, who has been drawn already.
void BattleTask::DrawReticleLayouts() {
    if (mReticleTask == 0 || mReticleArrowTask == 0) {
        return;
    }
    atn::D2A_Task* tasks[] = {mReticleTask, mReticleArrowTask};
    float timers[2];
    float steps[2];
    int frozen[2];
    for (int i = 0; i < 2; i++) {
        timers[i] = tasks[i]->GetTimer();
        steps[i] = tasks[i]->GetTimerStep();
        frozen[i] = tasks[i]->IsFreezeTask();
    }
    mReticleTask->SetTimer(mReticleTimer);
    UpdateReticle();
    for (int i = 0; i < 2; i++) {
        tasks[i]->DrawTree();
    }
    mReticleTimer = MIN(mReticleTask->GetLastFrame(), MAX(0.0f, mReticleTask->GetTimer() + mReticleTask->GetTimerStep()));
    for (int i = 0; i < 2; i++) {
        if (frozen[i]) {
            tasks[i]->Freeze();
        } else {
            tasks[i]->Melt();
        }
        tasks[i]->SetTimer(timers[i]);
        tasks[i]->SetTimerStep(steps[i]);
    }
}

// 0x800F5314
// Moves the arrow of the target, draws the debug texts of the hate values and the ranges of the last attacks.
void BattleTask::Draw() {
    UpdateReticle();

    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_PLAY && mMoraleDebugMode != 0) {
        float width = 580.0f;
        float height = 15.0f;
        atn::DrawHelper::GetInstance()->DrawD2Rect(30.0f, 30.0f, 20.0f, width, height, 0xFFFF0033);
        atn::DrawHelper::GetInstance()->DrawD2Rect(30.0f, 30.0f, 20.0f, width * mMorale / mMoraleMax, height,
                                                   0xFF0066FF);
        char text[32];
        sprintf(text, "%.2f\0", mMorale);
        atn::DrawHelper::GetInstance()->DrawFont(width * mMorale / mMoraleMax + 32.0f, 30.0f, 20.0f, 14.0f, 14.0f, text,
                                             0xFFFFFFFF, true, 1, 0.0f, false);
    }

    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (mDrawHateArrow > 0 && mDrawHateNumber != 0) {
        atn::Vector3 position = player->GetPosition();
        position.y += 18.0f;
        position = atn::RenderManager::instance_->GetScreenPosition(position);
        int num = 0;
        int targetNum = 0;
        for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
            if (chara->IsLiving()) {
                num++;
                if (chara->GetAIData()->mTarget == player) {
                    targetNum++;
                }
            }
        }
        wchar_t text[32];
        swprintf(text, sizeof(text) / sizeof(text[0]), L"%2d/%2d", targetNum, num);
        float width = atn::Font::instance_->GetFontSizeUnicode(12.0f, text, true, 1, 0.0f);
        atn::DrawHelper::GetInstance()->DrawFontU(position.x - width * 0.5f, position.y, 10.0f, 12.0f, 12.0f, text,
                                                  0xFFFFFFFF, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
    }

    if (Config::instance_->mDrawHateInfo > 0) {
        int hateInfo = Config::instance_->mDrawHateInfo;
        if (hateInfo == 1 || hateInfo == 2) {
            wchar_t text[256];
            char buffer[256];
            for (int i = 0; i < mCharaNum; i++) {
                HateStruct& hate = mHate[i];
                if (hate.mChara == 0 || !hate.mChara->IsRunning()) {
                    continue;
                }
                if ((atn::RenderManager::instance_->GetCamera().GetPosition() - hate.mChara->GetPosition())
                        .GetSquareLength() > 300.0f * 300.0f) {
                    continue;
                }
                atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(hate.mChara->GetPosition());
                if (position.z < 0.0f || 1.0f < position.z) {
                    continue;
                }
                int num = 0;
                for (int j = 0; j < mCharaNum; j++) {
                    HateStruct& other = mHate[j];
                    if (other.mChara != 0 && other.mChara->IsRunning() && !other.mChara->IsSameSide(hate.mChara, 1)) {
                        num++;
                    }
                }
                float size = 12.0f;
                float x = position.x + 50.0f;
                float y = position.y - 50.0f - size * num;
                if (hateInfo == 1) {
                    sprintf(buffer, "Timer:%d/%d\0", hate.mTimer, hate.mIgnoreLongTime);
                    atn::Font::instance_->ConvertUnicode(text, buffer, 256);
                    atn::DrawHelper::GetInstance()->DrawFontU(x + 60.0f, y, 0.0f, size, size, text, 0xAFFFFFFF, true, 1,
                                                              0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                    y += size;
                    for (int j = 0; j < mCharaNum; j++) {
                        HateStruct& other = mHate[j];
                        if (other.mChara != 0 && other.mChara->IsRunning() &&
                            !other.mChara->IsSameSide(hate.mChara, 1)) {
                            unsigned int color = 0xAFFFFFFF;
                            if (hate.mChara->GetAIData()->mTarget == other.mChara) {
                                color = 0xAFAFFFAF;
                            }
                            swprintf(text, sizeof(text) / sizeof(text[0]), L"%d",
                                     GetHateValue(hate.mChara, other.mChara));
                            atn::DrawHelper::GetInstance()->DrawFontU(x, y, 0.0f, size, size, text, color, true, 1,
                                                                      0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                            sprintf(buffer, "[%d: %s]", other.mChara->GetScriptId(),
                                    other.mChara->GetCharaIdTable()->mDebugName);
                            atn::Font::instance_->ConvertUnicode(text, buffer, 256);
                            atn::DrawHelper::GetInstance()->DrawFontU(x + 30.0f, y, 0.0f, size, size, text, color, true,
                                                                      1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                            y += size;
                        }
                    }
                } else if (hateInfo == 2) {
                    for (int j = 0; j < mCharaNum; j++) {
                        HateStruct& other = mHate[j];
                        if (other.mChara != 0 && other.mChara->IsRunning() &&
                            !other.mChara->IsSameSide(hate.mChara, 1)) {
                            unsigned int color = 0xAFFFFFFF;
                            if (other.mChara->GetAIData()->mTarget == hate.mChara) {
                                color = 0xAFFFAFAF;
                            }
                            swprintf(text, sizeof(text) / sizeof(text[0]), L"%d",
                                     GetHateValue(other.mChara, hate.mChara));
                            atn::DrawHelper::GetInstance()->DrawFontU(x, y, 0.0f, size, size, text, color, true, 1,
                                                                      0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                            sprintf(buffer, "[%d: %s]", other.mChara->GetScriptId(),
                                    other.mChara->GetCharaIdTable()->mDebugName);
                            atn::Font::instance_->ConvertUnicode(text, buffer, 256);
                            atn::DrawHelper::GetInstance()->DrawFontU(x + 30.0f, y, 0.0f, size, size, text, color, true,
                                                                      1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                            y += size;
                        }
                    }
                }
            }
        } else if (hateInfo == 3) {
            wchar_t text[256];
            char buffer[256];
            for (int i = 0; i < mCharaNum; i++) {
                const HelpData& help = mHelpData[i];
                // Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
                BattleCharaTask* chara;
                if (i < 0 || mCharaNum <= i) {
                    chara = 0;
                } else {
                    chara = mHate[i].mChara;
                }
                if (chara == 0 || chara->IsFreezeTask() || !chara->IsFriend()) {
                    continue;
                }
                if ((atn::RenderManager::instance_->GetCamera().GetPosition() - chara->mPosition).GetSquareLength() >
                    300.0f * 300.0f) {
                    continue;
                }
                atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(chara->mPosition);
                if (position.z < 0.0f || 1.0f < position.z) {
                    continue;
                }
                int num = 0;
                int j = 0;
                if (mCharaNum > 0) {
                    for (; j < mCharaNum; j++) {
                        BattleCharaTask* other = GetChara(j);
                        if (other != 0 && !other->IsFreezeTask() && !other->IsUntargetable() &&
                            other->IsSameSide(chara, 1)) {
                            num++;
                        }
                    }
                }
                float size = 12.0f;
                float x = position.x + 50.0f;
                float y = position.y - 50.0f - size * num;
                CharaTask* highest = GetHelpTarget(chara);
                int k = 0;
                if (mCharaNum > 0) {
                    for (; k < mCharaNum; k++) {
                        BattleCharaTask* other = GetChara(k);
                        if (other != 0 && !other->IsFreezeTask() && !other->IsUntargetable() &&
                            other->IsSameSide(chara, 1)) {
                            unsigned int color = 0xAFFFFFFF;
                            if (highest == other) {
                                color = 0xAFFFAFAF;
                            }
                            swprintf(text, sizeof(text) / sizeof(text[0]), L"%d", help.mValues[k]);
                            atn::DrawHelper::GetInstance()->DrawFontU(x, y, 0.0f, size, size, text, color, true, 1,
                                                                      0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                            sprintf(buffer, "[%d: %s]", other->GetScriptId(), other->GetCharaIdTable()->mDebugName);
                            atn::Font::instance_->ConvertUnicode(text, buffer, 256);
                            atn::DrawHelper::GetInstance()->DrawFontU(x + 60.0f, y, 0.0f, size, size, text, color, true,
                                                                      1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                            y += size;
                        }
                    }
                }
            }
        }
    }

    if (Config::instance_->mDrawHateAttInfo != 0) {
        char text[256];
        float fontSize = 14.0f;
        PlayerTask* leader = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (leader != 0) {
            atn::Vector3 center = leader->GetPosition();
            atn::DrawHelper::GetInstance()->DrawCylinder(center.x, center.y, center.z, 0.0f, mHateAttRange, 20.0f, 32,
                                                    0x2288AAFF);
            atn::Vector3 position =
                atn::RenderManager::instance_->GetScreenPosition(center + atn::Vector3(0.0f, 10.0f, 0.0f));
            if (mHateAttRange <= 300) {
                sprintf(text, "Range: %d\0", mHateAttRange);
            } else {
                sprintf(text, "Range: Infinity\0");
            }
            atn::DrawHelper::GetInstance()->DrawFont(position.x + 15.0f, position.y, 0.0f, fontSize, fontSize, text,
                                                     0xFFFFFFFF, true, 1, 0.0f, false);
        }
        for (int i = 0; i < mCharaNum; i++) {
            HateStruct& hate = mHate[i];
            if (hate.mChara != 0 && hate.mChara->GetStatus()->mHateAttLv > 0) {
                atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(
                    hate.mChara->GetPosition() + atn::Vector3(0.0f, 10.0f, 0.0f));
                if (!(position.z < 0.0f) && !(1.0f < position.z)) {
                    sprintf(text, "HateAtt: Lv%d\0", hate.mChara->GetStatus()->mHateAttLv);
                    atn::DrawHelper::GetInstance()->DrawFont(position.x + 15.0f, position.y, 0.0f, fontSize, fontSize,
                                                             text, 0xFFFFFFFF, true, 1, 0.0f, false);
                }
            }
        }
    }

    if (mDrawAttackLog != 0) {
        for (atn::static_deque<AttackLog, 32>::iterator it = mAttackLog.begin(); it != mAttackLog.end(); it++) {
            if (it->mSkill == 0) {
                continue;
            }
            float rate = it->mFrame < 45 ? 1.0f : (60 - it->mFrame) / 15.0f;
            unsigned int alpha = (unsigned int)(255.0f * rate) << 24;
            if (it->mType == 0) {
                unsigned int color = alpha | 0xFFFF00;
                atn::Vector3 top = it->mPosition;
                atn::Vector3 bottom = it->mPosition;
                top.y += it->mRadius;
                bottom.y -= it->mRadius;
                atn::DrawHelper::GetInstance()->DrawFan(top.x, top.y, top.z, it->mRotation.y, 0.0f, it->mRadius,
                                                        it->mSkill->mEffect.mAngle, 16, color);
                atn::DrawHelper::GetInstance()->DrawFan(bottom.x, bottom.y, bottom.z, it->mRotation.y, 0.0f,
                                                        it->mRadius, it->mSkill->mEffect.mAngle, 16, color);
                atn::DrawHelper::GetInstance()->DrawLine(top, bottom, 0.0f, color);
                atn::Vector3 side(0.0f, 0.0f, it->mRadius);
                side.Transform(atn::RotMatrix('y', it->mRotation.y - it->mSkill->mEffect.mAngle * 0.5f));
                atn::DrawHelper::GetInstance()->DrawLine(top + side, bottom + side, 0.0f, color);
                side.Transform(atn::RotMatrix('y', it->mSkill->mEffect.mAngle));
                atn::DrawHelper::GetInstance()->DrawLine(top + side, bottom + side, 0.0f, color);
                if (it->mSkill->mEffect.mWidth > 0.0f && it->mSkill->mEffect.mAngle > 0.0f &&
                    it->mRadius * sinf(it->mSkill->mEffect.mAngle * 0.5f) > it->mSkill->mEffect.mWidth) {
                    float length = it->mSkill->mEffect.mWidth / sinf(it->mSkill->mEffect.mAngle * 0.5f);
                    float sideAngle = asinf(it->mSkill->mEffect.mWidth / it->mRadius);
                    side.Set(0.0f, 0.0f, length);
                    side.Transform(atn::RotMatrix('y', it->mRotation.y - it->mSkill->mEffect.mAngle * 0.5f));
                    atn::Vector3 nearSide = side;
                    side.Set(0.0f, 0.0f, it->mRadius);
                    side.Transform(atn::RotMatrix('y', it->mRotation.y - sideAngle));
                    atn::Vector3 farSide = side;
                    atn::DrawHelper::GetInstance()->DrawLine(nearSide + top, farSide + top, 0.0f, color);
                    atn::DrawHelper::GetInstance()->DrawLine(nearSide + bottom, farSide + bottom, 0.0f, color);
                    atn::DrawHelper::GetInstance()->DrawLine(nearSide + top, nearSide + bottom, 0.0f, color);
                    atn::DrawHelper::GetInstance()->DrawLine(farSide + top, farSide + bottom, 0.0f, color);
                    nearSide.Transform(atn::RotMatrix('y', it->mSkill->mEffect.mAngle));
                    farSide.Transform(atn::RotMatrix('y', sideAngle * 2.0f));
                    atn::DrawHelper::GetInstance()->DrawLine(nearSide + top, farSide + top, 0.0f, color);
                    atn::DrawHelper::GetInstance()->DrawLine(nearSide + bottom, farSide + bottom, 0.0f, color);
                    atn::DrawHelper::GetInstance()->DrawLine(nearSide + top, nearSide + bottom, 0.0f, color);
                    atn::DrawHelper::GetInstance()->DrawLine(farSide + top, farSide + bottom, 0.0f, color);
                }
            } else if (it->mType == 1) {
                atn::DrawHelper::GetInstance()->DrawLineSphere(it->mPosition, it->mRadius, 0.0f, alpha | 0xFFFF);
            }
            atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(it->mPosition);
            if (0.0f <= position.z && position.z <= 1.0f) {
                wchar_t text[256];
                atn::swprintf(text, L"%d: %s\0", it->mSkill->mId, it->mSkill->mName);
                atn::DrawHelper::GetInstance()->DrawFontU(position.x, position.y, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF,
                                                          true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            }
        }
    }

    for (unsigned int i = 0; i < sizeof(mBetoModel) / sizeof(mBetoModel[0]); i++) {
        if (mBetoModel[i].mUsed != 0 && mBetoModel[i].mChara != 0) {
            mBetoModel[i].mModel.DrawRegister();
        }
    }
    if (!mHpUpTask->IsFreezeTask() && GameTask::instance_ != 0 &&
        GameTask::instance_->GetState() == GameTask::STATE_EVENT) {
        mHpUpTask->Freeze();
        mHpUpTask->SetTimer(0.0f);
    }
    if (mHpUpTask->GetTimer() >= mHpUpTask->GetLastFrame()) {
        mHpUpTask->Freeze();
        mHpUpTask->SetTimer(0.0f);
    }
}

// 0x800F72F4
// Draws the line from a character to the target of its AI. A new line grows for 12 frames.
void BattleTask::DrawHateLine(BattleCharaTask* chara, int useMagicColor) {
    if (!chara->CanDrawHateLine()) {
        return;
    }
    CharaAIData* data = chara->GetAIData();
    const BattleCharaTask* target = static_cast<BattleCharaTask*>(data->mTarget);
    if (target == 0) {
        return;
    }
    if (target->IsNpc()) {
        return;
    }
    int index = GetCharaIndex(chara);
    GetCharaIndex(target);  // the result is not used
    HateLine& line = mHateLine[index];
    bool changed = false;
    int type = 0;
    line.mFlags |= HateLine::FLAG_SHOWN;
    if (mIsHateLineWide != 0 || (target->IsPlayer() && target->GetAttractHate()) || MP::Manager2::Instance() != 0) {
        type = 1;
    } else if (PlayerManager::Order()->GetLeader()->GetAttractHate()) {
        type = 3;
    } else if (useMagicColor) {
        type = 2;
    }
    if (line.mType != type) {
        changed = true;
    }
    if (data->mPrevTarget != target && data->mPrevTarget != 0) {
        changed = true;
    }
    if (changed) {
        atn::EffectManager::GetInstance()->SetDisableCallback(1);
        atn::EffectManager::GetInstance()->GroupClear(&line, 0, 0);
        atn::EffectManager::GetInstance()->SetDisableCallback(0);
        line.mGrowTime = 12;
        line.mFlags &= ~HateLine::FLAG_ATTACK;
    } else if (chara->IsAboutToAttack()) {
        if ((line.mFlags & HateLine::FLAG_ATTACK) != HateLine::FLAG_ATTACK) {
            atn::EffectManager::GetInstance()->SetDisableCallback(1);
            atn::EffectManager::GetInstance()->SetGroup(&line, 0);
            atn::EffectManager::GetInstance()->PlayEx(&mHateLineAttackEff.mLineEff, -1, 5, &line.mLineMatrix, 0, 0,
                                                      1.0f, 0, 0, -1, 1);
            atn::EffectManager::GetInstance()->PlayEx(&mHateLineAttackEff.mTipEff, -1, 5, &line.mTipMatrix, 0, 0, 2.0f,
                                                      0, 0, -1, 1);
            if (chara->GetSpecialType() == SpecialEnemyBase::TYPE_EM203_RED ||
                chara->GetSpecialType() == SpecialEnemyBase::TYPE_EM203) {
                atn::EffectManager::GetInstance()->PlayEx(&mHateLineAttackEff.mLineEff, -1, 5, &line.mLineMatrix, 0, 0,
                                                          1.0f, 0, 0, -1, 1);
            }
            atn::EffectManager::GetInstance()->SetDisableCallback(0);
        }
        line.mFlags |= HateLine::FLAG_ATTACK;
    } else {
        line.mFlags &= ~HateLine::FLAG_ATTACK;
    }

    atn::Vector3 start = chara->GetHateLinePosition();
    atn::Vector3 end = target->GetHateLinePosition();
    atn::Vector3 direction = (end - start).GetNormalize();
    start += direction * chara->GetHateLineRadius();
    end -= direction * target->GetHateLineRadius() * 0.3f;
    direction = end - start;
    float length = (direction.GetLength() - 4.0f) / 50.0f;
    direction.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);

    atn::Color color;
    switch (type) {
        case 1:
            if (chara->GetStatus()->IsJobMagic()) {
                color = atn::Color(Config::Order()->GetHateConfig().mLineColorMagic);
            } else if (chara->GetStatus()->IsJobArcher()) {
                color = atn::Color(Config::Order()->GetHateConfig().mLineColorArcher);
            } else {
                color = atn::Color(Config::Order()->GetHateConfig().mLineColorSword);
            }
            switch (chara->GetSpecialType()) {
                case SpecialEnemyBase::TYPE_EM203:
                case SpecialEnemyBase::TYPE_EM203_RED:
                    color = atn::Color(Config::Order()->GetHateConfig().mLineColorMagic);
                    break;
            }
            break;
        case 2:
            color = atn::Color(Config::Order()->GetHateConfig().mLineColorMagic);
            break;
        default:
            color = atn::Color(Config::Order()->GetHateConfig().mLineColorNormal);
            break;
    }
    line.mType = type;

    float scale = 1.0f;
    switch (chara->GetSpecialType()) {
        case SpecialEnemyBase::TYPE_EM203:
            scale = 1.5f;
            break;
        case SpecialEnemyBase::TYPE_EM203_RED:
        case SpecialEnemyBase::TYPE_LAST_COCOON_IMAGO:
            scale = 2.0f;
            break;
    }

    line.mGrowTime--;
    if (mIsHateLineWide == 0 && line.mGrowTime >= 0) {
        float rate = MAX(0.0f, (line.mGrowTime - 6) / 6.0f);
        end = atn::Lerp(end, line.mLastEnd, rate);
        direction = end - start;
        length = (direction.GetLength() - 4.0f) / 50.0f;
        length = atn::Lerp(length, line.mLastLength, rate);
        direction.Normalize();
        rotation = atn::GetRotationFromDirection(direction);

        atn::Segment segment;
        atn::Segment clipped;
        segment.mStart = start;
        segment.mEnd = end;
        length = atn::RenderManager::Order()->GetCamera().GetFrustum().ClipSegment(segment, &clipped)
                     ? ((clipped.mEnd - clipped.mStart).GetLength() - 4.0f) / 50.0f
                     : 0.001f;
        line.mLineMatrix = atn::TransMatrix(clipped.mStart);
        line.mLineMatrix.Rotate(rotation);
        line.mLineMatrix.Scale(4.0f, 4.0f, length);
        line.mTipMatrix = atn::TransMatrix(end - direction * 4.0f);
        line.mTipMatrix.Rotate(rotation);

        atn::DrawHelper::Vertex vertices[7];
        vertices[0].Set(start, color.ToArgb(), atn::Vector2(0.0f, 1.0f));
        int num = MIN(line.mGrowTime, 6);
        for (int i = 0; i < num; i++) {
            float t = (num - i - 1) / 6.0f;
            vertices[i + 1].mPosition = atn::Lerp(end, line.mLastEnd, t);
            vertices[i + 1].mPosition +=
                (vertices[i + 1].mPosition - start).GetNormalize() * (4.0f * (1.0f - t * t));
            vertices[i + 1].mColor = color.ToArgb();
            vertices[i + 1].mUV = atn::Lerp(atn::Vector2(1.0f, 0.0f), atn::Vector2(0.0f, 0.0f), (float)i / num);
        }
        atn::DrawHelper::GetInstance()->DrawD3Vertices(vertices, num + 1, GX_TRIANGLEFAN, 0, &mHateMove, 0.0f);

        if (line.mGrowTime == 8) {
            if (data->mTarget->IsPlayer()) {
                if (data->mTarget->GetAttractHate()) {
                    atn::SE::Play(SE_NAME[0], 2.0f, 0, -1);
                } else {
                    atn::SE::Play(SE_NAME[0], 1.0f, 0, -1);
                }
            } else {
                atn::SE::Play(SE_NAME[1], 1.0f, 0, -1);
            }
        }
        if (MP::Manager2::Instance() != 0 && line.mGrowTime == 1) {
            PlayHateEfp(target, target->GetModel(), color);
        }
    } else {
        float fullLength = length;
        atn::Segment segment;
        atn::Segment clipped;
        segment.mStart = start;
        segment.mEnd = end;
        length = atn::RenderManager::Order()->GetCamera().GetFrustum().ClipSegment(segment, &clipped)
                     ? ((clipped.mEnd - clipped.mStart).GetLength() - 4.0f) / 50.0f
                     : 0.001f;
        line.mLineMatrix = atn::TransMatrix(clipped.mStart);
        line.mLineMatrix.Rotate(rotation);
        if (mIsHateLineWide != 0) {
            line.mLineMatrix.Scale(3.0f, 3.0f, length);
        } else {
            line.mLineMatrix.Scale(scale, scale, length);
        }
        line.mTipMatrix = atn::TransMatrix(end - direction * 4.0f);
        line.mTipMatrix.Rotate(rotation);
        line.mLastEnd = end;
        line.mLastLength = fullLength;
    }

    if (atn::EffectManager::GetInstance()->GroupCheck(&line, 0) == 0) {
        HateLineEff& eff = (type == 1 || type == 3) ? mAttractHateLineEff : mHateLineEff;
        atn::EffectManager::GetInstance()->SetDisableCallback(1);
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_SKILL);
        atn::EffectManager::GetInstance()->SetGroup(&line, 0);
        atn::EffectManager::GetInstance()->PlayEx(&eff.mLineEff, -1, 5, &line.mLineMatrix, 0, 0, 1.0f, &color, 0, -1,
                                                  1);
        atn::EffectManager::GetInstance()->PlayEx(&eff.mTipEff, -1, 5, &line.mTipMatrix, 0, 0, 1.0f, &color, 0, -1, 1);
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        atn::EffectManager::GetInstance()->SetDisableCallback(0);
    }
}

// 0x800F8548
int BattleTask::GetHitId() {
    int id = mHitId++;
    if (mHitId > 100000) {
        mHitId = 0;
    }
    return id;
}

// 0x800F8574
int BattleTask::Throw(CharaTask* owner, const db::Skill* skill, const atn::Vector3& position,
                      const atn::Vector3& direction, const HomingParam* homing, unsigned int flags, int delay,
                      float distance, float explodeScale) {
    if (skill == 0) {
        return 0;
    }
    const char* se = GetShotSe(skill->mEffectId);
    if (se != 0) {
        float volume = 1.0f;
        if (owner->IsPlayer() && IsAttackMagic(skill)) {
            volume = 1.75f;
        }
        atn::SE::Play(se, position, volume, 0, -1);
    }
    atn::Matrix3x4 matrix = atn::EulerMatrix(atn::GetRotationFromDirection(direction));
    for (int i = 0; i < skill->mEffect.mBulletNum; i++) {
        atn::Vector3 velocity(0.0f, 0.0f, 1.0f);
        float spread = owner->GetStatus()->mBaseParam.mSpread;
        spread *= 1.0f - owner->mSpreadReduction;
        float theta = atn::math::DegreeToRadian(spread);
        velocity.Transform(atn::RotMatrix('y', theta * RANDOM_RATE()));
        velocity.Transform(atn::RotMatrix('z', 2.0f * (float)M_PI * RANDOM_RATE()));
        velocity.Transform(matrix);
        BulletParam param;
        param.mForce = CalcForce(skill->mEffect.mKnockBackPower, 0);
        param.mEff = BattleEffSe::GetBulletEff(skill->mEffectId);
        param.mExplodeEfp = BattleEffSe::GetExplodeEfp(skill->mEffectId);
        param.mSkill = skill;
        param.mWaitFrame = delay;
        param.mDistanceMax = distance;
        param.mExplodeScale = explodeScale;
        if (homing == 0) {
            Bullet* bullet = instance_->GetFreeBullet();
            if (bullet == 0) {
                break;
            }
            bullet->Shoot(param, position, velocity, owner, -1, flags, -1.0f);
        } else {
            HomingBullet* bullet = instance_->GetFreeHomingBullet();
            if (bullet == 0) {
                break;
            }
            bullet->Fire(param, position, velocity, owner, *homing, flags);
        }
    }
    owner->AddSpreadReduction(0.33f);
    return 1;
}

// 0x800F8C6C
// Hits every character in reach of the skill, nearest first, then the gimmicks. Returns the number of characters hit.
int BattleTask::Attack(AttackResult* results, int resultMax, CharaTask* attacker, const db::Skill* skill, int hitId,
                       float angle, int time, int hitMax) {
    if (skill == 0) {
        return 0;
    }
    int hit = 0;
    int no;
    std::vector<AttackTarget> targets;
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrix('y', angle + attacker->GetRotation().y));
    for (PlayerTask* chara = PlayerManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        no = FindAttackHitSphere(attacker, chara, skill, hitId, angle);
        if (no >= 0) {
            const CharaTask::DamageSphere* sphere = chara->GetDamageSphere(no);
            atn::Vector3 diff = attacker->GetPosition() - sphere->mPosition;
            float distance = diff.GetLength() - sphere->mRadius;
            diff.y = 0.0f;
            if (diff.IsZero()) {
                diff.y = 1.0f;
            }
            diff.Normalize();
            distance *= 3.0f - 2.0f * diff.Dot(direction);
            targets.push_back(AttackTarget(chara, no, distance));
        }
    }
    for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        no = FindAttackHitSphere(attacker, chara, skill, hitId, angle);
        if (no >= 0) {
            const CharaTask::DamageSphere* sphere = chara->GetDamageSphere(no);
            atn::Vector3 diff = attacker->GetPosition() - sphere->mPosition;
            float distance = diff.GetLength() - sphere->mRadius;
            diff.y = 0.0f;
            if (diff.IsZero()) {
                diff.y = 1.0f;
            }
            diff.Normalize();
            distance *= 3.0f - 2.0f * diff.Dot(direction);
            targets.push_back(AttackTarget(chara, no, distance));
        }
    }
    std::sort(targets.begin(), targets.end());
    for (unsigned int i = 0; i < targets.size(); i++) {
        if (hitMax >= 0 && hit >= hitMax) {
            break;
        }
        ApplyAttackHit(attacker, targets[i].mChara, targets[i].mNo, skill, hitId, time);
        if (mAttackInfo.mResult.IsDamage() && targets[i].mChara->GetDamageSphere(targets[i].mNo) != 0) {
            atn::Vector3 position = mAttackInfo.mHitPosition;
            atn::Vector3 front = targets[i].mChara->GetDamageSphere(targets[i].mNo)->mPosition +
                                 targets[i].mChara->GetDirection();
            if (attacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_INTERNAL_EXPLOSION) != 0 ||
                attacker->mStatus.FindBuffSP(db::wp::SP_TYPE_INTERNAL_EXPLOSION) != 0) {
                int id = instance_->GetHitId();
                Explode(attacker, db::GetSkill(db::SKILL_ID_WEAPON_INNER_EXPLOSION), id, position, attacker->mRotation,
                        0.0f, 0, 30, -1, -1, 1.0f);
            }
            if (attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_LIGHTNING) != 0 ||
                attacker->mStatus.FindBuffSP(db::wp::SP_TYPE_LIGHTNING) != 0) {
                int id = instance_->GetHitId();
                Explode(attacker, db::GetSkill(db::SKILL_ID_WEAPON_THUNDER), id, front, attacker->mRotation, 0.0f, 0,
                        30, -1, -1, 1.0f);
            }
            if (attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_GROUNDER) != 0 ||
                attacker->mStatus.FindBuffSP(db::wp::SP_TYPE_GROUNDER) != 0) {
                CharaTask* target = targets[i].mChara;
                if (target->GetCharaId() == db::CHARA_ID_LAST_COCOON_QUADRUPED && target->GetDamageSphere(2) != 0) {
                    int id = instance_->GetHitId();
                    Explode(attacker, db::GetSkill(db::SKILL_ID_WEAPON_GRANDA), id,
                            target->GetDamageSphere(2)->mPosition -
                                atn::Vector3(0.0f, target->GetDamageSphere(2)->mRadius, 0.0f) + target->GetDirection(),
                            attacker->mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
                } else {
                    int id = instance_->GetHitId();
                    Explode(attacker, db::GetSkill(db::SKILL_ID_WEAPON_GRANDA), id,
                            target->mPosition + target->GetDirection(), attacker->mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
                }
            }
            if (attacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_GOLD) != 0) {
                PlayExplodeEfp(9005, 0, 0, 0, front, attacker->GetRotation(), 1.0f,
                               atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                PlayExplodeSe(9005, front, 1.0f);
            }
            if (attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_HPDR) != 0 ||
                attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_P_HPDR) != 0 ||
                attacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_LIFEDRAIN) != 0) {
                float distance = (attacker->GetPosition() - targets[i].mChara->GetPosition()).GetLength();
                PlayExplodeEfp(9007, 0, 0, 0, attacker->GetPosition(), attacker->GetRotation(), distance / 30.0f,
                               atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                PlayExplodeSe(9007, front, 1.0f);
                atn::static_vector<const CharaTask*, 16> charas;
                charas.push_back(attacker);
                if (attacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_P_HPDR) != 0) {
                    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                         player = player->GetNext()) {
                        if (player->IsLiving() && !player->IsUntargetable()) {
                            charas.push_back(player);
                        }
                    }
                }
                for (unsigned int j = 0; j < charas.size(); j++) {
                    const CharaTask* chara = charas[j];
                    const atn::Model* model = chara->GetModel();
                    PlayExplodeEfp(9008, 0, 0, model, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f,
                                   atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                    PlayExplodeSe(9008, chara->GetPosition(), 1.0f);
                }
            }
            const db::wp::SP* sp = attacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_BOOST_SWORD);
            if (sp != 0 && db::GetSkill(sp->mValue) != 0) {
                int id = instance_->GetHitId();
                Explode(attacker, db::GetSkill(sp->mValue), id, position, attacker->GetRotation(), 0.0f, 0, 30, -1, -1,
                        1.0f);
            }
        }
        if (hit < resultMax) {
            results[hit].mChara = attacker;
            results[hit].mFlags = mAttackInfo.mResultFlags;
        }
        hit++;
    }
    int damage = skill->mEffect.mDamage;
    if (attacker != 0) {
        damage += (int)(skill->mEffect.mAtkRate * attacker->GetStatus()->mBaseParam.mAtk);
    }
    float range = skill->mEffect.mRange + attacker->GetStatus()->mBaseParam.mRange;
    int power = skill->mEffect.mKnockBackPower + attacker->GetStatus()->mBaseParam.mKnockBackPower;
    if (damage > 0) {
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            atn::Vector3 center = gimmick->GetCenterPosition();
            atn::Vector3 diff = center - attacker->GetPosition();
            float distance = diff.GetLength() - gimmick->GetRadius();
            atn::Vector3 flat;
            flat = diff;
            flat.y = 0.0f;
            float squareLength = flat.GetSquareLength();
            if (squareLength > 0.0f) {
                flat.Normalize();
            }
            atn::Vector3 front(0.0f, 0.0f, 1.0f);
            front.Transform(atn::RotMatrix('y', angle + attacker->GetRotation().y));
            float dot = flat.Dot(front);
            if (!(distance <= range) || !(dot >= (float)cos(0.5f * skill->mEffect.mAngle))) {
                continue;
            }
            if (skill->mEffect.mWidth > 0.0f) {
                float sine = sqrtf(1.0f - dot * dot);
                distance = sqrtf(squareLength);
                if (distance * sine > skill->mEffect.mWidth + gimmick->GetRadius()) {
                    continue;
                }
            }
            atn::Vector3 rotation = !diff.IsZero() ? diff.GetNormalize() : atn::Vector3(0.0f, 1.0f, 0.0f);
            atn::DirectionToRotation(rotation);
            GimmickDamageParam param;
            memset(&param, 0, sizeof(param));
            param.mDamage = damage;
            param.mDirection = diff;
            param.mAttacker = attacker;
            switch (gimmick->GetKind()) {
            case GimmickCommon::KIND_FRAGILE_OBJECT:
                if (power >= 2) {
                    gimmick->Damaged(&param);
                }
                break;
            case GimmickCommon::KIND_BRAZIER:
                if (attacker->IsPlayer()) {
                    gimmick->Damaged(&param);
                }
                break;
            }
        }
    }
    if (hit > 0 && attacker != 0 && attacker->IsPlayer()) {
        AddFriendMorale(mMoraleSwordAttack * (attacker->GetAttractHate() ? mMoraleHateUpBoost : 1.0f));
    }
    if (mDrawAttackLog != 0) {
        AttackLog log;
        log.mType = 0;
        log.mSkill = skill;
        log.mPosition = attacker->GetPosition();
        log.mRotation = attacker->GetRotation();
        log.mRotation.y += angle;
        log.mRadius = skill->mEffect.mRange + attacker->GetStatus()->mBaseParam.mRange;
        if (mAttackLog.full()) {
            mAttackLog.pop_front();
        }
        mAttackLog.push_back(log);
    }
    if (attacker != 0) {
        attacker->GetStatus()->mSPs.clear();
    }
    return hit;
}

// 0x800FAB80
int BattleTask::Explode(CharaTask* attacker, const db::Skill* skill, int hitId, const atn::Vector3& position,
                        const atn::Vector3& rotation, float radius, int ignoreTargetType, int time, int unused,
                        int type, float attackPowerRate) {
    mAttackInfo.Clear();
    if (skill == 0) {
        return 0;
    }
    int hit = 0;
    for (PlayerTask* chara = PlayerManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        int no = FindExplodeHitSphere(attacker, chara, skill, hitId, position, ignoreTargetType, type);
        if (no >= 0) {
            ApplyExplodeHit(attacker, chara, no, skill, hitId, position, time, radius, attackPowerRate, 0);
            hit = 1;
        }
    }
    for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        int no = FindExplodeHitSphere(attacker, chara, skill, hitId, position, ignoreTargetType, type);
        if (no >= 0) {
            ApplyExplodeHit(attacker, chara, no, skill, hitId, position, time, radius, attackPowerRate, 0);
            hit = 1;
        }
    }
    float scale = 1.0f;
    if (db::IsMagicSkill(skill) && attacker != 0) {
        scale = attacker->GetSkillScale();
    }
    if (IsGimmickSkill(skill)) {
        float range = skill->mEffect.mRadius * scale;
        int damage = skill->mEffect.mMagicDamage;
        if (attacker != 0) {
            damage += (int)(skill->mEffect.mMAtkRate * attacker->GetStatus()->mBaseParam.mMAtk);
        }
        int power = skill->mEffect.mKnockBackPower;
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            if (!gimmick->IsQueriedTask() || gimmick->IsDeleteRequestedTask()) {
                continue;
            }
            atn::Vector3 diff = gimmick->GetCenterPosition() - position;
            float length = diff.GetLength() - gimmick->GetRadius();
            if (length <= range) {
                GimmickDamageParam param;
                memset(&param, 0, sizeof(param));
                param.mDamage = damage;
                param.mDirection = diff;
                param.mPosition = position;
                param.mSkill = skill;
                param.mAttacker = attacker;
                switch (gimmick->GetKind()) {
                case GimmickCommon::KIND_FRAGILE_OBJECT:
                    if (power >= 2) {
                        int id = gimmick->GetId() % 1000;
                        if (id == 58 || id == 107 || id == 123) {
                            gimmick->Damaged(&param);
                        } else if (!IsBurstArrow(skill)) {
                            gimmick->Damaged(&param);
                        }
                    }
                    break;
                case GimmickCommon::KIND_MOTION_OBJECT:
                    if (power >= 2) {
                        gimmick->Damaged(&param);
                    }
                    break;
                case GimmickCommon::KIND_BRAZIER:
                case GimmickCommon::KIND_WAIT_OBJECT:
                case GimmickCommon::KIND_SPARK_CUBE:
                    if (power > 0) {
                        gimmick->Damaged(&param);
                    }
                    break;
                }
            }
        }
    }
    PlayExplosion(attacker, skill, position, rotation, mAttackInfo.mResultFlags, 0, scale);
    if (hit && attacker != 0 && attacker->IsPlayer()) {
        AddFriendMorale(mMoraleMagicAttack * (attacker->GetAttractHate() ? mMoraleHateUpBoost : 1.0f));
    }
    if (mDrawAttackLog != 0) {
        AttackLog log;
        log.mType = 1;
        log.mSkill = skill;
        log.mPosition = position;
        log.mRotation = rotation;
        log.mRadius = skill->mEffect.mRadius;
        if (mAttackLog.full()) {
            mAttackLog.pop_front();
        }
        mAttackLog.push_back(log);
    }
    if (attacker != 0) {
        attacker->GetStatus()->mSPs.clear();
    }
    return hit;
}

// 0x800FB1BC
void BattleTask::PlayExplosion(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                               const atn::Vector3& rotation, unsigned int flags, int useOwnSkill, float scale) {
    if (skill == 0) {
        return;
    }
    const atn::EfpFile* efp = BattleEffSe::GetExplodeEfp(skill->mEffectId);
    if (efp != 0) {
        atn::Sphere sphere;
        sphere.mCenter = position;
        sphere.mRadius = 10.0f;
        atn::Color color = MapManager::instance_->GetMagicColor(sphere);
        atn::EffectManager::instance_->mDirector.mFadeNear = 1;
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(*efp, position, atn::constant::VEC3_ZERO, scale, color);
        atn::EffectManager::instance_->mDirector.mFadeNear = 0;
    }
    const char* se = GetApplySe(skill->mEffectId);
    if (se != 0) {
        float volume = 1.0f;
        if (skill->mEffectId == 1748) {
            volume = 0.6f;
        }
        if (atn::SoundManager::instance_ != 0 && skill->mEffectId >= 328 && skill->mEffectId <= 330) {
            atn::SoundManager::instance_->mRefuseSilent = 0;
        }
        atn::SE::Play(se, position, volume, 0, -1);
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->mRefuseSilent = 1;
        }
    }
    if ((flags & AttackInfo::FLAG_NO_EFFECT) != AttackInfo::FLAG_NO_EFFECT) {
        const db::Skill* effectSkill = useOwnSkill != 0 ? skill : db::GetSkill(skill->mEffect.mSubSkillId);
        if (effectSkill != 0 && effectSkill->mId != 0) {
            SkillEffectManager::instance_->Play(effectSkill, attacker, 0, position, rotation, scale,
                                                0);
        }
    }
    ExplodeParam param;
    param.mSkillId = skill->mId;
    param.mPosition = position;
    param.mRotation = rotation;
    param.mUseOwnSkill = useOwnSkill;
    EventHookList::GetInstance()->Call(EventHookList::EVENT_EXPLOSION, attacker, &param);
}

// 0x800FB4B0
bool BattleTask::ApplySkillInRange(CharaTask* attacker, const db::Skill* skill, int hitId, const atn::Vector3& position,
                                   int popupOnScreen, int time, int unused, int effect) {
    if (skill == 0 || attacker == 0) {
        return false;
    }
    bool hit = false;
    float radius = skill->mEffect.mDistance;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (player->IsIgnoreHit(hitId, skill) && !IsForcedHealMagic(skill)) {
            continue;
        }
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_ENEMIES && attacker->IsSameSide(player, 1)) {
            continue;
        }
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS && !attacker->IsSameSide(player, 0)) {
            continue;
        }
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_OWNER && attacker != player) {
            continue;
        }
        if ((position - player->GetPosition()).GetSquareLength() < radius * radius) {
            if (IsAreaMagic(skill)) {
                if (player->AddBufferedSkill(skill, 0, skill->mEffect.mDuration, attacker, 0)) {
                    hit = true;
                }
            } else {
                // BUG: popupOnScreen and hitId are swapped, ApplySkillHit takes hitId first.
                hit |= ApplySkillHit(attacker, player, skill, popupOnScreen, hitId, time);
                if (effect != 0) {
                    const atn::Model* model = player->GetModel();
                    PlayExplodeEfp(skill->mEffectId, 0, 0, model, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                   1.0f, atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                }
            }
        }
    }
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (enemy->IsIgnoreHit(hitId, skill) && !IsForcedHealMagic(skill)) {
            continue;
        }
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_ENEMIES && attacker->IsSameSide(enemy, 1)) {
            continue;
        }
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS && !attacker->IsSameSide(enemy, 1)) {
            continue;
        }
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_OWNER && attacker != enemy) {
            continue;
        }
        if ((position - enemy->GetPosition()).GetSquareLength() < radius * radius) {
            if (IsAreaMagic(skill)) {
                if (enemy->AddBufferedSkill(skill, 0, skill->mEffect.mDuration, attacker, 0)) {
                    hit = true;
                }
            } else {
                // BUG: popupOnScreen and hitId are swapped, ApplySkillHit takes hitId first.
                hit |= ApplySkillHit(attacker, enemy, skill, popupOnScreen, hitId, time);
                if (effect != 0) {
                    const atn::Model* model = enemy->GetModel();
                    PlayExplodeEfp(skill->mEffectId, 0, 0, model, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                   1.0f, atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                }
            }
        }
    }
    if (effect != 0) {
        PlayApplyEfp(skill->mEffectId, 0, 0, 0, attacker->GetPosition(), attacker->GetRotation(), 1.0f,
                     atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
        PlayExplodeSe(skill->mEffectId, attacker->GetPosition(), 1.0f);
    }
    if (hit && attacker != 0 && attacker->IsPlayer()) {
        AddFriendMorale(mMoraleMagicAttack * (attacker->GetAttractHate() ? mMoraleHateUpBoost : 1.0f));
    }
    if (attacker != 0) {
        attacker->GetStatus()->mSPs.clear();
    }
    return hit;
}

// 0x800FBA30
int BattleTask::ExplodeWithSPAttacker(CharaTask* attacker, CharaTask* owner, const db::Skill* skill, int hitId,
                                      const atn::Vector3& position, const atn::Vector3& rotation) {
    mSPAttacker = owner;
    int hit = Explode(attacker, skill, hitId, position, rotation, 0.0f, 0, 30, -1, -1, 1.0f);
    mSPAttacker = 0;
    return hit;
}

// 0x800FBA9C
int BattleTask::FindAttackHitSphere(CharaTask* attacker, CharaTask* target, const db::Skill* skill, int hitId,
                                    float angle) {
    if (target->IsIgnoreHit(hitId, skill)) {
        return -1;
    }
    if (attacker != 0 && skill != 0) {
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_ENEMIES && attacker->IsSameSide(target, 1) &&
            !attacker->CanHitFriend(target)) {
            return -1;
        }
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS && !attacker->IsSameSide(target, 1)) {
            return -1;
        }
    }
    if (target->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        target->GetCtrlModeSub() == CharaTask::CTRL_SUB_ABSORBED) {
        return -1;
    }
    int result = -1;
    float nearest = 1e16f;
    float length = skill->mEffect.mRange + attacker->GetStatus()->mBaseParam.mRange;
    float theta = skill->mEffect.mAngle;
    float width = skill->mEffect.mWidth;
    for (unsigned int i = 0; i < target->GetDamageSpheres().size(); i++) {
        const CharaTask::DamageSphere* sphere = target->GetDamageSphere(i);
        if (sphere == 0 || IsGuardSphere(sphere->mFlags, skill)) {
            continue;
        }
        float reach = length + sphere->mRadius;
        atn::Vector3 diff = sphere->mPosition - attacker->GetPosition();
        if (atn::Abs(diff.y) > reach) {
            continue;
        }
        float distance = atn::Vector3(diff.x, 0.0f, diff.z).GetSquareLength();
        if (distance > reach * reach) {
            continue;
        }
        diff.y = 0.0f;
        if (!diff.IsZero()) {
            diff.Normalize();
            atn::Vector3 direction(0.0f, 0.0f, 1.0f);
            direction.Transform(atn::RotMatrix('y', angle + attacker->GetRotation().y));
            float dot = diff.Dot(direction);
            if ((float)acos(dot) > 0.5f * theta) {
                continue;
            }
            if (width > 0.0f) {
                float sine = sqrtf(1.0f - dot * dot);
                distance = sqrtf(distance);
                if (distance * sine > width + sphere->mRadius) {
                    continue;
                }
            }
        }
        distance = (sphere->mPosition - attacker->GetPosition()).GetSquareLength();
        if (distance < nearest) {
            result = i;
            nearest = distance;
        }
    }
    return result;
}

// 0x800FBE70
int BattleTask::FindExplodeHitSphere(CharaTask* attacker, CharaTask* target, const db::Skill* skill, int hitId,
                                     const atn::Vector3& position, int ignoreTargetType, int type) {
    if (target->IsIgnoreHit(hitId, skill)) {
        return -1;
    }
    if (ignoreTargetType == 0) {
        if (attacker != 0) {
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_ENEMIES &&
                attacker->IsSameSide(target, 1) && !attacker->CanHitFriend(target)) {
                return -1;
            }
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS &&
                !attacker->IsSameSide(target, 1)) {
                return -1;
            }
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_OWNER && attacker != target) {
                return -1;
            }
        } else {
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_ENEMIES && target->IsSameSideType(type)) {
                return -1;
            }
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS && !target->IsSameSideType(type)) {
                return -1;
            }
        }
    }
    if (target->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        target->GetCtrlModeSub() == CharaTask::CTRL_SUB_ABSORBED) {
        return -1;
    }
    float nearest = 1e16f;
    float scale = 1.0f;
    int result = -1;
    if (db::IsMagicSkill(skill) && attacker != 0) {
        scale = attacker->GetSkillScale();
    }
    for (unsigned int i = 0; i < target->GetDamageSpheres().size(); i++) {
        const CharaTask::DamageSphere* sphere = target->GetDamageSphere(i);
        if (sphere != 0 && IsGuardSphere(sphere->mFlags, skill)) {
            continue;
        }
        if (i == 0 && target->mHasBodyDamageSphere) {
            atn::Capsule capsule = target->GetColliCapsule()->GetShape();
            atn::Sphere explosion;
            explosion.mCenter = position;
            explosion.mRadius = skill->mEffect.mRadius * scale;
            atn::ColliResult entry;
            if (HitCapsuleSphere(&entry, capsule, explosion)) {
                nearest = 0.0f;
                result = i;
            }
        } else if (sphere != 0) {
            float reach = skill->mEffect.mRadius * scale + sphere->mRadius;
            float squareDistance = (position - sphere->mPosition).GetSquareLength();
            if (squareDistance < reach * reach && squareDistance < nearest) {
                result = i;
                nearest = squareDistance;
            }
        }
    }
    return result;
}

// 0x800FC1D0
int BattleTask::FindBulletHitSphere(CharaTask* attacker, CharaTask* target, const db::Skill* skill, int hitId,
                                    const atn::Vector3& position, int ignoreTargetType, int type) {
    if (target->IsIgnoreHit(hitId, skill)) {
        return -1;
    }
    if (ignoreTargetType == 0) {
        if (attacker != 0) {
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_ENEMIES &&
                attacker->IsSameSide(target, 1) && !attacker->CanHitFriend(target)) {
                return -1;
            }
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS &&
                !attacker->IsSameSide(target, 1)) {
                return -1;
            }
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_OWNER && attacker != target) {
                return -1;
            }
        } else {
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_ENEMIES && target->IsSameSideType(type)) {
                return -1;
            }
            if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS && !target->IsSameSideType(type)) {
                return -1;
            }
        }
    }
    float nearest = 1e16f;
    int result = -1;
    for (unsigned int i = 0; i < target->GetDamageSpheres().size(); i++) {
        const CharaTask::DamageSphere* sphere = target->GetDamageSphere(i);
        if (sphere == 0 || IsGuardSphere(sphere->mFlags, skill)) {
            continue;
        }
        float squareDistance = (position - sphere->mPosition).GetSquareLength();
        if (squareDistance < nearest) {
            result = i;
            nearest = squareDistance;
        }
    }
    return result;
}

// 0x800FC410
int BattleTask::ApplyAttackHit(CharaTask* attacker, CharaTask* target, int no, const db::Skill* skill, int hitId,
                               int time) {
    mAttackInfo.Clear();
    mAttackInfo.mAttacker = attacker;
    mAttackInfo.mTarget = target;
    mAttackInfo.mDamageSphereNo = no;
    mAttackInfo.mSkill = skill;
    atn::Vector3 offset = attacker->GetPosition() - target->GetDamagePosition(no);
    if (!(atn::Abs(offset.GetSquareLength()) < FLT_EPSILON)) {
        offset.Normalize();
        offset *= target->GetCollisionRadius();
        mAttackInfo.mHitPosition = offset + target->GetDamagePosition(no);
    } else {
        offset.Set(0.0f, 0.0f, target->GetCollisionRadius());
        offset.Transform(atn::EulerMatrix(target->GetRotation()));
        mAttackInfo.mHitPosition = offset + target->GetDamagePosition(no);
    }
    mAttackInfo.mDirection = -offset.GetNormalize();
    mAttackInfo.mHitId = hitId;
    mAttackInfo.mTime = time;
    if (attacker != 0 && attacker->mMainArms != 0) {
        mAttackInfo.mArmsCategory = attacker->mMainArms->GetCategory();
    }
    mAttackInfo.mKind = AttackInfo::KIND_ATTACK;
    int power = attacker->mStatus.mBaseParam.mKnockBackPower + skill->mEffect.mKnockBackPower -
                target->mStatus.mBaseParam.mKnockBackResist;
    mAttackInfo.mDamageMotion = attacker->GetDamageMotionNo(0);
    mAttackInfo.mKnockdownMotion = attacker->GetDamageMotionNo(1);
    bool weak = false;
    if (attacker->mIsMultiAttack != 0) {
        if (attacker->mHitCount == 0) {
            power = 1;
            weak = true;
        } else if (attacker->mHitCount == 1 && MP::Manager2::instance_ == 0) {
            power++;
        }
    }
    if (attacker->mStatus.IsJobDoubleSword()) {
        chr::ControlBase* control = attacker->mControl.get();
        int hitNum = 1;
        if (control != 0) {
            hitNum = control->GetHitNum();
        }
        if (hitNum > 0) {
            if (attacker->mHitCount + 1 < hitNum) {
                power = 1;
                weak = true;
            } else if (MP::Manager2::instance_ == 0) {
                power++;
            }
        }
    }
    if (attacker->mIsStrongAttack != 0) {
        mAttackInfo.mFlags |= AttackInfo::FLAG_CRITICAL;
        if (!weak) {
            power++;
        }
    }
    if (attacker->mIsGuardCounter != 0) {
        mAttackInfo.mFlags |= AttackInfo::FLAG_COUNTER_HIT;
    }
    if (power <= 4 && target != 0 && target->mProvoking) {
        power = MAX(power - 1, 1);
    }
    power = GetReducedPower(attacker, target, power);
    if (skill != 0 && (skill->mFlags & db::Skill::FLAG_REFLECT_SHOTS) == db::Skill::FLAG_REFLECT_SHOTS) {
        power = skill->mEffect.mKnockBackPower;
    }
    mAttackInfo.mAttackPowerRate = attacker->mAttackPowerRate;
    float force = CalcForce(power, &mAttackInfo);
    mAttackInfo.mForce = target->GetPosition() - attacker->GetPosition();
    if (!(atn::Abs(mAttackInfo.mForce.GetSquareLength()) < FLT_EPSILON)) {
        mAttackInfo.mForce.Normalize();
    } else {
        mAttackInfo.mForce = -target->GetDirection();
    }
    mAttackInfo.mForce *= force;
    if (target->mSurrounded && mAttackInfo.mForce.GetSquareLength() > 0.01f) {
        mAttackInfo.mForce *= Config::instance_->GetSurround().forceRatio;
        if (mAttackInfo.mForce.GetLength() < 0.11f) {
            mAttackInfo.mForce.Normalize();
            mAttackInfo.mForce *= 0.11f;
        }
    }
    return ApplyHit(mAttackInfo);
}

// 0x800FCD24
void BattleTask::ApplyExplodeHit(CharaTask* attacker, CharaTask* target, int no, const db::Skill* skill, int hitId,
                                 const atn::Vector3& position, int time, float radius, float attackPowerRate,
                                 AttackInfo* result) {
    if (MP::Manager2::instance_ != 0 &&
        (target->GetStatus()->mSkillFlags & db::Skill::FLAG_NO_DAMAGE) == db::Skill::FLAG_NO_DAMAGE && skill != 0 &&
        (skill->mId == db::SKILL_ID_STICKY_ARROW_ENEMY || skill->mId == db::SKILL_ID_PARALYSIS_ARROW_ENEMY)) {
        Battle::ApplyResult damage;
        damage.mAmount = 0;
        damage.mKind = Battle::ApplyResult::KIND_HIT;
        PopupDamage(damage, position, attacker, target, AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_PROTECTED, 0);
        return;
    }
    mAttackInfo.Clear();
    mAttackInfo.mAttacker = attacker;
    mAttackInfo.mTarget = target;
    mAttackInfo.mDamageSphereNo = no;
    mAttackInfo.mSkill = skill;
    mAttackInfo.mAttackPowerRate = attackPowerRate;
    atn::Vector3 offset = position - target->GetDamagePosition(no);
    if (!(atn::Abs(offset.GetSquareLength()) < FLT_EPSILON)) {
        offset.Normalize();
        offset *= target->GetCollisionRadius();
        mAttackInfo.mHitPosition = offset + target->GetDamagePosition(no);
    } else {
        offset.Set(0.0f, 0.0f, target->GetCollisionRadius());
        offset.Transform(atn::EulerMatrix(target->GetRotation()));
        mAttackInfo.mHitPosition = offset + target->GetDamagePosition(no);
    }
    mAttackInfo.mDirection = -offset.GetNormalize();
    mAttackInfo.mHitId = hitId;
    mAttackInfo.mTime = time;
    if (attacker != 0 && attacker->HasMainArms()) {
        mAttackInfo.mArmsCategory = attacker->GetMainArms()->GetCategory();
    }
    mAttackInfo.mKind = AttackInfo::KIND_EXPLOSION;
    mAttackInfo.mIsGuarded = 0;
    int power = skill->mEffect.mKnockBackPower - target->GetStatus()->mBaseParam.mKnockBackResist;
    power = GetReducedPower(attacker, target, power);
    float force = CalcForce(power, &mAttackInfo);
    mAttackInfo.mForce = target->GetPosition() - position;
    if (!(atn::Abs(mAttackInfo.mForce.GetSquareLength()) < FLT_EPSILON)) {
        mAttackInfo.mForce.Normalize();
    } else {
        mAttackInfo.mForce = -target->GetDirection();
    }
    mAttackInfo.mForce *= force;
    if (attacker != 0 && target->GetHide() && mAttackInfo.mSkill->mId == db::SKILL_ID_BURST_ARROW_ENEMY) {
        mAttackInfo.mForce *= 0.0f;
    }
    if (mAttackInfo.mSkill != 0 && mAttackInfo.mSkill->mId == db::SKILL_ID_THRUST_KRAKEN) {
        mAttackInfo.mFlags |= AttackInfo::FLAG_CRITICAL;
    }
    ApplyHit(mAttackInfo);
    if (result != 0) {
        *result = mAttackInfo;
    }
}

// 0x800FD658
int BattleTask::ApplySkillHit(CharaTask* attacker, CharaTask* target, const db::Skill* skill, int hitId,
                              int popupOnScreen, int time) {
    mAttackInfo.Clear();
    mAttackInfo.mAttacker = attacker;
    mAttackInfo.mTarget = target;
    mAttackInfo.mSkill = skill;
    mAttackInfo.mFlags = 0;
    if (popupOnScreen != 0) {
        mAttackInfo.mFlags |= AttackInfo::FLAG_POPUP_ON_SCREEN;
    }
    atn::Vector3 offset(0.0f, 0.0f, 1.0f);
    if (attacker != 0) {
        offset = attacker->GetPosition() - target->GetPosition();
        if (!(atn::Abs(offset.GetSquareLength()) < FLT_EPSILON)) {
            offset.Normalize();
            offset *= target->GetCollisionRadius();
            mAttackInfo.mHitPosition = offset + target->GetDamagePosition(0);
        } else {
            offset.Set(0.0f, 0.0f, target->GetCollisionRadius());
            offset.Transform(atn::EulerMatrix(target->GetRotation()));
            mAttackInfo.mHitPosition = offset + target->GetDamagePosition(0);
        }
    }
    mAttackInfo.mDirection = -offset.GetNormalize();
    mAttackInfo.mHitId = hitId;
    mAttackInfo.mTime = time;
    mAttackInfo.mKind = AttackInfo::KIND_EFFECT;
    return ApplyHit(mAttackInfo);
}

// 0x800FDB20
int BattleTask::ApplyBulletHit(CharaTask* attacker, CharaTask* target, int no, const db::Skill* skill, int hitId,
                               const atn::Vector3& position, const atn::Vector3& direction, float unusedForce,
                               int time) {
    if (target->IsIgnoreHit(hitId, skill)) {
        return 0;
    }
    if ((target->GetStatus()->mSkillFlags & db::Skill::FLAG_NO_DAMAGE) == db::Skill::FLAG_NO_DAMAGE &&
        !IsHealMagic(skill) && skill != 0 &&
        (skill->mFlags & db::Skill::FLAG_IGNORE_NO_DAMAGE) != db::Skill::FLAG_IGNORE_NO_DAMAGE) {
        if (attacker != 0 && attacker->GetCharaIdTable()->mSpecialType == SpecialEnemyBase::TYPE_EM204) {
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_BARRIER_EFFECT);
        }
        Battle::ApplyResult damage;
        damage.mAmount = 0;
        damage.mKind = Battle::ApplyResult::KIND_HIT;
        PopupDamage(damage, position, attacker, target, AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_PROTECTED, 0);
        return 4;
    }
    mAttackInfo.Clear();
    mAttackInfo.mAttacker = attacker;
    mAttackInfo.mTarget = target;
    mAttackInfo.mDamageSphereNo = no;
    mAttackInfo.mSkill = skill;
    mAttackInfo.mHitPosition = position;
    mAttackInfo.mDirection = direction;
    mAttackInfo.mHitId = hitId;
    mAttackInfo.mTime = time;
    mAttackInfo.mArmsCategory = 1;
    mAttackInfo.mKind = AttackInfo::KIND_BULLET;
    mAttackInfo.mIsGuarded = 0;
    int power = skill->mEffect.mKnockBackPower - target->GetStatus()->mBaseParam.mKnockBackResist;
    power = GetReducedPower(attacker, target, power);
    if (attacker != 0 && attacker->GetStatus()->CalcBuffSPTotal(db::wp::SP_TYPE_SPEEDSHOT, -1) > 15) {
        power /= (attacker->GetStatus()->CalcBuffSPTotal(db::wp::SP_TYPE_SPEEDSHOT, -1) + 10) / 10;
    }
    float force = CalcForce(power, &mAttackInfo);
    mAttackInfo.mForce = mAttackInfo.mDirection;
    mAttackInfo.mForce *= force;
    ApplyHit(mAttackInfo);
    if (attacker != 0 && attacker->IsPlayer()) {
        AddFriendMorale(mMoraleCrossbowAttack * (attacker->GetAttractHate() ? mMoraleHateUpBoost : 1.0f));
    }
    return 0;
}

// 0x800FDE60
int BattleTask::ExecDeadDamage(CharaTask* attacker, CharaTask* target, const atn::Vector3 direction) {
    mAttackInfo.Clear();
    mAttackInfo.mAttacker = attacker;
    mAttackInfo.mTarget = target;
    mAttackInfo.mSkill = db::GetSkill(db::SKILL_ID_DEBUG_KILL);
    mAttackInfo.mKind = AttackInfo::KIND_EFFECT;
    mAttackInfo.mDirection = direction;
    mAttackInfo.mIsGuarded = 0;
    mAttackInfo.mIsDamagePopupShown = 0;
    mAttackInfo.mFlags |= AttackInfo::FLAG_FORCE;
    return ApplyHit(mAttackInfo);
}

// 0x800FDF14
// One hit: works out the flags, damages the target and shows what happened. Returns 0 if the target cannot be hit.
int BattleTask::ApplyHit(AttackInfo& info) {
    CharaTask* attacker = info.mAttacker;
    CharaTask* target = info.mTarget;
    const db::Skill* skill = info.mSkill;
    if (target == 0 || skill == 0) {
        return 0;
    }
    if (target->IsUntargetable() && (skill->mFlags & db::Skill::FLAG_HIT_NPC) != db::Skill::FLAG_HIT_NPC) {
        return 0;
    }
    if (!CanShootArea(attacker, target)) {
        return 0;
    }
    if (info.mKind == AttackInfo::KIND_ATTACK) {
        atn::Vector3 direction(0.0f, 0.0f, target->GetHide() ? 1.0f : -1.0f);
        direction.Transform(atn::RotMatrix('y', target->GetRotation().y));
        float dot = direction.Dot(info.mDirection);
        if (dot < (float)cos(atn::math::DegreeToRadian(120.0f))) {
            info.mFlags |= AttackInfo::FLAG_BACK;
        }
    }
    if (info.mKind == AttackInfo::KIND_BULLET && attacker != 0 && attacker->IsPlayer()) {
        const atn::Matrix3x4* head = target->GetModel()->GetNodeMatrix("head");
        if (head != 0 && target->IsBoss() != 1 && !IsNoHeadChara(target)) {
            float radius = target->GetCollisionHeight();
            radius *= 0.25f;
            if ((head->GetTranslation() - info.mHitPosition).GetSquareLength() < radius * radius) {
                info.mFlags |= AttackInfo::FLAG_HEAD_SHOT;
                info.mResultFlags |= AttackInfo::FLAG_HEAD_SHOT;
            }
        }
    }
    if (target->HasBufferedSkill(db::SKILL_ID_DIFFUSE_HOLY_CIRCLE, 0)) {
        info.mFlags |= AttackInfo::FLAG_PROTECTED;
        info.mResultFlags |= AttackInfo::FLAG_PROTECTED;
    }
    if (skill->mId >= db::SKILL_ID_GATHERING_CHAIN_SHOT_1 && skill->mId <= db::SKILL_ID_GATHERING_CHAIN_SHOT_3) {
        info.mFlags &= ~AttackInfo::FLAG_HEAD_SHOT;
        info.mResultFlags &= ~AttackInfo::FLAG_HEAD_SHOT;
    }
    if (AddHitSPs(info)) {
        info.mFlags |= AttackInfo::FLAG_WEAPON_SP;
        info.mResultFlags |= AttackInfo::FLAG_WEAPON_SP;
    }
    if (attacker != 0 && !attacker->IsSameSide(target, 1)) {
        if (attacker != 0 && target != 0 && attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_SNATCH) != 0) {
            int treasureId = target->GetParam() != 0 ? target->GetParam()->mTreasureId : 0;
            if (treasureId > 0) {
                HateStruct* hate = GetHateStruct(target);
                if (hate != 0 && !hate->mIsStolen) {
                    unsigned int flags = db::TreasureBoxParam::FLAG_ALWAYS | db::TreasureBoxParam::FLAG_NO_PRECIOUS |
                                         db::TreasureBoxParam::FLAG_NO_GROWTH;
                    if (target->IsBoss() == 1) {
                        flags |= db::TreasureBoxParam::FLAG_NO_WEAPON;
                    }
                    int index = CalcTreasureBoxPatternIndex(treasureId, flags);
                    if (index >= 0) {
                        int itemId = 0;
                        int num = 0;
                        int upgrade = 0;
                        Inventory::Order()->mDropDoping = 0;
                        if (Inventory::Order()->AddTreasureBoxItem(treasureId, 0, index, 0, 0, &itemId, &num,
                                                                   &upgrade)) {
                            const db::Item* item = db::GetItem(itemId > 0 ? itemId : -1);
                            if (itemId > 0 && num > 0 && item != 0) {
                                hate->mIsStolen = true;
                                AddWeaponSPLog(attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_SNATCH), attacker);
                                wchar_t text[256];
                                const db::CharaIdTable* data = attacker->GetCharaIdTable();
                                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_SKL_STEAL), data->mName,
                                              item->mName, num);
                                if (Config::instance_->mLogMessageMode > Config::LOG_MESSAGE_OFF &&
                                    LogMessageTask::instance_ != 0) {
                                    LogMessageTask::instance_->AddMessage(text, 0xFFFFCCFF, 0, 0);
                                }
                                atn::SE::Play(SE_NAME[21], 1.0f, 0, -1);
                                if (GameUI::instance_ != 0) {
                                    GameUI::instance_->StartItemGet(itemId, num, upgrade);
                                }
                                info.mFlags |= AttackInfo::FLAG_WEAPON_SP | AttackInfo::FLAG_STOLEN;
                                info.mResultFlags |= AttackInfo::FLAG_WEAPON_SP | AttackInfo::FLAG_STOLEN;
                            }
                        }
                        Inventory::Order()->mDropDoping = 1;
                    }
                }
            }
        }
        if (attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_BAT) != 0) {
            info.mForce *= 2.0f;
        }
    }
    if (attacker != 0 &&
        ((skill->mType == db::Skill::TYPE_ATTACK && info.mKind == AttackInfo::KIND_ATTACK) || IsWeaponSkill(skill))) {
        unsigned int flags = attacker->GetBufferedSkillFlags();
        if ((flags & CharaTask::SKILL_EFFECT_ATTRIBUTE_FIRE) == CharaTask::SKILL_EFFECT_ATTRIBUTE_FIRE) {
            info.mFlags |= AttackInfo::FLAG_ATTRIBUTE_FIRE;
        }
        if ((flags & CharaTask::SKILL_EFFECT_ATTRIBUTE_ICE) == CharaTask::SKILL_EFFECT_ATTRIBUTE_ICE) {
            info.mFlags |= AttackInfo::FLAG_ATTRIBUTE_ICE;
        }
        if ((flags & CharaTask::SKILL_EFFECT_ATTRIBUTE_HOLY) == CharaTask::SKILL_EFFECT_ATTRIBUTE_HOLY) {
            info.mFlags |= AttackInfo::FLAG_ATTRIBUTE_HOLY;
        }
        if ((flags & CharaTask::SKILL_EFFECT_ATTRIBUTE_FOREST) == CharaTask::SKILL_EFFECT_ATTRIBUTE_FOREST) {
            info.mFlags |= AttackInfo::FLAG_ATTRIBUTE_FOREST;
        }
        if ((flags & CharaTask::SKILL_EFFECT_STRONG_ATTRIBUTE) == CharaTask::SKILL_EFFECT_STRONG_ATTRIBUTE) {
            info.mFlags |= AttackInfo::FLAG_STRONG_ATTRIBUTE;
        }
        info.mResultFlags |= info.mFlags & (AttackInfo::FLAG_STRONG_ATTRIBUTE | AttackInfo::FLAG_ATTRIBUTE_FIRE |
                                            AttackInfo::FLAG_ATTRIBUTE_ICE | AttackInfo::FLAG_ATTRIBUTE_HOLY |
                                            AttackInfo::FLAG_ATTRIBUTE_FOREST);
    }
    if (attacker != 0 && (info.mIgnoreFlags & AttackInfo::FLAG_CRITICAL) != AttackInfo::FLAG_CRITICAL) {
        float rate = 0.0f;
        rate += attacker->mStatus.CalcBuffSPTotal(db::wp::SP_TYPE_CRITICAL, -1) / 100.0f;
        rate += attacker->mStatus.mBaseParam.mCriticalRate;
        if (RANDOM_RATE() < rate) {
            info.mFlags |= AttackInfo::FLAG_CRITICAL;
            info.mForce *= 1.5f;
        }
    }
    if (attacker != 0) {
        if (attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_STRIKE_WEAPON) != 0) {
            info.mFlags &= ~AttackInfo::FLAG_CRITICAL;
        }
        if (attacker->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            (attacker->GetCtrlModeSub() == CharaTask::CTRL_SUB_DASH_ATTACK ||
             attacker->GetCtrlModeSub() == CharaTask::CTRL_SUB_JUMP_ATTACK ||
             attacker->GetCtrlModeSub() == CharaTask::CTRL_SUB_WALL_SLASH)) {
            info.mFlags &= ~AttackInfo::FLAG_CRITICAL;
        }
    }
    if (skill->mId >= db::SKILL_ID_GATHERING_CHAIN_SHOT_1 && skill->mId <= db::SKILL_ID_GATHERING_CHAIN_SHOT_3) {
        info.mFlags &= ~AttackInfo::FLAG_CRITICAL;
        info.mResultFlags &= ~AttackInfo::FLAG_CRITICAL;
    }
    if (attacker != 0) {
        if ((info.mFlags & AttackInfo::FLAG_CRITICAL) != AttackInfo::FLAG_CRITICAL) {
            attacker->mStatus.RemoveWeaponSP(-1, db::wp::SP_COND_CRITICAL);
        } else {
            for (unsigned int i = 0; i < attacker->mStatus.mSPs.size(); i++) {
                const db::wp::SP& sp = attacker->mStatus.mSPs[i];
                if (sp.mCondition == db::wp::SP_COND_CRITICAL) {
                    AddWeaponSPLog(&sp, attacker);
                }
            }
        }
    }
    if ((skill->mFlags & db::Skill::FLAG_NO_DAMAGE_POPUP) == db::Skill::FLAG_NO_DAMAGE_POPUP) {
        info.mIsDamagePopupShown = 0;
    }
    if ((attacker != 0 && attacker->IsPlayer()) ||
        (target != 0 && target->IsPlayer())) {
        info.mFlags |= AttackInfo::FLAG_POPUP_ON_SCREEN;
    }
    if ((skill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
        info.mFlags |= AttackInfo::FLAG_POPUP_ON_SCREEN;
    }
    if (attacker != 0 && attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_PERFECT_GUARD) != 0) {
        info.mFlags |= AttackInfo::FLAG_NO_DAMAGE;
    }
    target->Damaged(info, 1);
    if (attacker != 0) {
        if (attacker->mStatus.GetWeaponSPNum(-1, db::wp::SP_COND_AT_DEFEAT) > 0) {
            if (!info.mResult.mDefeated) {
                attacker->mStatus.RemoveWeaponSP(-1, db::wp::SP_COND_AT_DEFEAT);
            }
            if (attacker->mStatus.GetWeaponSPNum(-1, db::wp::SP_COND_AT_DEFEAT) > 0) {
                info.mFlags |= AttackInfo::FLAG_WEAPON_SP;
                info.mResultFlags |= AttackInfo::FLAG_WEAPON_SP;
            }
        }
        if (attacker->mStatus.GetWeaponSPNum(db::wp::SP_TYPE_FURAFURA, -1) > 0) {
            if ((info.mResultFlags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED ||
                (info.mResultFlags & AttackInfo::FLAG_DIVING) == AttackInfo::FLAG_DIVING ||
                (info.mResultFlags & AttackInfo::FLAG_HIDDEN) == AttackInfo::FLAG_HIDDEN ||
                (info.mResultFlags & AttackInfo::FLAG_AVOIDED) == AttackInfo::FLAG_AVOIDED) {
                attacker->mStatus.RemoveWeaponSP(db::wp::SP_TYPE_FURAFURA, -1);
            }
            if (attacker->mStatus.GetWeaponSPNum(-1, -1) <= 0) {
                info.mFlags &= ~AttackInfo::FLAG_WEAPON_SP;
                info.mResultFlags &= ~AttackInfo::FLAG_WEAPON_SP;
            }
        }
        if (attacker->mStatus.GetWeaponSPNum(db::wp::SP_TYPE_HP_REC, -1) > 0) {
            if (info.mResult.mDefeated) {
                attacker->mStatus.RemoveWeaponSP(db::wp::SP_TYPE_HP_REC, -1);
            }
            if (attacker->mStatus.GetWeaponSPNum(-1, -1) <= 0) {
                info.mFlags &= ~AttackInfo::FLAG_WEAPON_SP;
                info.mResultFlags &= ~AttackInfo::FLAG_WEAPON_SP;
            }
        }
        if (info.mResult.mKind != Battle::ApplyResult::KIND_HIT ||
            (info.mResultFlags & AttackInfo::FLAG_NO_DAMAGE) == AttackInfo::FLAG_NO_DAMAGE) {
            attacker->mStatus.mSPs.clear();
            info.mFlags &= ~AttackInfo::FLAG_WEAPON_SP;
            info.mResultFlags &= ~AttackInfo::FLAG_WEAPON_SP;
        }
    }
    if (attacker != 0 && (skill->mFlags & db::Skill::FLAG_DRAIN) != 0) {
        Battle::ApplyResult result;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        result.mAmount = -(int)(info.mResult.mAmount * 0.5f);
        attacker->mStatus.ApplyDamage(result.mAmount, 0, 0);
        if (info.mIsPopupShown != 0) {
            atn::Vector3 position;
            if (attacker->GetDamageSphere(info.mDamageSphereNo) != 0) {
                position = attacker->GetDamageSphere(info.mDamageSphereNo)->mPosition;
            } else {
                position = attacker->GetPosition();
            }
            position += atn::Vector3(0.0f, 15.0f, 0.0f);
            PopupDamage(result, position, attacker, attacker, 0, 0);
        }
    }
    if (attacker != 0 && attacker->GetAttractHate() && info.mResult.mAmount > 0 &&
        Config::instance_->GetPlayerConfig().mHateAbsorbHpRate > 0.0f) {
        Battle::ApplyResult result;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        result.mAmount = -(int)(info.mResult.mAmount * Config::instance_->GetPlayerConfig().mHateAbsorbHpRate);
        attacker->mStatus.ApplyDamage(result.mAmount, 0, 0);
        if (Config::instance_->GetUI().mShowPlayerUI != 0 && info.mIsPopupShown != 0) {
            if (result.mAmount != mHpUpAmount) {
                mHpUpTask->SetTimer(0.0f);
                mHpUpAmount = result.mAmount;
            }
            wchar_t text[8];
            atn::swprintf(text, L"%d", -result.mAmount);
            mHpUpTask->GetVars().SetVariableString("hpUpNum", text);
            mHpUpTask->GetVars().SetVariableString("hpUpSubNum", text);
            mHpUpTask->GetVars().SetVariableFloat("hpRate",
                                                    attacker->mStatus.mHP / attacker->mStatus.mBaseParam.mMaxHP);
            mHpUpTask->Melt();
        }
    }
    if (attacker != 0 && attacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_HP_REC) != 0 &&
        !target->mStatus.CheckCondition(CharaStatus::COND_DEAD)) {
        Battle::ApplyResult result;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        int value = attacker->mStatus.CalcWeaponSPTotal(db::wp::SP_TYPE_HP_REC, -1);
        float rate = value > 0 ? value / 100.0f : 2.0f;
        result.mAmount -= (int)(info.mResult.mAmount * rate);
        target->mStatus.ApplyDamage(result.mAmount, 0, 0);
        atn::Vector3 position;
        if (target->GetDamageSphere(info.mDamageSphereNo) != 0) {
            position = target->GetDamageSphere(info.mDamageSphereNo)->mPosition;
        } else {
            position = target->GetPosition();
        }
        position += atn::Vector3(0.0f, 10.0f, 0.0f);
        PopupDamage(result, position, target, target, 0, 0);
    }
    if (attacker != 0) {
        CharaStatus& status = *attacker->GetStatus();
        atn::static_vector<CharaTask*, 16> charas;
        int amount = 0;
        int count = 0;
        if (status.FindWeaponSP(db::wp::SP_TYPE_HPDR) != 0) {
            int percent = status.CalcWeaponSPTotal(db::wp::SP_TYPE_HPDR, -1);
            amount = (int)(info.mResult.mAmount * (percent / 100.0f));
            charas.push_back(attacker);
        } else if (status.FindWeaponSP(db::wp::SP_TYPE_P_HPDR) != 0) {
            int percent = status.CalcWeaponSPTotal(db::wp::SP_TYPE_P_HPDR, -1);
            amount = (int)(info.mResult.mAmount * (percent / 100.0f));
            for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                if (player->IsLiving() && !player->IsUntargetable()) {
                    charas.push_back(player);
                }
            }
        } else if (status.FindWeaponSP(db::wp::SP_TYPE_LIFEDRAIN) != 0) {
            status.FindWeaponSP(db::wp::SP_TYPE_LIFEDRAIN);  // the result is not used
            count = 1;
            charas.push_back(attacker);
        } else if (status.FindWeaponSP(db::wp::SP_TYPE_HP_REC_RATE) != 0) {
            amount = (int)(status.mBaseParam.mMaxHP *
                           status.CalcWeaponSPTotal(db::wp::SP_TYPE_HP_REC_RATE, -1) / 100.0f);
            charas.push_back(attacker);
        }
        if (charas.size() != 0) {
            if (amount > 0) {
                Battle::ApplyResult result;
                result.mKind = Battle::ApplyResult::KIND_HIT;
                result.mAmount = -amount;
                for (unsigned int i = 0; i < charas.size(); i++) {
                    CharaTask* chara = charas[i];
                    chara->mStatus.ApplyDamage(result.mAmount, 0, 0);
                    if (info.mIsPopupShown != 0) {
                        atn::Vector3 position;
                        if (chara->GetDamageSphere(info.mDamageSphereNo) != 0) {
                            position = chara->GetDamageSphere(info.mDamageSphereNo)->mPosition;
                        } else {
                            position = chara->GetPosition();
                        }
                        position += atn::Vector3(0.0f, 10.0f, 0.0f);
                        PopupDamage(result, position, chara, chara, 0, 0);
                    }
                }
            }
            if (count > 0) {
                for (unsigned int i = 0; i < charas.size(); i++) {
                    CharaTask* chara = charas[i];
                    chara->mStatus.mLife =
                        MIN(MAX(chara->mStatus.mLife + count, 0), chara->mStatus.mBaseParam.mMaxLife);
                }
            }
        }
    }
    if (info.mIsDamagePopupShown != 0 && info.mIsPopupShown != 0) {
        atn::Vector3 position;
        if (target->GetDamageSphere(info.mDamageSphereNo) != 0) {
            position = target->GetDamageSphere(info.mDamageSphereNo)->mPosition;
        } else {
            position = target->GetPosition();
        }
        position += atn::Vector3(0.0f, 15.0f, 0.0f);
        PopupDamage(info.mResult, position, attacker, target, info.mResultFlags, 0);
    }
    PlayAttackHitEff(info);
    PlayAttackHitSe(info);
    if (MP::Manager2::instance_ != 0) {
        mAttackInfo.mIsHateAdded = 0;
    }
    if (mAttackInfo.mIsHateAdded != 0) {
        int hate = 0;
        if (info.mKind == AttackInfo::KIND_ATTACK) {
            hate = 100;
            if (attacker != 0 && attacker->IsPlayer() && attacker->GetMainArms() != 0 &&
                attacker->GetMainArms()->GetCategory() != ArmsParam::CATEGORY_CROSSBOW) {
                hate = 200;
            }
            if ((mAttackInfo.mResultFlags & AttackInfo::FLAG_BACK) == AttackInfo::FLAG_BACK) {
                hate *= 2;
            }
            if (attacker != 0 && attacker->GetAttractHate()) {
                if (!target->mStatus.CheckCondition(CharaStatus::COND_HATE)) {
                    target->SetAttractState(1);
                    attacker->mStatus.AddExplosion(Config::instance_->mAttractHate.mExplsnAddHateAtt);
                }
                HateStruct* hateStruct = GetHateStruct(target);
                if (hateStruct != 0) {
                    hateStruct->mAttractHateTime = GameTask::instance_ != 0 ? GameTask::instance_->GetPlayTime() : 0;
                }
            }
        } else if (info.mKind == AttackInfo::KIND_EXPLOSION) {
            if (attacker->IsPlayer()) {
                hate = 20;
            } else {
                hate = 100;
            }
        } else if (info.mKind == AttackInfo::KIND_BULLET) {
            hate = 10;
            if (attacker != 0 && attacker->GetAttractHate() &&
                !target->mStatus.CheckCondition(CharaStatus::COND_HATE)) {
                target->SetAttractState(1);
                attacker->mStatus.AddExplosion(Config::instance_->mAttractHate.mExplsnAddHateAtt);
            }
        }
        AddHate(target, attacker, hate, -1);
        RemoveDamageHate(attacker, target, 0);
        if (attacker != 0 && attacker->GetAttractHate()) {
            ClearIgnoreLongRate(target, attacker);
        }
    }
    if (attacker != 0 && !attacker->IsSameSide(target, 1)) {
        if (info.mResult.mDefeated) {
            target->mLastAttacker = attacker;
            if (attacker->IsFriend()) {
                GameUI::instance_->PlayOneshotIcon(GameUI::OneshotParam::TYPE_DEFEAT, attacker);
                GameVoice::instance_->PlayBattleVoice(attacker, db::VoiceTable::VOICE_ENEMY_DEFEATED_1, 15, 1.0f,
                                                      10.0f);
            }
            for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                 gimmick = gimmick->GetNext()) {
                if (gimmick->GetKind() == GimmickCommon::KIND_TODOME_COUNT_UP) {
                    gmk::ScriptParam param(3);
                    param.mChara = attacker;
                    gimmick->ScriptTrigger(&param);
                }
            }
        }
        if (info.mKind == AttackInfo::KIND_ATTACK || info.mKind == AttackInfo::KIND_EXPLOSION) {
            target->mStatus.AddExplosion(Config::instance_->mAttractHate.mExplsnAddDamage);
        } else {
            target->mStatus.AddExplosion(0.5f * Config::instance_->mAttractHate.mExplsnAddDamage);
        }
        if (GameTask::instance_ != 0 && GameTask::instance_->IsEnableTension()) {
            float rate = 1.0f;
            float tension = 0.0f;
            if (attacker->IsPlayer()) {
                if (attacker->GetAttractHate()) {
                    for (int i = 0; i < mCharaNum; i++) {
                        HateStruct& hate = mHate[i];
                        if (hate.mChara != 0 && hate.mChara->IsLiving() && !hate.mChara->IsSameSide(attacker, 1) &&
                            hate.mChara->GetAIData()->mTarget == attacker) {
                            rate += 0.25f;
                        }
                    }
                    rate = MIN(2.0f, rate);
                }
            } else if (attacker->IsFriend()) {
                PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
                if (player != 0 && player->GetAttractHate()) {
                    rate = 1.5f;
                }
            }
            if (info.mKind >= AttackInfo::KIND_ATTACK && info.mKind <= AttackInfo::KIND_BULLET) {
                tension += mTensionAttack;
            } else {
                tension += mTensionMagicAttack;
            }
            if (info.mResult.mDefeated) {
                tension += mTensionDefeat;
            }
            if (target->IsBoss() == 1) {
                tension += mTensionBoss;
            }
            attacker->mStatus.AddTension(tension * rate);
            target->mStatus.AddTension(mTensionDamage);
            if ((target->IsPlayer() || target->IsFriend()) &&
                info.mResult.mDefeated) {
                int targetType = db::GetPlayerTypeFromCharaId(target->GetCharaId());
                for (PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
                     player != 0; player = player->GetNext()) {
                    float value = 0.0f;
                    int type = db::GetPlayerTypeFromCharaId(player->GetCharaId());
                    switch (type) {
                    case db::PLAYER_TYPE_ELZA:
                        if (targetType == db::PLAYER_TYPE_KANAN || targetType == db::PLAYER_TYPE_AL ||
                            targetType == db::PLAYER_TYPE_KANAN_TORN_DRESS) {
                            value = 0.3f;
                        } else if (targetType != type) {
                            value = 0.1f;
                        }
                        break;
                    case db::PLAYER_TYPE_KANAN:
                    case db::PLAYER_TYPE_AL:
                    case db::PLAYER_TYPE_KANAN_TORN_DRESS:
                        if (targetType == db::PLAYER_TYPE_ELZA) {
                            value = 0.3f;
                        } else if (targetType != type) {
                            value = 0.1f;
                        }
                        break;
                    case db::PLAYER_TYPE_QUARK:
                        if (targetType == db::PLAYER_TYPE_ELZA) {
                            value = 0.25f;
                        } else if (targetType != type) {
                            value = 0.1f;
                        }
                        break;
                    case db::PLAYER_TYPE_YURIS:
                        if (targetType != type) {
                            value = 0.1f;
                        }
                        break;
                    case db::PLAYER_TYPE_JACKAL:
                        if (targetType == db::PLAYER_TYPE_KANAN || targetType == db::PLAYER_TYPE_AL ||
                            targetType == db::PLAYER_TYPE_KANAN_TORN_DRESS || targetType == db::PLAYER_TYPE_MANAMIA) {
                            value = 0.2f;
                        } else if (targetType == db::PLAYER_TYPE_SEIREN) {
                            value = 0.3f;
                        } else if (targetType != type) {
                            value = 0.1f;
                        }
                        break;
                    case db::PLAYER_TYPE_SEIREN:
                        if (targetType == db::PLAYER_TYPE_JACKAL) {
                            value = 0.3f;
                        } else if (targetType != type) {
                            value = 0.1f;
                        }
                        break;
                    case db::PLAYER_TYPE_MANAMIA:
                        if (targetType != type) {
                            value = 0.15f;
                        }
                        break;
                    }
                    player->mStatus.AddTension(value);
                }
            }
        }
    }
    if (ArenaTask::instance_ != 0 && info.mResult.mDefeated) {
        ArenaTask::instance_->NotifyDefeat(1, attacker, target);
    }
    if (attacker != 0 && attacker->IsPlayer()) {
        if (info.mResult.mDefeated) {
            AddFriendMorale(mMoraleDefeat * (attacker->GetAttractHate() ? mMoraleHateUpBoost : 1.0f));
        }
    } else if (target != 0 && target->IsPlayer()) {
        AddFriendMorale(mMoraleDamage * (target->GetAttractHate() ? mMoraleHateUpBoost : 1.0f));
    }
    if (attacker != 0 && !info.mResult.mDefeated && info.mKind == AttackInfo::KIND_ATTACK &&
        target->GetParam()->CheckParamFlag(CharaParamBase::FLAG_POISON_ATTACKER)) {
        attacker->mStatus.SetConditionChange(CharaStatus::COND_WEAK_POISON, 0, 0, 0, 0, 0, 1);
    }
    if (MP::Manager2::instance_ != 0 && attacker != 0 && attacker->GetMainArms() != 0 &&
        info.mKind == AttackInfo::KIND_ATTACK && attacker->GetMainArms()->mIsUseLimited != 0) {
        attacker->GetMainArms()->mUseNum = MAX(attacker->GetMainArms()->mUseNum - 1, 0);
    }
    return 1;
}

// 0x800FFE68
CharaTask* BattleTask::FindTargetInDirection(const CharaTask* chara, const atn::Vector3& rotation, int includeNpc,
                                             int preferAttackers, float length, float theta) {
    if (chara == 0) {
        return 0;
    }
    const CharaTask* target;
    float limit = cos(0.5f * theta);
    float nearest = 1e16f;
    CharaTask* result = 0;
    bool isRangeHalved = chara->HasBufferedSkill(0, db::Skill::FLAG_USE_TENSION | db::Skill::FLAG_REFLECT_SHOTS);
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrix('y', rotation.y));
    atn::Vector3 position = chara->GetPosition();
    position.y += chara->GetCollisionRadius();
    if (chara->IsSwallowed()) {
        position -= atn::Vector3(0.0f, 24.0f, -2.0f);
    }
    for (unsigned int i = 0; i < mTargets.size(); i++) {
        if (includeNpc == 0 && mTargets[i]->IsNpc()) {
            continue;
        }
        if (!CanShootArea(chara, mTargets[i])) {
            continue;
        }
        if (preferAttackers != 0 && mTargets[i]->mNoDirectionTarget) {
            continue;
        }
        if (GameTask::instance_->GetCurrentMap() != 0) {
            int type = GameTask::instance_->GetCurrentMap()->GetMapType();
            int id = GameTask::instance_->GetCurrentMap()->GetMapId();
            int subId = GameTask::instance_->GetCurrentMap()->GetMapSubId();
            if (type == MapTask::MAP_TYPE_DUNGEON && id == db::DUNGEON_SHIPWRECK && subId == 2 &&
                atn::Abs(chara->GetPosition().y - mTargets[i]->GetPosition().y) > 25.0f) {
                continue;
            }
            if (type == MapTask::MAP_TYPE_DUNGEON && id == db::DUNGEON_BANDIT_STOREHOUSE && subId == 2 &&
                mTargets[i]->GetCharaIdTable()->mSpecialType == SpecialEnemyBase::TYPE_EM309 &&
                atn::Abs(chara->GetPosition().y - mTargets[i]->GetPosition().y) > 18.0f) {
                continue;
            }
        }
        float range = length;
        target = mTargets[i];
        if (isRangeHalved && target->IsBoss() != 1) {
            range *= 0.5f;
        }
        for (unsigned int j = 0; j < target->GetDamageSpheres().size(); j++) {
            if ((target->GetDamageSpheres()[j].mFlags & CharaTask::DamageSphere::FLAG_NO_TARGET) ==
                CharaTask::DamageSphere::FLAG_NO_TARGET) {
                continue;
            }
            atn::Vector3 diff = target->GetDamageSpheres()[j].mPosition - position;
            float distance = diff.GetLength();
            if (0.0f == distance) {
                nearest = distance;
                result = mTargets[i];
                continue;
            }
            distance -= target->GetDamageSpheres()[j].mRadius;
            if (preferAttackers != 0 && !mTargets[i]->IsNpc() && mTargets[i]->GetAIData()->mTarget == chara &&
                static_cast<BattleCharaTask*>(mTargets[i])->IsAboutToAttack()) {
                distance *= 0.001f;
            }
            diff.Normalize();
            float dot = diff.Dot(direction);
            if (dot > limit && distance < range) {
                distance += distance * (1.0f - dot);
                if (distance < nearest) {
                    nearest = distance;
                    result = mTargets[i];
                }
            }
        }
    }
    return result;
}

// 0x801002DC
CharaTask* BattleTask::FindAimTarget(const CharaTask* chara, const atn::Vector3& position,
                                     const atn::Vector3& direction, int includeNpc, float length, float theta) {
    if (chara == 0) {
        return 0;
    }
    float limit = cos(0.5f * theta);
    float nearest = 1e16f;
    CharaTask* result = 0;
    for (unsigned int i = 0; i < mTargets.size(); i++) {
        if (includeNpc == 0 && mTargets[i]->IsNpc()) {
            continue;
        }
        const CharaTask* target = mTargets[i];
        atn::Vector3 center = (target->mColliCapsule.GetStart() + target->mColliCapsule.GetEnd()) * 0.5f;
        atn::Vector3 diff = center - position;
        float distance = diff.GetLength();
        if (distance < 10.0f || distance > length) {
            continue;
        }
        distance -= mTargets[i]->GetCollisionRadius();
        diff.Normalize();
        float dot = direction.Dot(diff);
        if (dot > limit) {
            distance += 3000.0f * (1.0f - dot * dot * dot * dot);
            if (distance < nearest) {
                nearest = distance;
                result = mTargets[i];
            }
        }
    }
    return result;
}

// 0x801004FC
bool BattleTask::FindLockOnPoint(LockOnPoint& point, const CharaTask* chara, const atn::Vector3& rotation, float length,
                                 float theta) {
    CharaTask* target = FindTargetInDirection(chara, rotation, 0, 0, 2.0f * length, 2.0f * (float)M_PI);
    if (target == 0) {
        return false;
    }
    int index = -1;
    float nearest = 2.0f * length;
    atn::Vector3 position = chara->GetPosition();
    position.y += chara->GetCollisionRadius();
    if (chara->IsSwallowed()) {
        position.y -= 24.0f;
    }
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrix('y', rotation.y));
    for (unsigned int i = 0; i < target->GetDamageSpheres().size(); i++) {
        if ((target->GetDamageSpheres()[i].mFlags & CharaTask::DamageSphere::FLAG_NO_TARGET) ==
            CharaTask::DamageSphere::FLAG_NO_TARGET) {
            continue;
        }
        atn::Vector3 diff = target->GetDamageSpheres()[i].mPosition - position;
        bool isNear;
        float distance;
        if (MP::IsVersusBattle()) {
            distance = atn::Vector3(diff.x, 0.0f, diff.z).GetLength();
            distance -= target->mDamageSpheres[i].mRadius;
            float height = atn::Abs(diff.y) - chara->mStatus.mBaseParam.mRange;
            isNear = false;
            if (distance < length && height < 0.0f) {
                isNear = true;
            }
        } else {
            distance = atn::Vector3(diff.x, MAX(0.0f, atn::Abs(diff.y) - length), diff.z).GetLength();
            distance -= target->GetDamageSpheres()[i].mRadius;
            isNear = distance < length;
        }
        if (isNear) {
            if (atn::Abs(diff.GetSquareLength()) < FLT_EPSILON) {
                diff.Set(0.0f, 0.0f, 0.1f);
            }
            diff.Normalize();
            if (!chara->IsSwallowed()) {
                float limit = cosf(theta);
                if (!(diff.Dot(direction) > limit)) {
                    continue;
                }
            }
            if (distance < nearest) {
                nearest = distance;
                index = i;
            }
        }
    }
    if (index < 0) {
        return false;
    }
    if (MP::Manager2::instance_ != 0 && MP::Manager2::instance_->mState.GetState() != MP::STATE_PLAY) {
        return false;
    }
    point.mChara = target;
    point.mIndex = index;
    point.mPosition = target->GetDamageSpheres()[index].mPosition;
    return true;
}

// 0x8010089C
bool BattleTask::FindSlashLockOnPoint(LockOnPoint& point, const CharaTask* chara, const atn::Vector3& rotation,
                                      float length, float theta) {
    atn::static_vector<CharaTask*, 4>& targets = GameUI::instance_->mSlashTargets;
    float limit;
    float nearest = 2.0f * length;
    int index = -1;
    limit = cos(0.5f * theta);
    CharaTask* result = 0;
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrix('y', rotation.y));
    atn::Vector3 position = chara->GetPosition();
    position.y += chara->GetCollisionRadius();
    for (unsigned int i = 0; i < targets.size(); i++) {
        const atn::SimpleVector<CharaTask::DamageSphere>& spheres = targets[i]->GetDamageSpheres();
        for (unsigned int j = 0; j < spheres.size(); j++) {
            atn::Vector3 diff = spheres[j].mPosition - position;
            float distance = diff.GetLength();
            if (0.0f == distance || diff.x * diff.x + diff.z * diff.z < 0.00001f) {
                nearest = distance;
                result = targets[i];
                index = j;
                continue;
            }
            distance -= spheres[j].mRadius;
            diff.y = 0.0f;
            diff.Normalize();
            float dot = diff.Dot(direction);
            atn::Vector3 front(0.0f, 0.0f, 1.0f);
            front.Transform(atn::RotMatrix('y', chara->GetRotation().y));
            distance += 16.0f * (1.0f - direction.Dot(front));
            if (dot > limit && distance < length) {
                distance += distance * (1.0f - dot);
                if (distance < nearest) {
                    nearest = distance;
                    result = targets[i];
                    index = j;
                }
            }
        }
    }
    if (result == 0) {
        return false;
    }
    point.mChara = result;
    point.mIndex = index;
    point.mPosition = result->GetDamageSpheres()[index].mPosition;
    return true;
}

// 0x80100BB8
int BattleTask::FindOtherLockOnPoint(LockOnPoint& point, const CharaTask* chara, const atn::Vector3& rotation,
                                     float length, float theta) {
    return 0;
}

// 0x80100BC0
void BattleTask::OnChangeDrawHateArrow(void* listener, void* value) {
    ((BattleTask*)listener)->UpdateHateLines(0);
    atn::EffectManager::instance_->StepKind(5);
}

// 0x80100BF0
void BattleTask::InitMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("Battle");
    folder->AddInt("DrawHateArrow", &mDrawHateArrow, 0, 3, 1, OnChangeDrawHateArrow, this);
    folder->AddBool("DrawHateNumber", &mDrawHateNumber, 0, 0);
    folder->AddFloat("ReticleBlur", &mReticleBlur, 1.0f, 300.0f, 1.0f, 0, 0);
    folder->AddFloat("ReticleCenterLerp", &mReticleCenterLerp, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddFloat("ReticleCenterOfs", &mReticleCenterOfs, 0.0f, 300.0f, 1.0f, 0, 0);
    atn::MindowsFolder* morale = folder->AddFolder("Morale");
    morale->AddBool("DebugMode", &mMoraleDebugMode, 0, 0);
    morale->AddFloat("Max", &mMoraleMax, 1.0f, 300.0f, 1.0f, 0, 0);
    morale->AddFloat("DownSpeed", &mMoraleDownSpeed, -100.0f, 100.0f, 0.01f, 0, 0);
    morale->AddFloat("SwordAttack", &mMoraleSwordAttack, -100.0f, 100.0f, 1.0f, 0, 0);
    morale->AddFloat("CrossbowAttack", &mMoraleCrossbowAttack, -100.0f, 100.0f, 1.0f, 0, 0);
    morale->AddFloat("MagicAttack", &mMoraleMagicAttack, -100.0f, 100.0f, 1.0f, 0, 0);
    morale->AddFloat("Defeat", &mMoraleDefeat, -100.0f, 100.0f, 1.0f, 0, 0);
    morale->AddFloat("Damage", &mMoraleDamage, -100.0f, 100.0f, 1.0f, 0, 0);
    morale->AddFloat("Replay", &mMoraleReplay, -100.0f, 100.0f, 1.0f, 0, 0);
    morale->AddFloat("AttractHate", &mMoraleAttractHate, -100.0f, 100.0f, 1.0f, 0, 0);
    morale->AddFloat("WaitMin", &mMoraleWaitMin, -1000.0f, 1000.0f, 1.0f, 0, 0);
    morale->AddFloat("WaitMax", &mMoraleWaitMax, -1000.0f, 1000.0f, 1.0f, 0, 0);
    morale->AddFloat("HateUpBoost", &mMoraleHateUpBoost, -1000.0f, 1000.0f, 1.0f, 0, 0);
    morale->AddFloat("HateDownBoost", &mMoraleHateDownBoost, -1000.0f, 1000.0f, 1.0f, 0, 0);
    morale->AddFloat("EnemyRatio", &mMoraleEnemyRatio, -1000.0f, 1000.0f, 1.0f, 0, 0);
    atn::MindowsFolder* tension = folder->AddFolder("Tension");
    tension->AddFloat("Attack", &mTensionAttack, -1.0f, 1.0f, 0.01f, 0, 0);
    tension->AddFloat("MagicAttack", &mTensionMagicAttack, -1.0f, 1.0f, 0.01f, 0, 0);
    tension->AddFloat("Defeat", &mTensionDefeat, -1.0f, 1.0f, 0.01f, 0, 0);
    tension->AddFloat("Damage", &mTensionDamage, -1.0f, 1.0f, 0.01f, 0, 0);
    tension->AddFloat("Boss", &mTensionBoss, -1.0f, 1.0f, 0.01f, 0, 0);
    folder->AddBool("DrawAttackLog", &mDrawAttackLog, 0, 0);
    folder->AddBool("DrawPick", &mDrawPick, 0, 0);
}

// 0x801010A0
Bullet* BattleTask::GetFreeBullet() {
    for (int i = 0; i < BULLET_MAX; i++) {
        if (!mBullet[i].IsUsed()) {
            return &mBullet[i];
        }
    }
    return 0;
}

// 0x801010E8
HomingBullet* BattleTask::GetFreeHomingBullet() {
    for (int i = 0; i < HOMING_BULLET_MAX; i++) {
        if (!mHomingBullet[i].IsUsed()) {
            return &mHomingBullet[i];
        }
    }
    return 0;
}

// 0x80101138
void BattleTask::MoveBullets() {
    for (unsigned int i = 0; i < BULLET_MAX; i++) {
        if (mBullet[i].IsUsed()) {
            mBullet[i].Move(0);
        }
    }
}

// Inlined in BattleTask::ClearBattle; the name is descriptive. It does not stand in front of it: boost::array<HateLine,
// 72>::operator[] (0x800F8538) comes behind 0x800F72F4 in the game.
inline void BattleTask::ClearCharaData() {
    for (int i = 0; i < CHARA_MAX; i++) {
        mHate[i].Clear();
        memset(&mHelpData[i], 0, sizeof(mHelpData[i]));
        HateLine& line = mHateLine[i];
        line.mGrowTime = 0;
        line.mFlags = 0;
        line.mType = 0;
    }
    mCharaNum = 0;
    fn_80371664();
    mSurroundMarks.clear();
    for (int i = 0; i < 8; i++) {
        mBetoModel[i].mChara = 0;
        mBetoModel[i].mUsed = 0;
    }
}

// 0x801011B8
void BattleTask::ClearBullets() {
    for (unsigned int i = 0; i < BULLET_MAX; i++) {
        if (mBullet[i].IsUsed()) {
            mBullet[i].End(0, 1);
        }
    }
    for (unsigned int i = 0; i < HOMING_BULLET_MAX; i++) {
        if (mHomingBullet[i].IsUsed()) {
            mHomingBullet[i].End(0, 1);
        }
    }
}

// 0x8010129C
void BattleTask::FreeBullets() {
    for (unsigned int i = 0; i < BULLET_MAX; i++) {
        mBullet[i].ClearUsed();
    }
    for (unsigned int i = 0; i < HOMING_BULLET_MAX; i++) {
        mHomingBullet[i].ClearUsed();
    }
}

// 0x80101340
int BattleTask::CountHitBullets(const CharaTask* chara) {
    int num = 0;
    for (int i = 0; i < BULLET_MAX; i++) {
        if (mBullet[i].IsUsed() && mBullet[i].IsHit() && mBullet[i].GetHitChara() == chara) {
            num++;
        }
    }
    return num;
}

// 0x80101434
void BattleTask::PlayHitEfp(const atn::Vector3& position, const atn::Vector3& rotation, int type, int size) {
    if (type <= 0 || size < 0) {
        return;
    }
    bool isSmall = size == 0 || size == 1 || size == 2;
    atn::eff::nbEffGroup(this, 0);
    if (isSmall) {
        atn::EffectManager::instance_->mDirector.mFadeNear = 1;
    }
    atn::EffectManager::instance_->PlayEx(&mHitEff[type - 1][size], -1, 0, 0, &position, &rotation, 1.0f, 0, 0, -1, 1);
    if (isSmall) {
        atn::EffectManager::instance_->mDirector.mFadeNear = 0;
    }
}

// 0x80101524
void BattleTask::PlayConditionEffect(const atn::Vector3& position, const atn::Vector3& rotation, unsigned int condition,
                                     unsigned int oldCondition, const CharaTask* chara) {
    if (oldCondition & CharaStatus::COND_DEAD) {
        return;
    }
    unsigned int changed = condition ^ oldCondition;
    unsigned int ended = oldCondition & changed;
    unsigned int started = condition & changed;
    ended &= ~(CharaStatus::COND_DEAD | CharaStatus::COND_HATE | CharaStatus::COND_INVINCIBLE |
               CharaStatus::COND_FRIENDLY_FIRE);
    started &= ~(CharaStatus::COND_DEAD | CharaStatus::COND_HATE | CharaStatus::COND_INVINCIBLE |
                 CharaStatus::COND_FRIENDLY_FIRE);
    if (ended != 0 || started != 0) {
        if (ended & CharaStatus::COND_POISON) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEx(&mConditionEndEff[0], -1, 0, 0, &position, &rotation, 1.0f, 0, 0, -1,
                                                  1);
        }
        if (ended & CharaStatus::COND_WEAK_POISON) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEx(&mConditionEndEff[1], -1, 0, 0, &position, &rotation, 1.0f, 0, 0, -1,
                                                  1);
        }
        if (ended & CharaStatus::COND_STONE) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEx(&mConditionEndEff[2], -1, 0, 0, &position, &rotation, 1.0f, 0, 0, -1,
                                                  1);
        }
        if ((ended & (CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP)) && chara != 0) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp((ended & CharaStatus::COND_GUARD_BREAK)
                                                   ? mGuardBreakEndEfp : mConditionEndEfp, chara->GetModel(), 1.0f);
        }
        ended &= ~(CharaStatus::COND_DEAD | CharaStatus::COND_HATE | CharaStatus::COND_INVINCIBLE |
                   CharaStatus::COND_FRIENDLY_FIRE | CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP);
        started &= ~(CharaStatus::COND_DEAD | CharaStatus::COND_HATE | CharaStatus::COND_INVINCIBLE |
                     CharaStatus::COND_FRIENDLY_FIRE | CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP);
        if (ended & CharaStatus::COND_POISON) {
            atn::SE::Play("SE_BTCOM_113", position, 1.0f, 0, -1);
        } else if (ended & CharaStatus::COND_WEAK_POISON) {
            atn::SE::Play("SE_BTCOM_086", position, 1.0f, 0, -1);
        } else if (ended & CharaStatus::COND_BETOBETO) {
            atn::SE::Play("SE_BTCOM_111", position, 1.0f, 0, -1);
        } else if (ended != 0) {
            atn::SE::Play("SE_BTCOM_073", position, 1.0f, 0, -1);
        }
        if (started & (CharaStatus::COND_POISON | CharaStatus::COND_WEAK_POISON)) {
            atn::SE::Play("SE_BTCOM_087", position, 1.0f, 0, -1);
        } else if (started & CharaStatus::COND_STONE) {
            atn::SE::Play("SE_BTCOM_072", position, 1.0f, 0, -1);
        } else if (started != 0) {
            atn::SE::Play("SE_BTCOM_074", position, 1.0f, 0, -1);
        }
    }
}

// 0x801018E4
void BattleTask::PlayAttackHitEff(const AttackInfo& info) {
    CharaTask* attacker = info.mAttacker;
    CharaTask* target = info.mTarget;
    bool enable = false;
    if (info.mKind == AttackInfo::KIND_ATTACK) {
        enable = true;
    } else if (info.mKind == AttackInfo::KIND_EXPLOSION && info.mSkill != 0 &&
               (info.mSkill->mFlags & db::Skill::FLAG_EXPLOSION_HIT_EFFECT) == db::Skill::FLAG_EXPLOSION_HIT_EFFECT) {
        enable = true;
    }
    if (!enable) {
        return;
    }
    atn::Vector3 rotation = atn::GetRotationFromDirection(info.mDirection);
    if (target != 0 && target->IsDead()) {
        int no = attacker != 0 ? attacker->GetHitEffectNo() : 0;
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEx(&mCriticalHitEff[no], -1, 0, 0, &info.mHitPosition, &rotation, 1.0f, 0, 0,
                                              -1, 1);
        return;
    }
    switch (info.mEffectKind) {
    case AttackInfo::EFFECT_KIND_AVOIDED:
        break;
    case AttackInfo::EFFECT_KIND_GUARDED:
        if (info.mHitEffectType > 0) {
            int type = info.mHitEffectType;
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEx(&mHitEff[type - 1][5], -1, 0, 0, &info.mHitPosition, &rotation, 1.0f,
                                                  0, 0, -1, 1);
        }
        break;
    default: {
        int critical = (info.mFlags & AttackInfo::FLAG_CRITICAL) == AttackInfo::FLAG_CRITICAL;
        int no = attacker != 0 ? attacker->GetHitEffectNo() : 0;
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEx(critical ? &mCriticalHitEff[no] : &mWeaponHitEff[no], -1, 0, 0,
                                              &info.mHitPosition, &rotation, 1.0f, 0, 0, -1, 1);
        break;
    }
    }
}

// Hit sound of a weapon without its own; some weapons keep the pitch. Inlined, the name is descriptive.
inline void SetHitSe(int weapon, int& no, float& pitch) {
    switch (weapon % 1000) {
    case 595:
        no = 5;
        break;
    case 597:
        no = 10;
        break;
    case 599:
        no = 6;
        break;
    case 600:
        no = 9;
        break;
    case 601:
        no = 13;
        break;
    case 602:
        no = 12;
        break;
    case 603:
        no = 11;
        break;
    case 606:
    case 765:
    case 766:
    case 767:
    case 768:
    case 769:
    case 770:
    case 771:
        no = 6;
        break;
    case 607:
    case 772:
    case 773:
    case 774:
    case 775:
    case 776:
    case 777:
    case 778:
        no = 13;
        break;
    case 608:
    case 779:
    case 780:
    case 781:
    case 782:
    case 783:
    case 784:
    case 785:
        no = 13;
        break;
    case 609:
    case 786:
    case 787:
    case 788:
    case 789:
    case 790:
    case 791:
    case 792:
        no = 14;
        break;
    case 611:
    case 612:
    case 613:
    case 800:
    case 801:
    case 802:
    case 803:
    case 804:
    case 805:
    case 806:
    case 807:
    case 808:
    case 809:
    case 810:
    case 811:
    case 812:
    case 813:
    case 814:
    case 815:
    case 816:
    case 817:
    case 818:
    case 819:
    case 820:
        no = 15;
        break;
    case 596:
    case 598:
    case 604:
    case 605:
    case 610:
    case 793:
    case 794:
    case 795:
    case 796:
    case 797:
    case 798:
    case 799:
        break;
    default:
        return;
    }
    pitch = 1.0f + (0.15f * RANDOM_RATE() - 0.075f);
}

// 0x80101CDC
void BattleTask::PlayAttackHitSe(const AttackInfo& info) {
    CharaTask* attacker = info.mAttacker;
    if (info.mKind == AttackInfo::KIND_ATTACK) {
        if (info.mEffectKind == AttackInfo::EFFECT_KIND_GUARDED) {
            atn::SE::Play(SE_NAME[17 + rand() % 3], info.mHitPosition, 1.0f, 0, -1);
        } else if (info.mEffectKind == AttackInfo::EFFECT_KIND_HIT) {
            int no = rand() % 3 + 2;
            float pitch = 1.0f;
            const Arms* arms = GetAttackArms(attacker);
            if (arms != 0 && arms->GetParam() != 0) {
                SetHitSe(arms->GetParam()->mNumber, no, pitch);
                if (attacker->GetCharaId() == db::CHARA_ID_JILL_LAST_FORM) {
                    no = 16;
                }
            }
            atn::SoundHandle sound = atn::SE::Play(SE_NAME[no], info.mHitPosition, 1.0f, 0, -1);
            sound.SetPitch(pitch, 0);
            if ((info.mResultFlags & AttackInfo::FLAG_CRITICAL) == AttackInfo::FLAG_CRITICAL) {
                atn::SE::Play(SE_NAME[7], info.mHitPosition, 1.0f, 0, -1);
            }
            if (info.mResult.mElement >= 0) {
                atn::SE::Play(SE_NAME[8], info.mHitPosition, 1.0f, 0, -1);
            }
        }
    } else if (info.mKind == AttackInfo::KIND_EXPLOSION) {
        if (info.mSkill != 0 && info.mSkill->mEffectId <= 0) {
            if (info.mEffectKind == AttackInfo::EFFECT_KIND_GUARDED) {
                atn::SE::Play(SE_NAME[20], info.mHitPosition, 1.0f, 0, -1);
            } else if (info.mEffectKind == AttackInfo::EFFECT_KIND_HIT) {
                if (info.mSkill->mEffect.mRadius < 10.0f) {
                    atn::SE::Play(SE_NAME[5], info.mHitPosition, 1.0f, 0, -1);
                } else {
                    atn::SE::Play(SE_NAME[6], info.mHitPosition, 1.0f, 0, -1);
                }
            }
        }
    }
}

// 0x801021B4
void BattleTask::SetAimTarget(atn::ColliBase* colli, int enemy, int gimmick) {
    mReticleColli = colli;
    mReticleChara = 0;
    mReticleGimmick = 0;
    mReticleOnGimmick = gimmick;
    mReticleOnEnemy = enemy;
    if (colli != 0) {
        if ((colli->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA) {
            mReticleChara = colli->GetOwner();
        } else if ((colli->GetFlags() & atn::ColliBase::FLAG_GIMMICK) == atn::ColliBase::FLAG_GIMMICK) {
            mReticleGimmick = colli->GetOwner();
        }
    }
}

// 0x8010220C
void BattleTask::DrawReticle(int unused) {
    if (MP::Manager2::instance_ != 0 && !MP::Manager2::instance_->IsPlayRunning()) {
        return;
    }
    float centerX = 0.5f * atn::GraphicsDevice::instance_->GetWidth();
    float centerY = 0.5f * atn::GraphicsDevice::instance_->GetHeight();
    float r;
    float g;
    float b;
    float on = 0.0f;
    if (mReticleChara != 0 || mReticleGimmick != 0 || mReticleOnGimmick != 0) {
        if ((mReticleChara != 0 && mReticleOnEnemy != 0) || mReticleOnGimmick != 0) {
            r = 195.0f;
            g = 65.0f;
            b = 80.0f;
            on = 1.0f;
        } else if (mReticleGimmick != 0) {
            r = 195.0f;
            g = 65.0f;
            b = 80.0f;
        } else {
            r = 24.0f;
            g = 85.0f;
            b = 243.0f;
            on = 1.0f;
        }
    } else {
        r = 104.0f;
        g = 121.0f;
        b = 166.0f;
    }
    mReticleShown = 1;
    mReticleTask->GetVars().SetVariableFloat("colorR", r);
    mReticleTask->GetVars().SetVariableFloat("colorG", g);
    mReticleTask->GetVars().SetVariableFloat("colorB", b);
    mReticleTask->GetVars().SetVariableFloat("on", on);
    atn::Vector2 stick(0.0f, 0.0f);
    if (HomeButtonMenu::instance_->mState != HomeButtonMenu::STATE_OPEN) {
        stick.x = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
        stick.y = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    }
    mReticleTask->GetVars().SetVariablePos(
        "posOuter2",
        mReticlePrevStick.x + (centerX + stick.x * mReticleBlur + 0.75f * (mReticleStick.x * mReticleBlur)), 0);
    mReticleTask->GetVars().SetVariablePos(
        "posOuter2",
        mReticlePrevStick.y + (centerY + stick.y * mReticleBlur + 0.75f * (mReticleStick.y * mReticleBlur)), 1);
    mReticleTask->GetVars().SetVariablePos("posOuter1", mReticleStick.x + (centerX + 0.75f * (stick.x * mReticleBlur)),
                                           0);
    mReticleTask->GetVars().SetVariablePos("posOuter1", mReticleStick.y + (centerY + 0.75f * (stick.y * mReticleBlur)),
                                           1);
    mReticlePrevStick = mReticleStick;
    mReticleStick = stick;
    if (mReticleChara != 0 || mReticleGimmick != 0) {
        mReticleCenterGoal = atn::constant::VEC2_ZERO;
    } else {
        mReticleCenterGoal = stick * -mReticleCenterOfs;
    }
    mReticleCenter = atn::Lerp(mReticleCenter, mReticleCenterGoal, mReticleCenterLerp);
    mReticleTask->GetVars().SetVariablePos("centerPos", mReticleCenter.x, 0);
    mReticleTask->GetVars().SetVariablePos("centerPos", mReticleCenter.y, 1);
    mReticleArrowTask->GetVars().SetVariablePos("centerPos", 320.0f + mReticleCenter.x, 0);
    mReticleArrowTask->GetVars().SetVariablePos("centerPos", 224.0f + mReticleCenter.y, 1);
}

// 0x801027A4
void BattleTask::AddChara(BattleCharaTask* chara) {
    if (GetCharaIndex(chara) < 0) {
        mHate[mCharaNum].mChara = chara;
        mCharaNum++;
    }
}

// 0x80102824
void BattleTask::ReplaceChara(const CharaTask* chara, BattleCharaTask* newChara) {
    int index = GetCharaIndex(chara);
    if (index >= 0) {
        mHate[index].mChara = newChara;
    }
}

// 0x80102890
int BattleTask::GetCharaIndex(const CharaTask* chara) {
    if (chara == 0) {
        return -1;
    }
    for (int i = 0; i < GetCharaNum(); i++) {
        if (mHate[i].mChara == chara) {
            return i;
        }
    }
    return -1;
}

// 0x801028E4
void BattleTask::SetHate(const CharaTask* chara, const CharaTask* target, int hate) {
    int index = GetCharaIndex(chara);
    int targetIndex = GetCharaIndex(target);
    if (targetIndex < 0) {
        return;
    }
    if (index >= 0) {
        mHate[index].mHate[targetIndex] = hate;
    } else {
        for (int i = 0; i < CHARA_MAX; i++) {
            mHate[i].mHate[targetIndex] = hate;
        }
    }
}

// 0x80102A40
void BattleTask::AddAttractHate(const CharaTask* chara, const CharaTask* target, int hate, int minHate) {
    if (MP::Manager2::instance_ == 0 && hate >= 100000) {
        hate = 200;
        const HateParam* param = GetHateParam(Config::instance_->mAttractHate.mParamIndex);
        int index = GetCharaIndex(chara);
        int targetIndex = GetCharaIndex(target);
        if (targetIndex >= 0) {
        if (index >= 0) {
            HateStruct* hateStruct = &mHate[index];
            if (hateStruct->mChara != 0 && hateStruct->mChara->IsLiving()) {
                if (minHate >= 0) {
                    float distance = (hateStruct->mChara->GetPosition() - target->GetPosition()).GetLength();
                    float rate = MIN(MAX(distance / param->mMaxDistance, 0.0f), 1.0f);
                    hate = minHate + (int)((1.0f - rate) * (hate - minHate));
                }
                hateStruct->mHate[targetIndex] += hate;
                if (hateStruct->mHate[targetIndex] < 0) {
                    hateStruct->mHate[targetIndex] = 0;
                }
            }
        } else {
            for (int i = 0; i < mCharaNum; i++) {
                HateStruct* hateStruct = &mHate[i];
                if (hateStruct->mChara != 0 && hateStruct->mChara->IsLiving()) {
                    if (minHate >= 0) {
                        float distance = (hateStruct->mChara->GetPosition() - target->GetPosition()).GetLength();
                        float rate = MIN(MAX(distance / param->mMaxDistance, 0.0f), 1.0f);
                        hate = minHate + (int)((1.0f - rate) * (hate - minHate));
                    }
                    hateStruct->mHate[targetIndex] += hate;
                    if (hateStruct->mHate[targetIndex] < 0) {
                        hateStruct->mHate[targetIndex] = 0;
                    }
                }
            }
        }
        }
    }
}

// 0x80102EAC
void BattleTask::AddHate(const CharaTask* chara, const CharaTask* target, int hate, int unused) {
    GetHateParam(Config::instance_->mAttractHate.mParamIndex);  // the result is not used
    if (target != 0 && target->IsPlayer() && MP::Manager2::instance_ == 0) {
        hate = hate * 1.0f;
    }
    int index = GetCharaIndex(chara);
    int targetIndex = GetCharaIndex(target);
    if (targetIndex >= 0 && index >= 0) {
        HateStruct* hateStruct = &mHate[index];
        if (hateStruct->mChara != 0 && hateStruct->mChara->IsLiving()) {
            hateStruct->AddDamageHate(targetIndex, hate);
            for (int i = 0; i < mCharaNum; i++) {
                HateStruct* other = &mHate[i];
                if (other->mChara != 0 && other->mChara->IsLiving() && other->mChara->IsSameSide(chara, 1) &&
                    other->mChara->GetAIData()->mActMode == CharaAIData::ACT_GUARD &&
                    other->mChara->GetAIData()->mGuardTarget == chara) {
                    other->AddDamageHate(targetIndex, hate);
                }
            }
        }
        if (hateStruct->mKyoroTime > 0 && hateStruct->mChara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            hateStruct->mChara->GetCtrlModeSub() == CharaTask::CTRL_SUB_LOOK_AROUND) {
            hateStruct->mKyoroTime = 0;
            hateStruct->mChara->SetControlMode(hateStruct->mChara->GetPrevCtrlMode());
        }
    }
}

// 0x801031D0
void BattleTask::RemoveDamageHate(const CharaTask* chara, const CharaTask* target, int hate) {
    GetHateParam(Config::instance_->mAttractHate.mParamIndex);  // the result is not used
    int index = GetCharaIndex(chara);
    int targetIndex = GetCharaIndex(target);
    if (targetIndex >= 0 && index >= 0) {
        HateStruct* hateStruct = &mHate[index];
        if (hateStruct->mChara != 0 && hateStruct->mChara->IsLiving()) {
            hateStruct->RemoveDamageHate(targetIndex, hate);
        }
    }
}

// 0x8010337C
void BattleTask::ClearIgnoreLongRate(const CharaTask* chara, const CharaTask* target) {
    int index = GetCharaIndex(chara);
    int targetIndex = GetCharaIndex(target);
    if (targetIndex < 0) {
        return;
    }
    if (index >= 0) {
        mHate[index].mIgnoreLongRate[targetIndex] = 0.0f;
    } else {
        for (int i = 0; i < mCharaNum; i++) {
            mHate[i].mIgnoreLongRate[targetIndex] = 0.0f;
        }
    }
}

// 0x80103484
int BattleTask::GetHateValue(const CharaTask* chara, const CharaTask* target) {
    int index = GetCharaIndex(chara);
    int targetIndex = GetCharaIndex(target);
    if (targetIndex < 0) {
        return -1;
    }
    if (index >= 0) {
        HateStruct* hate = &mHate[index];
        if (hate->mChara->IsPausedTask()) {
            return -1;
        }
        return hate->CalcHate(targetIndex);
    }
    int sum = 0;
    int num = 0;
    for (int i = 0; i < mCharaNum; i++) {
        HateStruct* hate = &mHate[i];
        if (!hate->mChara->IsPausedTask()) {
            sum += hate->CalcHate(targetIndex);
            num++;
        }
    }
    return num > 0 ? sum / num : -1;
}

// 0x80103600
void BattleTask::UpdateTarget(BattleCharaTask* chara) {
    if (chara == 0) {
        return;
    }
    GetHateParam(Config::instance_->mAttractHate.mParamIndex);  // the result is not used
    if (chara->GetAIData()->mPrevTarget != chara->GetAIData()->mTarget) {
        if (chara->GetAIData()->mPrevTarget != 0 && chara->GetAIData()->mPrevTarget->HasAttacker(chara)) {
            chara->GetAIData()->mPrevTarget->RemoveAttacker(chara);
        }
        chara->SetLookTarget(chara->GetAIData()->mTarget);
        if (Config::instance_->mDetectTime > 0 && chara->GetAIData()->mTarget != 0 &&
            chara->GetAIData()->mPrevTarget != 0 && !chara->GetRemote()) {
            chara->StartDetect(Config::instance_->mDetectTime);
        }
    }
    CharaTask* target = chara->GetAIData()->mTarget;
    chara->GetAIData()->mPrevTarget = target;
    if (chara->mTargetMode != BattleCharaTask::TARGET_MODE_AUTO) {
        return;
    }
    chara->GetAIData()->mTarget = 0;
    bool hasLeader = false;
    const CharaTask* leader = chara->GetAIData()->GetLeader();
    if (chara->GetAIData()->mJob == db::AITable::JOB_LEADER_GUARD && leader != 0 && leader->IsLiving()) {
        hasLeader = true;
    }
    int index = GetCharaIndex(chara);
    HateStruct* hate = &mHate[index];
    if (index >= 0 && chara->GetAIData()->mBattleMode > 0 && hate->mKyoroTime <= 0) {
        GetHateParam(Config::instance_->mAttractHate.mParamIndex);  // the result is not used
        int maxHate = -1;
        int maxIndex = -1;
        int maxHateAll = -1;
        int maxIndexAll = -1;
        bool isTarget = false;
        for (int i = 0; i < mCharaNum; i++) {
            if (IsEnableTarget(chara, mHate[i].mChara, 1)) {
                isTarget = true;
                break;
            }
        }
        if (chara->IsFriend() &&
            chara->GetStatus()->CheckCondition(CharaStatus::COND_SHADE) &&
            PlayerManager::instance_->GetCharaTop() != 0 &&
            PlayerManager::instance_->GetCharaTop() != chara) {
            chara->GetAIData()->mTarget = PlayerManager::instance_->GetCharaTop();
        } else {
            for (int i = 0; i < mCharaNum; i++) {
                if (!IsEnableTarget(chara, mHate[i].mChara, isTarget)) {
                    continue;
                }
                int value = hate->CalcHate(i);
                if (maxHateAll < value) {
                    maxHateAll = value;
                    maxIndexAll = i;
                }
                if (chara->GetAIData()->mTeamAI != 0) {
                    BattleCharaTask* other = mHate[i].mChara;
                    int attackerNum = other->mTargetedNum;
                    int max = chara->GetAIData()->mTeamAI->mAttackerMax;
                    if (hasLeader) {
                        max = 1;
                    }
                    if (other->IsLimitAttackers()) {
                        if (other == chara->GetAIData()->mTarget) {
                            attackerNum--;
                        }
                        if (attackerNum >= max) {
                            continue;
                        }
                    }
                }
                if (maxHate < value) {
                    maxHate = value;
                    maxIndex = i;
                }
            }
        }
        maxIndex = maxIndex >= 0 ? maxIndex : (maxIndexAll >= 0 ? maxIndexAll : -1);
        if (maxIndex >= 0) {
            int targetIndex = GetCharaIndex(target);
            if (targetIndex >= 0 && target->IsLiving() && !target->IsUntargetable() && !target->IsSameSide(chara, 1) &&
                !target->IsSwallowed()) {
                chara->GetAIData()->mTarget = target;
                int targetHate = hate->CalcHate(targetIndex) + 30;
                if (hate->CalcHate(maxIndex) > targetHate) {
                    chara->GetAIData()->mTarget = mHate[maxIndex].mChara;
                    mNewAttackerNum[maxIndex]++;
                }
            } else {
                chara->GetAIData()->mTarget = mHate[maxIndex].mChara;
                mNewAttackerNum[maxIndex]++;
            }
            UpdateAttackerNum(chara->GetAIData()->mPrevTarget);
            UpdateAttackerNum(chara->GetAIData()->mTarget);
        }
    }
}

// 0x80103B58
bool BattleTask::IsEnableTarget(const CharaTask* chara, const CharaTask* target, bool checkRate) {
    if (chara == 0 || target == 0) {
        return false;
    }
    if (!target->IsLiving() || target->IsUntargetable() || target->IsSameSide(chara, 1) || target->IsSwallowed()) {
        return false;
    }
    if (target->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        (target->GetCtrlModeSub() == CharaTask::CTRL_SUB_CAUGHT ||
         target->GetCtrlModeSub() == CharaTask::CTRL_SUB_FALL_DEAD)) {
        return false;
    }
    int index = GetCharaIndex(chara);
    int targetIndex = GetCharaIndex(target);
    if (index < 0 || targetIndex < 0) {
        return false;
    }
    if (mHate[targetIndex].mNoTargetTime > 0) {
        return false;
    }
    if (checkRate && mHate[targetIndex].mHatedRate <= 0.0f) {
        return false;
    }
    if (target->mAIData.mBattleMode <= 0 ||
        (target->mAIData.mActionFlag & CharaAIData::ACTION_FLAG_NO_TARGET) == CharaAIData::ACTION_FLAG_NO_TARGET) {
        return false;
    }
    if (target->mAIData.mPick.HasState() && !target->mAIData.mPick.IsNotSearching()) {
        return false;
    }
    if (chara->mAIData.mAreaID > 0 && target->mAIData.mAreaID > 0 &&
        chara->mAIData.mAreaID != target->mAIData.mAreaID) {
        if (chara->mAIData.mJob == db::AITable::JOB_SWORD || chara->mAIData.mJob == db::AITable::JOB_LEADER_GUARD) {
            return false;
        }
        const gs::AiArea* area = GameTask::instance_->GetCurrentScene()->FindAiArea(chara->mAIData.mAreaID);
        if (area != 0 && area->mShootAreaID >= 0 && area->mShootAreaID != target->mAIData.mAreaID) {
            return false;
        }
    }
    return true;
}

// 0x80103E60
void BattleTask::UpdateAttackerNum(CharaTask* target) {
    if (target == 0) {
        return;
    }
    int num = 0;
    for (int i = 0; i < mCharaNum; i++) {
        const HateStruct* hate = &mHate[i];
        if (hate->mChara == 0) {
            continue;
        }
        const CharaTask* chara = hate->mChara;
        if (chara->IsLiving() &&
            (chara->mCharaFlags & CharaTask::CHARA_FLAG_UNTARGETABLE) != CharaTask::CHARA_FLAG_UNTARGETABLE &&
            (chara->mType == CharaTask::TYPE_PLAYER || chara->mAIData.mState != CharaAIData::STATE_INIT) &&
            chara->mAIData.mTarget == target) {
            num++;
        }
    }
    target->mTargetedNum = num;
}

// 0x80103F60
BattleTask::HateStruct* BattleTask::GetHateStruct(const CharaTask* chara) {
    int index = GetCharaIndex(chara);
    if (index >= 0) {
        return &mHate[index];
    }
    return 0;
}

// Removed by the linker. Reconstructed from its two inlined copies in 0x80103FD4 and from the place of its 0.8f
// (0x80881598), in front of the constants of 0x80103FD4; the name and body are not proven.
// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
float BattleTask::GetWeakenedHate(float hate) {
    return 0.8f * hate;
}

// Removed by the linker. Reconstructed from its three inlined copies in 0x8010A4A8 and 0x8010A868 and from the place of
// its 5.0f (0x8088159C), in front of the constants of 0x80103FD4; the name and body are not proven.
// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
float BattleTask::GetSurroundEffectScale(const CharaTask* chara) const {
    return MAX(1.0f, chara->mColliCapsule.GetShape().mRadius / 5.0f);
}

// 0x80103FD4
// Works out the parts of the hate that change every frame.
void BattleTask::UpdateHate() {
    const Config::HateConfig& config = Config::instance_->GetHateConfig();
    GetHateParam(Config::instance_->mAttractHate.mParamIndex);  // the result is not used
    if (mUnk363B4 > 0) {
        mUnk363B4--;
    }
    for (int i = 0; i < mCharaNum; i++) {
        CharaTask* attractor = 0;
        CharaTask* provoker = 0;
        HateStruct& hate = mHate[i];
        HateLine& line = mHateLine[i];
        if (!hate.mChara->IsLiving() || hate.mChara->IsUntargetable()) {
            int index = GetCharaIndex(hate.mChara);
            if (index >= 0) {
                for (int j = 0; j < CHARA_MAX; j++) {
                    mHate[j].mHate[index] = 0;
                }
            }
            if (hate.mNeedReset) {
                hate.Reset();
            }
            line.Reset();
            if (hate.mChara->IsReviving()) {
                hate.mNoTargetTime = 60;
            }
            hate.mChara->SetAttractState(0);
        } else {
            hate.mNeedReset = true;
            if (hate.mNoTargetTime > 0) {
                hate.mNoTargetTime--;
            }
            if (hate.mKyoroTime > 0) {
                if (hate.mChara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                    hate.mChara->GetCtrlModeSub() == CharaTask::CTRL_SUB_LOOK_AROUND) {
                    hate.mKyoroTime--;
                } else {
                    hate.mKyoroTime = 0;
                }
            }
            if (config.mIgnoreLongHateEnabled != 0 && hate.mChara != 0) {
                int race = hate.mChara->GetParam()->mRace;
                if (config.mIgnoreLongHateValue[race] > 0) {
                    if (hate.mChara->GetAIData()->mTarget != hate.mChara->GetAIData()->mPrevTarget) {
                        hate.mTimer = 0;
                        hate.mIgnoreLongTime = config.mIgnoreLongHateValue[race];
                        if (config.mIgnoreLongHateRand[race] > 0) {
                            hate.mIgnoreLongTime += rand() % config.mIgnoreLongHateRand[race];
                        }
                    } else {
                        hate.mTimer++;
                    }
                }
            }
            for (int j = 0; j < mCharaNum; j++) {
                CharaTask* target = mHate[j].mChara;
                if (target == 0) {
                    continue;
                }
                if (hate.mIgnoreLongTime > 0) {
                    if (target == hate.mChara->GetAIData()->mTarget) {
                        hate.mIgnoreLongRate[j] =
                            MIN(MAX((float)hate.mTimer / (float)hate.mIgnoreLongTime, 0.0f), 1.0f);
                    } else if (hate.mIgnoreLongRate[j] > 0.0f) {
                        hate.mIgnoreLongRate[j] = MIN(MAX(hate.mIgnoreLongRate[j] - 1.0f / 300.0f, 0.0f), 1.0f);
                    }
                } else {
                    hate.mIgnoreLongRate[j] = 0.0f;
                }
                hate.mDistance[j] = (hate.mChara->GetPosition() - target->GetPosition()).GetLength();
                if (target->GetAttractHate()) {
                    float start = 12000.0f;
                    float end = 15000.0f;
                    float rate = GetFalloff(hate.mDistance[j], start, end);
                    if (target != hate.mChara->GetAIData()->mTarget && hate.mIgnoreLongRate[j] > 0.05f) {
                        rate = 0.0f;
                    }
                    if (rate > 0.0f) {
                        int value = (int)(1000.0f * rate + 2000.0f);
                        value += hate.mHateRand;
                        float time = target->GetAttractHateTime();
                        float timeRate = 1.0f;
                        if (Config::instance_->mAttractHate.mTimeReset != 0) {
                            timeRate = GetFalloff(time, 240.0f, 300.0f);
                        }
                        hate.mAttractHate[j] = value * timeRate;
                        if (hate.mChara != 0 &&
                            !hate.mChara->GetStatus()->CheckCondition(CharaStatus::COND_HATE)) {
                            if (hate.mDistance[j] < mHateAttRange || hate.mChara->GetAIData()->mTarget == target ||
                                (hate.mChara->mPointFlags & gs::NpcSetPoint::FLAG_ATTRACT_FAR) ==
                                gs::NpcSetPoint::FLAG_ATTRACT_FAR ||
                                GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_GATHERING_FAR) > 0) {
                                attractor = target;
                            }
                        } else {
                            attractor = target;
                        }
                        if (time == 1.0f) {
                            hate.mHateRand = 70.0f * (rand() / 32767.0f);
                        }
                    } else {
                        hate.mAttractHate[j] = 0;
                    }
                } else {
                    hate.mAttractHate[j] = 0;
                }
                if (target->mProvoking && hate.mDistance[j] < 1.5f * mHateAttRange &&
                    hate.mAttractHateTime < target->GetProvokeStartTime()) {
                    provoker = target;
                }
                const CharaTask* leader = hate.mChara->GetAIData()->GetLeader();
                if (leader != 0 && leader->IsLiving() && leader->GetAttractHate() &&
                    (hate.mChara->GetAIData()->mJob == db::AITable::JOB_ATTACK_MAGIC ||
                     hate.mChara->GetAIData()->mJob == db::AITable::JOB_SWORD)) {
                    atn::Vector3 position;
                    atn::Vector3 direction(0.0f, 0.0f, 25.0f);
                    position = leader->GetPosition();
                    direction.Transform(atn::RotMatrix('y', leader->GetRotation().y));
                    position += direction;
                    float rate = GetFalloff((position - target->GetPosition()).GetLength(), 50.0f, 150.0f);
                    if (rate > 0.0f) {
                        int value = (int)(100.0f * rate + 50.0f);
                        value += hate.mHateRand;
                        float valueRate = 1.0f;
                        hate.mAttractHate[j] += (int)(value * valueRate);
                    }
                }
                if (target->GetChantFrame() > 10.0f) {
                    if (MP::Manager2::instance_ == 0) {
                        if (target->mType == CharaTask::TYPE_ENEMY) {
                            hate.mSkillHate[j] = 0;
                            hate.mSkillHateTime[j] = 0;
                        } else {
                            if (target->GetSkill() != 0) {
                                hate.mSkillHate[j] = target->GetSkill()->mHate.mValue;
                            } else {
                                hate.mSkillHate[j] = 220;
                            }
                            if (hate.mChara->HasMainArms() &&
                                hate.mChara->GetMainArms()->GetCategory() != ArmsParam::CATEGORY_CROSSBOW) {
                                hate.mSkillHate[j] = 0.4f * hate.mSkillHate[j];
                            }
                            int type = db::GetPlayerTypeFromCharaId(target->GetCharaId());
                            if ((type >= db::PLAYER_TYPE_AL && type <= db::PLAYER_TYPE_KANAN_TORN_DRESS) ||
                                type == db::PLAYER_TYPE_KANAN) {
                                hate.mSkillHate[j] = 0.7f * hate.mSkillHate[j];
                            }
                            hate.mSkillHateTime[j] = 600;
                        }
                    } else {
                        hate.mSkillHate[j] = 220;
                        hate.mSkillHateTime[j] = 200;
                    }
                }
                if (hate.mSkillHateTime[j] > 0) {
                    hate.mSkillHateTime[j]--;
                }
                if (target->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
                    hate.mSkillHate[j] = 0;
                    hate.mSkillHateTime[j] = 0;
                }
                if (target->IsPlayer() && target->GetHide() && !target->IsHidingAtSide()) {
                    hate.mSkillHate[j] = GetWeakenedHate(hate.mSkillHate[j]);
                    for (int k = 0; k < hate.mDamageHateNum; k++) {
                        if (hate.mDamageHate[k] > 0 && j == hate.mDamageHateIndex[k]) {
                            hate.mDamageHate[k] = GetWeakenedHate(hate.mDamageHate[k]);
                        }
                    }
                }
                if (hate.mChara->GetAIData()->mActMode == CharaAIData::ACT_GUARD &&
                    hate.mChara->GetAIData()->mGuardTarget != 0 &&
                    hate.mChara->GetAIData()->mGuardTarget == target->GetAIData()->mTarget) {
                    hate.mDistance[j] *= 0.5f;
                }
                hate.mBonusHate[j] = 0;
                if (hate.mChara->IsFriend()) {
                    const AiTarget* aiTarget =
                        AIManager::Instance() != 0 ? AIManager::Instance()->FindTarget(hate.mChara, 0) : 0;
                    const AiTarget* aiTargetByChara =
                        AIManager::Instance() != 0 ? AIManager::Instance()->FindTargetByChara(target) : 0;
                    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
                    if (aiTarget != 0 && aiTarget->mType == AiTarget::TYPE_CHARA && aiTarget->mChara == target) {
                        hate.mBonusHate[j] += 2000;
                    } else if (aiTargetByChara != 0) {
                        hate.mBonusHate[j] += (aiTargetByChara->mBonusHateLevel + 1) * 200;
                    } else if (player != 0 && (player->GetLookTarget() == target || player == target->mComboAttacker)) {
                        if (player->GetAttractHate()) {
                            int job = hate.mChara->mParam != 0 ? hate.mChara->mParam->mJob : -1;
                            if (job != 3) {
                                if (job == 2) {
                                    hate.mBonusHate[j] += 70;
                                } else {
                                    hate.mBonusHate[j] += 35;
                                }
                            }
                        }
                        if (player == target->mComboAttacker &&
                            hate.mChara->HasBufferedSkill(0, db::Skill::FLAG_COMBO)) {
                            hate.mBonusHate[j] += 175;
                        }
                    }
                }
                if (provoker != 0 && provoker == target) {
                    hate.mBonusHate[j] += 3000;
                }
            }
            if (attractor != 0 && hate.mChara->mType == CharaTask::TYPE_ENEMY &&
                (hate.mChara->mPointFlags & 0x2000) == 0x2000 && GameTask::instance_ != 0 &&
                GameTask::instance_->GetCurrentMap() != 0 && PlayerManager::instance_ != 0) {
                MapTask* map = GameTask::instance_->GetCurrentMap();
                if (map->GetMapType() == MapTask::MAP_TYPE_DUNGEON && map->GetMapId() == db::DUNGEON_HARBOR) {
                    PlayerTask* player = PlayerManager::instance_->FindByPlayerType(db::PLAYER_TYPE_TASHA);
                    if (player != 0 && player->IsLiving() && !player->IsUntargetable()) {
                        float attractorSquareDistance =
                            (hate.mChara->mPosition - attractor->mPosition).GetSquareLength();
                        float playerSquareDistance =
                            (hate.mChara->GetPosition() - player->GetPosition()).GetSquareLength();
                        if (attractorSquareDistance > 0.8f * playerSquareDistance) {
                            hate.mAttractHate[GetCharaIndex(attractor)] = 0;
                            attractor = 0;
                        }
                    }
                }
            }
            if (attractor != 0 && provoker != 0 && hate.mChara->mType == CharaTask::TYPE_ENEMY) {
                if (attractor->GetAttractHateStartTime() < provoker->GetProvokeStartTime()) {
                    hate.mAttractHate[GetCharaIndex(attractor)] = 0;
                    attractor = 0;
                } else {
                    hate.mBonusHate[GetCharaIndex(provoker)] = 0;
                }
            }
            if (hate.mChara->GetStatus()->CheckCondition(CharaStatus::COND_HATE)) {
                if (attractor == 0) {
                    hate.mChara->SetAttractState(0);
                    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
                    if (player != 0) {
                        RemoveDamageHate(hate.mChara, player, 1);
                    }
                    hate.mAttractHateTime = 0;
                }
            } else if (attractor != 0 &&
                       !hate.mChara->CheckFlag(CharaTask::CHARA_FLAG_INVINCIBLE)) {
                if (hate.mChara->mType == CharaTask::TYPE_ENEMY) {
                    hate.mChara->ReactToAttractHate(attractor);
                }
                hate.mChara->SetAttractState(1);
                if (hate.mChara->GetStatus()->CheckCondition(CharaStatus::COND_HATE)) {
                    attractor->mStatus.AddExplosion(Config::instance_->mAttractHate.mExplsnAddHateAtt);
                }
                if (hate.mKyoroTime > 0 && hate.mChara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                    hate.mChara->GetCtrlModeSub() == CharaTask::CTRL_SUB_LOOK_AROUND) {
                    hate.mKyoroTime = 0;
                    hate.mChara->SetControlMode(hate.mChara->GetPrevCtrlMode());
                }
                hate.mAttractHateTime = attractor->mAttractHateParam.mStartTime;
            }
        }
        if (hate.mChara->mType != CharaTask::TYPE_ENEMY && hate.mChara->GetHide() && !hate.mChara->IsHidingAtSide()) {
            hate.mHatedRate = MIN(MAX(hate.mHatedRate - 1.0f / 15.0f, 0.0f), 1.0f);
        } else if (hate.mChara->GetType() == CharaTask::TYPE_PLAYER &&
                   hate.mChara->GetCtrlMode() == CharaTask::CONTROL_MODE_LOCK) {
            hate.mHatedRate = MIN(MAX(hate.mHatedRate - 1.0f / 15.0f * 0.2f, 0.0f), 1.0f);
        } else {
            hate.mHatedRate = MIN(MAX(hate.mHatedRate + 1.0f / 15.0f, 0.0f), 1.0f);
        }
    }
}

// 0x80105510
void BattleTask::SetHateAttRange(int range) {
    if (range > 300) {
        if (mHateAttRange < range) {
            mHateAttRange = 9999;
        } else {
            mHateAttRange = 300;
        }
    } else if (range < 20) {
        mHateAttRange = 20;
    } else {
        mHateAttRange = range;
    }
    if (GameTask::instance_ != 0) {
        if (mHateAttRange == 9999) {
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_GATHERING_FAR, 1, 0);
        } else {
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_GATHERING_FAR, 0, 0);
        }
    }
}

// 0x801055A8
void BattleTask::UpdateHateLines(int isWide) {
    mIsHateLineWide = isWide;
    for (unsigned int i = 0; i < CHARA_MAX; i++) {
        mHateLine[i].Clear();
    }
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (mDrawHateArrow > 0 && SetConfig::instance_->mDrawHateLine != 0) {
        int mode = SetConfig::instance_->GetBattleUI().mDrawHateLine;
        if (mode == SetConfig::BattleUIConfig::HATE_LINE_MIN) {
            if (player->GetAttractHate()) {
                if (player->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)) {
                    DrawHateLine(player, 0);
                }
                for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0;
                     chara = chara->GetNext()) {
                    if (chara->mTeam != 0 || mDrawAllFriendHateLines != 0) {
                        DrawHateLine(chara, 0);
                    }
                }
                for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
                    DrawHateLine(chara, 0);
                }
            }
        } else if (mode == SetConfig::BattleUIConfig::HATE_LINE_NORMAL) {
            if (player->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)) {
                DrawHateLine(player, 0);
            }
            for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
                if (chara->mTeam != 0 || mDrawAllFriendHateLines != 0) {
                    DrawHateLine(chara, 0);
                }
            }
            for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
                DrawHateLine(chara, 0);
            }
        } else if (mode == SetConfig::BattleUIConfig::HATE_LINE_MAX) {
            for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
                DrawHateLine(chara, 0);
            }
            for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
                DrawHateLine(chara, 0);
            }
        }
    }
    for (unsigned int i = 0; i < CHARA_MAX; i++) {
        HateLine& line = mHateLine[i];
        if ((line.mFlags & HateLine::FLAG_WAS_SHOWN) == HateLine::FLAG_WAS_SHOWN &&
            (line.mFlags & HateLine::FLAG_SHOWN) != HateLine::FLAG_SHOWN) {
            atn::EffectManager::instance_->SetDisableCallback(1);
            atn::EffectManager::instance_->GroupClear(&line, 0, 0);
            atn::EffectManager::instance_->SetDisableCallback(0);
        }
    }
}

// 0x801058F8
void BattleTask::UpdatePlayerTargets() {
    UpdateHate();
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        UpdateTarget(player);
    }
}

// 0x80105950
void BattleTask::PlayChargeEfp(const CharaTask* chara, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(chara, 0);
    atn::EffectManager::instance_->PlayEfp(mChargeEfp, model, 1.0f);
}

// 0x801059F8
void BattleTask::StopChargeEfp(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 0, 1);
}

// 0x80105A08
void BattleTask::PlayChargeFullEfp(const CharaTask* chara, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(chara, 0);
    atn::EffectManager::instance_->PlayEfp(mChargeFullEfp, model, 1.0f);
}

// 0x80105AB0
void BattleTask::PlayChantEfp(const CharaTask* chara, const atn::ModelBase* model, const atn::Color& color) {
    atn::eff::nbEffGroup(chara, 0);
    atn::EffectManager::instance_->PlayEfp(mChantStartEfp, model, 0, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                           1.0f, color, -1, -1, 1);
}

// 0x80105B3C
void BattleTask::StopChantEfp(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 0, 0);
}

// 0x80105B4C
void BattleTask::PlayChantLoopEfp(const CharaTask* chara, const atn::ModelBase* model, const atn::Color& color) {
    atn::eff::nbEffGroup(chara, 0);
    atn::EffectManager::instance_->PlayEfp(mChantEfp, model, 0, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                           1.0f, color, -1, -1, 1);
}

// 0x80105BD8
void BattleTask::PlayVanishEfp(const atn::ModelBase* model) {
    atn::EffectManager::instance_->mDirector.mFadeNear = 1;
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mVanishEfp, model, 1.0f);
    atn::EffectManager::instance_->mDirector.mFadeNear = 0;
}

// 0x80105C9C
void BattleTask::PlayAttractHateChargeEfp(const CharaTask* chara, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(chara, 3);
    if (db::GetPlayerTypeFromCharaId(chara->GetCharaId()) == db::PLAYER_TYPE_QUARK) {
        atn::EffectManager::instance_->PlayEfp(mAttractHateChargeEfp2, model, 1.0f);
    } else {
        atn::EffectManager::instance_->PlayEfp(mAttractHateChargeEfp, model, 1.0f);
    }
}

// 0x80105DCC
void BattleTask::PlayAttractHateStartEfp(const CharaTask* chara, const atn::ModelBase* model, int no) {
    atn::eff::nbEffGroup(chara, 4);
    if (db::GetPlayerTypeFromCharaId(chara->GetCharaId()) == db::PLAYER_TYPE_QUARK) {
        atn::EffectManager::instance_->PlayEfp(mAttractHateStartEfp2, model, 1.0f);
    } else {
        // BUG: the upper limit is one too high; both callers pass 1.
        atn::EffectManager::instance_->PlayEfp(
            mAttractHateStartEfp[MIN(MAX(no, 0), sizeof(mAttractHateStartEfp) / sizeof(mAttractHateStartEfp[0]))],
            model, 1.0f);
    }
}

// 0x80105F3C
void BattleTask::StopAttractHateStartEfp(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 4, 1);
}

// 0x80105F4C
void BattleTask::PlayAttractHateEfp(const CharaTask* chara, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(chara, 3);
    if (db::GetPlayerTypeFromCharaId(chara->GetCharaId()) == db::PLAYER_TYPE_QUARK) {
        atn::EffectManager::instance_->PlayEfp(mAttractHateEfp2, model, 1.0f);
    } else {
        atn::EffectManager::instance_->PlayEfp(mAttractHateEfp, model, 1.0f);
    }
}

// 0x8010607C
void BattleTask::StopAttractHateEfp(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 3, 1);
}

// 0x8010608C
void BattleTask::PlayAttractHateEndEfp(const CharaTask* chara, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(chara, 3);
    if (db::GetPlayerTypeFromCharaId(chara->GetCharaId()) == db::PLAYER_TYPE_QUARK) {
        atn::EffectManager::instance_->PlayEfp(mAttractHateEndEfp2, model, 1.0f);
    } else {
        atn::EffectManager::instance_->PlayEfp(mAttractHateEndEfp, model, 1.0f);
    }
}

// 0x801061BC
void BattleTask::PlayExplosionLevelEfp(const CharaTask* chara, const atn::ModelBase* model, int level) {
    atn::eff::nbEffGroup(chara, 30);
    atn::EffectManager::instance_->mDirector.mFadeNear = 1;
    if (db::GetPlayerTypeFromCharaId(chara->GetCharaId()) == db::PLAYER_TYPE_QUARK) {
        atn::EffectManager::instance_->PlayEfp(mExplosionLevelEfp2[level], model, 0, atn::constant::VEC3_ZERO,
                                               atn::constant::VEC3_ZERO, 1.0f, atn::Color(1.0f, 0.0f, 0.0f, 1.0f), -1,
                                               -1, 1);
    } else {
        atn::EffectManager::instance_->PlayEfp(mExplosionLevelEfp[level], model, 1.0f);
    }
    atn::EffectManager::instance_->mDirector.mFadeNear = 0;
    if (level >= 1) {
        atn::SE::Play(SE_NAME[24], 1.0f, 0, -1);
        atn::SoundHandle sound = atn::SE::Play(SE_NAME[25], 0.75f, 0, -1);
        float pitch = 1.0f;
        for (int i = 0; i < level; i++) {
            pitch *= 1.122462f;  // two semitones
        }
        sound.SetPitch(pitch, 0);
        sound.FadeIn(10);
    }
    if (PopupTask::instance_ != 0 && level >= 1) {
        wchar_t text[2] = L"";
        atn::Vector3 position(0.0f, 3.0f, 0.0f);
        if (model != 0 && model->GetNodeMatrix("neck") != 0) {
            position += atn::GetTranslation(*model->GetNodeMatrix("neck"));
        }
        PopupTask::instance_->AddPopup(PopupTask::TYPE_BOOST, text, position, level == 2, 0, 1, false, 0, 0,
                                       PopupTask::SIZE_NORMAL, -1, -1);
    }
}

// 0x8010652C
void BattleTask::StopExplosionLevelEfp(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 30, 1);
}

// 0x8010653C
void BattleTask::PlayWarpEfp(const CharaTask* chara, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(chara, 6);
    atn::EffectManager::instance_->PlayEfp(mWarpEfp, model, 1.0f);
}

// 0x801065E4
void BattleTask::StopWarpEfp(const CharaTask* chara) {
    atn::EffectManager::instance_->GroupClear(chara, 6, 1);
}

// 0x801065F4
void BattleTask::PlayHateEfp(const CharaTask* chara, const atn::ModelBase* model, const atn::Color& color) {
    atn::eff::nbEffGroup(chara, 7);
    atn::EffectManager::instance_->PlayEfp(mHateEfp, model, 0, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f,
                                           color, -1, -1, 1);
}

// 0x80106680
void BattleTask::PlayTensionMaxEfp(const CharaTask* chara, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(chara, 8);
    atn::EffectManager::instance_->PlayEfp(mTensionMaxEfp, model, 1.0f);
}

// 0x80106728
void BattleTask::PlayArmsUsedUpEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mArmsUsedUpEfp, model, 1.0f);
}

// 0x801067D0
void BattleTask::PlayDefenseDownStartEfp(const CharaTask* chara, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mDefenseDownStartEfp, model, 1.0f);
}

// 0x80106878
void BattleTask::PlayAttackMotionEfp(CharaTask* chara) {
    atn::Model* model = chara->GetModel();
    const atn::Motion* motion = model->GetMotion(model->GetMotionNo(0));
    if (motion == 0) {
        return;
    }
    std::string name = atn::FileGetLeaf(motion->GetName());
    int no = 7;
    if (name == "na000_ats00_00.motion") {
        no = 0;
    } else if (name == "na000_ats00_01.motion") {
        no = 1;
    } else if (name == "na000_ats00_02.motion") {
        no = 2;
    } else if (name == "na000_ats00_04.motion") {
        no = 3;
    } else if (name == "na000_ats00_05.motion") {
        no = 4;
    } else if (name == "na000_ats08_00.motion") {
        no = 0;
    } else if (name == "na000_ats08_01.motion") {
        no = 6;
    }
    if (no == 7) {
        return;
    }
    atn::eff::nbEffGroup(chara, 9);
    atn::EffectManager::instance_->PlayEfp(mAttackMotionEfp[no], model, 1.0f);
    const Arms* arms = chara->GetMainArms();
    if (arms != 0 && arms->HasSp(db::wp::SP_COND_ATTACK, -1, db::wp::SP_TYPE_HANA, -1)) {
        PlayApplyEfp(9004, chara, 9, model, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f,
                     atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
        PlayExplodeSe(9004, chara->GetPosition(), 1.0f);
    }
    float frame = model->GetMotionFrame(0);
    if (frame > 0.0f) {
        atn::EffectManager::instance_->GroupSkip(chara, 9, frame);
    }
    atn::EffectManager::instance_->GroupSetStepScale(chara, 9, model->GetMotionSpeed(0));
}

// 0x801070C8
void BattleTask::PlayApplyEfp(int id, const CharaTask* key, int group, const atn::ModelBase* model,
                              const atn::Vector3& position, const atn::Vector3& rotation, float scale,
                              const atn::Color& color) {
    const atn::EfpFile* efp = BattleEffSe::GetApplyEfp(id);
    if (efp != 0) {
        atn::eff::nbEffGroup(key, group);
        atn::EffectManager::instance_->PlayEfp(*efp, model, 0, position, rotation, scale, color, -1, -1, 1);
    }
}

// 0x80107168
void BattleTask::PlayExplodeEfp(int id, const CharaTask* key, int group, const atn::ModelBase* model,
                                const atn::Vector3& position, const atn::Vector3& rotation, float scale,
                                const atn::Color& color) {
    const atn::EfpFile* efp = BattleEffSe::GetExplodeEfp(id);
    if (efp != 0) {
        atn::eff::nbEffGroup(key, group);
        atn::EffectManager::instance_->PlayEfp(*efp, model, 0, position, rotation, scale, color, -1, -1, 1);
    }
}

// 0x80107208
void BattleTask::PlayExplodeSe(int id, const atn::Vector3& position, float volume) {
    const char* name = GetApplySe(id);
    if (name != 0) {
        atn::SE::Play(name, position, volume, 0, -1);
    }
}

// 0x80107274
bool BattleTask::AddBetoModel(CharaTask* chara) {
    for (int i = 0; i < 8; i++) {
        if (mBetoModel[i].mUsed != 0 && mBetoModel[i].mChara == chara) {
            return false;
        }
    }
    for (int i = 0; i < 8; i++) {
        if (mBetoModel[i].mUsed == 0) {
            mBetoModel[i].mUsed = 1;
            mBetoModel[i].mChara = chara;
            return true;
        }
    }
    return false;
}

// 0x80107380
void BattleTask::RemoveBetoModel(const CharaTask* chara) {
    for (int i = 0; i < 8; i++) {
        if (mBetoModel[i].mUsed != 0 && mBetoModel[i].mChara == chara) {
            mBetoModel[i].mUsed = 0;
            mBetoModel[i].mChara = 0;
        }
    }
}

// 0x8010743C
void BattleTask::PlayAimEff(const atn::Vector3* position, int restart, float scale) {
    mAimEffState = AIM_EFF_SHOWN;
    atn::EffectManager::instance_->SetDisableCallback(1);
    if (restart != 0) {
        atn::EffectManager::instance_->GroupClear(&mAimEff, 0, 0);
    }
    if (restart != 0 || !atn::EffectManager::instance_->GroupCheck(&mAimEff, 0)) {
        atn::Color color = mAimEffColor;
        color.a = mAimEffAlpha;
        atn::eff::nbEffGroup(&mAimEff, 0);
        atn::EffectManager::instance_->PlayEx(&mAimEff, -1, 6, position, 0, 0, scale / 15.0f, &color, 0, -1, 1);
    }
    atn::EffectManager::instance_->SetDisableCallback(0);
}

// 0x80107574
void BattleTask::StopAimEff() {
    mAimEffState = AIM_EFF_ENDS;
}

// 0x80107584
void BattleTask::UpdateAimEff() {
    atn::EffectManager::instance_->SetDisableCallback(1);
    switch (mAimEffState) {
    case AIM_EFF_SHOWN: {
        mAimEffAlpha = MIN(1.0f, mAimEffAlpha + 0.1f);
        atn::Color color = mAimEffColor;
        color.a = mAimEffAlpha;
        atn::EffectManager::instance_->GroupSetColor(&mAimEff, 0, &color);
        break;
    }
    case AIM_EFF_ENDS: {
        mAimEffAlpha = MAX(0.0f, mAimEffAlpha - 0.1f);
        atn::Color color = mAimEffColor;
        color.a = mAimEffAlpha;
        atn::EffectManager::instance_->GroupSetColor(&mAimEff, 0, &color);
        if (mAimEffAlpha < 0.001f) {
            atn::EffectManager::instance_->GroupClear(&mAimEff, 0, 0);
            mAimEffState = AIM_EFF_NONE;
        }
        break;
    }
    }
    atn::EffectManager::instance_->SetDisableCallback(0);
}

// 0x801076D0
void BattleTask::PlayParalyzedEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    if (atn::EffectManager::instance_->GroupCheck(key, 20) == 0) {
        atn::eff::nbEffGroup(key, 20);
        atn::EffectManager::instance_->PlayEfp(mParalyzedEfp, model, 1.0f);
    }
}

// 0x80107798
void BattleTask::StopParalyzedEfp(const atn::ModelBase* key, unsigned int stop) {
    atn::EffectManager::instance_->GroupClear(key, 20, stop);
}

// 0x801077A8
void BattleTask::PlayBetrayEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(key, 21);
    atn::EffectManager::instance_->PlayEfp(mBetrayEfp, model, 1.0f);
}

// 0x80107850
void BattleTask::StopBetrayEfp(const atn::ModelBase* model) {
    atn::EffectManager::instance_->GroupClear(model, 21, 1);
}

// 0x80107860
void BattleTask::PlayStoneEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(key, 22);
    atn::EffectManager::instance_->PlayEfp(mStoneEfp, model, 1.0f);
}

// 0x80107908
void BattleTask::PlayPoisonEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(key, 23);
    atn::EffectManager::instance_->PlayEfp(mPoisonEfp, model, 1.0f);
}

// 0x801079B0
void BattleTask::StopPoisonEfp(const atn::ModelBase* model) {
    atn::EffectManager::instance_->GroupClear(model, 23, 1);
}

// 0x801079C0
void BattleTask::PlayPiyoEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(key, 24);
    atn::EffectManager::instance_->PlayEfp(mPiyoEfp, model, 1.0f);
}

// 0x80107A68
void BattleTask::StopPiyoEfp(const atn::ModelBase* key) {
    atn::EffectManager::instance_->GroupClear(key, 24, 1);
}

// 0x80107A78
void BattleTask::PlayBetrayEfp2(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(key, 25);
    atn::EffectManager::instance_->PlayEfp(mBetrayEfp2, model, 1.0f);
}

// 0x80107B20
void BattleTask::StopBetrayEfp2(const atn::ModelBase* model) {
    atn::EffectManager::instance_->GroupClear(model, 25, 1);
}

// 0x80107B30
void BattleTask::PlayBetoEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(key, 26);
    atn::EffectManager::instance_->PlayEfp(mBetoEfp, model, 1.0f);
}

// 0x80107BD8
void BattleTask::StopBetoEfp(const atn::ModelBase* model) {
    atn::EffectManager::instance_->GroupClear(model, 26, 1);
}

// 0x80107BE8
void BattleTask::PlayCurseEffect(const CharaTask* chara, const atn::ModelBase* model) {
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
    atn::eff::nbEffGroup(chara, 27);
    atn::EffectManager::instance_->PlayEfp(mCurseEfp, model, 1.0f);
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
}

// 0x80107CA8
void BattleTask::StopCurseEffect(const CharaTask* chara, unsigned int stop) {
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
    atn::EffectManager::instance_->GroupClear(chara, 27, stop);
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
}

// 0x80107CEC
void BattleTask::PlaySilenceEfp(const atn::ModelBase* key, const atn::ModelBase* model, float scale) {
    atn::eff::nbEffGroup(key, 28);
    atn::EffectManager::instance_->PlayEfp(mSilenceEfp, model, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                           scale);
}

// 0x80107D94
void BattleTask::StopSilenceEfp(const atn::ModelBase* model) {
    atn::EffectManager::instance_->GroupClear(model, 28, 1);
}

// 0x80107DA4
void BattleTask::PlayGuardBreakEfp(const atn::ModelBase* key, const atn::ModelBase* model,
                                    const atn::Vector3& position, float scale) {
    atn::eff::nbEffGroup(key, 29);
    atn::EffectManager::instance_->PlayEfp(mGuardBreakEfp, model, position, atn::constant::VEC3_ZERO, scale);
}

// 0x80107E58
void BattleTask::StopGuardBreakEfp(const atn::ModelBase* model) {
    atn::EffectManager::instance_->GroupClear(model, 29, 1);
}

// 0x80107E68
void BattleTask::PlayWeakPoisonEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(key, 30);
    atn::EffectManager::instance_->PlayEfp(mWeakPoisonEfp, model, 1.0f);
}

// 0x80107F10
void BattleTask::StopWeakPoisonEfp(const atn::ModelBase* model) {
    atn::EffectManager::instance_->GroupClear(model, 30, 1);
}

// 0x80107F20
void BattleTask::PlaySlipEfp(const atn::ModelBase* key, const atn::ModelBase* model, float scale) {
    atn::eff::nbEffGroup(key, 31);
    atn::EffectManager::instance_->PlayEfp(mSlipEfp, model, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, scale);
}

// 0x80107FC8
void BattleTask::StopSlipEfp(const atn::ModelBase* model) {
    atn::EffectManager::instance_->GroupClear(model, 31, 1);
}

// 0x80107FD8
void BattleTask::PlaySleepEfp(const atn::ModelBase* key, const atn::ModelBase* model) {
    atn::eff::nbEffGroup(key, 32);
    atn::EffectManager::instance_->PlayEfp(mSleepEfp, model, 1.0f);
}

// 0x80108080
void BattleTask::StopSleepEfp(const atn::ModelBase* key) {
    atn::EffectManager::instance_->GroupClear(key, 32, 1);
}

// 0x80108090
BattleTask::HateStruct::HateStruct() : mDamageHate(0), mDamageHateIndex(0), mDamageHateNum(0) {
    mDamageHateNum = MP::Manager2::instance_ == 0 ? 5 : 10;
    mDamageHate = new (MEMORY_TAG_3, "", "", 0) short[mDamageHateNum];
    mDamageHateIndex = new (MEMORY_TAG_3, "", "", 0) short[mDamageHateNum];
    Clear();
}

// 0x80108150
BattleTask::HateStruct::~HateStruct() {
    if (mDamageHate != 0) {
        delete[] mDamageHate;
        mDamageHate = 0;
    }
    if (mDamageHateIndex != 0) {
        delete[] mDamageHateIndex;
        mDamageHateIndex = 0;
    }
    mDamageHateNum = 0;
}

// 0x801081D8
void BattleTask::HateStruct::Reset() {
    for (int i = 0; i < CHARA_MAX; i++) {
        mHate[i] = 0;
        mHateRate[i] = 1.0f;
        mSkillHate[i] = 0;
        mSkillHateTime[i] = 0;
        mAttractHate[i] = 0;
        mDistance[i] = 0.0f;
        mBonusHate[i] = 0;
        mIgnoreLongRate[i] = 0.0f;
    }
    for (int i = 0; i < mDamageHateNum; i++) {
        mDamageHate[i] = 0;
        mDamageHateIndex[i] = -1;
    }
    mHateRand = rand() / 32767.0f * 70.0f;
    mTimer = 0;
    mIgnoreLongTime = 0;
    mKyoroTime = 0;
    mNoTargetTime = 0;
    mNeedReset = false;
    mAttractHateTime = 0;
}

// 0x80108378
int BattleTask::HateStruct::GetCharaIndex(const CharaTask* chara) {
    if (instance_ != 0) {
        return instance_->GetCharaIndex(chara);
    }
    return -1;
}

// 0x801083D8
int BattleTask::HateStruct::CalcHate(int index) const {
    int result = -1;
    if (index >= 0) {
        const Config::HateConfig* config;
        int hate = mHate[index];
        GetHateParam(Config::instance_->mAttractHate.mParamIndex);  // the result is not used
        config = &Config::Order()->GetHateConfig();
        const CharaTask* target = BattleTask::instance_ != 0 ? BattleTask::instance_->GetChara(index) : 0;
        const CharaTask* center;
        if (mChara->GetAIData()->mJob == db::AITable::JOB_LEADER_GUARD) {
            center = mChara->GetAIData()->GetLeader();
        } else {
            center = mChara;
        }
        if (mChara != 0 && !mChara->GetStatus()->CheckCondition(CharaStatus::COND_HATE) &&
            mChara->GetAIData()->mTargetType == 1 && center != 0 &&
            center->IsLiving()) {
            float limit = 120.0f;
            float distance = (center->GetPosition() - target->GetPosition()).GetLength();
            if (distance < limit) {
                hate += (int)((limit - distance) * 3.0f);
            }
            for (int i = 0; i < mDamageHateNum; i++) {
                if (mDamageHate[i] > 0 && index == mDamageHateIndex[i] && distance < limit) {
                    hate += mDamageHate[i] / 2;
                }
            }
            if (target->IsPlayer()) {
                hate = MAX(hate - config->mPlayerMinusHate, 0);
            }
            if (BattleTask::instance_ != 0) {
                float rate = BattleTask::instance_->mHate[index].mHatedRate;
                rate *= 1.0f - mIgnoreLongRate[index];
                hate *= rate;
            }
            return hate;
        }
        float range = 500.0f;
        if (mChara->GetStatus()->CheckCondition(CharaStatus::COND_DARKNESS)) {
            range *= 0.1f;
        }
        if (mChara->GetAIData()->mTargetType == 1) {
            range = 50.0f;
        }
        float distance = mDistance[index];
        if (distance < 500.0f) {
            hate += (int)((500.0f - distance) * 100.0f / 500.0f);
        }
        for (int i = 0; i < mDamageHateNum; i++) {
            if (mDamageHate[i] > 0 && index == mDamageHateIndex[i] && distance < range) {
                hate += mDamageHate[i];
            }
        }
        if (mChara->GetStatus()->CheckCondition(CharaStatus::COND_HATE)) {
            hate += mAttractHate[index];
        }
        if (distance < range && mSkillHateTime[index] > 0) {
            hate += mSkillHate[index];
        }
        if (target->mType == CharaTask::TYPE_PLAYER && MP::Manager2::instance_ == 0 &&
            db::GetPlayerTypeFromCharaId(target->mCharaId) != db::PLAYER_TYPE_QUARK) {
            hate = MAX(hate - config->mPlayerMinusHate, 0);
        }
        hate = MAX(hate + target->mStatus.CalcBuffSPTotal(db::wp::SP_TYPE_HATE, -1), 0);
        result = hate * mHateRate[index] + 0.1f;
        if (BattleTask::instance_ != 0 && MP::Manager2::instance_ == 0) {
            float rate = BattleTask::instance_->mHate[index].mHatedRate;
            rate *= 1.0f - mIgnoreLongRate[index];
            result *= rate;
        }
        result += mBonusHate[index];
    }
    return result;
}

// 0x801088B8
void BattleTask::HateStruct::AddDamageHate(int index, int hate) {
    int num = 0;
    for (int i = 0; i < mDamageHateNum; i++) {
        if (index == mDamageHateIndex[i]) {
            num++;
        }
    }
    if (num >= 10) {
        return;
    }
    for (int i = 0; i < mDamageHateNum - 1; i++) {
        mDamageHateIndex[i] = mDamageHateIndex[i + 1];
        mDamageHate[i] = mDamageHate[i + 1];
    }
    mDamageHateIndex[mDamageHateNum - 1] = index;
    mDamageHate[mDamageHateNum - 1] = hate;
}

// 0x8010895C
void BattleTask::HateStruct::RemoveDamageHate(int index, int all) {
    for (int i = 0; i < mDamageHateNum; i++) {
        if (index == mDamageHateIndex[i]) {
            mDamageHateIndex[i] = -1;
            mDamageHate[i] = 0;
            if (all == 0) {
                break;
            }
        }
    }
    bool isEmpty = true;
    for (int i = 0; i < mDamageHateNum; i++) {
        if (mDamageHateIndex[i] >= 0 && mDamageHate[i] > 0) {
            isEmpty = false;
        }
        if (!isEmpty && (mDamageHateIndex[i] < 0 || mDamageHate[i] == 0)) {
            for (int j = i + 1; j < mDamageHateNum; j++) {
                mDamageHateIndex[j - 1] = mDamageHateIndex[j];
                mDamageHate[j - 1] = mDamageHate[j];
            }
        }
    }
}

// 0x80108A54
void BattleTask::UpdateLookTarget(CharaTask* chara) {
    UpdateLookTarget(chara, chara->GetRotation());
}

// 0x80108A5C
void BattleTask::UpdateLookTarget(CharaTask* chara, const atn::Vector3& rotation) {
    CharaTask* target = chara->GetLookTarget();
    const Config* config = Config::Order();
    if (target != 0) {
        if (!target->IsLiving()) {
            target = 0;
        } else if ((target->GetPosition() - chara->GetPosition()).GetSquareLength() >
                       config->GetPlayerConfig().mLockOnReleaseLen * config->GetPlayerConfig().mLockOnReleaseLen &&
                   (target->GetCtrlMode() != CharaTask::CONTROL_MODE_PROGRAM ||
                    target->GetCtrlModeSub() != CharaTask::CTRL_SUB_MAGIC)) {
            target = 0;
        }
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 &&
        GameTask::instance_->GetCurrentMap()->GetMapId() == db::DUNGEON_WITCH_CORRIDOR &&
        GameTask::instance_->GetCurrentMap()->GetMapSubId() == 2) {
        target = 0;
    }
    if (target == 0) {
        CharaTask* newTarget = FindTargetInDirection(chara, rotation, 0, 1, config->GetPlayerConfig().mLockOnLen,
                                                     config->GetPlayerConfig().mLockOnTheta);
        if (newTarget != 0) {
            target = newTarget;
        }
    }
    chara->SetLookTarget(target);
}

// 0x80108C10
void BattleTask::PopupDamage(Battle::ApplyResult& result, const atn::Vector3& position, CharaTask* attacker,
                             CharaTask* target, unsigned int flags, int skipZero) {
    if (!result.IsDamage() || (skipZero && result.mAmount == 0 && result.mLevelChange == 0)) {
        return;
    }
    if (MP::Manager2::instance_ == 0) {
        if (target != 0 && (target->IsPlayer() || target->IsFriend()) &&
            SetConfig::instance_->GetBattleUI().mDrawFriendPopup == 0) {
            return;
        }
        if (target != 0 && target->IsEnemy() &&
            SetConfig::instance_->GetBattleUI().mDrawEnemyPopup == 0) {
            return;
        }
    } else {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (attacker != 0 && !attacker->GetRemote()) {
            if (MP::Manager2::instance_->GetMode() != MP::GAME_MODE_RAID) {
                if (player != 0) {
                    if (target != 0 && target->IsSameSide(player, 1) &&
                        SetConfig::instance_->GetBattleUI().mDrawFriendPopup == 0) {
                        return;
                    }
                    if (target != 0 && !target->IsSameSide(player, 1) &&
                        SetConfig::instance_->GetBattleUI().mDrawEnemyPopup == 0) {
                        return;
                    }
                }
            } else {
                if (MP::Manager2::instance_->FindPlayerByChara(target) != 0 &&
                    SetConfig::instance_->GetBattleUI().mDrawFriendPopup == 0) {
                    return;
                }
                if (MP::Manager2::instance_->FindEntryByChara(target) != 0 &&
                    SetConfig::instance_->GetBattleUI().mDrawEnemyPopup == 0) {
                    return;
                }
            }
        } else if (player != 0) {
            if (attacker != 0 && !attacker->IsSameSide(player, 1) &&
                SetConfig::instance_->GetBattleUI().mDrawFriendPopup == 0) {
                return;
            }
            if (attacker != 0 && attacker->IsSameSide(player, 1) &&
                SetConfig::instance_->GetBattleUI().mDrawEnemyPopup == 0) {
                return;
            }
        }
    }
    int amount = result.mAmount;
    int type = PopupTask::TYPE_DAMAGE;
    if (amount < 0) {
        type = PopupTask::TYPE_HEAL;
        amount = -amount;
    }
    int sizeType = 1;
    if (attacker != 0 && attacker->IsPlayer() && type != 1) {
        sizeType = 0;
    }
    if ((flags & AttackInfo::FLAG_GUARD_BREAK) == AttackInfo::FLAG_GUARD_BREAK) {
        flags &= ~AttackInfo::FLAG_GUARDED;
        if (target != 0 && target->IsPlayer()) {
            sizeType = 0;
        }
    }
    wchar_t text[32];
    memset(text, 0, sizeof(text));
    swprintf(text, sizeof(text) / sizeof(text[0]), L"%d\0", amount);
    PopupTask::instance_->AddPopup(type, text, position, 0, flags, result.mComboCount, result.mLevelChange != 0,
                                   attacker, target, sizeType, result.mElement, result.mWeaknessAttribute);
}

// 0x80108F38
void BattleTask::PopupCondition(const atn::Vector3& position, unsigned int condition) {
    const wchar_t* text = 0;
    int type = 3;
    switch (condition) {
        case CharaStatus::COND_POISON:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_POISON);
            break;
        case CharaStatus::COND_WEAK_POISON:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_POISON_MILD);
            break;
        case CharaStatus::COND_CONFUSION:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_CONFUSE);
            break;
        case CharaStatus::COND_SILENCE:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_SILENCE);
            break;
        case CharaStatus::COND_SLEEP:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_SLEEP);
            break;
        case CharaStatus::COND_DEAD:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_DEAD);
            break;
        case CharaStatus::COND_STONE:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_STONE);
            break;
        case CharaStatus::COND_PARALYSIS:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_PARALYZE);
            break;
        case CharaStatus::COND_SHADE:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_BETRAY);
            break;
        case CharaStatus::COND_DIZZY:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_PIYO);
            break;
        case CharaStatus::COND_BETOBETO:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_BETO);
            break;
        case CharaStatus::COND_CHARM:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_CHARM);
            break;
        case CharaStatus::COND_SHIELD_BREAK:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_SHIELD_BREAK);
            break;
        case CharaStatus::COND_GUARD_BREAK:
            text = GameTextList::instance_->GetText(ID_POPUP_GUARD_BREAK);
            break;
        case CharaStatus::COND_SLOW:
        case CharaStatus::COND_WEAK_SLOW:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_SLOW);
            break;
        case CharaStatus::COND_GATHERING_SLOW:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_HATE_SLOW);
            break;
        case CharaStatus::COND_LEVEL_DOWN:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_LEVELDOWN);
            break;
        case CharaStatus::COND_STOP:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_STOP);
            break;
        case CharaStatus::COND_SLIP:
            text = GameTextList::instance_->GetText(ID_POPUP_COND_SLIP);
            type = PopupTask::TYPE_SLIP;
            break;
    }
    if (text != 0) {
        PopupTask::instance_->AddPopup(type, text, position, -188, 0, 1, 0, 0, 0, PopupTask::SIZE_NORMAL, -1, -1);
    }
}

// 0x801092C8
void BattleTask::AddLogEvent(int kind, const CharaTask* chara, int value, int num) {
    if (Config::instance_->mLogMessageMode <= Config::LOG_MESSAGE_OFF || LogMessageTask::instance_ == 0) {
        return;
    }
    int important = 0;
    wchar_t text[256];
    const LogLine& line = LOG_LINES[kind];
    memset(text, 0, sizeof(text));
    switch (kind) {
        case LOG_EVENT_TEXT:
            if (value == ID_ATTACK_AUTO || value == ID_ATTACK_MANUAL) {
                important = 1;
            }
            wcscpy(text, GameTextList::instance_->GetText(value));
            break;
        case LOG_EVENT_GET_ITEM: {
            important = 1;
            const db::Item* item = db::GetItem(value);
            if (item != 0) {
                atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), item->mName, num);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_NO_ITEM), value);
            }
            break;
        }
        case LOG_EVENT_GET_APPRAISE_ITEM: {
            important = 1;
            const ArmsParam* weapon = db::GetWeaponByItemId(value);
            if (weapon != 0) {
                const wchar_t* name = GameTextList::instance_->GetText(weapon->mKind + ID_WEAPON_UNKNOWN_NAME_NONE);
                atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), name, num);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_NO_ITEM), value);
            }
            break;
        }
        case LOG_EVENT_GET_MONEY:
        case LOG_EVENT_LOST_MONEY:
            important = 1;
            atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), value);
            break;
        case LOG_EVENT_SURROUNDED:
            atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId));
            break;
        case LOG_EVENT_CHECK_POINT:
            important = 1;
            atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId));
            break;
        case LOG_EVENT_ENEMY_DEAD:
        case LOG_EVENT_FRIEND_DEAD:
            return;
        case LOG_EVENT_ENEMY_BAD_CONDITION:
        case LOG_EVENT_FRIEND_BAD_CONDITION:
        case LOG_EVENT_ENEMY_BAD_CONDITION_REGIST:
        case LOG_EVENT_FRIEND_BAD_CONDITION_REGIST:
        case LOG_EVENT_REVIVE: {
            const db::CharaIdTable* table = chara->GetCharaIdTable();
            atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), table->mName);
            break;
        }
        case LOG_EVENT_ENEMY_SKILL:
        case LOG_EVENT_FRIEND_SKILL: {
            const db::Skill* skill = db::GetSkill(value);
            if (skill != 0 && chara != 0 && chara->GetCharaIdTable() != 0) {
                atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), chara->GetCharaIdTable()->mName,
                              skill->mName);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_NO_SKILL), value);
            }
            break;
        }
        case LOG_EVENT_FRIEND_GROWTH_SKILL: {
            const db::SkillGrowth* growth = db::GetSkillGrowth(value);
            if (growth != 0 && chara != 0 && chara->GetCharaIdTable() != 0) {
                const wchar_t* name = growth->mName.c_str();
                atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), chara->GetCharaIdTable()->mName,
                              name);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_NO_SKILL), value);
            }
            break;
        }
        case LOG_EVENT_GROWTH_LEVEL:
            if (chara != 0 && chara->GetCharaIdTable() != 0) {
                atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), chara->GetCharaIdTable()->mName,
                              value);
            }
            break;
        case LOG_EVENT_GROWTH_HP:
        case LOG_EVENT_GROWTH_ATK:
        case LOG_EVENT_GROWTH_DEF:
            atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), value, num);
            break;
        case LOG_EVENT_DOPING_HP:
        case LOG_EVENT_DOPING_ATK:
        case LOG_EVENT_DOPING_DEF:
        case LOG_EVENT_DOPING_MATK:
        case LOG_EVENT_DOPING_MDEF:
        case LOG_EVENT_DOPING_AGI:
        case LOG_EVENT_DOPING_SKILL_HASTE:
        case LOG_EVENT_DOPING_SKILL_GATHERING:
        case LOG_EVENT_DOPING_ARROW_DAMAGE: {
            const db::CharaIdTable* table = chara->GetCharaIdTable();
            atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), table->mName, value);
            break;
        }
        case LOG_EVENT_LEARN_SKILL: {
            const db::SkillGrowth* growth = db::GetSkillGrowth(value);
            if (chara != 0 && chara->GetCharaIdTable() != 0 && growth != 0) {
                const wchar_t* name = growth->mName.c_str();
                atn::swprintf(text, GameTextList::instance_->GetText(line.mTextId), chara->GetCharaIdTable()->mName,
                              name);
            }
            break;
        }
    }
    LogMessageTask::instance_->AddMessage(text, line.mColor, line.mFlags, important);
}

// 0x80109828
void BattleTask::AddLogMessage(const wchar_t* text) {
    if (Config::instance_->mLogMessageMode <= Config::LOG_MESSAGE_OFF || LogMessageTask::instance_ == 0) {
        return;
    }
    if (text != 0) {
        LogMessageTask::instance_->AddMessage(text, 0xFFFFCCFF, 0, 0);
    }
}

// 0x80109864
void BattleTask::AddWeaponSPLog(const db::wp::SP* sp, const CharaTask* chara) {
    if (Config::instance_->mLogMessageMode <= Config::LOG_MESSAGE_OFF || LogMessageTask::instance_ == 0) {
        return;
    }
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_WPSP);
    wchar_t name[256];
    memset(name, 0, sizeof(name));
    if (MakeSpTypeText(name, sp)) {
        atn::swprintf(text, format, chara->GetCharaIdTable()->mName, name);
    }
    if (text[0] != 0) {
        LogMessageTask::instance_->AddMessage(text, 0xFFCCCCCC, LogMessageTask::LogMessage::FLAG_NO_REPEAT, 0);
    }
}

// 0x80109950
atn::Vector3 BattleTask::CalcBattlePosition(CharaTask* chara) {
    CharaTask* target = chara->GetAIData()->mTarget;
    if (target == 0) {
        return chara->GetPosition();
    }
    atn::static_vector<CharaTask::SurroundChara, 8>& list = target->GetSurroundCharas();
    if (list.size() <= 1) {
        return chara->GetPosition();
    }
    int num = list.size();
    bool found = false;
    for (CharaTask::SurroundChara* it = list.begin(); it != list.end(); it++) {
        if (it->mChara == chara) {
            found = true;
            break;
        }
    }
    if (!found) {
        return chara->GetPosition();
    }
    float rotation = target->GetRotation().y;
    float nearest = 1e16f;
    CharaTask* center = 0;
    float angle = 0.0f;
    unsigned int i;
    for (i = 0; i < list.size(); i++) {
        const CharaTask::SurroundChara& surround = list[i];
        atn::Vector3 diff = surround.mChara->GetPosition() - target->GetPosition();
        float squareDistance = diff.GetSquareLength();
        CharaTask* other = surround.mChara;
        if (other->IsPlayer()) {
            angle = surround.mAngle;
            center = other;
            break;
        }
        if (other->IsEnemy() && other->GetCharaId() < 100) {
            angle = surround.mAngle;
            center = other;
            break;
        }
        if (squareDistance < nearest) {
            nearest = squareDistance;
            angle = surround.mAngle;
            center = other;
        }
    }
    float sum = 0.0f;
    for (i = 0; i < list.size(); i++) {
        const CharaTask::SurroundChara& surround = list[i];
        sum += surround.mChara->GetSurroundZocAngle();
    }
    if (sum < 2.0f * (float)M_PI) {
        return chara->GetPosition();
    }
    float scale = 2.0f * (float)M_PI / sum;
    if (center == chara) {
        return chara->GetPosition();
    }
    int index = num - 1;
    for (; index >= 0; index--) {
        if (list[index].mChara == center) {
            index--;
            break;
        }
    }
    float offset = 0.5f * (scale * center->GetSurroundZocAngle());
    bool reached = false;
    while (true) {
        if (index < 0) {
            index = num - 1;
        }
        const CharaTask::SurroundChara& surround = list[index];
        if (atn::NormalizeAngle(angle - surround.mAngle) < 0.0f) {
            break;
        }
        offset += 0.5f * (scale * surround.mChara->GetSurroundZocAngle());
        if (surround.mChara == chara) {
            reached = true;
            break;
        }
        offset += 0.5f * (scale * surround.mChara->GetSurroundZocAngle());
        index--;
    }
    if (reached) {
        atn::Vector3 position(0.0f, 0.0f, chara->mAITable->mBattleMoveRange);
        position.Transform(atn::RotMatrix('y', atn::NormalizeAngle(rotation + angle - offset)));
        atn::Vector3 result = target->GetPosition() + position;
        result.y = chara->GetPosition().y;
        return result;
    }
    for (index = 0; index < num; index++) {
        if (list[index].mChara == center) {
            index++;
            break;
        }
    }
    float offsetNext = 0.5f * (scale * center->GetSurroundZocAngle());
    bool reachedNext = false;
    while (true) {
        if (index >= num) {
            index = 0;
        }
        const CharaTask::SurroundChara& surround = list[index];
        if (atn::NormalizeAngle(angle - surround.mAngle) >= 0.0f) {
            break;
        }
        offsetNext += 0.5f * (scale * surround.mChara->GetSurroundZocAngle());
        if (surround.mChara == chara) {
            reachedNext = true;
            break;
        }
        offsetNext += 0.5f * (scale * surround.mChara->GetSurroundZocAngle());
        index++;
    }
    if (reachedNext) {
        atn::Vector3 position(0.0f, 0.0f, chara->mAITable->mBattleMoveRange);
        position.Transform(atn::RotMatrix('y', atn::NormalizeAngle(rotation + angle + offsetNext)));
        atn::Vector3 result = target->GetPosition() + position;
        result.y = chara->GetPosition().y;
        return result;
    }
    return chara->GetPosition();
}

// 0x80109F7C
void BattleTask::UpdateEnemyNotice() {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_PLAY &&
        GameTask::instance_->IsBattle()) {
        return;
    }
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player == 0) {
        return;
    }
    for (int i = 0; i < mCharaNum; i++) {
        BattleCharaTask* chara = mHate[i].mChara;
        const db::AITable* param = chara->GetAITable();
        if (!chara->IsLiving() || !chara->IsEnemy() || chara->GetAIData()->mBattleMode > 0 ||
            param == 0 || chara->GetAIData()->mPick.HasState()) {
            continue;
        }
        switch (chara->GetSpecialType()) {
            case SpecialEnemyBase::TYPE_EM002:
            case SpecialEnemyBase::TYPE_EM205:
            case SpecialEnemyBase::TYPE_EM_SEA_LIZERD:
            case SpecialEnemyBase::TYPE_EM_LIZERD_BLADE:
                break;
            default:
                if (chara->GetSpecialType() > SpecialEnemyBase::TYPE_NONE) {
                    continue;
                }
                break;
        }
        int found = 0;
        if ((player->GetPosition() - chara->GetPosition()).GetSquareLength() <
            param->mBattleModeRange * param->mBattleModeRange) {
            found = 1;
        }
        if (chara->GetStatus()->GetMaxHP() - chara->GetStatus()->mHP > 0.01f) {
            found = 1;
        }
        if (found <= 0) {
            for (int j = 0; j < mCharaNum; j++) {
                const CharaTask* other = mHate[j].mChara;
                if (other == chara || other->IsFreezeTask() || other->mAIData.mBattleMode == 0) {
                    continue;
                }
                if ((chara->GetPosition() - other->GetPosition()).GetSquareLength() <
                    param->mNoticeBattleRange * param->mNoticeBattleRange) {
                    int action = other->GetCtrlModeSub();
                    if (other->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                        (other->IsAttackAction() || action == CharaTask::CTRL_SUB_CHANT ||
                         action == CharaTask::CTRL_SUB_MAGIC)) {
                        found = 1;
                        break;
                    }
                    if (chara->IsSameSide(other, 1) && other->mStatus.GetMaxHP() - other->mStatus.mHP > 0.01f) {
                        found = other->mAIData.mBattleMode;
                        break;
                    }
                }
            }
        }
        if (found > 0) {
            chara->GetAIData()->mBattleMode = found;
            chara->StopPointMove();
        }
    }
}

// 0x8010A308
void BattleTask::PlaySplash(const atn::Vector3& start, const atn::Vector3& end, float radius) {
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
        entry.mAttribute != 0 && entry.mAttribute->mId == COLLI_ATTR_WATER_SURFACE) {
        enum { SMALL, LARGE, TOWN } type;
        if (radius < 6.0f) {
            type = SMALL;
        } else {
            type = LARGE;
        }
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 &&
            GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_TOWN) {
            type = TOWN;
        }
        float scale = 1.0f;
        if (radius > 8.0f) {
            scale = radius / 8.0f;
        }
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mSplashEfp[type], entry.mContact, atn::constant::VEC3_ZERO, scale);
        atn::SE::Play(SE_NAME[23], entry.mContact, 1.0f, 0, -1);
    }
}

// 0x8010A4A8
void BattleTask::SetSurroundEffect(CharaTask* chara) {
    for (unsigned int i = 0; i < mSurroundMarks.size(); i++) {
        if (mSurroundMarks[i].mChara == chara) {
            mSurroundMarks[i].mTimer = 1;
            return;
        }
    }
    if (mSurroundMarks.full()) {
        return;
    }
    SurroundInfo entry;
    entry.mChara = chara;
    entry.mTimer = 1;
    entry.mLoopStarted = 0;
    mSurroundMarks.push_back(entry);
    bool enemy;
    if (PlayerManager::instance_ != 0 && PlayerManager::instance_->GetCharaTop() != 0) {
        enemy = !chara->IsSameSide(PlayerManager::instance_->GetCharaTop(), 1);
    } else {
        enemy = chara->IsEnemy();
    }
    if (chara->GetStatus()->CheckCondition(CharaStatus::COND_CHARM) ||
        chara->GetStatus()->CheckCondition(CharaStatus::COND_SHADE)) {
        enemy = !enemy;
    }
    int no = enemy ? 0 : 1;
    float scale = GetSurroundEffectScale(chara);
    atn::eff::nbEffGroup(chara, 1001);
    atn::EffectManager::instance_->PlayEfp(mSurroundEfp[no][0], chara->GetModel(), 0, atn::constant::VEC3_ZERO,
                                           atn::constant::VEC3_ZERO, scale, atn::Color(1.0f, 1.0f, 1.0f, 1.0f), -1, -1,
                                           1);
    PopupTask::PopupText param;
    param.mType = PopupTask::TYPE_SURROUND;
    param.mText = GameTextList::instance_->GetText(ID_POPUP_SURROUND);
    param.mPosition.Set(0.0f, 3.0f, 0.0f);
    param.mNode = chara->GetModel()->GetNodeMatrix("neck");
    if (param.mNode == 0) {
        param.mNode = &chara->GetModel()->GetMatrix();
        float height = chara->mCollisionHeight;
        param.mPosition.y += height;
    }
    param.mEndFrame = 40.0f;
    param.mValue = enemy ? 0xFF6496E6 : 0xFFFF2020;
    param.mSizeType = PopupTask::SIZE_SMALL;
    PopupTask::instance_->PushPopup(param);
    if (chara->IsPlayer() && GameTask::instance_ != 0 &&
        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_DG010_PROGRESS) >= 7) {
        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_SURROUND);
    }
}

// 0x8010A868
void BattleTask::UpdateSurroundEffects() {
    for (SurroundInfo* entry = mSurroundMarks.begin(); entry != mSurroundMarks.end();) {
        bool enemy = entry->IsEnemy();
        if (entry->mTimer <= 0) {
            int no = enemy ? 0 : 1;
            float scale = GetSurroundEffectScale(entry->mChara);
            atn::EffectManager::instance_->GroupClear(entry->mChara, 1001, 0);
            atn::EffectManager::instance_->GroupClear(entry->mChara, 1002, 0);
            atn::eff::nbEffGroup(0, 0);
            const atn::ModelBase* model = entry->mChara->GetModel();
            atn::EffectManager::instance_->PlayEfp(mSurroundEfp[no][2], model, 0, atn::constant::VEC3_ZERO,
                                                   atn::constant::VEC3_ZERO, scale, atn::Color(1.0f, 1.0f, 1.0f, 1.0f),
                                                   -1, -1, 1);
            mSurroundMarks.erase(entry);
        } else {
            entry->mTimer--;
            if (entry->mLoopStarted == 0 && !atn::EffectManager::instance_->GroupCheck(entry->mChara, 1001)) {
                int no = enemy ? 0 : 1;
            float scale = GetSurroundEffectScale(entry->mChara);
                atn::eff::nbEffGroup(entry->mChara, 1002);
                const atn::ModelBase* model = entry->mChara->GetModel();
                atn::EffectManager::instance_->PlayEfp(mSurroundEfp[no][1], model, 0, atn::constant::VEC3_ZERO,
                                                       atn::constant::VEC3_ZERO, scale,
                                                       atn::Color(1.0f, 1.0f, 1.0f, 1.0f), -1, -1, 1);
                entry->mLoopStarted = 1;
            }
            entry++;
        }
    }
}

// 0x8010AB34
void BattleTask::AddReplayMorale() {
    AddFriendMorale(mMoraleReplay);
}

// 0x8010AB94
void BattleTask::AddAttractHateMorale() {
    AddFriendMorale(mMoraleAttractHate);
}

// 0x8010ABF4
void BattleTask::StartBattlePower() {
    mMorale = 0.0f;
    UpdateBattlePower();
    mBaseBattlePower = mBattlePower;
    UpdateSituation();
}

// 0x8010AC60
void BattleTask::EndBattlePower() {
    mBaseBattlePower.Clear();
    for (int i = 0; i < mCharaNum; i++) {
        HateStruct* hate = &mHate[i];
        if (hate->mChara != 0 && hate->mChara->GetAIData()->mTargetGimmick != 0) {
            hate->mChara->GetAIData()->mTargetGimmick = 0;
        }
        hate->mIsStolen = false;
    }
    SetHateAttRange(40);
}

// 0x8010ACCC
void BattleTask::UpdateBattlePower() {
    mPrevBattlePower = mBattlePower;
    mBattlePower.Clear();
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->IsFreezeTask() && player->mStatus.mLife > 0 && !player->IsUntargetable() && player->mAiNo != 0) {
            float rate = (float)player->mStatus.mLife / player->mStatus.mBaseParam.mMaxLife;
            mBattlePower.mPlayerPower += (int)(rate * player->mStatus.mBaseParam.mLv);
            mBattlePower.mPlayerNum++;
        }
    }
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if ((enemy->IsLiving() ||
             enemy->CheckFlag(CharaTask::CHARA_FLAG_REINFORCE)) &&
             !enemy->IsUntargetable() && enemy->GetAiNo() != 0) {
            mBattlePower.mEnemyPower += enemy->GetStatus()->mBaseParam.mLv;
            if (enemy->IsBoss() == 1) {
                mBattlePower.mHasBoss = true;
            }
            mBattlePower.mEnemyNum++;
        }
    }
}

// 0x8010AEF4
void BattleTask::UpdateSituation() {
    mPrevSituation = mSituation;
    if (GameTask::instance_ != 0 && GameTask::instance_->IsBattle()) {
        if (mBattlePower.IsBattle() && mBaseBattlePower.IsBattle() && !mBattlePower.mHasBoss) {
            if ((mBaseBattlePower.mEnemyNum >= 3 && mBaseBattlePower.mEnemyPower / 2 >= mBattlePower.mEnemyPower) ||
                (mBaseBattlePower.mPlayerNum >= 2 && mBaseBattlePower.mPlayerPower * 2 <= mBattlePower.mPlayerPower)) {
                mSituation = SITUATION_ADVANTAGE;
                mBaseBattlePower = mBattlePower;
            } else if ((mBaseBattlePower.mPlayerNum >= 3 &&
                        mBaseBattlePower.mPlayerPower / 2 >= mBattlePower.mPlayerPower) ||
                       (mBaseBattlePower.mEnemyNum >= 2 &&
                        mBaseBattlePower.mEnemyPower * 2 <= mBattlePower.mEnemyPower)) {
                mSituation = SITUATION_DISADVANTAGE;
                mBaseBattlePower = mBattlePower;
            }
            if (!mBaseBattlePower.IsBattle() && mBattlePower.IsBattle()) {
                mBaseBattlePower = mBattlePower;
            }
        }
    } else {
        mSituation = SITUATION_NONE;
        if (mBaseBattlePower.IsBattle()) {
            mBaseBattlePower.Clear();
        }
    }
}

// 0x8010B180
bool BattleTask::CanShootArea(const CharaTask* attacker, const CharaTask* target) {
    if (attacker == 0 || target == 0 || !GameTask::instance_->IsShootAreaEnabled()) {
        return true;
    }
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene == 0) {
        return true;
    }
    int attackerArea = attacker->mAIData.mAreaID;
    int targetArea = target->mAIData.mAreaID;
    if (attackerArea > 0 && targetArea > 0 && attackerArea != targetArea) {
        const gs::AiArea* area = scene->FindAiArea(attackerArea);
        if (area != 0 && area->mShootAreaID >= 0 && area->mShootAreaID != targetArea) {
            return false;
        }
    }
    return true;
}

// 0x8010B250
float BattleTask::CalcForce(int power, const AttackInfo* info) {
    if (info != 0 && info->mSkill != 0 && info->mAttacker != 0 && info->mTarget != 0 &&
        info->mKind != AttackInfo::KIND_BULLET) {
        int rate = info->mTarget->GetStatus()->CalcBuffSPTotal(db::wp::SP_TYPE_DWALL, -1);
        if (rate > 0) {
            int random = rand() % 100;
            if (rate > random) {
                if (power > 0) {
                    power = MAX(power - 1, 1);
                } else {
                    power = 0;
                }
            }
        } else if (rate < 0) {
            int random = rand() % 100;
            if (-rate > random) {
                power += 2;
            }
        }
    }
    static const float force[16] = {0.0f,  0.2f,  4.0f,  6.0f,  8.0f,  10.0f, 12.0f, 14.0f,
                                    16.0f, 18.0f, 20.0f, 22.0f, 24.0f, 26.0f, 28.0f, 30.0f};
    int no = MIN(MAX(power, 0), 15);
    return force[no];
}

// 0x8010B398
bool BattleTask::AddHitSPs(AttackInfo& info) {
    bool result = false;
    CharaTask* attacker = info.mAttacker;
    CharaTask* target = info.mTarget;
    if (attacker == 0 || target == 0) {
        return false;
    }
    int kind = info.mKind;
    atn::Vector3 position = info.mHitPosition;
    unsigned int flags = info.mFlags;
    const Arms* arms = GetAttackArms(attacker);
    if (arms == 0 || arms->GetParam() == 0) {
        return false;
    }
    const db::Skill* skill = info.mSkill;
    CharaStatus* status = attacker->GetStatus();
    const CharaStatus* targetStatus = target->GetStatus();
    if (mSPAttacker != 0) {
        attacker = mSPAttacker;
        arms = GetAttackArms(attacker);
    }
    status->mSPs.clear();
    if (mDisableSP != 0) {
        return false;
    }
    if (info.mSkill != 0 && (info.mSkill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP &&
        !info.mSkill->mCondition.Check(CharaStatus::COND_SLIP)) {
        return false;
    }
    if (TownTask::instance_ != 0) {
        return false;
    }
    if (status->FindBuffSP(db::wp::SP_TYPE_STRIKE_WEAPON) != 0) {
        status->AddSP(*status->FindBuffSP(db::wp::SP_TYPE_STRIKE_WEAPON)->mSP);
    }
    if (status->FindBuffSP(db::wp::SP_TYPE_BOOST_SWORD) != 0) {
        status->AddSP(*status->FindBuffSP(db::wp::SP_TYPE_BOOST_SWORD)->mSP);
    }
    if (status->FindBuffSP(db::wp::SP_TYPE_ENCHANT_SWORD) != 0 && (kind == 0 || IsThrustSkill(skill))) {
        status->AddSP(*status->FindBuffSP(db::wp::SP_TYPE_ENCHANT_SWORD)->mSP);
    }
    if (status->FindBuffSP(db::wp::SP_TYPE_DIFFUSIONX) != 0 && skill != 0 &&
        (skill->mFlags & db::Skill::FLAG_DIFFUSION) == db::Skill::FLAG_DIFFUSION) {
        status->AddSP(*status->FindBuffSP(db::wp::SP_TYPE_DIFFUSIONX)->mSP);
    }
    if (targetStatus->FindBuffSP(db::wp::SP_TYPE_PERFECT_GUARD) != 0) {
        const db::wp::BuffSP* buff = targetStatus->FindBuffSP(db::wp::SP_TYPE_PERFECT_GUARD);
        int rate = targetStatus->CalcBuffSPRateTotal(db::wp::SP_TYPE_PERFECT_GUARD, -1);
        if (rate > rand() % 100 && skill != 0 &&
            (skill->mFlags & db::Skill::FLAG_IGNORE_GUARD) != db::Skill::FLAG_IGNORE_GUARD) {
            status->AddSP(*buff->mSP);
        }
    }
    if (targetStatus->FindBuffSP(db::wp::SP_TYPE_HP_REC) != 0) {
        for (unsigned int i = 0; i < targetStatus->GetBuffSPs().size(); i++) {
            const db::wp::BuffSP& buff = targetStatus->GetBuffSPs()[i];
            if (buff.mSP->mType == db::wp::SP_TYPE_HP_REC && buff.mSP->mRate > rand() % 100 &&
                (buff.mSP->mCondition != db::wp::SP_COND_GUARD ||
                 (skill->mFlags & db::Skill::FLAG_IGNORE_GUARD) != db::Skill::FLAG_IGNORE_GUARD)) {
                status->AddSP(*buff.mSP);
            }
        }
    }
    for (int i = 0; i < 2; i++) {
        if (arms->CheckSPHit(i, kind, position, flags, attacker, target, skill)) {
            const db::wp::SP& sp = arms->GetParam()->mSPs[i];
            if (sp.mRate > rand() % 100) {
                status->AddSP(sp);
            }
        }
    }
    const CrossbowMenuTask* menu = CoopPlayers::GetCrossbowMenu(attacker);
    if (attacker->IsPlayer() && attacker->HasCrossbow() && menu != 0) {
        const db::Item* item = db::GetItem(menu->mItemIds[menu->mCursor]);
        if (item != 0) {
            for (int i = 0; i < 2; i++) {
                const db::wp::SP& sp = item->mSPs[i];
                if (CheckSPHitCondition(sp, kind, position, flags, attacker, target, 0) && sp.mRate > rand() % 100) {
                    status->AddSP(sp);
                }
            }
        }
    }
    if (arms->GetParam()->mCategory == ArmsParam::CATEGORY_SWORD) {
        int number = arms->GetParam()->mNumber % 1000;
        if (399 <= number && number <= 405) {
            db::wp::SP sp;
            sp.mType = db::wp::SP_TYPE_ENCHANT_SWORD;
            sp.mValue = CharaParam::ATTRIBUTE_STAR;
            sp.mCondition = db::wp::SP_COND_ATTACK;
            sp.mArgument = 0;
            sp.mRate = 100;
            if (CheckSPHitCondition(sp, kind, position, flags, attacker, target, skill)) {
                status->AddSP(sp);
            }
        }
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_CHARM) != 0 &&
        (targetStatus->mImmuneCondition & CharaStatus::COND_CHARM) != 0) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_CHARM, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_POISON_MILD) != 0 &&
        ((targetStatus->mImmuneCondition & CharaStatus::COND_WEAK_POISON) != 0 ||
         (targetStatus->mImmuneCondition & CharaStatus::COND_POISON) != 0 || target->IsBoss() == 1)) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_POISON_MILD, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_PARA) != 0 &&
        (targetStatus->mImmuneCondition & CharaStatus::COND_PARALYSIS) != 0) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_PARA, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_POISON) != 0 &&
        ((targetStatus->mImmuneCondition & CharaStatus::COND_POISON) != 0 || target->IsBoss() == 1)) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_POISON, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_STONE) != 0 &&
        (targetStatus->mImmuneCondition & CharaStatus::COND_STONE) != 0) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_STONE, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_SLEEP) != 0 &&
        (targetStatus->mImmuneCondition & CharaStatus::COND_SLEEP) != 0) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_SLEEP, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_BETOBETO) != 0 &&
        (targetStatus->mImmuneCondition & CharaStatus::COND_BETOBETO) != 0) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_BETOBETO, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_SILENCE) != 0 &&
        (targetStatus->mImmuneCondition & CharaStatus::COND_SILENCE) != 0) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_SILENCE, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_FURAFURA) != 0 &&
        (targetStatus->mImmuneCondition & CharaStatus::COND_DIZZY) != 0) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_FURAFURA, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_PARA) != 0 &&
        (targetStatus->CheckCondition(CharaStatus::COND_STONE) ||
         targetStatus->CheckCondition(CharaStatus::COND_SHADE) ||
         targetStatus->CheckCondition(CharaStatus::COND_DIZZY) ||
         targetStatus->CheckCondition(CharaStatus::COND_CHARM) ||
         targetStatus->CheckCondition(CharaStatus::COND_SLEEP))) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_PARA, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_CHARM) != 0 &&
        (targetStatus->CheckCondition(CharaStatus::COND_STONE) ||
         targetStatus->CheckCondition(CharaStatus::COND_SHADE) ||
         targetStatus->CheckCondition(CharaStatus::COND_DIZZY) ||
         targetStatus->CheckCondition(CharaStatus::COND_PARALYSIS) ||
         targetStatus->CheckCondition(CharaStatus::COND_SLEEP))) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_CHARM, -1);
    }
    if (status->FindWeaponSP(db::wp::SP_TYPE_IGNORE_DEF) != 0 && target->IsBoss() == 1) {
        status->RemoveWeaponSP(db::wp::SP_TYPE_IGNORE_DEF, -1);
    }
    for (unsigned int i = 0; i < status->GetSPs().size(); i++) {
        const db::wp::SP& sp = status->GetSPs()[i];
        bool enable = true;
        if (sp.mCondition == db::wp::SP_COND_CRITICAL) {
            enable = false;
        }
        if (sp.mType == db::wp::SP_TYPE_HANA) {
            enable = false;
        }
        if (sp.mType == db::wp::SP_TYPE_ENCHANT_SWORD) {
            enable = false;
        }
        if (sp.mCondition == db::wp::SP_COND_HEADSHOOT) {
            enable = false;
        }
        if (sp.mType == db::wp::SP_TYPE_SNATCH) {
            enable = false;
        }
        if (sp.mType == db::wp::SP_TYPE_DIFFUSIONX &&
            (info.mSkill == 0 || (info.mSkill->mFlags & db::Skill::FLAG_DIFFUSION) != db::Skill::FLAG_DIFFUSION)) {
            enable = false;
        }
        if (sp.mCondition == db::wp::SP_COND_AT_DEFEAT) {
            enable = false;
        }
        if (enable) {
            result = true;
        }
        if (sp.mType != db::wp::SP_TYPE_SNATCH) {
            AddWeaponSPLog(&sp, attacker);
        }
    }
    return result;
}

// 0x8010C00C
void BattleTask::CalcWeaponPassiveSp(CharaTask* chara) {
    if (!chara->IsUntargetable() &&
        (chara->IsPlayer() || chara->IsFriend())) {
        const Arms* arms[2] = {chara->GetMainArms(), chara->mSubArms};
        for (int i = 0; i < sizeof(arms) / sizeof(arms[0]); i++) {
            const Arms* weapon = arms[i];
            if (weapon == 0 || weapon->GetParam() == 0) {
                continue;
            }
            for (int j = 0; j < 2; j++) {
                if (weapon->CheckSPChara(j, chara)) {
                    const db::wp::SP& sp = weapon->GetParam()->mSPs[j];
                    db::wp::BuffSP buff(&sp, (uintptr_t)weapon, chara, 1, 0);
                    if (sp.mType == db::wp::SP_TYPE_P_DEF || sp.mType == db::wp::SP_TYPE_P_MDEF ||
                        sp.mType == db::wp::SP_TYPE_P_POWUP) {
                        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                             player = player->GetNext()) {
                            if (!player->IsUntargetable() && player->IsSameSide(chara, 1)) {
                                player->GetStatus()->AddBuffSP(buff, 1);
                            }
                        }
                    } else {
                        chara->GetStatus()->AddBuffSP(buff, 1);
                    }
                }
            }
            if (weapon->GetParam()->mCategory == ArmsParam::CATEGORY_CROSSBOW && chara->mArmsNo >= 1) {
                const Arms* sub = chara->mTempArms != 0 ? chara->mTempArms : chara->GetArmsList()[0];
                if (sub != 0) {
                    for (int j = 0; j < 2; j++) {
                        if (sub->CheckSPChara(j, chara)) {
                            const db::wp::SP& sp = sub->GetParam()->mSPs[j];
                            if (sp.mType == db::wp::SP_TYPE_BOOST_ARROW) {
                                db::wp::BuffSP buff(&sp, (uintptr_t)sub->GetParam(), chara, 1, 0);
                                chara->GetStatus()->AddBuffSP(buff, 1);
                            }
                        }
                    }
                }
                if (MP::Manager2::instance_ != 0) {
                    const Arms* third =
                        chara->mTempArms == 0 && chara->mArms.size() >= 3 ? chara->GetArmsList()[2] : 0;
                    if (third != 0 && third->GetParam() != 0 &&
                        third->GetParam()->mCategory == ArmsParam::CATEGORY_SWORD) {
                        for (int j = 0; j < 2; j++) {
                            if (third->CheckSPChara(j, chara)) {
                                const db::wp::SP& sp = third->GetParam()->mSPs[j];
                                if (sp.mType == db::wp::SP_TYPE_BOOST_ARROW) {
                                    db::wp::BuffSP buff(&sp, (uintptr_t)third->GetParam(), chara, 1, 0);
                                    chara->GetStatus()->AddBuffSP(buff, 1);
                                }
                            }
                        }
                    }
                }
            }
        }
        for (int i = 0; i < 4; i++) {
            const Protector* equip = chara->GetProtector(i);
            if (equip == 0 || equip->GetEquipParam() == 0) {
                continue;
            }
            for (int j = 0; j < 2; j++) {
                const db::wp::SP& sp = equip->GetEquipParam()->mSPs[j];
                if (CheckSPCharaCondition(sp, chara)) {
                    db::wp::BuffSP buff(&sp, (uintptr_t)equip->GetEquipParam(), chara, 1, 0);
                    if (sp.mType == db::wp::SP_TYPE_P_DEF || sp.mType == db::wp::SP_TYPE_P_MDEF ||
                        sp.mType == db::wp::SP_TYPE_P_POWUP) {
                        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                             player = player->GetNext()) {
                            if (!player->IsUntargetable() && player->IsSameSide(chara, 1)) {
                                player->GetStatus()->AddBuffSP(buff, 1);
                            }
                        }
                    } else {
                        chara->GetStatus()->AddBuffSP(buff, 1);
                    }
                }
            }
        }
    }
}

// 0x8010C3E4
void BattleTask::UpdateHelpData() {
    for (int i = 0; i < mCharaNum; i++) {
        HelpData& values = mHelpData[i];
        CharaTask* chara = GetChara(i);
        if (!chara->IsLiving()) {
            memset(&values, 0, sizeof(values));
            continue;
        }
        for (int j = 0; j < mCharaNum; j++) {
            CharaTask* other = GetChara(j);
            values.mValues[j] = 0;
            if (chara == other || other->IsFreezeTask() || other->IsUntargetable() || !chara->IsSameSide(other, 1) ||
                !chara->IsSameSide(other, 1)) {
                continue;
            }
            int value = 0;
            if (other->IsLiving()) {
                value = 100.0f * (1.0f - other->GetStatus()->GetHPRate());
            }
            float distance = (other->GetPosition() - chara->GetPosition()).GetLength();
            value += (int)(100.0f * MIN(MAX((200.0f - distance) / 200.0f, 0.0f), 1.0f));
            if (chara->GetParam() != 0 && other->GetParam() != 0) {
                int type = chara->GetParam()->mJobType;
                int otherType = other->GetParam()->mJobType;
                if (type == CharaParam::JOB_TYPE_SWORD || type == CharaParam::JOB_TYPE_DOUBLE_SWORD) {
                    if (otherType != CharaParam::JOB_TYPE_SWORD && otherType != CharaParam::JOB_TYPE_DOUBLE_SWORD &&
                        !other->IsPlayer()) {
                        value += 200;
                    }
                    value += (int)(100.0f * MIN(MAX(other->mTargetedNum / 3.0f, 0.0f), 1.0f));
                } else if (otherType == CharaParam::JOB_TYPE_SWORD || otherType == CharaParam::JOB_TYPE_DOUBLE_SWORD ||
                           other->IsPlayer()) {
                    value += 200;
                }
            }
            if (chara->IsFriend() && other->IsFriend()) {
                int type = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
                int otherType = db::GetPlayerTypeFromCharaId(other->GetCharaId());
                if (type == db::PLAYER_TYPE_KANAN || type == db::PLAYER_TYPE_AL ||
                    type == db::PLAYER_TYPE_KANAN_TORN_DRESS) {
                    if (otherType == db::PLAYER_TYPE_ELZA) {
                        value += 200;
                    }
                } else if (type == db::PLAYER_TYPE_JACKAL) {
                    if (otherType == db::PLAYER_TYPE_KANAN || otherType == db::PLAYER_TYPE_AL ||
                        otherType == db::PLAYER_TYPE_KANAN_TORN_DRESS || otherType == db::PLAYER_TYPE_MANAMIA) {
                        value += 100;
                    } else if (otherType == db::PLAYER_TYPE_SEIREN) {
                        value += 200;
                    }
                } else if (type == db::PLAYER_TYPE_SEIREN) {
                    if (otherType == db::PLAYER_TYPE_JACKAL) {
                        value += 200;
                    }
                }
            }
            if (value == 0 && other->IsPlayer()) {
                value = 1;
            }
            values.mValues[j] = value;
        }
    }
}

// 0x8010C948
CharaTask* BattleTask::GetHelpTarget(const CharaTask* chara) {
    int index = GetCharaIndex(chara);
    if (index < 0) {
        return 0;
    }
    const HelpData& help = mHelpData[index];
    int highest = 0;
    int highestIndex = -1;
    for (int i = 0; i < mCharaNum; i++) {
        if (highest < help.mValues[i]) {
            highest = help.mValues[i];
            highestIndex = i;
        }
    }
    return GetChara(highestIndex);
}

// 0x8010CA24
float BattleTask::GetSpeedUpChargeRate() {
    return 2.4f;
}

// 0x8010CA2C
float BattleTask::GetSpeedUpAttackBonus() {
    return 0.15f;
}

// 0x8010CA34
float BattleTask::GetSpeedUpMotionRate() {
    return 1.5f;
}

// 0x8010CA3C
float BattleTask::CalcMoveSpeed(const CharaTask* chara, float speed) {
    speed += chara->mStatus.CalcBuffSPTotal(db::wp::SP_TYPE_SPEEDUP, -1) / 100.0f;
    if (chara->mStatus.FindBuffSP(db::wp::SP_TYPE_OVERWEIGHT) != 0) {
        speed *= 0.7f;
    }
    if ((chara->mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        speed *= 1.5f;
        if (chara->IsEnemy() && chara->GetGuard()) {
            speed *= 1.5f;
        }
    }
    if (chara->IsPlayer()) {
        speed = MIN(2.2f, speed);
    }
    return speed;
}

// 0x8010CB2C
float BattleTask::CalcChantSpeed(const CharaTask* chara, float speed) {
    speed *= 1.0f + chara->mStatus.mBaseParam.mAgi / 2000.0f;
    if (chara->mType == CharaTask::TYPE_PLAYER || chara->mType == CharaTask::TYPE_FRIEND) {
        speed *= chara->HasBufferedSkill(db::SKILL_ID_CURE_BOOST, 0) ? 2.0f : 1.4f;
    }
    speed *= chara->mStatus.GetMotionSpeedRate();
    speed += speed * chara->mStatus.CalcBuffSPTotal(db::wp::SP_TYPE_CASTUP, -1) / 100.0f;
    if ((chara->mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        speed *= 2.4f;
    }
    if (chara->IsPlayer() || chara->IsFriend()) {
        if ((GameTask::instance_ != 0 && !GameTask::instance_->IsGatheringEnabled()) ||
            (PlayerManager::instance_ != 0 && PlayerManager::instance_->GetCharaTop() != 0 &&
             (PlayerManager::instance_->GetCharaTop()->GetAttractHate() ||
              PlayerManager::instance_->GetCharaTop() !=
              PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_ELZA)))) {
            speed *= 2.0f;
        }
        if (chara->IsPlayer() && MP::Manager2::instance_ != 0) {
            speed *= 1.4f;
        }
    }
    return speed;
}

// 0x8010CCD0: the caller leaves the character in r4
float BattleTask::GetPlayerMPRecoveryRate(const CharaTask* chara) {
    return 0.75f;
}

// 0x8010CCD8
float BattleTask::GetMagicTension(const CharaTask* chara) {
    if (chara == 0 || chara->IsEnemy()) {
        return 0.0f;
    }
    float value = 2.0f * mTensionMagicAttack;
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player != 0 && player->GetAttractHate()) {
        value *= 1.5f;
    }
    return value;
}

// 0x8010CD3C
bool BattleTask::CheckAutoSkill(int skillGrowth, const CharaTask* chara, const CharaTask* target) {
    switch (skillGrowth) {
    case db::SKILL_GROWTH_GUARD_COUNTER:
    case db::SKILL_GROWTH_GUARD_COUNTER_2:
        if (chara != 0 && chara->mCtrlMode != CharaTask::CONTROL_MODE_PROGRAM &&
            chara->mStatus.IsLearnedSkill(skillGrowth, 0) && rand() % 100 < 15) {
            return true;
        }
        break;
    case db::SKILL_GROWTH_STEAL:
        if (chara != 0 && target != 0 && chara->mStatus.IsLearnedSkill(db::SKILL_GROWTH_STEAL, 0)) {
            int treasureId = target->mParam != 0 ? target->mParam->mTreasureId : 0;
            if (treasureId > 0 && rand() % 100 < 5) {
                return true;
            }
        }
        break;
    case db::SKILL_GROWTH_MAGIC_GUARD:
    case db::SKILL_GROWTH_MAGIC_GUARD_2:
        if (chara != 0 &&
            (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PLAYER ||
             chara->GetCtrlMode() == CharaTask::CONTROL_MODE_AI) &&
            (chara->GetParam()->mJobType == CharaParam::JOB_TYPE_SWORD ||
             chara->GetParam()->mJobType == CharaParam::JOB_TYPE_ARCHER ||
             chara->GetParam()->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD) &&
            (chara->mProvoking || rand() % 100 < 15)) {
            return true;
        }
        break;
    case db::SKILL_GROWTH_UTSUSEMI:
        if (chara != 0 && chara->mStatus.IsLearnedSkill(db::SKILL_GROWTH_UTSUSEMI, 0) && rand() % 100 < 30) {
            return true;
        }
        break;
    }
    return false;
}

// 0x8010CF28
void BattleTask::StartAutoSkill(int skillGrowth, CharaTask* chara, CharaTask* target) {
    switch (skillGrowth) {
    case db::SKILL_GROWTH_STEAL:
        if (chara != 0 && target != 0) {
            int treasureId = target->GetParam() != 0 ? target->GetParam()->mTreasureId : 0;
            if (treasureId > 0) {
                HateStruct* hate = GetHateStruct(target);
                if (hate != 0 && !hate->mIsStolen) {
                    int index = CalcTreasureBoxPatternIndex(treasureId, 1);
                    int itemId = 0;
                    int num = 0;
                    if (Inventory::instance_->AddTreasureBoxItem(treasureId, 0, index, 0, 0, &itemId, &num, 0) &&
                        itemId > 0 &&
                        num > 0) {
                        hate->mIsStolen = true;
                        wchar_t text[256];
                        const db::Item* item = db::GetItem(itemId);
                        if (item != 0) {
                            const db::CharaIdTable* data = chara->GetCharaIdTable();
                            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_SKL_STEAL), data->mName,
                                          item->mName, num);
                        } else {
                            atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_NO_ITEM), itemId);
                        }
                        if (Config::instance_->mLogMessageMode > Config::LOG_MESSAGE_OFF &&
                            LogMessageTask::instance_ != 0) {
                            LogMessageTask::instance_->AddMessage(text, 0xFFFFCCFF, 0, 0);
                        }
                        atn::SE::Play(SE_NAME[21], 1.0f, 0, -1);
                        if (GameUI::instance_ != 0) {
                            GameUI::instance_->StartItemGet(itemId, num, 1);
                        }
                    }
                }
            }
        }
        break;
    case db::SKILL_GROWTH_MAGIC_GUARD:
    case db::SKILL_GROWTH_MAGIC_GUARD_2:
    case db::SKILL_GROWTH_MAGIC_REFLECT:
    case db::SKILL_GROWTH_MAGIC_REFLECT_2:
        if (chara != 0 && !chara->IsPlayer()) {
            AddLogEvent(LOG_EVENT_FRIEND_GROWTH_SKILL, chara, skillGrowth, 0);
        }
        break;
    case db::SKILL_GROWTH_UTSUSEMI:
        if (chara != 0) {
            chara->StartAvoid(-chara->GetDirection() * 0.2f);
            const atn::Model* model = chara->GetModel();
            PlayApplyEfp(9009, 0, 0, model, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f,
                         atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
            PlayExplodeSe(9009, chara->GetPosition(), 1.0f);
            AddLogEvent(LOG_EVENT_FRIEND_GROWTH_SKILL, chara, skillGrowth, 0);
        }
        break;
    }
}

// 0x8010D320
void BattleTask::ShowArrow(atn::Vector3 position) {
    mArrowShown = 1;
    const atn::Camera& camera = atn::RenderManager::instance_->GetCamera();
    atn::Vector3 direction = camera.GetDirection();
    atn::Vector3 offset = position - camera.GetPosition();
    if (offset.IsZero()) {
        offset.Set(0.0f, 0.0f, 1.0f);
    }
    offset.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    atn::Matrix3x4 matrix = atn::RotMatrix('y', rotation.y);
    offset = offset - direction;
    offset.Transform(atn::GetInverse(matrix));
    offset.z = 0.0f;
    if (offset.IsZero()) {
        offset.Set(0.0f, 1.0f, 0.0f);
    }
    offset.Normalize();
    mArrowGoalDirection.Set(-offset.x, 0.0f, offset.y);
}

// 0x8010D770
bool BattleTask::IsThrustSkill(const db::Skill* skill) {
    if (skill != 0 &&
        (skill->mId == db::SKILL_ID_THRUST_MURUU || skill->mId == db::SKILL_ID_THRUST_SPIDER ||
         skill->mId == db::SKILL_ID_THRUST_KRAKEN ||
         skill->mId == db::SKILL_ID_THRUST_LAST_COCOON || skill->mId == db::SKILL_ID_THRUST_GHOUL_HEAD)) {
        return true;
    }
    return false;
}

// 0x8010D7B4
bool BattleTask::IsBurstArrow(const db::Skill* skill) {
    if (skill == 0) {
        return false;
    }
    if (skill->mId == db::SKILL_ID_GARGOYLE_KILLER || skill->mId == db::SKILL_ID_BURST_ARROW_ENEMY ||
        skill->mId == db::SKILL_ID_BURST_ARROW || skill->mId == db::SKILL_ID_BURST_ARROW_2 ||
        skill->mId == db::SKILL_ID_DESTRUCT_ARROW || skill->mId == db::SKILL_ID_WEAPON_BURST_ARROW) {
        return true;
    }
    return false;
}

// 0x8010D808
BattleTask::BetoModel::BetoModel() : mUsed(0), mModel(0x505), mChara(0) {}

// 0x8010D854
void BattleTask::BetoModel::ScaleNode(atn::Matrix3x4* matrix, const atn::NodeChunk& node,
                                      const atn::ModelNodeCallbackContext& context) {
    if (mChara != 0) {
        float scale = mChara->GetBetobetoScale();
        const atn::Matrix3x4* nodeMtx = mChara->GetModel()->GetNodeMatrix(node.mName);
        if (nodeMtx != 0) {
            atn::Vector3 position = atn::GetTranslation(*nodeMtx);
            matrix->m[0][3] = position.x;
            matrix->m[1][3] = position.y;
            matrix->m[2][3] = position.z;
            matrix->Scale(scale, scale, scale);
        }
    }
}
