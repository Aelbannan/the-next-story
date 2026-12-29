#include "EnemyQuarkSecond.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <boost/tokenizer.hpp>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "Bullet.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EnemyQuarkStand.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "HomingBullet.h"
#include "MapTask.h"
#include "PlayerManager.h"
#include "EquipItemData.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/ColliCapsule.h"
#include "atn/ColliSphere.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/Keyboard.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gmk/SparkCube.h"
#include "gs/NpcSetPoint.h"

// Has the motion reached a frame.
inline bool EnemyQuarkSecond::IsMotionFrame(float frame) const {
    bool result = false;
    if (mModel.GetMotionFrame(0) >= frame) {
        result = true;
    }
    return result;
}

// Is the motion between two frames.
inline bool EnemyQuarkSecond::IsMotionFrame(float start, float end) const {
    bool result = false;
    if (mModel.GetMotionFrame(0) >= start && mModel.GetMotionFrame(0) < end) {
        result = true;
    }
    return result;
}

EnemyQuarkSecond::EnemyQuarkSecond(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mActionState(0), mActionTimer(0), mBarrierState(BARRIER_NONE),
      mAttackWaitTimer(0), mYuris(0), mYurisChants(false), mSonicSkill(0), mMode(0), mShortRangeIndex(0),
      mMiddleRangeIndex(0), mLongRangeIndex(0), mBarrierDone(false), mSonicActive(false), mSonicRadius(0.0f),
      mExtraActionNext(0), mExtraActionKind(0), mAttackCount(0), mDownCount(150), mStundUpDamageCount(10),
      mDownHitCount(0), mUnk16B0(false), mGatheringBurstNext(false), mUnk16B2(false), mUnk16B3(true),
      mIsAppearing(false), mBurstHitCount(0), mGatheringBurstCount(15), mGatheringTime(1200), mThird(0), mDebugDisp(0),
      mShockExpandSonicWave(8.0f), mSonicRadiusMax(300.0f), mAttakedInStick(10), mSwordDirectionLine(150.0f),
      mSwordThrowTime(30) {
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_enemy_quark_second.csv");
    Event::String userData(point->mUserData);
    boost::tokenizer<boost::char_separator<char> > tokens(userData, boost::char_separator<char>(";"));
    for (boost::tokenizer<boost::char_separator<char> >::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        }
    }
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mBs072fEfp.LoadRequest("ef_bs072f.efp");
    mBs054dEfp.LoadRequest("ef_bs054d.efp");
    mBs054aEfp.LoadRequest("ef_bs054a.efp");
    mBs054e01Eff.LoadRequest("ef_bs054e_01.eff");
    mBs058aEfp.LoadRequest("ef_bs058a.efp");
    mBs058cEfp.LoadRequest("ef_bs058c.efp");
    mBs051bEff.LoadRequest("ef_bs051b.eff");
    mBu040aEfp.LoadRequest("ef_bu040a.efp");
    mBu040hEfp.LoadRequest("ef_bu040h.efp");
    mBd008dEfp.LoadRequest("ef_bd008d.efp");
    mBu047bEfp.LoadRequest("ef_bu047b.efp");
    mBu047cEfp.LoadRequest("ef_bu047c.efp");
    mBs079bEfp.LoadRequest("ef_bs079b.efp");
    GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_LOW, 1, 0);
    GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_FAR, 1, 0);
    mColliCapsule.SetUpright(false);
    mCenterPosition.Set(0.0f, 0.0f, 0.0f);
    mIsHomingTarget = 1;
    mSightEnabled = 0;
}

void EnemyQuarkSecond::ReadNumbers(std::vector<int>& table, atn::Csv& csv) {
    while (int value = atn::atoi(csv.GetNextCell())) {
        table.push_back(value);
    }
}

bool EnemyQuarkSecond::Query() {
    if (!IsLoading() && !mBs072fEfp.IsLoading() && !mBs054dEfp.IsLoading() && !mBs054aEfp.IsLoading() &&
        !mBs054e01Eff.IsLoading() && !mBs058cEfp.IsLoading() && !mBs058aEfp.IsLoading() && !mBs051bEff.IsLoading() &&
        !mParamFile.IsLoading() && !mBu040aEfp.IsLoading() && !mBu040hEfp.IsLoading() && !mBd008dEfp.IsLoading() &&
        !mBu047bEfp.IsLoading() && !mBu047cEfp.IsLoading() && !mBs079bEfp.IsLoading() && IsChildTaskAllQueried()) {
        CreateMindows();
        SetFlag(CHARA_FLAG_PASS_WALLS);
        SetTurnRate(0.03f);
        mModel.SetHipsScale("hips", 4.3f, "em211");
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO | CharaStatus::COND_WEAK_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_LEVEL_DOWN | CharaStatus::COND_GUARD_BREAK |
                                    CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mBarrierHpMax = mStatus.mBaseParam.mMaxHP / 5;
        GameScene* scene = GameTask::Order() ? GameTask::Order()->GetCurrentScene() : 0;
        if (mParamFile.GetBuffer() != 0 && scene != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "ShockExpandSnicWave") == 0) {
                    mShockExpandSonicWave = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "AttackWaitTime") == 0) {
                    mAttackWaitTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "BarrierHp") == 0) {
                    mBarrierHpMax = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "GatheringBurstCount") == 0) {
                    mGatheringBurstCount = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "DownCount") == 0) {
                    mDownCount = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "StundUpDamageCount") == 0) {
                    mStundUpDamageCount = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AttackedMaxInStick") == 0) {
                    mAttakedInStick = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "SwordDirectionLine") == 0) {
                    mSwordDirectionLine = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "SwordThrowTime") == 0) {
                    mSwordThrowTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ShortRange") == 0) {
                    mShortRange = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "MiddleRange") == 0) {
                    mMiddleRange = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "LongRange") == 0) {
                    mLongRange = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "ShortRangeTableMode1") == 0) {
                    ReadNumbers(mRangeTable[0][0], csv);
                } else if (strcmp(cell, "MiddleRangeTableMode1") == 0) {
                    ReadNumbers(mRangeTable[0][1], csv);
                } else if (strcmp(cell, "LongRangeTableMode1") == 0) {
                    ReadNumbers(mRangeTable[0][2], csv);
                } else if (strcmp(cell, "ShortRangeTableMode2") == 0) {
                    ReadNumbers(mRangeTable[1][0], csv);
                } else if (strcmp(cell, "MiddleRangeTableMode2") == 0) {
                    ReadNumbers(mRangeTable[1][1], csv);
                } else if (strcmp(cell, "LongRangeTableMode2") == 0) {
                    ReadNumbers(mRangeTable[1][2], csv);
                } else if (strcmp(cell, "ShortRangeTableMode3") == 0) {
                    ReadNumbers(mRangeTable[2][0], csv);
                } else if (strcmp(cell, "MiddleRangeTableMode3") == 0) {
                    ReadNumbers(mRangeTable[2][1], csv);
                } else if (strcmp(cell, "LongRangeTableMode3") == 0) {
                    ReadNumbers(mRangeTable[2][2], csv);
                } else if (strcmp(cell, "LaserSkillID") == 0) {
                    mLaserSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "PierceSkillID") == 0) {
                    mPierceSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "SonicSkillID") == 0) {
                    mSonicSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "SwordSkillID") == 0) {
                    mSwordSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "AttackSkill") == 0) {
                    mAttackSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "BurstSkill") == 0) {
                    mBurstSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "ThirdScriptId") == 0) {
                    mThird = static_cast<EnemyQuarkStand*>(
                        EnemyManager::Order()->FindByScriptId(atoi(csv.GetNextCell())));
                } else if (strcmp(cell, "RainSkill") == 0) {
                    int i = 0;
                    while (int id = atn::atoi(csv.GetNextCell())) {
                        mRainSkill[i] = db::GetSkill(id);
                        i++;
                    }
                }
            } while (csv.NextLine());
        }
        mBarrierHp = mBarrierHpMax;
        mYuris = PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_YURIS);
        if (mSonicSkill != 0) {
            mStatus.SetSkillPack(3, SkillPack(mSonicSkill->mId));
        }
        return true;
    }
    return false;
}

