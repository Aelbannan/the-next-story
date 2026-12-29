#include "Em201ZanGurgFinal.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "Arms.h"
#include "BattleTask.h"
#include "Config.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "HomingBullet.h"
#include "Inventory.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SkillEffectManager.h"
#include "atn/ColliBase.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "db/CharaParam.h"
#include "db/EquipParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// Parts of the model. The names of the tables are descriptive.
static const char* const sSwordNodes[4] = {"op_09_chain1", "op_09_chain2", "op_09_spike", "op_09_sword1"};
static const char* const sShieldNodes[3] = {"op_03_shield1", "op_03_shield2", "op_04_shield_dam_a"};
static const char* const sBrokenShieldNodes[5] = {"op_05_shield_dam_b1", "op_05_shield_dam_b2", "op_05_shield_dam_b3",
                                            "op_05_shield_dam_b4", "op_05_shield_dam_b5"};

// Kind of weapon that breaks the shield. The name is descriptive.
static inline bool IsShieldBreaker(const Arms* arms) {
    int number = arms->GetNumber();
    return number >= 0x1D5 && number <= 0x1DA;
}

Em201ZanGurgFinal::Em201ZanGurgFinal(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mTarget(0),
      mActionTimer(0),
      mSequence(0),
      mActionState(0),
      mUnk14C8(1.0f),
      mAttackCount(0),
      mUnk14D0(0),
      mExplosionTime(0),
      mExplosionEfpTime(0),
      mCenterPoint(0.0f, 0.0f, 0.0f),
      mAtkInterval(45),
      mGuardHitCount(0),
      mCatchHit(0),
      mShotDirection(0.0f, 0.0f, 0.0f),
      mAfterWarpAction(ACTION_MODE_DEFAULT),
      mMoveDirection(0.0f, 0.0f, 0.0f),
      mUnk153C(0.0f),
      mMoveDistance(0.0f),
      mIsDefeated(0),
      mDamageRotation(0.0f, 0.0f, 0.0f),
      mOwnSwordTaken(0),
      mSwordOut(0),
      mShieldBroken(0),
      mUnk1638(0),
      mIsFinalDefeated(0),
      mSwordAttention(0),
      mWatchSword(0),
      mThrowAtSeiren(1),
      mGuardTime(0),
      mBu040aEfpPlayed(0),
      mBu040aEfpWait(0),
      mDamagedCount(0),
      mDebugDisp(0) {
    memset(mComboOK, 0, sizeof(mComboOK));
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_zangurg_final.csv");
    atn::Csv csv(point->mUserData, strlen(point->mUserData));
    do {
        const char* cell = csv.GetNextCell();
        if (cell == 0 || strcmp(cell, "") == 0) {
            break;
        }
        if (strncmp(cell, "db_name=", 8) == 0) {
            name = cell + 8;
        }
    } while (csv.NextLine());
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    atn::MindowsFolder* folder = mMindows.CreateFolder("Em201ZanGurgFinal");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    mBs007aEfp.LoadRequest("/effect/ef_bs007a.efp");
    mBs065aEfp.LoadRequest("/effect/ef_bs065a.efp");
    mBs065cEfp.LoadRequest("/effect/ef_bs065c.efp");
    mBu031aEfp.LoadRequest("/effect/ef_bu031a.efp");
    mBs064aEfp.LoadRequest("/effect/ef_bs064a.efp");
    mBu032aEfp.LoadRequest("/effect/ef_bu032a.efp");
    mBu033aEfp.LoadRequest("/effect/ef_bu033a.efp");
    mBs063aEfp.LoadRequest("/effect/ef_bs063a.efp");
    mBu040aEfp.LoadRequest("/effect/ef_bu040a.efp");
    mBu040dEfp.LoadRequest("/effect/ef_bu040d.efp");
    mBu040eEfp.LoadRequest("/effect/ef_bu040e.efp");
    mBu040fEfp.LoadRequest("/effect/ef_bu040f.efp");
    mBu040hEfp.LoadRequest("/effect/ef_bu040h.efp");
    mBu040g01Eff.LoadRequest("/effect/ef_bu040g_01.eff");
    mWe006Efp.LoadRequest("ef_we006.efp");
    mBs073fEfp.LoadRequest("ef_bs073f.efp");
    mIsHomingTarget = 1;
    const ArmsParam* param = db::GetWeaponByItemId(0x18875);  // 100469, 「ザンランス」
    mOwnSword = mSword = CreateArms(param->mCategory, param->mNumber, 0, this, 0);
}

Em201ZanGurgFinal::~Em201ZanGurgFinal() {
    delete mSword;
}

bool Em201ZanGurgFinal::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && mSword->IsLoading() == 0 &&
        !mBs007aEfp.IsLoading() && !mBs065aEfp.IsLoading() && !mBs065cEfp.IsLoading() && !mBu031aEfp.IsLoading() &&
        !mBs064aEfp.IsLoading() && !mBu032aEfp.IsLoading() && !mBu033aEfp.IsLoading() && !mBs063aEfp.IsLoading() &&
        !mBu040aEfp.IsLoading() && !mBu040dEfp.IsLoading() && !mBu040eEfp.IsLoading() && !mBu040fEfp.IsLoading() &&
        !mBu040hEfp.IsLoading() && !mBu040g01Eff.IsLoading() && !mWe006Efp.IsLoading() && !mBs073fEfp.IsLoading() &&
        !mParamFile.IsLoading()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        StoreActionMode(ACTION_MODE_NORMAL);
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        SetControlMode(CONTROL_MODE_AI);
        ReadParameter();
        mStatus.SetTensionRate(1.0f);
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        mMaxShieldHP = 10000;
        mShieldHP = 10000;
        if (mSequence == 1) {
            mUnk14C8 = 2.0f;
            mStatus.mTension = 0.5f;
            SkillPack skill;
            skill.mSkillIds[0] = db::SKILL_ID_LAST_ZANGURG_METEOR;
            mStatus.SetSkillPack(3, skill);
        } else if (mSequence == 0) {
            mShieldBroken = 1;
        }
        mCharaFlags &= ~CHARA_FLAG_NO_SLIP;
        return true;
    }
    return false;
}