void EnemyQuarkSecond::Execute() {
    if (mIsAppearing) {
        if (mModel.GetMotionFrame(0) < 6.0f) {
            SetVisible(0);
            mActionState = 0;
        } else {
            if (!IsVisible()) {
                atn::EffectManager::GetInstance()->SetGroup(&mBu047bEfp, 0);
                atn::EffectManager::GetInstance()->PlayEfp(mBu047bEfp, &mModel, 1);
                atn::EffectManager::GetInstance()->GroupSkip(&mBu047bEfp, 0, 6);
                atn::EffectManager::GetInstance()->GroupSetStepScale(&mBu047bEfp, 0, 0.5f);
            }
            mModel.SetMotionSpeed(0, 0.5f);
            SetVisible(1);
            if (mModel.GetMotionFrame(0) >= 54.0f && mActionState == 0) {
                GameTask::Order()->GetCamera().SetShake(20, 0.0f, 10.0f);
                mProtectors[0]->SetVisible(1);
                mActionState++;
            }
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mIsAppearing = false;
            SetUntargetable(0);
            StartWait();
        }
        Update();
        UpdateColliCapsule();
        return;
    }
    if (mSonicActive) {
        UpdateShockWaveHit();
    }
    mActionTimer++;
    mAttackWaitTimer++;
    mTarget = mAIData.mTarget;
    UpdateHate();
    if (mTarget == 0) {
        mAIData.mTarget = mTarget = PlayerManager::Order()->GetLeader();
    }
    if (GameTask::Order()->GetLocalFlag(140)) {
        if (mActionMode == ACTION_MODE_DOWN) {
            SetControlMode(CONTROL_MODE_ACTION);
            StartMotion(MOTION_ID::CH_DMA04B, 1, 1.0f);
            mModel.SetMotionBlend(0, 1.0f);
            mActionState = 1;
            mActionTimer = 0;
        } else {
            SetControlMode(CONTROL_MODE_ACTION);
            StartWait();
            ResetAction();
            ReleaseCamera();
            for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                if (player->GetCtrlModeSub() == CTRL_SUB_STICK_BY_QUARK && player->IsLiving()) {
                    player->StartGetUp();
                }
            }
        }
        GameTask::Order()->SetLocalFlag(140, 0);
        if (mBarrierState == BARRIER_ACTIVE) {
            atn::EffectManager::GetInstance()->GroupClear(&mBu040aEfp, 0, 0);
            atn::EffectManager::GetInstance()->SetGroup(&mBu040aEfp, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mBu040aEfp, &mModel, atn::Vector3(0.0f, 0.0f, 0.0f),
                                                       atn::Vector3(0.0f, 0.0f, 0.0f), 4.0f);
            GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_YURIS_BIG_BANG, 1, 0);
            mYuris->GetStatus()->SetPlayerSkills();
            mYuris->GetStatus()->mTension = 1.0f;
            mYuris->GetModel()->SetNodeVisible("op_eyepatch", 0);
        }
    }
    if (mStatus.GetHPRate() < 0.5f) {
        mMode = 2;
    } else if (mStatus.GetHPRate() < 0.8f) {
        mMode = 1;
    } else {
        mMode = 0;
    }
    if (mMode > 1) {
        mStatus.SetTensionRate(1.2f);
    } else if (mMode > 0) {
        mStatus.SetTensionRate(0.7f);
    } else {
        mStatus.SetTensionRate(0.0f);
    }
    if (mBarrierState == BARRIER_ACTIVE && mYuris->GetStatus()->mTension >= 1.0f) {
        if (mYurisChants) {
            if (mYuris->GetCtrlModeSub() == CTRL_SUB_MAGIC) {
                SetLocalFlagOnce(119, 1);
                mYurisChants = false;
            } else if (mYuris->GetCtrlModeSub() != CTRL_SUB_CHANT) {
                SetLocalFlagOnce(117, 1);
                mYurisChants = false;
            }
        } else if (mYuris->GetCtrlModeSub() == CTRL_SUB_CHANT &&
                   mYuris->GetSkill()->mId == db::SKILL_ID_BIG_BANG) {
            mYurisChants = true;
        }
    }
    PlayerManager::Order()->GetLeader();  // the result is not used
    int breaksGimmicks = 0;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        SetTargetMode(TARGET_MODE_AUTO);
    } else {
        if (mTarget != 0) {
            switch (mActionMode) {
            case ACTION_MODE_LASER:
                UpdateLaser();
                break;
            case ACTION_MODE_SHOCK_WAVE:
                UpdateShockWave();
                break;
            case ACTION_MODE_HOMING_SWORD:
                UpdateHomingSword();
                break;
            case ACTION_MODE_SWORD_ATTACK:
                UpdateSwordAttack();
                break;
            case ACTION_MODE_PIERCE:
                UpdatePierce();
                breaksGimmicks = 1;
                break;
            case ACTION_MODE_FALL:
                UpdateFall();
                break;
            case ACTION_MODE_DOWN:
                UpdateDown();
                break;
            case ACTION_MODE_END:
                UpdateEnd();
                break;
            case ACTION_MODE_BURST:
                UpdateBurst();
                break;
            case ACTION_MODE_BULLET_RAIN:
                UpdateBulletRain();
                breaksGimmicks = 1;
                break;
            case ACTION_MODE_GATHERING_BURST:
                UpdateGatheringBurst();
                breaksGimmicks = 1;
                break;
            case ACTION_MODE_BARRIER:
                UpdateBarrier();
                break;
            default:
                UpdateFollow();
                SelectAction();
                breaksGimmicks = 1;
                break;
            }
        }
        if (mActionMode == ACTION_MODE_NORMAL) {
            if (mTarget != 0) {
                mSightControl.SetTargetNode(mTarget->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
            }
        } else {
            mSightControl.ClearTarget(0.3f);
        }
        SetTargetMode(mActionMode < ACTION_MODE_LASER || mActionMode > ACTION_MODE_PIERCE);
        MapTask* map = GameTask::Order()->GetCurrentMap();
        int cameraId = mPosition.y - PlayerManager::Order()->GetLeader()->GetPosition().y > 20.0f ? 3 : 0;
        if (cameraId != map->GetCameraId()) {
            map->SetCameraId(cameraId, 15, -1, 0);
            map->SetDefaultCameraId(cameraId);
        }
    }
    UpdateStatus();
    Update();
    UpdateColliCapsule();
    DamageGimmicks(100, 25.0f, 2 * (float)M_PI, breaksGimmicks);
    if (mDebugDisp) {
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'L')) {
            StartLaser();
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'D')) {
            StartShockWave();
        }
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'M')) {
            StartBulletRain();
        }
    }
}

void EnemyQuarkSecond::Damaged(AttackInfo& info, int unused) {
    if (mIsAppearing) {
        return;
    }
    if (mActionMode == ACTION_MODE_GATHERING_BURST && info.mSkill->mType == db::Skill::TYPE_MAGIC) {
        return;
    }
    if (mActionMode == ACTION_MODE_BARRIER) {
        return;
    }
    info.mForce *= 0.0f;
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    info.mDamageSphereNo = 0;
    switch (mBarrierState) {
    case BARRIER_ACTIVE:
        if (info.mSkill->mId == db::SKILL_ID_BIG_BANG || info.mSkill->mId == db::SKILL_ID_DEBUG_KILL) {
            info.mFlags |= AttackInfo::FLAG_CRITICAL;
            SetLocalFlagOnce(148, 1);
        } else {
            info.mFlags |= AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_NO_DAMAGE;
            SetLocalFlagOnce(145, 1);
            if (info.mAttacker != 0 && info.mKind == AttackInfo::KIND_ATTACK &&
                info.mAttacker->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
                (info.mAttacker->GetCtrlModeSub() == CTRL_SUB_ATTACK ||
                 info.mAttacker->GetCtrlModeSub() == CTRL_SUB_ATTACK_NEXT)) {
                info.mAttacker->StartGuarded(0);
            }
        }
        break;
    case BARRIER_DEFEATED:
        if (info.mAttacker == PlayerManager::Order()->GetLeader() && info.mKind == AttackInfo::KIND_ATTACK) {
            break;
        }
        return;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

// Falls down.
inline void EnemyQuarkSecond::StartDown() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_DOWN;
    StartMotion(MOTION_ID::CH_DMA04A, 0, 1.0f);
    ReleaseCamera();
    mVelocity.y = 0.0f;
    if (mBarrierState == BARRIER_DEFEATED) {
        mShowHateLine = 0;
    }
}

void EnemyQuarkSecond::DamagedSub(AttackInfo& info) {
    if (mActionMode == ACTION_MODE_DOWN && info.mAttacker != 0 && info.mAttacker->IsPlayer()) {
        mDownHitCount++;
    }
    switch (mBarrierState) {
    case BARRIER_NONE:
        mBurstHitCount++;
        if (mStatus.mHP <= 0.0f) {
            mStatus.mHP = 1.0f;
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
            mBarrierState = BARRIER_DEFEATED;
            StartDown();
        } else if (info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
            StartDown();
        }
        break;
    case BARRIER_DEFEATED:
        if (mStatus.mHP <= 0.0f) {
            if (mActionMode != ACTION_MODE_END || info.mSkill->mId != db::SKILL_ID_FINISHING_SLASH) {
                mStatus.mHP = 1.0f;
                mStatus.ClearCondition(CharaStatus::COND_DEAD);
            } else {
                GameTask::Order()->SetLocalFlag(206, 1);
                mModel.SetNodeVisible("op_01_horn_l", 0);
                mModel.SetNodeVisible("op_01_hornlight_l", 0);
            }
        }
        break;
    case BARRIER_ACTIVE:
        mStatus.mHP += info.mResult.mAmount;
        mStatus.ClearCondition(CharaStatus::COND_DEAD);
        mBarrierHp -= info.mResult.mAmount;
        if (mBarrierHp <= 0 || info.mSkill->mId == db::SKILL_ID_BIG_BANG ||
            info.mSkill->mId == db::SKILL_ID_DEBUG_KILL) {
            mBarrierHp = 0;
            info.mResultFlags &= ~AttackInfo::FLAG_PROTECTED;
            info.mResultFlags |= AttackInfo::FLAG_BARRIER_BROKEN;
            mBarrierState = BARRIER_NONE;
            atn::EffectManager::GetInstance()->GroupClear(&mBu040aEfp, 0, 0);
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mBu040hEfp, &mModel, atn::Vector3(0.0f, 0.0f, 0.0f),
                                                       atn::Vector3(0.0f, 0.0f, 0.0f), 4.0f);
            atn::SE::Play("SE_SP007_003", mPosition, 1.0f, 0, -1);
            if (GameVoice::instance_ != 0) {
                GameVoice::instance_->PlayBattleVoice(this, db::VoiceTable::VOICE_DAMAGE_1, 0, 1.0f, 10.0f);
            }
            StartDown();
        }
        break;
    }
}

void EnemyQuarkSecond::SelectAction() {
    if (mTarget == 0) {
        return;
    }
    PlayerManager::Order()->GetLeader();  // the result is not used
    atn::Vector3 position = mTarget->GetPosition();
    float distance = (mPosition - position).GetLengthXZ();
    int action = 0;
    if (mBarrierState != BARRIER_DEFEATED) {
        if (mStatus.mTension >= 1.0f) {
            action = SKILL_SHOCK_WAVE;
        } else if (!mBarrierDone && mMode > 0) {
            action = SKILL_BARRIER;
        } else if (mGatheringBurstNext) {
            mGatheringBurstNext = false;
            action = SKILL_GATHERING_BURST;
        } else if (mBurstHitCount >= mGatheringBurstCount) {
            action = SKILL_BURST;
        } else if (mExtraActionNext != 0) {
            if (mExtraActionKind == 0) {
                mExtraActionKind = 1;
                action = SKILL_HOMING_SWORD;
            } else {
                mExtraActionKind = 0;
                action = SKILL_BULLET_RAIN;
            }
            mExtraActionNext = 0;
        } else if (mAttackWaitTimer > mAttackWaitTime) {
            if (IsFarFromRoomCenter(mPosition)) {
                action = SKILL_BULLET_RAIN;
            } else if (distance <= mShortRange) {
                mShortRangeIndex = MIN(mShortRangeIndex, (int)mRangeTable[mMode][0].size() - 1);
                action = mRangeTable[mMode][0][mShortRangeIndex];
                mShortRangeIndex = (mShortRangeIndex + 1) % mRangeTable[mMode][0].size();
            } else if (distance <= mMiddleRange) {
                mMiddleRangeIndex = MIN(mMiddleRangeIndex, (int)mRangeTable[mMode][1].size() - 1);
                action = mRangeTable[mMode][1][mMiddleRangeIndex];
                mMiddleRangeIndex = (mMiddleRangeIndex + 1) % mRangeTable[mMode][1].size();
            } else {
                mLongRangeIndex = MIN(mLongRangeIndex, (int)mRangeTable[mMode][2].size() - 1);
                action = mRangeTable[mMode][2][mLongRangeIndex];
                mLongRangeIndex = (mLongRangeIndex + 1) % mRangeTable[mMode][2].size();
            }
            mAttackCount++;
            if (mAttackCount >= 3) {
                mExtraActionNext = 1;
                mAttackCount = 0;
            }
        }
    }
    switch (action) {
    case SKILL_SWORD_ATTACK:
        StartSwordAttack();
        break;
    case SKILL_PIERCE:
        StartPierce();
        break;
    case SKILL_SHOCK_WAVE:
        StartShockWave();
        break;
    case SKILL_LASER:
        StartLaser();
        break;
    case SKILL_HOMING_SWORD:
        StartHomingSword();
        break;
    case SKILL_BURST:
        StartBurst();
        break;
    case SKILL_BULLET_RAIN:
        StartBulletRain();
        break;
    case SKILL_GATHERING_BURST:
        StartGatheringBurst();
        break;
    case SKILL_BARRIER:
        StartBarrier();
        break;
    }
}

void EnemyQuarkSecond::UpdateColliCapsule() {
    atn::Capsule shape = mColliCapsule.GetShape();
    shape.mStart = mColliSphere.mCenter + GetDirection() * 10.0f;
    shape.mStart.y -= 10.0f;
    mColliCapsule.mShape = shape;
}

void EnemyQuarkSecond::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mPosition = mColliSphere.mCenter + GetDirection() * 10.0f;
    sphere.mRadius = mColliSphere.mRadius;
    sphere.mPosition.y -= 10.0f;
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 10.0f;
    sphere.mPosition = mModel.GetNodeMatrix("head")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 18.0f;
    sphere.mPosition = mModel.GetNodeMatrix("spine")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 18.0f;
    sphere.mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 1;
}

void EnemyQuarkSecond::UpdateDamageSphere() {
    if (mDamageSpheres.size() == 0) {
        return;
    }
    int i = 0;
    mDamageSpheres[i].mRadius = mColliSphere.mRadius;
    mDamageSpheres[i].mPosition = mColliSphere.mCenter + GetDirection() * 10.0f;
    mDamageSpheres[i].mPosition.y -= 10.0f;
    i++;
    mDamageSpheres[i].mRadius = 10.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("head")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 18.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("spine")->GetTranslation();
    i++;
    mDamageSpheres[i].mRadius = 18.0f;
    mDamageSpheres[i].mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
}

atn::Vector3 EnemyQuarkSecond::GetTargetPosition(int kind) const {
    return mDamageSpheres[0].mPosition;
}