void Em201ZanGurgFinal::ReadParameter() {
    if (GameTask::instance_ != 0) {
        const gs::WarpPoint* point = GameTask::Order()->FindPoint(0x262);
        if (point != 0) {
            mCenterPoint = point->mPosition;
        }
    }
    atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '\0') {
            if (strcmp(cell, "CenterPoint") == 0) {
                if (GameTask::instance_ != 0) {
                    const gs::WarpPoint* point = GameTask::Order()->FindPoint(atoi(csv.GetNextCell()));
                    if (point != 0) {
                        mCenterPoint = point->mPosition;
                    }
                }
            } else if (strcmp(cell, "Sequence") == 0) {
                mSequence = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "AtkInterval") == 0) {
                mAtkInterval = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "ComboOK") == 0) {
                mComboOK[0] = atoi(csv.GetNextCell());
                mComboOK[1] = atoi(csv.GetNextCell());
                mComboOK[2] = atoi(csv.GetNextCell());
                mComboOK[3] = atoi(csv.GetNextCell());
                mComboOK[4] = atoi(csv.GetNextCell());
                mComboOK[5] = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "ShieldHP") == 0) {
                mShieldHP = mMaxShieldHP = atoi(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

void Em201ZanGurgFinal::Execute() {
    SelectTarget();
    mActionTimer++;
    if (mExplosionTime > 0) {
        mExplosionTime--;
        mStatus.mTension = 0.0f;
        if (mExplosionTime == 0) {
            atn::EffectManager::GetInstance()->GroupClear(&mBu033aEfp, 0, 1);
            atn::EffectManager::GetInstance()->SetGroup(&mBu032aEfp, 0);
            atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
            atn::EffectManager::GetInstance()->PlayEfp(mBu032aEfp, &mModel, 1);
            atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
    }
    if (mExplosionEfpTime > 0) {
        mExplosionEfpTime--;
        if (mExplosionEfpTime == 0) {
            if (mActionMode == ACTION_MODE_DEFAULT) {
                atn::EffectManager::GetInstance()->GroupClear(this, 1000, 0);
            } else {
                mExplosionEfpTime = 1;
            }
        }
    }
    if (mSequence == 1) {
        if (GameTask::Order()->GetLocalFlag(233) == 2) {
            mShieldBroken = 1;
            for (int i = 0; i < 3; i++) {
                mModel.SetNodeVisible(sShieldNodes[i], 0);
            }
            for (int i = 0; i < 5; i++) {
                mModel.SetNodeVisible(sBrokenShieldNodes[i], 1);
            }
            StartDefaultAction();
            GameTask::Order()->SetLocalFlag(233, 3);
        }
        if (mShieldBroken != 0) {
            mStatus.SetTensionRate(1.0f);
        } else {
            mStatus.SetTensionRate(0.0f);
        }
    }
    GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ZANGURG_SWORD_TIME, 0, 0);
    if (mSwordOut != 0) {
        UpdateSword();
    }
    if (mShieldBroken != 0 && mSwordOut == 0) {
        SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_GDS00_01);
        SetBaseMotion(BASE_MOTION_GUARD_DAMAGE, MOTION_ID::CH_GDS01_01);
    } else {
        SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_GDS00);
        SetBaseMotion(BASE_MOTION_GUARD_DAMAGE, MOTION_ID::CH_GDS01);
    }
    mStatus.mBaseParam.ClearFlag(4);
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        if (mTarget == 0) {
            if (mActionMode == ACTION_MODE_DEFAULT) {
                UpdateDefaultAction();
            } else {
                StartDefaultAction();
            }
        } else {
            SetControlMode(CONTROL_MODE_ACTION);
            StoreActionMode(ACTION_MODE_NORMAL);
        }
    } else {
        if (mBu040aEfpPlayed == 0 && mSequence == 1) {
            mBu040aEfpWait--;
            if (mBu040aEfpWait < 0) {
                atn::EffectManager::GetInstance()->GroupClear(this, 200, 1);
                atn::EffectManager::GetInstance()->SetGroup(this, 200);
                atn::EffectManager::GetInstance()->PlayEfp(mBu040aEfp, &mModel, 1);
                mBu040aEfpPlayed = 1;
            }
        }
        if (mCtrlMode == CONTROL_MODE_AI) {
            SetControlMode(CONTROL_MODE_ACTION);
        }
        switch (mActionMode) {
        case ACTION_MODE_NORMAL_ATTACK:
            UpdateNormalAttack();
            break;
        case ACTION_MODE_SHOT:
            UpdateShot();
            break;
        case ACTION_MODE_COMBO:
            UpdateCombo();
            break;
        case ACTION_MODE_SHIELD_ATTACK:
            UpdateShieldAttack();
            break;
        case ACTION_MODE_HOMING_SHOTS:
            UpdateHomingShots();
            break;
        case ACTION_MODE_CATCH:
            UpdateCatch();
            break;
        case ACTION_MODE_CATCH_LEADER:
            UpdateCatchLeader();
            break;
        case ACTION_MODE_RUSH:
            mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_COUNTER);
            UpdateRush();
            break;
        case ACTION_MODE_WARP:
            UpdateWarp();
            break;
        case ACTION_MODE_AFTER_WARP:
            UpdateAfterWarp();
            break;
        case ACTION_MODE_COUNTER:
            UpdateCounter();
            break;
        case ACTION_MODE_ENCHANT_SWORD:
            UpdateEnchantSword();
            break;
        case ACTION_MODE_GUARD:
            UpdateGuard();
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                SelectAttack();
            }
            break;
        case ACTION_MODE_DEFEATED:
            UpdateDefeated();
            break;
        case ACTION_MODE_DEATH:
            UpdateDeath();
            break;
        case ACTION_MODE_DROP_SWORD:
            UpdateDropSword();
            break;
        case ACTION_MODE_PICK_UP_SWORD:
            UpdatePickUpSword();
            break;
        case ACTION_MODE_THROW_SWORD:
            UpdateThrowSword();
            break;
        case ACTION_MODE_WARP_ATTACK:
            UpdateWarpAttack();
            break;
        default:
            UpdateDefaultAction();
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                SelectAttack();
            }
            break;
        }
    }
    UpdateStatus();
    Update();
    GameCamera& camera = GameTask::Order()->GetCamera();
    PlayerTask* player = PlayerManager::Order()->GetLeader();  // not used
    if (mIsFinalDefeated == 0 && mSwordOut != 0 && mWatchSword != 0 && mSwordState == SWORD_STATE_FALLS &&
        mSwordRate < 0.7f) {
        // The camera follows the sword.
        if (mSwordAttention == 0) {
            camera.StartAttention(mSword->GetModelBase()->GetMatrix().GetTranslation(), false, 0.0f);
            mSwordAttention = 1;
        } else {
            camera.GetAttention().mPosition = mSword->GetModelBase()->GetMatrix().GetTranslation();
        }
    } else if (mSwordAttention != 0) {
        camera.SetTargetChara(0);
        camera.StopAttention(false);
        mSwordAttention = 0;
    }
}

void Em201ZanGurgFinal::Draw() {
    BattleCharaTask::Draw();
    if (mSwordOut != 0 && mSwordState != SWORD_STATE_HELD_BY_LEADER) {
        mSword->DrawRegister();
    }
    if (mShieldBroken == 0) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if ((player->GetPosition() - mPosition).GetSquareLength() < 1600.0f) {
            GameUI::instance_->AddBarrierCount(this, mShieldHP, mMaxShieldHP, 0);
        }
    }
}