void EnemyQuarkSecond::UpdateMove() {
    float speed = 0.0f;
    float rate = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        rate *= 0.2f;
        atn::Vector3 move = mPointMove.GetMoveVector();
        if ((mTarget->GetPosition() - mPosition).GetLength() < 0.7f * mShortRange) {
            speed = 0.0f;
        } else {
            speed = move.GetLength();
        }
        if (speed > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        } else {
            rotation = mRotation;
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    mPosition.y = 0.0f;
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 0);
}

void EnemyQuarkSecond::ControlMotion() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        return;
    }
    if (mInertia <= 0.0f) {
        mModel.SetMotionSpeed(0, 2.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.1f, 1);
    } else {
        mModel.SetMotionSpeed(0, 2.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
    }
}

void EnemyQuarkSecond::UpdateFollow() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
            if (mAIData.mPrevTarget != mTarget) {
                SetControlMode(CONTROL_MODE_ACTION);
                MoveToChara(mTarget, -1.0f, 0);
            }
        } else {
            SetControlMode(CONTROL_MODE_ACTION);
            MoveToChara(mTarget, -1.0f, 0);
        }
    }
    mPushVelocity = atn::constant::VEC3_ZERO;
    mVelocity = atn::constant::VEC3_ZERO;
    UpdateMove();
}

// Turns towards a position.
inline void EnemyQuarkSecond::Turn(const atn::Vector3& target) {
    float angle = atn::GetRotationFromDirection(target - mPosition).y;
    float difference = atn::NormalizeAngle(angle - mRotation.y);
    float length = ABS(difference);
    float limit = atn::math::DegreeToRadian(12.0f);
    if (length <= limit) {
        mRotation.y = angle;
    } else if (difference <= 0.0f) {
        mRotation.y -= limit;
    } else {
        mRotation.y += limit;
    }
}

// Turns towards a character.
inline void EnemyQuarkSecond::Turn(const CharaTask* target) {
    Turn(target->GetPosition());
}

void EnemyQuarkSecond::UpdateLaser() {
    if (mActionState == 0) {
        Turn(mTarget);
        atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation * 0.3f);
        if (mModel.GetMotionFrame(0) >= 70.0f) {
            mActionState++;
            atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
            atn::eff::nbEffGroup(this, 1000);
            atn::EffectManager::GetInstance()->PlayEfp(mBs054aEfp, &mModel, atn::constant::VEC3_ZERO,
                                                       atn::constant::VEC3_ZERO, 1.0f);
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= 75.0f) {
            mActionState++;
            atn::Vector3 position(0.0f, 0.0f, 20.0f);
            position.Transform(*mModel.GetNodeMatrix("head"));
            atn::Vector3 target = mTarget->GetModel()->GetNodeMatrix("spine")->GetTranslation();
            mLaserDirection = target - position;
            mLaserDirection.Normalize();
            mLaserMatrix.SetIdentity();
            mLaserMatrix.Rotate(atn::GetRotationFromDirection(mLaserDirection));
            mLaserMatrix.m[0][3] = position.x;
            mLaserMatrix.m[1][3] = position.y;
            mLaserMatrix.m[2][3] = position.z;
            atn::eff::nbEffGroup(this, 1000);
            atn::EffectManager::GetInstance()->PlayEx(&mBs054e01Eff, -1, 5, &mLaserMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
            CalcBaseMatrix();
            BattleTask::Order()->Throw(this, mLaserSkill, position, mLaserDirection, 0, 0, 0, 0.0f, 1.0f);
            atn::SE::Play("SE_EM211_009_2", 1.0f, 0, -1);
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
        atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
    }
}

void EnemyQuarkSecond::UpdateShockWave() {
    if (mActionState == 0) {
        UpdateJump(1, mCenterPosition + atn::Vector3(0.0f, 0.0f, 1.0f), 90.0f);
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01C) {
            mActionState++;
            StartMotion(MOTION_ID::CH_IMS06A, 0, 1.0f);
            atn::eff::nbEffGroup(this, 1002);
            atn::EffectManager::GetInstance()->PlayEfp(mBs058aEfp, &mModel, 1.0f);
            mActionTimer = 0;
        }
    } else if (mActionState == 1) {
        if (mActionTimer >= mSonicSkill->mCastTime) {
            mActionState++;
            mModel.SetMotion(0, MOTION_ID::CH_IMS06C, 0.0f, 0, 0, 0.1f, 1);
            atn::EffectManager::GetInstance()->GroupClear(this, 1002, 0);
            atn::eff::nbEffGroup(this, 1001);
            atn::EffectManager::GetInstance()->PlayEfp(mBs058cEfp, &mModel, 1.0f);
        }
        mPosition.y = MIN(90.0f, 5.0f + mPosition.y);
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_IMS06A && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_IMS06B, 1.0f, 1, 0, 0.1f, 1);
        }
    } else if (mActionState == 2) {
        mPosition.y = atn::Lerp(90.0f, 0.0f, MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 45.0f) / 4.0f)));
        GameTask* task = GameTask::Order();
        if (mModel.GetMotionFrame(0) >= 49.0f) {
            atn::Vector3 start(0.0f, 0.0f, 90.0f);  // not used
            mActionState++;
            task->SetShake(10, 7.0f, 8.0f);
            atn::Vector3 offset(0.0f, 0.0f, 65.0f);
            offset.Transform(atn::EulerMatrix(mRotation));
            mSonicActive = true;
            mSonicHitId = BattleTask::Order()->GetHitId();
            mSonicPosition = mPosition + offset;
            mSonicPosition.y = 0.0f;
            mStatus.mTension = 0.0f;
            atn::SE::Play("SE_EM211_010", 1.0f, 0, -1);
        }
    } else {
        mPosition.y = atn::Lerp(90.0f, 0.0f, MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 45.0f) / 4.0f)));
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
            mPosition.y = 0.0f;
        }
    }
}

void EnemyQuarkSecond::UpdateSwordAttack() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
        return;
    }
    if (mModel.GetMotionFrame(0) < 38.0f) {
        Turn(mTarget);
    }
    if (mModel.GetMotionFrame(0) >= 47.0f && mModel.GetMotionFrame(0) < 49.0f) {
        BattleTask::Order()->Attack(this, mAttackSkill, mHitId, 0.0f, 30, -1);
    }
}

void EnemyQuarkSecond::UpdateBurst() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 45.0f) {
            mActionState++;
            BattleTask::Order()->Explode(this, mBurstSkill, BattleTask::Order()->GetHitId(), mPosition,
                                               mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
            atn::static_vector<CharaTask*, 32> targets;
            for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                if (player->IsLiving() && !player->IsUntargetable() && !IsSameSide(player, 1) &&
                    player->GetAIData()->mBattleMode != 0) {
                    targets.push_back(player);
                }
            }
            int num = MAX(7, targets.size());
            int hitId = BattleTask::Order()->GetHitId();
            for (int i = 0; i < num; i++) {
                atn::Vector3 direction = GetDirection() * atn::RotMatrix('y', i * (2 * (float)M_PI / num));
                direction.y += 0.4f;
                if (targets.size() != 0) {
                    HomingParam param;
                    param.mTarget = targets[i % targets.size()];
                    param.mTurnAngleMax = 1.2566371f;
                    param.mStraightTime = 0.0f;
                    param.mHitId = hitId;
                    BattleTask::Order()->Throw(
                        this, db::GetSkill(mBurstSkill->mEffect.mSubSkillId), GetCapsuleCenter(), direction, &param,
                        Bullet::FLAG_ONLY_CHARAS | Bullet::FLAG_STAY | Bullet::FLAG_ONLY_TARGET, 0, 0.0f, 1.0f);
                }
            }
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

// Sets where the attack moves to, on the ground.
inline void EnemyQuarkSecond::SetWay(atn::Vector3 target) {
    mAttackWay.mTarget = target;
    mAttackWay.mTarget.y = 0.0f;
    mAttackWay.mRotation = atn::GetRotationFromDirection(target - mPosition);
    mAttackWay.mDirection = target - mPosition;
    mAttackWay.mDirection.y = 0.0f;
    mAttackWay.mDirection.Normalize();
    mAttackWay.mStart = mPosition;
    mInertia = 0.0f;
}

void EnemyQuarkSecond::UpdatePierce() {
    if (IsMotionFrame(mModel.GetMotionEndFrame(0) - 5.0f)) {
        StartWait();
        return;
    }
    if (IsMotionFrame(65.0f, 67.0f)) {
        mModel.SetMotionSpeed(0, 0.15f);
    } else {
        mModel.SetMotionSpeed(0, 2.0f);
    }
    atn::EffectManager::GetInstance()->GroupSetStepScale(&mBs079bEfp, 0, mModel.GetMotionSpeed(0));
    float rate = MAX(0.0f, MIN(1.0f, (mModel.GetMotionFrame(0) - 58.0f) / 3.0f));
    mPosition = atn::Lerp(mAttackWay.mStart, mAttackWay.mTarget, rate);
    if (mModel.GetMotionFrame(0) <= 49.0f) {
        Turn(mTarget);
        atn::Vector3 target = mTarget->GetPosition();
        SetWay(target);
        atn::Vector3 offset(0.0f, 0.0f, 45.0f);
        offset.Transform(atn::RotMatrix('y', mAttackWay.mRotation.y));
        mAttackWay.mTarget -= offset;
    }
    if (mModel.GetMotionFrame(0) >= 61.0f && mModel.GetMotionFrame(0) < 65.0f) {
        BattleTask::Order()->Attack(this, mPierceSkill, mHitId, 0.0f, 30, -1);
    }
}

void EnemyQuarkSecond::UpdateJump(int isHorizontal, const atn::Vector3& target, float height) {
    float distance;
    if (isHorizontal) {
        distance = (mAttackWay.mTarget - mPosition).GetLengthXZ();
    } else {
        distance = (mAttackWay.mTarget - mPosition).GetLength();
    }
    float limit = MIN(10.0f, distance);
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01A) {
        mModel.SetMotionSpeed(0, 2.0f);
        if (IsMotionFrame(mModel.GetMotionEndFrame(0) - 5.0f)) {
            mModel.SetMotion(0, MOTION_ID::CH_SK01B, 0.0f, 0, 0, 0.1f, 1);
        }
        if (IsMotionFrame(15.0f)) {
            mInertia = MIN(limit, 0.5f + mInertia);
        }
    } else if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01B) {
        mModel.SetMotionSpeed(0, 1.0f);
        if (distance < 20.0f) {
            mModel.SetMotion(0, MOTION_ID::CH_SK01C, 0.0f, 0, 0, 0.1f, 1);
        }
        mInertia = MIN(limit, 0.5f + mInertia);
    } else if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01C) {
        mModel.SetMotionSpeed(0, 2.0f);
        atn::Vector3 difference = mAttackWay.mTarget - mPosition;
        difference.y = 0.0f;
        mInertia = MIN(limit, 0.2f * distance);
        difference.Normalize();
        if (difference.Dot(mAttackWay.mDirection) < 0.0f) {
            mInertia = 0.0f;
        }
        if (IsMotionFrame(mModel.GetMotionEndFrame(0) - 8.0f)) {
            StartWait();
            return;
        }
    }
    if (mInertia > 0.5f) {
        Turn(target);
    }
    atn::Vector3 move = mAttackWay.mDirection * mInertia;
    mPosition += move;
    mPosition.y += height / mModel.GetMotionEndFrame(0);
}

void EnemyQuarkSecond::UpdateHomingSword() {
    if (mActionState == 0) {
        UpdateJump(1, mCenterPosition, 90.0f);
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01C) {
            mModel.SetMotion(0, MOTION_ID::CH_IMS06A, 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
            mActionTimer = 0;
            mActionState++;
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_CHANT;
            SetSkill(mSwordSkill);
            mChantFrame = mActionTimer;
            mChantTime = mSwordSkill->mCastTime;
        }
    } else if (mActionState == 1) {
        mChantFrame = mActionTimer;
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_IMS06B, 0.0f, 0, 0, 0.1f, 1);
            mActionState++;
        }
    } else if (mActionState == 2) {
        mChantFrame = mActionTimer;
        if (mActionTimer >= mSwordSkill->mCastTime) {
            SetControlMode(CONTROL_MODE_ACTION);
            mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.05f, 1);
            mModel.SetMotionSpeed(0, 0.7f);
            mActionState++;
        }
    } else if (mActionState == 3) {
        if (mModel.GetMotionFrame(0) >= 35.0f) {
            atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);  // not used
            atn::static_vector<CharaTask*, 4> targets;
            if (mTarget->GetAttractHate()) {
                targets.push_back(mTarget);
            } else {
                for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                     player = player->GetNext()) {
                    if (player->IsAlive()) {
                        targets.push_back(player);
                    }
                }
            }
            if (targets.size() != 0) {
                for (int i = 0; i < 5; i++) {
                    CharaTask* target = targets[i % targets.size()];
                    atn::Vector3 direction(0.0f, 1.0f, 0.0f);
                    direction.Transform(
                        atn::EulerMatrix(0.0f, mRotation.y, (float)M_PI * ((i + 0.5f) / 5.0f) - (float)M_PI / 2.0f));
                    atn::Vector3 position = mModel.GetNodeMatrix("spine")->GetTranslation();
                    HomingParam param;
                    param.mTarget = target;
                    param.mStraightTime = 6.0f;
                    param.mAcceleration = 0.3f;
                    param.mSpeedAddMax = 8.0f;
                    param.mHomingTime = 300.0f;
                    param.mTurnAngleMax = 0.62831855f;
                    param.mHitId = BattleTask::Order()->GetHitId();
                    BattleTask::Order()->Throw(this, mSwordSkill, position, direction, &param,
                                               Bullet::FLAG_STAY | Bullet::FLAG_GUARDABLE, 0, 0.0f,
                                                     1.0f);
                }
            }
            atn::SE::Play("SE_EM211_012", 1.0f, 0, -1);
            mActionState++;
        }
    } else if (mActionState == 4) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK01C, 0.0f, 0, 0, 0.1f, 1);
            mActionState++;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
        mPosition.y = 0.0f;
    } else {
        mPosition.y -= 90.0f / mModel.GetMotionEndFrame(0);
        if (mPosition.y < 0.0f) {
            mPosition.y = 0.0f;
        }
    }
}