void Em201ZanGurgFinal::Damaged(AttackInfo& info, int unused) {
    mDamagedCount++;
    if (mActionMode == ACTION_MODE_ENCHANT_SWORD) {
        info.mForce *= 0.0f;
        info.mResult.mKind = Battle::ApplyResult::KIND_BLOCKED;
        info.mIsPopupShown = 0;
        info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mResult.mAmount = 0;
        return;
    }
    if (info.mKind == AttackInfo::KIND_BULLET || info.mSkill->mType == db::Skill::TYPE_MAGIC) {
        info.mForce *= 0.0f;
    }
    if (mActionMode == ACTION_MODE_HOMING_SHOTS) {
        info.mForce *= 0.0f;
    }
    if ((info.mSkill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP) {
        if ((mCharaFlags & CHARA_FLAG_NO_SLIP) != CHARA_FLAG_NO_SLIP) {
            StartDefaultAction();
            StartSlip(0);
            mActionTimer = 0;
            if (mSequence == 1 && mSwordOut == 0) {
                ReleaseSword(1);
            }
        }
        info.mIsPopupShown = 0;
        return;
    }
    if (mSequence == 1) {
        if (mShieldBroken != 0) {
            info.mForce *= 0.01f;
            ApplyDamage(info);
            DamagedSub(info);
            return;
        }
        if (info.mAttacker != 0 && info.mAttacker->HasMainArms() && IsShieldBreaker(info.mAttacker->GetMainArms())) {
            info.mIgnoreFlags |= AttackInfo::FLAG_GUARDED;
            info.mFlags |= AttackInfo::FLAG_SHIELD;
            atn::Vector3 rotation = atn::GetRotationFromDirection(info.mDirection);  // not used
            atn::EffectManager::GetInstance()->SetGroup(0, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mBu040hEfp, &mModel, 1);
            if (GameTask::Order()->GetLocalFlag(236) == 0) {
                GameTask::Order()->SetLocalFlag(236, 1);
            }
            if (!(mActionMode >= ACTION_MODE_WARP && mActionMode <= ACTION_MODE_COUNTER) &&
                mActionMode != ACTION_MODE_GUARD && mActionMode != ACTION_MODE_SHOT) {
                info.mForce *= 0.0f;
            }
        } else {
            if (info.mSkill->mId == db::SKILL_ID_GUARD_COUNTER && mSwordOut == 0) {
                StartDropSword();
            }
            info.mIsGuarded = 1;
            info.mFlags |= AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_NO_DAMAGE;
            if (GameTask::Order()->GetLocalFlag(235) == 0) {
                GameTask::Order()->SetLocalFlag(235, 1);
            }
            if (!(mActionMode >= ACTION_MODE_WARP && mActionMode <= ACTION_MODE_COUNTER) &&
                mActionMode != ACTION_MODE_GUARD) {
                info.mResult.mKind = Battle::ApplyResult::KIND_HIT;
                info.mIsPopupShown = 1;
                info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
                info.mHitEffectType = info.mSkill->mHitEffectType;
                info.mResult.mAmount = 0;
                info.mResultFlags = info.mFlags;
                atn::EffectManager::GetInstance()->SetGroup(0, 0);
                atn::EffectManager::GetInstance()->PlayEfp(mBu031aEfp, &mModel, 1);
                mStatus.AddTension(0.01f);
                atn::SE::Play("SE_EM201_008", info.mHitPosition, 1.0f, 0, -1);
                DamageInfo damage;
                damage.mHitId = info.mHitId;
                damage.mTime = info.mTime;
                mDamageInfos.push_back(damage);
                return;
            }
        }
        ApplyDamage(info);
        DamagedSub(info);
    } else if (mIsDefeated == 0 || info.mKind == AttackInfo::KIND_ATTACK) {
        ApplyDamage(info);
        DamagedSub(info);
    }
}

void Em201ZanGurgFinal::DamagedSub(AttackInfo& info) {
    if (mSequence == 1) {
        if (mShieldBroken == 0) {
            mShieldHP -= info.mResult.mAmount;
            mStatus.mHP = mStatus.mBaseParam.mMaxHP;
            if (mStatus.IsDead()) {
                mStatus.ClearCondition(CharaStatus::COND_DEAD);
            }
            if (mShieldHP <= 0) {
                GameTask::Order()->SetLocalFlag(233, 1);
                if (mPushVelocity.GetSquareLength() > 0.0f) {
                    StartDamageReaction(mPushVelocity, -1);
                } else {
                    StartDamageReaction(-GetDirection(), -1);
                }
                StoreActionMode(ACTION_MODE_NORMAL);
                ResetAction();
                mShieldHP = 0;
            }
            if (mShieldHP < mMaxShieldHP / 2 && GameTask::Order()->GetLocalFlag(239) == 0) {
                GameTask::Order()->SetLocalFlag(239, 1);
            }
        } else if (info.mSkill->mId == db::SKILL_ID_GUARD_COUNTER && mSwordOut == 0) {
            StartDropSword();
        }
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
            atn::EffectManager::GetInstance()->SetGroup(this, 101);
            if ((info.mFlags & AttackInfo::FLAG_SHIELD) == AttackInfo::FLAG_SHIELD && mShieldHP > 0) {
                atn::Vector3 move = info.mForce;
                mGuardHitCount++;
                if (mShieldHP > 0 && info.mAttacker != 0 && info.mKind == AttackInfo::KIND_ATTACK &&
                    mGuardHitCount >= 4) {
                    info.mAttacker->StartGuarded(1);
                    StartCounter(info.mAttacker);
                    mGuardHitCount = 0;
                } else {
                    StartControlGuard(move, info.mAttacker, 0.1f);
                    SetPushVelocity(move * 0.9f);
                    StoreActionMode(ACTION_MODE_NORMAL);
                    ResetAction();
                }
            } else if (mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
                StartDamageReaction(mPushVelocity, -1);
                StoreActionMode(ACTION_MODE_NORMAL);
                ResetAction();
            } else {
                StoreActionMode(ACTION_MODE_NORMAL);
                ResetAction();
            }
            atn::EffectManager::GetInstance()->GroupClear(this, 100, 0);
            atn::EffectManager::GetInstance()->GroupClear(this, 101, 1);
        } else if (mCtrlModeSub == CTRL_SUB_GUARD) {
            mRotation.y = atn::GetRotationFromDirection(-info.mDirection).y;
            atn::EffectManager::GetInstance()->SetGroup(0, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mBu031aEfp, &mModel, 1);
            if (mActionMode != ACTION_MODE_GUARD) {
                StoreActionMode(ACTION_MODE_GUARD);
                ResetAction();
                mGuard = 1;
                mGuardTime = 10;
                atn::EffectManager::GetInstance()->GroupClear(this, 100, 0);
                atn::EffectManager::GetInstance()->GroupClear(this, 101, 1);
            } else if (info.mAttacker != 0) {
                mGuardHitCount++;
                if (mGuardHitCount >= 2) {
                    if (info.mKind == AttackInfo::KIND_ATTACK) {
                        info.mAttacker->StartGuarded(1);
                        StartCounter(info.mAttacker);
                    } else {
                        atn::Vector3 direction = info.mAttacker->GetPosition() - mPosition;
                        if (direction.GetLength() < 35.0f) {
                            StartShieldAttack();
                        } else {
                            StartShot();
                        }
                    }
                    mGuardHitCount = 0;
                }
            }
            mActionTimer = 0;
        }
    }
    if (mStatus.IsDead()) {
        atn::EffectManager::GetInstance()->SetGroup(this, 101);
        mStatus.ClearCondition(CharaStatus::COND_DEAD);
        mStatus.mHP = 1.0f;
        if (mSequence == 0) {
            mIsDefeated = 1;
            GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ZANGURG_DEFEATED, 1, 0);
        } else {
            atn::EffectManager::GetInstance()->SetGroup(this, 101);
            GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ZANGURG_DEFEATED, 0, 0);
            GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ZANGURG_SWORD_TIME, 0, 0);
            if (GameTask::Order()->GetLocalFlag(234) == 0) {
                GameTask::Order()->SetLocalFlag(234, 1);
                PlayerTask* player = PlayerManager::Order()->GetLeader();
                if (player != 0 && player->GetArmsList()[0] == mOwnSword && mSword != 0) {
                    int itemId = GetItemIdByWeapon(mSword->GetParam());
                    Inventory::Order()->AddItem(itemId, 1, 1, 0, 0, 1, 0);
                }
            }
            mIsFinalDefeated = 1;
        }
    }
}

void Em201ZanGurgFinal::SelectTarget() {
    if (mSequence == 1) {
        mAIData.mPrevTarget = mAIData.mTarget;
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        PlayerTask* member = PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_SEIREN);
        if (player->GetAttractHate() || (mSwordOut != 0 && mSwordState == SWORD_STATE_HELD_BY_LEADER)) {
            mTargetMode = TARGET_MODE_NONE;
            mTarget = player;
        } else if (mActionMode == ACTION_MODE_THROW_SWORD && mThrowAtSeiren != 0 && member != 0 && member->IsLiving() &&
                   !member->IsUntargetable()) {
            mTargetMode = TARGET_MODE_NONE;
            mTarget = member;
        } else {
            mTargetMode = TARGET_MODE_AUTO;
            mTarget = mAIData.mTarget;
        }
        mAIData.mTarget = mTarget;
    } else {
        mTarget = mAIData.mTarget;
    }
}

void Em201ZanGurgFinal::UpdateMove() {
    float speed = 0.0f;
    float rate = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        atn::Vector3 move = atn::constant::VEC3_ZERO;
        if (mSequence == 1) {
            mPointMove.Update();
            move = mPointMove.GetMoveVector();
            speed = move.GetLength();
            if (speed > 0.0001f) {
                rotation = atn::GetRotationFromDirection(move.GetNormalize());
            } else {
                rotation = mRotation;
            }
        } else {
            atn::Vector3 direction = (mTarget->GetPosition() - mPosition).GetNormalize();
            if ((mTarget->GetPosition() - mPosition).GetLength() < 25.0f) {
                speed = 0.0f;
            } else {
                speed = direction.GetLength();
            }
            rotation = atn::GetRotationFromDirection(direction);
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 0);
}

void Em201ZanGurgFinal::SelectAttack() {
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 target = mTarget->GetPosition();
    atn::Vector3 direction = target - mPosition;
    float distance = direction.GetLength();
    if (mSequence == 0) {
        if (mTarget->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            mTarget->GetCtrlModeSub() == CTRL_SUB_CLIFFHANG_ZAN_GURG) {
            StartWarpAction(5, ACTION_MODE_CATCH_LEADER);
            return;
        }
        if (mIsDefeated != 0) {
            StartDefeated();
            return;
        }
    } else {
        if (mIsDefeated != 0) {
            StartDefeated();
            return;
        }
        if (mStatus.mTension >= 1.0f) {
            mStatus.mTension = 0.0f;
            StartWarpAction(2, ACTION_MODE_ENCHANT_SWORD);
            return;
        }
    }
    if (mActionTimer > mAtkInterval) {
        if (mSequence == 1) {
            int count = mSwordOut != 0 ? 6 : 4;
            if (mSwordOut != 0 && mSwordState == SWORD_STATE_ON_GROUND) {
                StartWarpAction(6, ACTION_MODE_PICK_UP_SWORD);
            } else if (mAttackCount >= count) {
                if (mSwordOut == 0) {
                    StartWarpAction(2, ACTION_MODE_THROW_SWORD);
                } else if (rand() % 100 < 50 && mDamagedCount >= 5) {
                    StartWarpAction(0, ACTION_MODE_HOMING_SHOTS);
                } else {
                    StartWarpAction(2, ACTION_MODE_SHOT);
                }
                mAttackCount = 0;
            }
        }
        if (distance <= 35.0f) {
            bool front = direction.Dot(GetDirection()) >= 0.0f;
            if (front) {
                switch (rand() % 3) {
                case 0:
                    if (mSwordOut == 0) {
                        StartNormalAttack();
                    } else {
                        StartWarpAttack();
                    }
                    break;
                case 1:
                    StartShieldAttack();
                    break;
                case 2:
                    if (mSwordOut == 0) {
                        StartNormalAttack();
                    } else if (!mTarget->GetStatus()->IsDefenseDown() && mDamagedCount >= 5) {
                        StartHomingShots();
                    } else {
                        StartWarpAttack();
                    }
                    break;
                }
            } else {
                StartShieldAttack();
            }
            mAttackCount++;
        } else if (mSequence != 1 || mActionTimer > mAtkInterval * 3) {
            switch (rand() % 5) {
            case 0:
            case 1:
                if (mSwordOut == 0) {
                    StartWarpAction(0, ACTION_MODE_COMBO);
                } else {
                    StartWarpAttack();
                }
                break;
            case 2:
                if (mSwordOut == 0) {
                    StartWarpAction(0, ACTION_MODE_CATCH);
                } else {
                    StartShot();
                }
                break;
            case 3:
                if (mSwordOut == 0) {
                    StartWarpAction(4, ACTION_MODE_RUSH);
                } else {
                    StartWarpAction(0, ACTION_MODE_SHIELD_ATTACK);
                }
                break;
            default:
                if (mSwordOut == 0 && mSequence == 1) {
                    StartThrowSword();
                } else if (!mTarget->GetStatus()->IsDefenseDown() && mDamagedCount >= 5) {
                    StartWarpAction(0, ACTION_MODE_HOMING_SHOTS);
                } else {
                    StartShot();
                }
                break;
            }
            mAttackCount++;
        }
    }
}