void EnemyQuarkSecond::UpdateBulletRain() {
    if (mActionState == 0) {
        UpdateJump(1, mCenterPosition, 90.0f);
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01C) {
            mActionState++;
            mModel.SetMotion(0, MOTION_ID::CH_IMS06A, 0.0f, 0, 0, 0.1f, 1);
            atn::Vector3 position = mPosition + GetDirection() * 35.0f;
            position.y += 30.0f;
            mLaserMatrix = atn::TransMatrix(position);
            mLaserMatrix.Scale(0.1f, 0.1f, 0.1f);
            atn::eff::nbEffGroup(this, 1007);
            atn::EffectManager::GetInstance()->PlayEx(&mBs051bEff, -1, 5, &mLaserMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_CHANT;
            SetSkill(mSwordSkill);
            mChantFrame = mActionTimer;
            mChantTime = mRainSkill[0]->mCastTime;
        }
    } else if (mActionState == 1) {
        mChantFrame = mActionTimer;
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_IMS06B, 0.0f, 0, 0, 0.1f, 1);
            mActionState++;
        }
    } else if (mActionState == 2) {
        mChantFrame = mActionTimer;
        if (mActionTimer >= mRainSkill[0]->mCastTime) {
            mActionState++;
            atn::EffectManager::GetInstance()->GroupClear(this, 1002, 1);
            mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
            atn::Vector3 position = mPosition + GetDirection() * 35.0f;
            position.y += 30.0f;
            mLaserMatrix = atn::TransMatrix(position);
            mLaserMatrix.Scale(0.1f, 0.1f, 0.1f);
            atn::eff::nbEffGroup(this, 1007);
            atn::EffectManager::GetInstance()->PlayEx(&mBs051bEff, -1, 5, &mLaserMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
        }
    } else if (mActionState == 3) {
        SetControlMode(CONTROL_MODE_ACTION);
        atn::Vector3 position = mPosition + GetDirection() * 35.0f;
        position.y += 30.0f;
        float scale = atn::Lerp(0.1f, 4.0f, mModel.GetMotionFrame(0) / 35.0f);
        if (mModel.GetMotionFrame(0) >= 35.0f) {
            scale = atn::Lerp(4.0f, 0.01f, (mModel.GetMotionFrame(0) - 35.0f) / 35.0f);
            for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                for (int i = 0; i < 3; i++) {
                    atn::Vector3 target = player->GetPosition();
                    target += atn::Vector3(GetRandomFloat(-20.0f, 20.0f), GetRandomFloat(-20.0f, 20.0f),
                                           GetRandomFloat(-20.0f, 20.0f));
                    atn::Vector3 direction = target - position;
                    direction.Normalize();
                    BattleTask::Order()->Throw(this, mRainSkill[rand() % 2],
                                                     position + direction * GetRandomFloat(-10.0f, 20.0f), direction, 0,
                                                     Bullet::FLAG_NO_HIT_EFFECT, 0, 0.0f, 1.0f);
                }
            }
            if (mModel.GetMotionFrame(0) >= 70.0f) {
                mActionState++;
                atn::EffectManager::GetInstance()->GroupClear(this, 1007, 0);
            }
        }
        mLaserMatrix = atn::TransMatrix(position);
        mLaserMatrix.Scale(scale, scale, scale);
    } else if (mActionState == 4) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 1.0f) {
            mActionState++;
            atn::EffectManager::GetInstance()->GroupClear(this, 1007, 0);
            mModel.SetMotion(0, MOTION_ID::CH_SK01C, 0.0f, 0, 0, 0.1f, 1);
        }
    } else {
        mPosition.y -= 90.0f / mModel.GetMotionEndFrame(0);
        if (mPosition.y < 0.0f) {
            mPosition.y = 0.0f;
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
            mPosition.y = 0.0f;
        }
    }
}

void EnemyQuarkSecond::DrawInBullet(Bullet* bullet, const atn::Vector3& position) {
    bullet->AddFlags(Bullet::FLAG_BOUNCED);
    atn::Vector3 bulletPosition = bullet->GetPosition();
    atn::Vector3 difference = position - bulletPosition;
    float distance = difference.GetLength();
    if (distance <= 5.0f) {
        if (!mTakenBulletSkills.full()) {
            mTakenBulletSkills.push_back(bullet->GetParam().mSkill);
        }
        bullet->End(1, 0);
        return;
    }
    difference.Normalize();
    atn::Vector3 velocity = bullet->GetVelocity();
    float speed = velocity.GetLength();
    if (bullet->GetDistance() > 250.0f) {
        velocity.Normalize();
        velocity = atn::Lerp(velocity, difference, MIN(1.0f, (bullet->GetDistance() - 200.0f) / 400.0f));
    } else {
        difference *= 3.0f;
        velocity = velocity + difference;
    }
    velocity.Normalize();
    velocity.x *= speed > distance ? distance : speed;
    velocity.y *= speed > distance ? distance : speed;
    velocity.z *= speed > distance ? distance : speed;
    bullet->SetVelocity(velocity);
}

void EnemyQuarkSecond::UpdateGatheringBurst() {
    if (mActionState == 0) {
        UpdateJump(1, mCenterPosition, 90.0f);
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01C) {
            mActionState++;
            mModel.SetMotion(0, MOTION_ID::CH_SK01B, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 0.7f);
            atn::eff::nbEffGroup(this, 1002);
            atn::EffectManager::GetInstance()->PlayEfp(mBs058aEfp, &mModel, 1.0f);
            mActionTimer = 0;
            mUnk16B2 = true;
            mUnk16B3 = false;
        }
    } else if (mActionState == 1) {
        if (mActionTimer > mGatheringTime || mTakenBulletSkills.full()) {
            mActionState++;
            atn::EffectManager::GetInstance()->GroupClear(this, 1002, 0);
            mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else {
            atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
            for (int i = 0; i < BattleTask::HOMING_BULLET_MAX; i++) {
                HomingBullet& bullet = BattleTask::Order()->mHomingBullet[i];
                if (bullet.IsUsed()) {
                    DrawInBullet(&bullet, position);
                }
            }
            for (int i = 0; i < BattleTask::BULLET_MAX; i++) {
                Bullet& bullet = BattleTask::Order()->mBullet[i];
                if (bullet.IsUsed()) {
                    DrawInBullet(&bullet, position);
                }
            }
        }
    } else if (mActionState == 2) {
        if (mModel.GetMotionFrame(0) >= 35.0f) {
            if (mModel.GetMotionFrame(0) >= 38.5f) {
                mActionState++;
            }
            std::vector<PlayerTask*> targets;
            for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                targets.push_back(player);
            }
            atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
            for (unsigned int i = 0; i < mTakenBulletSkills.size(); i++) {
                const db::Skill* skill = mTakenBulletSkills[i];
                atn::Vector3 direction = targets[rand() % targets.size()]->GetPosition() - position;
                direction +=
                    atn::Vector3(GetRandomFloat(-5.0f, 5.0f), GetRandomFloat(-5.0f, 5.0f), GetRandomFloat(-5.0f, 5.0f));
                direction.Normalize();
                BattleTask::Order()->Throw(this, skill, position, direction, 0, 0, 0, 0.0f, 1.0f);
            }
        }
    } else {
        mPosition.y -= 90.0f / mModel.GetMotionEndFrame(0);
        if (mPosition.y < 0.0f) {
            mPosition.y = 0.0f;
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
            mPosition.y = 0.0f;
        }
    }
}

// Falls until the ground.
inline void EnemyQuarkSecond::Fall() {
    mVelocity.y += -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    mPosition.y += mVelocity.y;
    if (mPosition.y < 0.0f) {
        mPosition.y = 0.0f;
        mVelocity.y = 0.0f;
    }
}

void EnemyQuarkSecond::UpdateFall() {
    Fall();
    if (mActionTimer >= 150 || mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

void EnemyQuarkSecond::UpdateDown() {
    Fall();
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartMotion(MOTION_ID::CH_DMA04B, 1, 1.0f);
            mActionState = 1;
            mActionTimer = 0;
            mDownHitCount = 0;
        }
    } else if (mActionState == 1) {
        if (mBarrierState != BARRIER_DEFEATED && (mActionTimer >= mDownCount || mDownHitCount > mStundUpDamageCount)) {
            StartMotion(MOTION_ID::CH_DMA04C, 0, 1.0f);
            mActionState = 2;
        }
    } else if (mActionState == 2) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
        }
    }
}

void EnemyQuarkSecond::UpdateEnd() {
    Fall();
    GameTask* game = GameTask::Order();
    GameCamera* camera = &game->GetCamera();
    if (mActionState == 0) {
        mTarget = PlayerManager::Order()->GetLeader();
        Turn(mTarget);
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState++;
            if (!IsDead()) {
                mStatus.mHP = 0.0f;
                mStatus.SetCondition(CharaStatus::COND_DEAD, 0);
                GameTask::Order()->SetLocalFlag(206, 1);
                mModel.SetNodeVisible("op_01_horn_l", 0);
                mModel.SetNodeVisible("op_01_hornlight_l", 0);
            }
            mModel.SetMotion(0, MOTION_ID::CH_DMA09A, 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 0.5f);
            mProtectors[0]->SetVisible(0);
            mPosition.Set(0.0f, 0.0f, 0.0f);
            mActionTimer = 0;
            mThird->SetPosition(mPosition);
            mThird->SetRotation(mRotation);
            mThird->GetModel()->SetMotionFrame(0, 0.0f);
            mThird->GetModel()->SetMotionSpeed(0, mModel.GetMotionSpeed(0));
            PlayerTask* player = PlayerManager::Order()->GetLeader();
            BattleTask::Order()->Explode(player, db::GetSkill(db::SKILL_ID_QUARK_EVENT_HEAL),
                                         BattleTask::Order()->GetHitId(),
                                               mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
            atn::eff::nbEffGroup(&mBu047cEfp, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mBu047cEfp, &mModel, 1.0f);
            atn::EffectManager::GetInstance()->GroupSetStepScale(&mBu047cEfp, 0, 0.5f);
            atn::SE::Play("SE_DG040_106", 1.0f, 0, -1);
        }
    } else if (mActionState == 1 || mActionState == 2) {
        float rate = MAX(
            0.0f, MIN(1.0f, (mModel.GetMotionFrame(0) - 10.0f) / (mModel.GetMotionEndFrame(0) - 15.0f)));
        float scale = atn::Lerp(0.4f, 1.0f, rate);
        mScale.x = scale;
        mScale.y = scale;
        mScale.z = scale;
        if (camera->mTarget == 0) {
            GameCamera::Param param = camera->GetDefaultParam();
            camera->SetTargetChara(this);
            param.mPitch = 0.08726646f;
            param.mAngleOfView = 0.7853982f;
            param.mLength = 15.0f;
            param.mOffsetY = 8.0f;
            camera->StartParamChange(param, 0.05f);
            atn::Vector3 position = mModel.GetNodeMatrix("spine1")->GetTranslation();
            camera->StartAttention(position);
        } else {
            camera->SetTargetChara(this);
            camera->GetAttention().mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            ReleaseCamera();
            GameTask::Order()->SetLocalFlag(207, 1);
            mActionTimer = 0;
            mActionState++;
            Deactivate();
        }
        if (mModel.GetMotionFrame(0) >= 108.0f && mActionState == 1) {
            game->SetShake(30, 0.0f, 10.0f);
            mActionState++;
        }
        if (mModel.GetMotionFrame(0) >= 110.0f) {
            SetVisible(0);
        }
    } else if (camera->mTarget != 0) {
        camera->SetTargetChara(0);
        camera->GetActionParamChange()->End();
        camera->StopAttention(0);
    }
}

void EnemyQuarkSecond::UpdateBarrier() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 35.0f) {
            mActionState++;
            mBarrierState = BARRIER_ACTIVE;
            atn::eff::nbEffGroup(&mBu040aEfp, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mBu040aEfp, &mModel, atn::Vector3(0.0f, 0.0f, 0.0f),
                                                       atn::Vector3(0.0f, 0.0f, 0.0f), 4.0f);
            atn::SE::Play("SE_SP007_001", mPosition, 1.0f, 0, -1);
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 1.0f) {
        StartWait();
    }
}

void EnemyQuarkSecond::ResetAction() {
    mActionState = 0;
    mActionTimer = 0;
    mAttackWaitTimer = 0;
    mHitId = BattleTask::Order()->GetHitId();
    atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
    atn::EffectManager::GetInstance()->GroupClear(this, 1001, 0);
    atn::EffectManager::GetInstance()->GroupClear(this, 1002, 1);
    atn::EffectManager::GetInstance()->GroupClear(this, 1005, 0);
    atn::EffectManager::GetInstance()->GroupClear(this, 1007, 0);
    atn::EffectManager::GetInstance()->GroupClear(this, 1008, 0);
    atn::EffectManager::GetInstance()->GroupClear(this, 1009, 0);
}

void EnemyQuarkSecond::StartWait() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_NORMAL;
    StartMotion(MOTION_ID::CH_WTN00, 1, 1.0f);
}

void EnemyQuarkSecond::StartLaser() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_LASER;
    atn::eff::nbEffGroup(this, 1000);
    StartMotion(MOTION_ID::CH_SK03C, 0, 2.0f);
    atn::EffectManager::GetInstance()->PlayEfp(mBs054dEfp, &mModel, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                               1.0f);
    atn::Vector3 target = mTarget->GetModel()->GetNodeMatrix("spine")->GetTranslation();
    atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
    mLaserDirection = target - position;
    mLaserDirection.Normalize();
    atn::SE::Play("SE_EM211_009_1", 1.0f, 0, -1);
}

void EnemyQuarkSecond::StartShockWave() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_SHOCK_WAVE;
    mSonicRadius = 0.0f;
    mSonicActive = false;
    StartMotion(MOTION_ID::CH_SK01A, 0, 1.0f);
    atn::Vector3 target = mCenterPosition;
    SetWay(target);
}

// The one of two points of the map that is farther from the player.
static inline atn::Vector3 GetFarPoint() {
    const gs::WarpPoint* point3 = GameTask::Order()->GetCurrentScene()->FindPoint(3);
    const gs::WarpPoint* point4 = GameTask::Order()->GetCurrentScene()->FindPoint(4);
    atn::Vector3 position3 = point3->mPosition;
    atn::Vector3 position4 = point4->mPosition;
    atn::Vector3 player = PlayerManager::Order()->GetLeader()->GetPosition();
    float distance3 = (position3 - player).GetLengthXZ();
    float distance4 = (position4 - player).GetLengthXZ();
    return distance3 < distance4 ? position4 : position3;
}

void EnemyQuarkSecond::StartHomingSword() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_HOMING_SWORD;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_SK01A, 0, 1.0f);
    atn::Vector3 target = GetFarPoint();
    SetWay(target);
}

void EnemyQuarkSecond::StartSwordAttack() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_SWORD_ATTACK;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_ATS00, 0, 1.0f);
    atn::Vector3 target = mTarget->GetPosition();
    SetWay(target);
}

void EnemyQuarkSecond::StartBurst() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_BURST;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_ATS01, 0, 1.0f);
    mBurstHitCount = 0;
    atn::eff::nbEffGroup(this, 1008);
    atn::EffectManager::GetInstance()->PlayEfp(mBs072fEfp, &mModel, 1.0f);
}

void EnemyQuarkSecond::StartPierce() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_PIERCE;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_SK02A, 0, 1.0f);
    atn::Vector3 target = mTarget->GetPosition();
    SetWay(target);
    atn::eff::nbEffGroup(this, 1009);
    atn::EffectManager::GetInstance()->PlayEfp(mBs079bEfp, &mModel, 1.0f);
}

void EnemyQuarkSecond::StartBulletRain() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_BULLET_RAIN;
    StartMotion(MOTION_ID::CH_SK01A, 0, 1.0f);
    atn::Vector3 target = GetFarPoint();
    SetWay(target);
}

void EnemyQuarkSecond::StartGatheringBurst() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_GATHERING_BURST;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_SK01A, 0, 1.0f);
    atn::Vector3 target = GetFarPoint();
    SetWay(target);
}

void EnemyQuarkSecond::StartBarrier() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_BARRIER;
    StartMotion(MOTION_ID::CH_SK05A, 0, 1.0f);
    mBarrierDone = true;
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(this, db::VoiceTable::VOICE_STRONG_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

// A circle of explosions that grows.
void EnemyQuarkSecond::UpdateShockWaveHit() {
    atn::Vector3 offset(0.0f, 0.0f, mSonicRadius);
    float angle = mRotation.y;
    for (int i = 0; i < 180; i++) {
        angle += atn::math::DegreeToRadian(2.0f * i);
        angle = atn::NormalizeAngle(angle);
        offset.Transform(atn::RotMatrix('y', angle));
        BattleTask::Order()->Explode(this, mSonicSkill, mSonicHitId, mSonicPosition + offset,
                                           atn::Vector3(0.0f, angle, 0.0f), 3.0f, 0, 30, -1, -1, 1.0f);
        if (mDebugDisp) {
            atn::DrawHelper::instance_->DrawLineSphere(mSonicPosition + offset, mSonicSkill->mEffect.mRadius, 1000.0f,
                                                       0xFF000000);
        }
    }
    if (mSonicRadius >= mSonicRadiusMax) {
        atn::EffectManager::GetInstance()->GroupClear(this, 1001, 0);
        mSonicActive = false;
    }
    mSonicRadius += mShockExpandSonicWave;
}

void EnemyQuarkSecond::StartMotion(int motionNo, int loop, float speed) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, speed);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
}