int Em201ZanGurgFinal::GetAttackedSpecialType(CharaTask* attacker) {
    if (mSequence == 0 && mActionMode == ACTION_MODE_DEFEATED) {
        return ATTACKED_SPECIAL_ZAN_GURG;
    }
    return 0;
}

void Em201ZanGurgFinal::StartAttackedSpecialType(int type, CharaTask* attacker) {
    if (type == ATTACKED_SPECIAL_ZAN_GURG) {
        atn::Vector3 direction = mPosition - attacker->GetPosition();
        direction.y = 0.0f;
        direction.Normalize();
        StartDeath(direction);
    }
}

void Em201ZanGurgFinal::SetComboParam(CharaTask* attacker) {
    bool combo = false;
    if (mCircleCombo) {
        combo = true;
    } else if (attacker != 0 && attacker->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
               attacker->GetCtrlModeSub() == CTRL_SUB_MULTI_ATTACK) {
        combo = true;
    } else if (attacker != mComboAttacker &&
               ((attacker != 0 && attacker->IsPlayer()) || (mComboAttacker != 0 && mComboAttacker->IsPlayer()))) {
        combo = true;
    }
    mComboAttacker = attacker;
    mComboTime = 300;
    if (combo) {
        mComboCount++;
    } else {
        mComboCount = 1;
    }
}

void Em201ZanGurgFinal::PlayModelEfp() {
    bool play = mEfp && !mModelEfpPlaying;
    if (play) {
        atn::EffectManager::GetInstance()->SetGroup(mEfp.get(), 0);
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
        atn::EffectManager::GetInstance()->PlayEfp(*mEfp, &mModel, 1);
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        atn::EffectManager::GetInstance()->SetGroup(&mBu032aEfp, 0);
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
        atn::EffectManager::GetInstance()->PlayEfp(mBu032aEfp, &mModel, 1);
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        mModelEfpPlaying = 1;
    }
}

void Em201ZanGurgFinal::StopModelEfp(unsigned int stop) {
    if (mEfp && mModelEfpPlaying) {
        atn::EffectManager::GetInstance()->GroupClear(mEfp.get(), 0, stop);
        atn::EffectManager::GetInstance()->GroupClear(&mBu032aEfp, 0, stop);
        atn::EffectManager::GetInstance()->GroupClear(&mBu033aEfp, 0, stop);
        mModelEfpPlaying = 0;
    }
    atn::EffectManager::GetInstance()->GroupClear(this, 200, 0);
}

void Em201ZanGurgFinal::UpdateDefaultAction() {
    if ((mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) && mTarget != 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        MoveToChara(mTarget, -1.0f, 0);
    }
    UpdateMove();
    if (mCtrlMode != CONTROL_MODE_PROGRAM && mTarget != 0) {
        atn::Vector3 target = mTarget->GetPosition();
        atn::Vector3 direction = target - mPosition;
        if (direction.GetLength() < 30.0f) {
            mRotation.y = atn::GetRotationFromDirection(direction).y;
            ResetAction();
            StoreActionMode(ACTION_MODE_GUARD);
            SetControlMode(CONTROL_MODE_MOTION);
            StartMotion(mBaseMotions[BASE_MOTION_GUARD], 1);
            mGuard = 1;
            mGuardTime = 300;
        }
    }
}

void Em201ZanGurgFinal::UpdateGuard() {
    SetControlMode(CONTROL_MODE_MOTION);
    UpdateMove();
    if (mModel.GetMotionNo(0) == GetBaseMotions(BASE_MOTION_GUARD_DAMAGE)) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartMotion(mBaseMotions[BASE_MOTION_GUARD], 1);
        }
    } else if (mSequence == 0) {
        if (mCtrlMode != CONTROL_MODE_PROGRAM) {
            atn::Vector3 target = mTarget->GetPosition();
            if ((target - mPosition).GetLength() > 35.0f) {
                StartDefaultAction();
            }
        }
    } else {
        if (--mGuardTime <= 0) {
            StartDefaultAction();
        }
    }
}

void Em201ZanGurgFinal::UpdateNormalAttack() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    } else if (mModel.GetMotionFrame(0) >= 61.0f && mModel.GetMotionFrame(0) <= 66.0f) {
        if (mExplosionTime > 0 && mActionTimer == 43) {
            StartExplosion("rightwepoint");
        }
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_MELEE);
        CalcBaseMatrix();
        BattleTask::Order()->Attack(this, skill, mHitId, 0.0f, 30, -1);
    }
}

void Em201ZanGurgFinal::UpdateShot() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    } else if (mModel.GetMotionFrame(0) >= 5.0f && mModel.GetMotionFrame(0) <= 20.0f) {
        atn::Vector3 position = mModel.GetNodeMatrix("leftwepoint")->GetTranslation();
        if (mTarget != 0) {
            atn::Vector3 target = mTarget->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            mShotDirection = (target - position).GetNormalize();
            mRotation.y = atn::GetRotationFromDirection(mShotDirection).y;
        }
    } else if (fabsf(mModel.GetMotionFrame(0) - 50.0f) < FLT_EPSILON) {
        mSpreadReduction = 1.0f;
        atn::Vector3 left = mModel.GetNodeMatrix("ef_locater01")->GetTranslation();
        atn::Vector3 right = mModel.GetNodeMatrix("ef_locater02")->GetTranslation();
        if (mSequence == 1) {
            HomingParam homing;
            homing.mTarget = mTarget;
            homing.mTurnAngleMax = 0.3f * (float)M_PI;
            homing.mTargetNode = atn::crc32("hips");
            BattleTask* battle = BattleTask::Order();
            battle->Throw(this, db::GetSkill(db::SKILL_ID_LAST_ZANGURG_NEEDLE_2), left, mShotDirection, &homing, 0, 0,
                          0.0f, 1.0f);
            // The second one follows a magician.
            CharaTask* target = 0;
            for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                if (player->IsLiving() &&
                    (player->GetParam()->mJobType == CharaParam::JOB_TYPE_ATTACK_MAGIC ||
                     player->GetParam()->mJobType == CharaParam::JOB_TYPE_HEAL_MAGIC)) {
                    target = player;
                    break;
                }
            }
            homing.mTarget = target != 0 ? target : mTarget;
            homing.mTurnAngleMax = 0.3f * (float)M_PI;
            homing.mTargetNode = atn::crc32("hips");
            battle = BattleTask::Order();
            battle->Throw(this, db::GetSkill(db::SKILL_ID_LAST_ZANGURG_NEEDLE_2), right, mShotDirection, &homing, 0, 0,
                          0.0f, 1.0f);
        } else {
            BattleTask* battle = BattleTask::Order();
            battle->Throw(this, db::GetSkill(db::SKILL_ID_LAST_ZANGURG_NEEDLE), left, mShotDirection, 0, 0, 0, 0.0f,
                          1.0f);
            battle = BattleTask::Order();
            battle->Throw(this, db::GetSkill(db::SKILL_ID_LAST_ZANGURG_NEEDLE), right, mShotDirection, 0, 0, 0, 0.0f,
                          1.0f);
        }
    }
}