void EnemyQuarkSecond::DamageGimmicks(int damage, float range, float angle, int isBreak) {
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->GetId() != 48004 && gimmick->GetId() != 48001) {
            continue;
        }
        atn::Vector3 position = gimmick->GetCenterPosition();
        atn::Vector3 difference = position - mModel.GetNodeMatrix("spine")->GetTranslation();
        difference.y = 0.0f;
        float distance = difference.GetLengthXZ();
        const atn::ColliSphere* colli = static_cast<const atn::ColliSphere*>(gimmick->GetDamageColli());
        if (colli != 0) {
            distance -= colli->GetRadius();
        }
        if (distance <= range) {
            difference.Normalize();
            atn::Vector3 direction = GetDirection();
            direction.y = 0.0f;
            if ((float)acos(difference.Dot(direction)) <= 0.5f * angle && isBreak) {
                GimmickDamageParam param;
                memset(&param, 0, sizeof(param));
                param.mDamage = damage;
                param.mAttacker = this;
                gimmick->Damaged(&param);
            }
        }
        if (distance <= 2.0f * range && gimmick->GetState() == 3) {
            static_cast<gmk::SparkCube*>(gimmick)->mStateFrame = 0.0f;
        }
    }
}

bool EnemyQuarkSecond::IsFarFromRoomCenter(const atn::Vector3& position) const {
    return (position - mCenterPosition).GetLengthXZ() >= 380.0f;
}

void EnemyQuarkSecond::SetLocalFlagOnce(int flag, int value) {
    if (!GameTask::Order()->GetLocalFlag(flag)) {
        GameTask::Order()->SetLocalFlag(flag, value);
    }
}

void EnemyQuarkSecond::CreateMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("Quark");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddInt("AttackWaitTime", &mAttackWaitTime, 1, 999999, 1, 0, 0);
    folder->AddInt("GatheringBurstCount", &mGatheringBurstCount, 1, 999999, 1, 0, 0);
    folder->AddInt("DownCount", &mDownCount, 1, 999999, 1, 0, 0);
    folder->AddInt("StundUpDamageCount", &mStundUpDamageCount, 1, 999999, 1, 0, 0);
    folder->AddInt("AttakedInStick", &mAttakedInStick, 1, 999, 1, 0, 0);
    folder->AddFloat("ShortRange", &mShortRange, 0.0f, 9999.0f, 0.01f, 0, 0);
    folder->AddFloat("MiddleRange", &mMiddleRange, 0.0f, 9999.0f, 0.01f, 0, 0);
    folder->AddFloat("LongRange", &mLongRange, 0.0f, 9999.0f, 0.01f, 0, 0);
    folder->AddFloat("SwordDirectionLine", &mSwordDirectionLine, 0.0f, 1000.0f, 0.01f, 0, 0);
    folder->AddInt("SwordThrowTime", &mSwordThrowTime, 0, 999999, 1, 0, 0);
    folder->AddFloat("ShockExpandSonicWave", &mShockExpandSonicWave, 0.0f, 100.0f, 0.01f, 0, 0);
}

void EnemyQuarkSecond::UpdateHate() {
    BattleTask::HateStruct* hate = BattleTask::Order()->GetHateStruct(this);
    if (mYurisChants && !PlayerManager::Order()->GetCharaTop()->GetAttractHate()) {
        for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
            int index = hate->GetCharaIndex(player);
            if (player == mYuris) {
                hate->mHateRate[index] = 100.0f;
            } else {
                hate->mHateRate[index] = 0.0f;
            }
        }
    } else {
        for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
            hate->mHateRate[hate->GetCharaIndex(player)] = 1.0f;
        }
    }
}

int EnemyQuarkSecond::IsAttackingFrame() const {
    if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_LASER:
            return mModel.GetMotionFrame(0) >= 23.0f && mModel.GetMotionFrame(0) <= 24.0f;
        case ACTION_MODE_SHOCK_WAVE:
            return mModel.GetMotionFrame(0) >= 43.0f && mModel.GetMotionFrame(0) <= 45.0f;
        case ACTION_MODE_SWORD_ATTACK:
            return mModel.GetMotionFrame(0) >= 61.0f && mModel.GetMotionFrame(0) <= 63.0f;
        case ACTION_MODE_PIERCE:
            return mModel.GetMotionFrame(0) >= 7.0f && mModel.GetMotionFrame(0) <= 9.0f;
        }
    }
    return false;
}

void EnemyQuarkSecond::ReleaseCamera() {
    GameTask* task = GameTask::Order();
    if (task->GetCamera().mTarget != 0) {
        task->GetCamera().SetTargetChara(0);
        task->GetCamera().GetActionParamChange()->End();
        task->GetCamera().StopAttention(0);
    }
}

int EnemyQuarkSecond::GetMagicGuardType(CharaTask* attacker, const db::Skill* skill,
                                         const atn::Vector3& position, const atn::Vector3& direction) const {
    return mBarrierState == BARRIER_ACTIVE ? 3 : 0;
}

int EnemyQuarkSecond::GetAttackedSpecialType(CharaTask* attacker) {
    if (mBarrierState == BARRIER_DEFEATED && attacker->IsPlayer()) {
        return 9;
    }
    return 0;
}

void EnemyQuarkSecond::StartAttackedSpecialType(int type, CharaTask* attacker) {
    atn::Vector3 direction = mPosition - attacker->GetPosition();
    direction.y = 0.0f;
    direction.Normalize();
    if (type == 9) {
        ResetAction();
        SetControlMode(CONTROL_MODE_ACTION);
        mActionMode = ACTION_MODE_END;
        StartMotion(MOTION_ID::CH_DMA09B, 0, 1.0f);
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::GetInstance()->PlayEfp(mBd008dEfp, &mModel, atn::Vector3(0.0f, 0.0f, 0.0f),
                                                   atn::Vector3(0.0f, 0.0f, 0.0f), 1.0f);
        mThird->StartAppearance();
    }
}

void EnemyQuarkSecond::StartAppearance() {
    mIsAppearing = true;
    SetUntargetable(1);
    SetVisible(0);
    mProtectors[0]->SetVisible(0);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS09_00, 0.0f, 0, 1, 0.1f, 1);
    mModel.SetMotionSpeed(0, 0.05f);
}

// A place behind this enemy, or around it if a wall is there.
atn::Vector3 EnemyQuarkSecond::GetKagenuiTargetPosition(const CharaTask* attacker) const {
    atn::Vector3 position = mPosition;
    atn::Vector3 direction = mPosition - attacker->GetPosition();
    if (direction.GetSquareLength() > 0.001f) {
        direction.Normalize();
    } else {
        direction.Set(0.0f, 0.0f, 1.0f);
    }
    float distance = 25.0f;
    atn::Vector3 result = position - direction * distance;
    atn::ColliResult entry;
    for (unsigned int i = 0; i < 8; i++) {
        atn::Vector3 offset = direction * atn::RotMatrix('y', (float)M_PI * i / 4.0f);
        atn::Vector3 start;
        start = position;
        start.y += 5.0f;
        atn::Vector3 end = start - offset * (5.0f + distance);
        if (!atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            result = position - offset * distance;
            break;
        }
    }
    return result;
}

float EnemyQuarkSecond::GetKagenuiCameraAddScale() const {
    return 0.7f;
}

EnemyQuarkSecond::~EnemyQuarkSecond() {}