void Em201ZanGurgFinal::UpdateCombo() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    } else if (mModel.GetMotionFrame(0) >= 28.0f && mModel.GetMotionFrame(0) <= 30.0f) {
        if (mExplosionTime > 0 && mActionTimer == 29) {
            StartExplosion("rightwepoint");
        }
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_COMBO_1);
        CalcBaseMatrix();
        BattleTask::Order()->Attack(this, skill, mHitId, 0.0f, 30, -1);
    } else if (mModel.GetMotionFrame(0) >= 44.0f && mModel.GetMotionFrame(0) <= 46.0f) {
        if (mExplosionTime > 0 && mActionTimer == 45) {
            StartExplosion("rightwepoint");
        }
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_COMBO_2);
        CalcBaseMatrix();
        BattleTask::Order()->Attack(this, skill, mHitId, 0.0f, 30, -1);
    } else if (mModel.GetMotionFrame(0) >= 70.0f && mModel.GetMotionFrame(0) <= 73.0f) {
        if (mExplosionTime > 0 && mActionTimer == 72) {
            StartExplosion("rightwepoint");
        }
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_COMBO_3);
        CalcBaseMatrix();
        BattleTask::Order()->Attack(this, skill, mHitId, 0.0f, 30, -1);
    }
    int fps = Config::instance_->mFrameRate;
    float gravity = -98.1f / (fps * fps);
    atn::Vector3 move(0.0f, gravity, 0.29999998f);
    move.Transform(atn::EulerMatrix(mRotation));
    atn::ColliResult entry;
    atn::Sphere shape = GetColliSphere(mPosition);
    atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius, atn::ColliList::QUERY_NO_CHARA,
                                             &mColliCapsule, 0);
    const atn::Vector3& hit = entry.mPosition;
    atn::Vector3 position = hit;
    position -= mColliOffset;
    position.y -= shape.mRadius;
    mPosition = position;
}

void Em201ZanGurgFinal::UpdateShieldAttack() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    } else if (mModel.GetMotionFrame(0) >= 14.0f && mModel.GetMotionFrame(0) <= 16.0f) {
        if (mExplosionTime > 0 && mActionTimer == 15) {
            StartExplosion("leftwepoint");
        }
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_SHIELD);
        CalcBaseMatrix();
        BattleTask::Order()->Attack(this, skill, mHitId, 0.0f, 30, -1);
    }
}

void Em201ZanGurgFinal::UpdateHomingShots() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    } else if (mActionState == 0 && mModel.GetMotionFrame(0) >= 34.0f) {
        mActionState++;
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_BURST);
        BattleTask* battle = BattleTask::Order();
        battle->Explode(this, skill, battle->GetHitId(), mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        atn::static_vector<CharaTask*, 32> targets;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->IsLiving() && !player->IsUntargetable() && !IsSameSide(player, 1) &&
                player->GetAIData()->mBattleMode != 0) {
                targets.push_back(player);
            }
        }
        int num = MAX(7, targets.size());
        int hitId = BattleTask::Order()->GetHitId();
        for (int i = 0; i < num; i++) {
            atn::Vector3 direction = GetDirection() * atn::RotMatrix('y', i * (2.0f * (float)M_PI / num));
            direction.y += 0.4f;
            if (targets.size() != 0) {
                HomingParam homing;
                homing.mTarget = targets[i % targets.size()];
                homing.mTurnAngleMax = 1.25663708f;
                homing.mStraightTime = 0.0f;
                homing.mHitId = hitId;
                battle = BattleTask::Order();
                battle->Throw(this, db::GetSkill(skill->mEffect.mSubSkillId), GetCapsuleCenter(), direction, &homing,
                              Bullet::FLAG_ONLY_CHARAS | Bullet::FLAG_STAY | Bullet::FLAG_ONLY_TARGET,
                              0, 0.0f, 1.0f);
            }
        }
    }
}

void Em201ZanGurgFinal::UpdateCatch() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    } else if (fabsf(mModel.GetMotionFrame(0) - 24.0f) < FLT_EPSILON) {
        mCaughtChara = 0;
        float nearest = 1.0e16f;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->IsLiving() && !player->IsEarlyDive()) {
                atn::Vector3 direction = player->GetPosition() - mPosition;
                if (direction.Dot(GetDirection()) >= (float)cos((float)M_PI / 4)) {
                    float squareDistance = direction.GetSquareLength();
                    if (squareDistance < 1600.0f) {
                        if (player == mTarget) {
                            mCaughtChara = player;
                            break;
                        }
                        if (squareDistance < nearest) {
                            mCaughtChara = player;
                            nearest = squareDistance;
                        }
                    }
                }
            }
        }
        if (mCaughtChara != 0) {
            atn::Vector3 position = mPosition + GetDirection() * 20.0f;
            atn::Vector3 direction = -GetDirection();
            mCaughtChara->StartStickZanGurgStand(position, direction);
        } else {
            mCatchHit = 0;
        }
    } else if (mModel.GetMotionFrame(0) >= 31.0f && mModel.GetMotionFrame(0) <= 32.0f) {
        if (mCatchHit == 0) {
            StartDefaultAction();
        }
    } else if (mModel.GetMotionFrame(0) >= 70.0f && mModel.GetMotionFrame(0) < 95.0f) {
        mRotation.y += 0.125663713f;
    }
    if (fabsf(mModel.GetMotionFrame(0) - 103.0f) < FLT_EPSILON) {
        if (mExplosionTime > 0) {
            StartExplosion("leftwepoint");
        }
        Battle::ApplyResult result;
        Battle::ApplySkillChara(&result, db::GetSkill(db::SKILL_ID_LAST_ZANGURG_SLAM), this, mCaughtChara, 0,
                                Battle::gNullFactor, 0, 0);
        if (mCaughtChara->IsDead()) {
            mCaughtChara->SetDead();
        }
        atn::Vector3 position = mCaughtChara->GetDamageSphere(0)->mPosition;
        position += atn::Vector3(0.0f, 15.0f, 0.0f);
        BattleTask::Order()->PopupDamage(result, position, this, mCaughtChara, 0, 0);
    }
}

void Em201ZanGurgFinal::UpdateCatchLeader() {
    if (fabsf(mModel.GetMotionFrame(0) - 70.0f) < FLT_EPSILON) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK03A, 1.0f, 0, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotionFrame(0, 70.0f);
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    } else if (fabsf(mModel.GetMotionFrame(0) - 24.0f) < FLT_EPSILON) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player->GetHitIndex() < 5) {
            atn::Vector3 position = mPosition + GetDirection() * 20.0f;
            atn::Vector3 direction = -GetDirection();
            player->StartStickZanGurgCliff(position, direction);
        } else {
            player->StartEndCliffhangZanGurg(mPosition);
            mCatchHit = 0;
        }
    } else if (mModel.GetMotionFrame(0) >= 31.0f && mModel.GetMotionFrame(0) <= 32.0f) {
        if (mCatchHit == 0) {
            StartDefaultAction();
        }
    }
    if (mModel.GetMotionFrame(0) >= 70.0f && mModel.GetMotionFrame(0) <= 95.0f) {
        mRotation.y += 0.125663713f;
    }
}

void Em201ZanGurgFinal::UpdateRush() {
    float speed = 0.0f;
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState = 1;
            StartMotion(MOTION_ID::CH_SK04B, 0);
        }
    } else if (mActionState == 1) {
        speed = 1.63157892f;
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState = 2;
            StartMotion(MOTION_ID::CH_SK04C, 0);
        }
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_RUSH);
        CalcBaseMatrix();
        BattleTask::Order()->Attack(this, skill, mHitId, 0.0f, 30, -1);
    } else if (mActionState == 2) {
        speed = 0.966666639f;
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartDefaultAction();
        } else if (mModel.GetMotionFrame(0) <= 15.0f) {
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_RUSH);
            CalcBaseMatrix();
            BattleTask::Order()->Attack(this, skill, mHitId, 0.0f, 30, -1);
        }
    }
    atn::Vector3 move = mMoveDirection * speed;
    int fps = Config::instance_->mFrameRate;
    move.y += -98.1f / (fps * fps);
    atn::ColliResult entry;
    atn::Sphere shape = GetColliSphere(mPosition);
    atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius, atn::ColliList::QUERY_NO_CHARA,
                                             &mColliCapsule, 0);
    const atn::Vector3& hit = entry.mPosition;
    atn::Vector3 position = hit;
    position -= mColliOffset;
    position.y -= shape.mRadius;
    mPosition = position;
}

void Em201ZanGurgFinal::UpdateEnchantSword() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
        mExplosionTime = 900;
    } else if (fabsf(mModel.GetMotionFrame(0) - 80.0f) < FLT_EPSILON) {
        atn::EffectManager::GetInstance()->SetGroup(&mBu033aEfp, 0);
        atn::EffectManager::GetInstance()->PlayEfp(mBu033aEfp, &mModel, 1);
    } else if (fabsf(mModel.GetMotionFrame(0) - 60.0f) < FLT_EPSILON) {
        GameTask::Order()->SetShake(35, 0.3f, 0.3f);
        SkillEffectManager::instance_->FinishAll(0);
    }
}

void Em201ZanGurgFinal::UpdateWarp() {
    if (mActionTimer > 10) {
        ResetAction();
        StoreActionMode(ACTION_MODE_AFTER_WARP);
        SetControlMode(CONTROL_MODE_ACTION);
        mPosition = mWarpPosition;
        mRotation.y = mWarpRotationY;
        atn::SE::Play("SE_SP014_001", mPosition, 1.0f, 0, -1);
    }
}

void Em201ZanGurgFinal::UpdateAfterWarp() {
    if (mActionTimer > 10) {
        switch (mAfterWarpAction) {
        case ACTION_MODE_NORMAL_ATTACK:
            StartNormalAttack();
            break;
        case ACTION_MODE_SHOT:
            StartShot();
            break;
        case ACTION_MODE_COMBO:
            StartCombo();
            break;
        case ACTION_MODE_SHIELD_ATTACK:
            StartShieldAttack();
            break;
        case ACTION_MODE_HOMING_SHOTS:
            StartHomingShots();
            break;
        case ACTION_MODE_CATCH:
            StartCatch();
            break;
        case ACTION_MODE_CATCH_LEADER:
            StartCatchLeader();
            break;
        case ACTION_MODE_RUSH:
            StartRush();
            break;
        case ACTION_MODE_ENCHANT_SWORD:
            StartEnchantSword();
            break;
        case ACTION_MODE_PICK_UP_SWORD:
            StartPickUpSword();
            break;
        case ACTION_MODE_THROW_SWORD:
            StartThrowSword();
            break;
        case ACTION_MODE_WARP_ATTACK:
            StartWarpAttack();
            break;
        default:
            StartDefaultAction();
            break;
        }
    }
}

void Em201ZanGurgFinal::UpdateCounter() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    } else if (mModel.GetMotionFrame(0) >= 19.0f && mModel.GetMotionFrame(0) <= 21.0f) {
        if (mExplosionTime > 0 && mActionTimer == 20) {
            StartExplosion("rightwepoint");
        }
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_COUNTER);
        CalcBaseMatrix();
        BattleTask::Order()->Attack(this, skill, mHitId, 0.0f, 30, -1);
    }
}

void Em201ZanGurgFinal::UpdateDefeated() {
    SetControlMode(CONTROL_MODE_MOTION);
    UpdateMove();
}

void Em201ZanGurgFinal::UpdateDeath() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        GameTask::Order()->SetLocalFlag(230, 1);
    }
}

void Em201ZanGurgFinal::UpdateDropSword() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    }
}

void Em201ZanGurgFinal::UpdatePickUpSword() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    }
}

void Em201ZanGurgFinal::UpdateThrowSword() {
    if (mSwordOut == 0) {
        mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
        if (mModel.GetMotionFrame(0) > 67.0f) {
            ReleaseSword(0);
        }
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mThrowAtSeiren = !mThrowAtSeiren;
        StartDefaultAction();
    }
}

void Em201ZanGurgFinal::UpdateWarpAttack() {
    if (mActionState == 0 && mModel.GetMotionFrame(0) > 35.0f) {
        mActionState = 1;
        atn::Vector3 position;
        float rotationY;
        GetWarpPosition(0, position, rotationY);
        mPosition = position;
        mRotation.y = rotationY;
    }
    if (mActionState == 1 && mModel.GetMotionFrame(0) > 54.0f) {
        mActionState = 2;
        atn::Vector3 position = mPosition + GetDirection() * 20.0f;
        atn::EffectManager::GetInstance()->SetGroup(0, 0);
        atn::EffectManager::GetInstance()->PlayEfp(mWe006Efp, position, atn::constant::VEC3_ZERO, 3.0f);
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_GROUND);
        BattleTask* battle = BattleTask::Order();
        battle->Explode(this, skill, battle->GetHitId(), position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        atn::SE::Play("SE_MB099_003", position, 1.0f, 0, -1);
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartDefaultAction();
    }
}

void Em201ZanGurgFinal::ResetAction() {
    mActionTimer = 0;
    mHitId = BattleTask::Order()->GetHitId();
    mActionState = 0;
    mGuard = 0;
}

void Em201ZanGurgFinal::StartDefaultAction() {
    ResetAction();
    StoreActionMode(ACTION_MODE_DEFAULT);
    SetControlMode(CONTROL_MODE_ACTION);
    atn::EffectManager::GetInstance()->GroupClear(this, 100, 0);
    atn::EffectManager::GetInstance()->GroupClear(this, 101, 1);
}

void Em201ZanGurgFinal::StartNormalAttack() {
    ResetAction();
    StoreActionMode(ACTION_MODE_NORMAL_ATTACK);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_ATS00, 0, 1.5f);
    atn::EffectManager::GetInstance()->SetGroup(this, 101);
    atn::EffectManager::GetInstance()->PlayEfp(mBs064aEfp, &mModel, 1);
}

void Em201ZanGurgFinal::StartShot() {
    ResetAction();
    StoreActionMode(ACTION_MODE_SHOT);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK01A, 0);
    mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
    atn::EffectManager::GetInstance()->SetGroup(this, 100);
    atn::EffectManager::GetInstance()->PlayEfp(mBs063aEfp, &mModel, 1);
}

void Em201ZanGurgFinal::StartCombo() {
    ResetAction();
    StoreActionMode(ACTION_MODE_COMBO);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK01B, 0);
    mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
    atn::EffectManager::GetInstance()->SetGroup(this, 101);
    atn::EffectManager::GetInstance()->PlayEfp(mBs064aEfp, &mModel, 1);
}

void Em201ZanGurgFinal::StartShieldAttack() {
    ResetAction();
    StoreActionMode(ACTION_MODE_SHIELD_ATTACK);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK01C, 0);
    mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
}

void Em201ZanGurgFinal::StartHomingShots() {
    ResetAction();
    StoreActionMode(ACTION_MODE_HOMING_SHOTS);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK02A, 0);
    atn::EffectManager::GetInstance()->SetGroup(0, 0);
    atn::EffectManager::GetInstance()->PlayEfp(mBs073fEfp, &mModel, 1);
    mDamagedCount = 0;
}

void Em201ZanGurgFinal::StartCatch() {
    ResetAction();
    StoreActionMode(ACTION_MODE_CATCH);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK03A, 0);
    mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
    mCatchHit = 1;
    atn::EffectManager::GetInstance()->SetGroup(this, 101);
    atn::EffectManager::GetInstance()->PlayEfp(mBs064aEfp, &mModel, 1);
}

void Em201ZanGurgFinal::StartCatchLeader() {
    ResetAction();
    StoreActionMode(ACTION_MODE_CATCH_LEADER);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK03B, 0);
    mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
    mCatchHit = 1;
    atn::EffectManager::GetInstance()->SetGroup(this, 101);
    atn::EffectManager::GetInstance()->PlayEfp(mBs064aEfp, &mModel, 1);
}

void Em201ZanGurgFinal::StartRush() {
    ResetAction();
    StoreActionMode(ACTION_MODE_RUSH);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK04A, 0);
    mMoveDirection = mTarget->GetPosition() - mPosition;
    mMoveDistance = mMoveDirection.GetLength();
    mMoveDirection.Normalize();
    mUnk153C = 0.0f;
    atn::EffectManager::GetInstance()->SetGroup(this, 101);
    atn::EffectManager::GetInstance()->PlayEfp(mBs064aEfp, &mModel, 1);
}

void Em201ZanGurgFinal::StartEnchantSword() {
    ResetAction();
    StoreActionMode(ACTION_MODE_ENCHANT_SWORD);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK02B, 0);
    atn::EffectManager::GetInstance()->GroupClear(&mBu032aEfp, 0, 0);
    atn::EffectManager::GetInstance()->SetGroup(this, 100);
    atn::EffectManager::GetInstance()->PlayEfp(mBs065aEfp, &mModel, 1);
}

void Em201ZanGurgFinal::StartWarpAction(int place, int nextAction) {
    ResetAction();
    StoreActionMode(ACTION_MODE_WARP);
    SetControlMode(CONTROL_MODE_ACTION);
    mAfterWarpAction = nextAction;
    GetWarpPosition(place, mWarpPosition, mWarpRotationY);
    atn::EffectManager::GetInstance()->SetGroup(this, 101);
    atn::EffectManager::GetInstance()->PlayEfp(mBs007aEfp, &mModel, 1);
}

void Em201ZanGurgFinal::StartCounter(CharaTask* attacker) {
    ResetAction();
    StoreActionMode(ACTION_MODE_COUNTER);
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_GUARD_COUNTER;
    mRotation.y = atn::GetRotationFromDirection(attacker->GetPosition() - mPosition).y;
    StartMotion(MOTION_ID::CH_SKA06, 0);
}

void Em201ZanGurgFinal::StartDefeated() {
    ResetAction();
    StoreActionMode(ACTION_MODE_DEFEATED);
    SetControlMode(CONTROL_MODE_MOTION);
    StartMotion(MOTION_ID::CH_WTM00, 1);
}

void Em201ZanGurgFinal::StartDeath(atn::Vector3 direction) {
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    StoreActionMode(ACTION_MODE_DEATH);
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_DAMAGE_LAST_ONE;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDS09_00, 0.0f, 0, 0, 0.05f, 1);
    atn::Vector3 normal = direction.GetNormalize();
    atn::Vector3 move = direction;
    move.y *= 0.3f;
    mPushVelocity = move;
    mDamageRotation = atn::GetRotationFromDirection(-normal);
}

void Em201ZanGurgFinal::StartDropSword() {
    ResetAction();
    StoreActionMode(ACTION_MODE_DROP_SWORD);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_DMA00, 0);
    ReleaseSword(1);
    mWatchSword = 1;
    atn::EffectManager::GetInstance()->GroupClear(this, 100, 0);
    atn::EffectManager::GetInstance()->GroupClear(this, 101, 1);
}

void Em201ZanGurgFinal::StartPickUpSword() {
    if (mSwordState != SWORD_STATE_ON_GROUND) {
        StartDefaultAction();
        return;
    }
    ResetAction();
    StoreActionMode(ACTION_MODE_PICK_UP_SWORD);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK02B, 0, 1.0f, 1.0f);
    mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0) - 30.0f);
    mSwordOut = 0;
    for (int i = 0; i < 4; i++) {
        mModel.SetNodeVisible(sSwordNodes[i], 1);
    }
    if (mOwnSwordTaken != 0 && GameTask::Order()->GetLocalFlag(238) == 0) {
        GameTask::Order()->SetLocalFlag(238, 1);
    }
}

void Em201ZanGurgFinal::StartThrowSword() {
    ResetAction();
    StoreActionMode(ACTION_MODE_THROW_SWORD);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_ATD01, 0, 1.0f, 1.0f);
    mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
}

void Em201ZanGurgFinal::StartWarpAttack() {
    ResetAction();
    StoreActionMode(ACTION_MODE_WARP_ATTACK);
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_ATD00, 0);
}

void Em201ZanGurgFinal::ReleaseSword(int state) {
    mSwordOut = 1;
    for (int i = 0; i < 4; i++) {
        mModel.SetNodeVisible(sSwordNodes[i], 0);
    }
    int prevState = mSwordState;
    mSwordState = state;
    switch (mSwordState) {
    case SWORD_STATE_THROWN: {
        mSword->SetParentMtx(0);
        const atn::Matrix3x4* hand = mModel.GetNodeMatrix("rightwepoint");
        mSword->GetModel()->SetMatrix(*hand);
        mSwordRate = 0.0f;
        mSwordStart = mSword->GetModelBase()->GetMatrix().GetTranslation();
        atn::Vector3 direction = mTarget->GetPosition() - mSwordStart;
        direction.y = 0.0f;
        direction.Normalize();
        mSwordEnd = mTarget->GetPosition() + direction * 3.0f;
        atn::ColliResult entry;
        atn::Vector3 start = mSwordEnd;
        start.y += 10.0f;
        atn::Vector3 end = start;
        end.y -= 30.0f;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            mSwordEnd = entry.mContact;
        }
        mSwordEnd.y = mPosition.y;
        mSwordEnd.y += 3.0f;
        mSwordHitId = BattleTask::Order()->GetHitId();
        break;
    }
    case SWORD_STATE_FALLS: {
        PlayerManager* manager = PlayerManager::instance_;
        CharaTask* player = manager->GetCharaTop();
        mSword->SetParentMtx(0);
        if (prevState == 3) {
            const atn::Matrix3x4* hand = player->GetModel()->GetNodeMatrix("rightwepoint");
            mSword->GetModel()->SetMatrix(*hand);
        } else {
            const atn::Matrix3x4* hand = mModel.GetNodeMatrix("rightwepoint");
            mSword->GetModel()->SetMatrix(*hand);
        }
        mSwordRate = 0.0f;
        mSwordStart = mSword->GetModelBase()->GetMatrix().GetTranslation();
        atn::Vector3 axis(0.0f, 0.0f, 1.0f);
        atn::Matrix3x4 matrix = mSword->GetModelBase()->GetMatrix();
        matrix.ClearTranslation();
        axis.Transform(matrix);
        mSwordAngle = atn::GetRotationFromDirection(axis).x - 2.98451304f;
        atn::ColliResult entry;
        atn::Vector3 start = prevState == 3 ? player->GetPosition() : mPosition;
        start.y += 10.0f;
        atn::Vector3 end = start;
        atn::Vector3 direction = prevState == 3 ? player->GetDirection() : GetDirection();
        atn::Vector3 side = (direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) - direction).GetNormalize();
        end += side * 40.0f;
        mSwordEnd = end;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            mSwordEnd = entry.mContact - side * 5.0f;
        }
        mSwordEnd.y = mPosition.y;
        mSwordEnd.y += 11.0f;
        break;
    }
    }
}

// Gives the sword to the player and takes that of the player. Inlined twice in Em201ZanGurgFinal::UpdateSword,
// the name is descriptive.
inline void Em201ZanGurgFinal::ExchangeSword(PlayerTask* player) {
    const ArmsParam* param = mSword->GetParam();
    Inventory::instance_->EquipWeapon(param->mCategory, param->mNumber, 0, player->GetCharaId());
    Arms* arms = player->GetArmsList()[0];
    arms->StopEfp(1);
    player->GetArmsList()[0] = mSword;
    player->AttachArms();
    if (player->GetMainArms() == arms) {
        player->ChangeArms(0, 0, 0);
    }
    if (mSword == mOwnSword) {
        if (mOwnSwordTaken == 0) {
            Inventory::instance_->SetNewestItem(0x18875);
        }
        mOwnSwordTaken = 1;
    }
    mSword = arms;
}

void Em201ZanGurgFinal::UpdateSword() {
    switch (mSwordState) {
    case SWORD_STATE_THROWN: {
        atn::Vector3 difference = mSwordEnd - mSwordStart;
        float step = MIN(1.0f, 15.0f / difference.GetLength());
        bool check = false;
        bool landed = mSwordRate >= 1.0f;
        if (landed) {
            step = 0.1f;
        }
        if (!landed) {
            check = true;
        }
        float prevRate = mSwordRate;
        atn::Vector3 prevPosition = atn::Lerp(mSwordStart, mSwordEnd, MIN(1.0f, mSwordRate));
        mSwordRate += step * atn::RenderConfig::instance_->GetFrameStep();
        atn::Vector3 position = atn::Lerp(mSwordStart, mSwordEnd, MIN(1.0f, mSwordRate));
        if (mSwordRate >= 1.0f) {
            if (prevRate < 1.0f) {
                atn::SE::Play("SE_SP015_001", position, 1.0f, 0, -1);
            }
            if (mSwordRate >= 2.0f) {
                mSwordState = SWORD_STATE_ON_GROUND;
                mSwordRate = 2.0f;
                int hitId = BattleTask::Order()->GetHitId();
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_SWORD_THUNDER);
                atn::EffectManager::GetInstance()->SetGroup(this, 1000);
                atn::EffectManager::GetInstance()->PlayEfp(mBs065cEfp, mSwordEnd, mRotation, 1.0f);
                BattleTask::Order()->Explode(this, skill, hitId, mSwordEnd, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
                atn::SE::Play("SE_SP016_002", position, 1.0f, 0, -1);
            }
        }
        atn::Vector3 swordPosition = atn::Lerp(mSwordStart, mSwordEnd, MIN(1.0f, mSwordRate));
        atn::Vector3 rotation = atn::GetRotationFromDirection(difference);
        rotation.x = -rotation.x - (float)M_PI / 2;
        rotation.y += (float)M_PI;
        rotation.x = atn::NormalizeAngle(rotation.x);
        rotation.y = atn::NormalizeAngle(rotation.y);
        rotation.z = atn::NormalizeAngle(rotation.z);
        if (mSwordRate >= 0.8f) {
            float turn = atn::NormalizeAngle(-2.98451304f - rotation.x);
            rotation.x += turn * MIN(1.0f, 3.5f * (mSwordRate - 0.8f));
            swordPosition.y = atn::Lerp(swordPosition.y, 8.0f + mSwordEnd.y, MIN(1.0f, 3.5f * (mSwordRate - 0.8f)));
        }
        atn::Matrix3x4 matrix = atn::TransMatrix(swordPosition);
        matrix.RotateYXZ(rotation);
        mSword->GetModel()->SetMatrix(matrix);
        if (check) {
            atn::ColliResult entry;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, prevPosition, position, 2, &mColliCapsule, 0) &&
                entry.mOwner != 0 &&
                (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA) {
                atn::Vector3 hitPosition = entry.mContact;
                CharaTask* chara = (CharaTask*)entry.mOwner->GetOwner();
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_SWORD_THROW);
                atn::Vector3 direction = difference;
                direction.y = 0.0f;
                direction.Normalize();
                int guard = chara->GetMagicGuardType(this, skill, hitPosition, direction);
                if (db::GetPlayerTypeFromCharaId(chara->GetCharaId()) == db::PLAYER_TYPE_SEIREN && chara->IsLiving() &&
                    chara->GetAIData()->mBattleMode != 0 && rand() % 3 == 0) {
                    guard = 2;
                }
                if (guard != 0) {
                    int power = skill->mEffect.mKnockBackPower - chara->GetStatus()->mBaseParam.mKnockBackResist;
                    float force = BattleTask::Order()->CalcForce(power, 0);
                    atn::Vector3 move = direction * force * 4.0f;
                    chara->StartControlGuard(move, this, 0.1f);
                    atn::SE::Play("SE_BTCOM_015", hitPosition, 2.0f, 0, -1);
                    mSwordState = SWORD_STATE_FALLS;
                    mWatchSword = 1;
                    mSwordRate = 0.0f;
                    mSwordStart = mSword->GetModelBase()->GetMatrix().GetTranslation();
                    atn::Vector3 axis(0.0f, 0.0f, 1.0f);
                    atn::Matrix3x4 swordMatrix = mSword->GetModelBase()->GetMatrix();
                    swordMatrix.ClearTranslation();
                    axis.Transform(swordMatrix);
                    mSwordAngle = atn::GetRotationFromDirection(axis).x - 2.98451304f;
                    atn::ColliResult wall;
                    atn::Vector3 start = chara->GetPosition();
                    start.y += 10.0f;
                    atn::Vector3 end = start;
                    atn::Vector3 charaDirection = chara->GetDirection();
                    atn::Vector3 side;
                    side = charaDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) - charaDirection;
                    side.Normalize();
                    end += side * 20.0f;
                    mSwordEnd = end;
                    if (atn::ColliList::instance_->FindSegmentHit(&wall, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                                  0)) {
                        mSwordEnd = wall.mContact - side * 5.0f;
                    }
                    mSwordEnd.y = mPosition.y;
                    mSwordEnd.y += 11.0f;
                } else {
                    float force = BattleTask::Order()->CalcForce(skill->mEffect.mKnockBackPower, 0);
                    BattleTask::Order()->ApplyBulletHit(this, chara, 0, skill, mSwordHitId, hitPosition,
                                                        difference.GetNormalize(), force, 0);
                    BattleTask::Order()->PlayHitEfp(hitPosition, rotation, 0, 0);
                    atn::SE::Play("SE_BTCOM_006", hitPosition, 1.0f, 0, -1);
                }
            }
        }
        break;
    }
    case SWORD_STATE_FALLS: {
        mSwordRate += 0.03f * atn::RenderConfig::instance_->GetFrameStep();
        if (mSwordRate >= 1.0f) {
            atn::SE::Play("SE_SP015_001", mSwordEnd, 1.0f, 0, -1);
            mSwordState = SWORD_STATE_ON_GROUND;
            mSwordRate = 1.0f;
        }
        atn::Vector3 position = atn::Lerp(mSwordStart, mSwordEnd, MIN(1.0f, mSwordRate));
        position.y += atn::Lerp(0.0f, 50.0f, 1.0f - (1.0f - 2.0f * mSwordRate) * (1.0f - 2.0f * mSwordRate));
        float speed = mSwordRate > 0.95f ? 1.88495576f : 1.25663708f;
        if (mSwordRate > 0.9f) {
            if (fabsf(mSwordAngle) > 0.01f) {
                if (mSwordAngle < 0.0f && mSwordAngle > -speed) {
                    mSwordAngle = 0.0f;
                } else {
                    mSwordAngle += speed;
                }
            }
        } else {
            mSwordAngle += speed;
        }
        mSwordAngle = atn::NormalizeAngle(mSwordAngle);
        atn::Matrix3x4 matrix = atn::TransMatrix(position);
        matrix.RotateX(2.98451304f + mSwordAngle);
        mSword->GetModel()->SetMatrix(matrix);
        break;
    }
    case SWORD_STATE_ON_GROUND: {
        CharaTask* player = PlayerManager::instance_->GetCharaTop();
        if ((mSword->GetModelBase()->GetMatrix().GetTranslation() - player->GetPosition()).GetLengthXZ() < 20.0f &&
            player->IsNormalMode(0)) {
            if (GameUI::instance_ != 0) {
                GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_EQUIP);
                help.mReactionIndex = 1;
                GameUI::instance_->mButtonRHelp = help;
            }
            if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT)) {
                if (GameTask::Order()->GetLocalFlag(241) == 0) {
                    GameTask::Order()->SetLocalFlag(241, 1);
                }
                mSwordState = SWORD_STATE_HELD_BY_LEADER;
                ExchangeSword(PlayerManager::instance_->GetCharaTop());
                player->StartOneMotion(MOTION_ID::CH_ITA02, 0, 0, -1.0f, -1.0f);
                atn::SE::Play("SE_BTCOM_102", player->GetPosition(), 1.0f, 0, -1);
                if (GameUI::instance_ != 0) {
                    GameUI::instance_->ClearButtonHelp();
                }
                if (mIsFinalDefeated == 0) {
                    GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ZANGURG_SWORD_TIME, 1, 0);
                }
            }
        }
        if (GameTask::Order()->GetLocalFlag(237) == 0) {
            GameTask::Order()->SetLocalFlag(237, 1);
        }
        break;
    }
    case SWORD_STATE_HELD_BY_LEADER: {
        if (mIsFinalDefeated == 0) {
            GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ZANGURG_SWORD_TIME, 1, 0);
        }
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            (player->GetCtrlModeSub() == CTRL_SUB_KNOCKDOWN || player->GetCtrlModeSub() == CTRL_SUB_SLIP)) {
            ExchangeSword(player);
            ReleaseSword(1);
            GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ZANGURG_SWORD_TIME, 0, 0);
            mWatchSword = 0;
        }
        break;
    }
    }
    mSword->mModel.CalcMatrixStack(0, 0);
}

void Em201ZanGurgFinal::GetWarpPosition(int place, atn::Vector3& position, float& rotationY) {
    if (mTarget != 0) {
        atn::Vector3 direction = mTarget->GetPosition() - mCenterPoint;
        direction.y = 0.0f;
        if (direction.GetLength() > 0.0001f) {
            direction.Normalize();
        } else {
            direction = atn::Vector3(0.0f, 0.0f, 1.0f);
        }
        switch (place) {
        case 0:
            position = mTarget->GetPosition() + -direction * 25.0f;
            position.y += 10.0f;
            break;
        case 1:
            position = mTarget->GetPosition() + direction * 25.0f;
            position.y += 10.0f;
            break;
        case 2:
            position = mCenterPoint;
            position.y += 10.0f;
            break;
        case 4:
            position = mTarget->GetPosition() + -direction * 50.0f;
            position.y += 10.0f;
            break;
        case 5:
            position = mTarget->GetPosition() + -direction * 20.0f;
            position.y += 10.0f;
            break;
        case 6:
            position = mSword->GetModelBase()->GetMatrix().GetTranslation();
            position.y += 10.0f;
            break;
        }
        atn::ColliResult entry;
        atn::Vector3 end = atn::Vector3(0.0f, -100.0f, 0.0f) + position;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, position, end, atn::ColliList::QUERY_NO_CHARA,
                                                      &mColliCapsule, 0)) {
            position = entry.mPosition;
        }
        rotationY = atn::GetRotationFromDirection(mTarget->GetPosition() - position).y;
    }
}

void Em201ZanGurgFinal::StartExplosion(const char* nodeName) {
    atn::Vector3 offset(0.0f, 0.0f, 20.0f);
    offset.Transform(atn::RotMatrix('y', mRotation.y));
    atn::Vector3 position = mPosition + offset;
    atn::ColliResult entry;
    atn::Vector3 end = atn::Vector3(0.0f, -100.0f, 0.0f) + position;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, position, end, atn::ColliList::QUERY_NO_CHARA, &mColliCapsule,
                                                  0)) {
        position = entry.mPosition;
    }
    int hitId = BattleTask::Order()->GetHitId();
    const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_ZANGURG_METEOR);
    atn::EffectManager::GetInstance()->SetGroup(this, 1000);
    atn::EffectManager::GetInstance()->PlayEfp(mBs065cEfp, position, mRotation, 1.0f);
    BattleTask::Order()->Explode(this, skill, hitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    atn::SE::Play("SE_SP016_002", position, 1.0f, 0, -1);
    mExplosionEfpTime = 10;
}

int Em201ZanGurgFinal::GetMagicGuardType(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                                         const atn::Vector3& direction) const {
    return mShieldBroken != 0 ? 0 : 3;
}

bool Em201ZanGurgFinal::IsAboutToAttack() {
    if (mActionMode == ACTION_MODE_THROW_SWORD && mModel.GetMotionFrame(0) > 45.0f &&
        mModel.GetMotionFrame(0) < 67.0f) {
        return true;
    }
    return false;
}
