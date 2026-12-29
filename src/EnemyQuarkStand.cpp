#include "EnemyQuarkStand.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <boost/bind.hpp>
#include <boost/tokenizer.hpp>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "Bullet.h"
#include "Config.h"
#include "GameTask.h"
#include "GimmickManager.h"
#include "HomingBullet.h"
#include "MapTask.h"
#include "PlayerManager.h"
#include "Event/CommonData.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "Random.h"
#include "BattleEffSe.h"
#include "atn/Csv.h"
#include "atn/ColliCapsule.h"
#include "atn/ColliSphere.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/Keyboard.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "atn/XSCAObject.h"
#include "atn/XSCameraAnimation.h"
#include "chr/ControlBase.h"
#include "chr/ControlDamage.h"
#include "chr/ControlStickByQuark.h"
#include "db/EquipParam.h"
#include "db/Skill.h"
#include "gmk/SparkCube.h"
#include "gs/NpcSetPoint.h"

// Has the motion reached a frame.
inline bool EnemyQuarkStand::IsMotionFrame(float frame) const {
    bool result = false;
    if (mModel.GetMotionFrame(0) >= frame) {
        result = true;
    }
    return result;
}

EnemyQuarkStand::EnemyQuarkStand(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mActionState(0), mActionTimer(0), mIsDefeated(0),
      mAttackWaitTimer(0), mManamia(0), mSonicSkill(0), mHoneSlashSkill(0), mMode(0), mShortRangeIndex(0),
      mMiddleRangeIndex(0), mLongRangeIndex(0), mSonicActive(false), mSonicRadius(0.0f), mStickChara(0),
      mStickAttackedCount(0),
      mStickDirection(0), mDownCount(150), mStundUpDamageCount(10), mDownHitCount(0), mLeaderWasHigh(false),
      mIsAppearing(false), mWasJump(false), mHasCamera(false), mDamagedCount(0), mGatheringBurstCount(15),
      mThunderExplodeCount(0), mThunderNo(0), mDebugDisp(0), mShockExpandSonicWave(8.0f), mSonicRadiusMax(300.0f),
      mAttakedInStick(10), mSwordDirectionLine(150.0f), mSwordThrowTime(30) {
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_enemy_quark_stand.csv");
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
    mBs070dEfp.LoadRequest("ef_bs070d.efp");
    mBs070aEfp.LoadRequest("ef_bs070a.efp");
    mBs070e01Eff.LoadRequest("ef_bs070e_01.eff");
    mBs058aEfp.LoadRequest("ef_bs058a.efp");
    mBs058cEfp.LoadRequest("ef_bs058c.efp");
    mBs051bEff.LoadRequest("ef_bs051b.eff");
    mBd008bEfp.LoadRequest("ef_bd008b.efp");
    mBd009aEfp.LoadRequest("ef_bd009a.efp");
    mBd009bEfp.LoadRequest("ef_bd009b.efp");
    mBs078cEfp.LoadRequest("ef_bs078c.efp");
    mBs080aEfp.LoadRequest("ef_bs080a.efp");
    mBs049eEfp.LoadRequest("ef_bs049e.efp");
    mCameraFile0.LoadRequest("/camera/battle/cm000_em211_00.xsca");
    mCameraFile1.LoadRequest("/camera/battle/cm000_em211_01.xsca");
    mUiDirectionL = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_direction_l.d2a", 0);
    mUiDirectionL->SetTaskPause(1);
    mUiDirectionR = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_direction_r.d2a", 0);
    mUiDirectionR->SetTaskPause(1);
    GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_LOW, 1, 0);
    GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_FAR, 1, 0);
    mColliCapsule.SetUpright(false);
    mCenterPosition.Set(0.0f, 0.0f, 0.0f);
    mIsHomingTarget = 1;
    mSightEnabled = 0;
}

// Reads numbers up to the first 0.
void EnemyQuarkStand::ReadNumbers(std::vector<int>& table, atn::Csv& csv) {
    while (int value = atn::atoi(csv.GetNextCell())) {
        table.push_back(value);
    }
}

bool EnemyQuarkStand::Query() {
    if (!IsLoading() && !mBs072fEfp.IsLoading() && !mBs070dEfp.IsLoading() && !mBs070aEfp.IsLoading() &&
        !mBs070e01Eff.IsLoading() && !mBs058cEfp.IsLoading() && !mBs058aEfp.IsLoading() && !mBs051bEff.IsLoading() &&
        !mCameraFile0.IsLoading() && !mCameraFile1.IsLoading() && !mParamFile.IsLoading() && !mBd008bEfp.IsLoading() &&
        !mBd009aEfp.IsLoading() && !mBd009bEfp.IsLoading() && !mBs078cEfp.IsLoading() && !mBs080aEfp.IsLoading() &&
        !mBs049eEfp.IsLoading() && IsChildTaskAllQueried()) {
        CreateMindows();
        SetFlag(CHARA_FLAG_PASS_WALLS);
        SetTurnRate(0.03f);
        mModel.SetHipsScale("hips", 4.3f, "em211");
        mUiDirectionL->SetTaskPause(0);
        mUiDirectionL->FreezeTask();
        mUiDirectionR->SetTaskPause(0);
        mUiDirectionR->FreezeTask();
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO | CharaStatus::COND_WEAK_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_LEVEL_DOWN | CharaStatus::COND_GUARD_BREAK |
                                    CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        GameScene* scene = GameTask::Order() ? GameTask::Order()->GetCurrentScene() : 0;
        if (mParamFile.GetBuffer() != 0 && scene != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "Manamia") == 0) {
                    int id = atn::atoi(csv.GetNextCell());
                    mManamia = PlayerManager::Order()->FindByScriptId(id);
                } else if (strcmp(cell, "ShockExpandSnicWave") == 0) {
                    mShockExpandSonicWave = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "AttackWaitTime") == 0) {
                    mAttackWaitTime = atn::atoi(csv.GetNextCell());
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
                } else if (strcmp(cell, "LaserExplodeSkillID") == 0) {
                    mLaserExplodeSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "TackleSkillID") == 0) {
                    mTackleSkill[0] = db::GetSkill(atoi(csv.GetNextCell()));
                    mTackleSkill[1] = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "SonicSkillID") == 0) {
                    mSonicSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "HomingSkillID") == 0) {
                    mHomingSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "AttackSkill") == 0) {
                    mAttackSkill[0] = db::GetSkill(atoi(csv.GetNextCell()));
                    mAttackSkill[1] = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "StickSkill") == 0) {
                    mStickSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "HoneSlashSkill") == 0) {
                    mHoneSlashSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "BurstSkill") == 0) {
                    mBurstSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "ThunderSkill") == 0) {
                    mThunderSkill = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "RainSkill") == 0) {
                    int i = 0;
                    while (int id = atn::atoi(csv.GetNextCell())) {
                        mRainSkill[i] = db::GetSkill(id);
                        i++;
                    }
                }
            } while (csv.NextLine());
        }
        if (mSonicSkill != 0) {
            mStatus.SetSkillPack(3, SkillPack(mSonicSkill->mId));
        }
        return true;
    }
    return false;
}

void EnemyQuarkStand::Execute() {
    if (mIsAppearing) {
        if (mModel.GetMotionFrame(0) >= 110.0f) {
            SetVisible(1);
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mIsAppearing = false;
                SetUntargetable(0);
                StartWait();
            }
        }
        Update();
        UpdateColliCapsule();
        return;
    }
    if (mSonicActive) {
        UpdateShockWaveHit();
    }
    UpdateLaserExplosions();
    UpdateThunders();
    mMotionSpeeds.x = 0.01f;
    mMotionSpeeds.y = 0.01f;
    mMotionSpeeds.z = 1.0f;
    mActionTimer++;
    mAttackWaitTimer++;
    mTarget = mAIData.mTarget;
    UpdateStickChara();
    if (mTarget == 0) {
        mAIData.mTarget = mTarget = PlayerManager::Order()->GetLeader();
    }
    HideDirectionUi();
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
            ReleaseStickChara();
            for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                if (player->GetCtrlModeSub() == CTRL_SUB_STICK_BY_QUARK && player->IsLiving()) {
                    player->StartGetUp();
                }
            }
        }
        GameTask::Order()->SetLocalFlag(140, 0);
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
    PlayerTask* leader = PlayerManager::Order()->GetLeader();
    if (!mLeaderWasHigh && leader->GetPosition().y >= 25.0f) {
        mLeaderWasHigh = true;
    }
    int breaksGimmicks = 0;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        if (mActionMode == ACTION_MODE_PAIR_MOTION) {
            UpdatePairMotion();
        } else {
            SetControlMode(CONTROL_MODE_ACTION);
            SetTargetMode(TARGET_MODE_AUTO);
        }
    } else {
        if (mTarget != 0) {
            switch (mActionMode) {
            case ACTION_MODE_LASER:
                UpdateLaser();
                break;
            case ACTION_MODE_SHOCK_WAVE:
                UpdateShockWave();
                break;
            case ACTION_MODE_HOMING:
                UpdateHomingBullets();
                break;
            case ACTION_MODE_SINGLE_ATTACK:
                UpdateSingleAttack();
                break;
            case ACTION_MODE_DOUBLE_ATTACK:
                UpdateDoubleAttack();
                break;
            case ACTION_MODE_TACKLE:
                UpdateTackle();
                breaksGimmicks = 1;
                break;
            case ACTION_MODE_STICK_ATTACK:
                UpdateStickAttack();
                breaksGimmicks = 1;
                break;
            case ACTION_MODE_PAIR_MOTION:
                UpdatePairMotion();
                break;
            case ACTION_MODE_FALL:
                UpdateFall();
                break;
            case ACTION_MODE_DOWN:
                UpdateDown();
                break;
            case ACTION_MODE_BATTLE_END:
                UpdateBattleEnd();
                break;
            case ACTION_MODE_BULLET_RAIN:
                UpdateBulletRain();
                breaksGimmicks = 1;
                break;
            case ACTION_MODE_JUMP:
                UpdateJump();
                breaksGimmicks = 1;
                break;
            case ACTION_MODE_THUNDER_ATTACK:
                UpdateThunderAttack();
                breaksGimmicks = 1;
                break;
            default:
                WalkToTarget();
                SelectAction();
                breaksGimmicks = 1;
                break;
            }
        }
        SetTargetMode(mActionMode < ACTION_MODE_LASER || mActionMode > ACTION_MODE_PAIR_MOTION);
        MapTask* map = GameTask::Order()->GetCurrentMap();
        int cameraId = mPosition.y - PlayerManager::Order()->GetLeader()->GetPosition().y > 20.0f ? 3 : 1;
        if (cameraId != map->GetCameraId()) {
            map->SetCameraId(cameraId, 15, -1, 0);
            map->SetDefaultCameraId(cameraId);
        }
    }
    UpdateStatus();
    Update();
    UpdateColliCapsule();
    DamageGimmicks(100, 45.0f, 2 * (float)M_PI, breaksGimmicks);
    if (mActionMode == ACTION_MODE_STICK_ATTACK && mActionState == 1 && mStickChara != 0 && !mIsStickReleased) {
        mStickChara->CalcBaseMatrix();
        mStickChara->GetModel()->CalcMatrixStack(0);
        mStickChara->UpdateEquipModels(10.0f);
    }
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
        if (atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 'H')) {
            StartBattleEnd();
            mStatus.mHP = 1.0f;
        }
    }
}

void EnemyQuarkStand::Damaged(AttackInfo& info, int unused) {
    if (mIsAppearing) {
        return;
    }
    info.mForce *= 0.0f;
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    if (mIsDefeated == 1) {
        return;
    }
    info.mDamageSphereNo = 0;
    ApplyDamage(info);
    DamagedSub(info);
}

void EnemyQuarkStand::DamagedSub(AttackInfo& info) {
    if (mActionMode == ACTION_MODE_DOWN) {
        if (info.mAttacker != 0 && info.mAttacker->IsPlayer()) {
            mDownHitCount++;
        }
    } else if (mActionMode == ACTION_MODE_STICK_ATTACK) {
        mStickAttackedCount++;
    }
    switch (mIsDefeated) {
    case 0:
        mDamagedCount++;
        if (mStatus.mHP <= 0.0f) {
            mIsDefeated = 1;
            ReleaseCamera();
            mStatus.mHP = 1.0f;
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
            ResetAction();
            SetControlMode(CONTROL_MODE_ACTION);
            mActionMode = ACTION_MODE_BATTLE_END;
            StartMotion(MOTION_ID::CH_DMA03A, 0, 0.25f);
            mIsDefeated = 1;
            if (!GameTask::Order()->GetLocalFlag(201)) {
                GameTask::Order()->SetLocalFlag(201, 1);
            }
            GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_FRIENDS_HOLD_BACK, 1, 0);
            mShowHateLine = 0;
            atn::SE::Play("SE_DG040_109", 1.0f, 0, -1);
        } else if (info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
            ResetAction();
            SetControlMode(CONTROL_MODE_ACTION);
            mActionMode = ACTION_MODE_DOWN;
            StartMotion(MOTION_ID::CH_DMA04A, 0, 1.0f);
            ReleaseCamera();
            ReleaseStickChara();
            mVelocity.y = 0.0f;
        }
        break;
    case 1:
        if (mStatus.mHP < 1.0f) {
            mStatus.mHP = 1.0f;
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
        }
        break;
    }
}

// Distance of a position from mCenterPosition without the height.
inline float EnemyQuarkStand::GetCenterDistance(const atn::Vector3& position) const {
    return (position - mCenterPosition).GetLengthXZ();
}

// Chooses the next action.
void EnemyQuarkStand::SelectAction() {
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 position = mTarget->GetPosition();
    float distance = (mPosition - position).GetLengthXZ();
    int action = 0;
    if (mStickChara != 0) {
        action = SKILL_JUMP_TO_STUCK_CHARA;
    } else if (mAttackWaitTimer >= mAttackWaitTime && rand() % 8 == 0) {
        if (GetCenterDistance(mPosition) >= 380.0f) {
            action = rand() % 2 == 0 ? SKILL_BULLET_RAIN : SKILL_HOMING;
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
    }
    StartAction(action);
}

void EnemyQuarkStand::StartAction(int action) {
    switch (action) {
    case SKILL_SINGLE_ATTACK:
        StartSingleAttack();
        break;
    case SKILL_DOUBLE_ATTACK:
        StartDoubleAttack();
        break;
    case SKILL_TACKLE:
        StartTackle();
        break;
    case SKILL_SHOCK_WAVE:
        StartShockWave();
        break;
    case SKILL_LASER:
        StartLaser();
        break;
    case SKILL_HOMING:
        StartHomingBullets();
        break;
    case SKILL_JUMP_TO_STUCK_CHARA:
        StartJumpToTarget(1);
        break;
    case SKILL_BULLET_RAIN:
        StartBulletRain();
        break;
    case SKILL_JUMP_AWAY:
        if (!mWasJump) {
            StartJumpToTarget(0);
        }
        break;
    case SKILL_JUMP_NEAR:
        if (!mWasJump) {
            StartJumpToTarget(1);
        }
        break;
    case SKILL_THUNDER:
        StartThunderAttack();
        break;
    }
    mWasJump = mActionMode == ACTION_MODE_JUMP;
}

// Moves the collision capsule in front of the character.
void EnemyQuarkStand::UpdateColliCapsule() {
    atn::Capsule shape = mColliCapsule.GetShape();
    shape.mStart = mColliSphere.mCenter + GetDirection() * 10.0f;
    shape.mStart.y -= 10.0f;
    mColliCapsule.mShape = shape;
}

void EnemyQuarkStand::InitDamageSphere() {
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

void EnemyQuarkStand::UpdateDamageSphere() {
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

atn::Vector3 EnemyQuarkStand::GetTargetPosition(int kind) const {
    return mDamageSpheres[0].mPosition;
}

// Walks to the target.
void EnemyQuarkStand::WalkToTarget() {
    atn::Vector3 difference = mTarget->GetPosition() - mPosition;
    difference.y = 0.0f;
    float distance = difference.GetLength();
    int isFar = 1;
    if (distance < mShortRange && distance > 0.0f) {
        difference.Normalize();
        if (difference.Dot(GetDirection()) > 0.25881904f) {
            isFar = 0;
        }
    }
    if (isFar || mModel.GetMotionNo(0) == MOTION_ID::CH_WKN00) {
        TurnToTargetAngle(0.1f);
        StartMotion(MOTION_ID::CH_WKN00, 1, 1.0f);
        mPosition += GetDirection() * 0.3f;
    } else {
        mAttackWaitTimer++;
    }
}

// Direction and matrix of the laser, which starts at a position.
void EnemyQuarkStand::SetLaserPosition(const atn::Vector3& position) {
    float distance = atn::Lerp(100.0f, 500.0f, MAX(0.0f, MIN(1.0f, (mModel.GetMotionFrame(0) - 60.0f) / 20.0f)));
    atn::Vector3 target = mPosition + GetDirection() * distance;
    mLaserDirection = target - position;
    float scale = MAX(1.0f, mLaserDirection.GetLength() / 250.0f);
    mLaserDirection.Normalize();
    mLaserMatrix.SetIdentity();
    mLaserMatrix.Rotate(atn::GetRotationFromDirection(mLaserDirection));
    mLaserMatrix.Scale(scale, scale, scale);
    mLaserMatrix.m[0][3] = position.x;
    mLaserMatrix.m[1][3] = position.y;
    mLaserMatrix.m[2][3] = position.z;
}

// Laser.
void EnemyQuarkStand::UpdateLaser() {
    if (mActionState == 0) {
        TurnToTargetAngle(0.7f);
        if (mModel.GetMotionFrame(0) >= 56.0f) {
            atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
            atn::EffectManager::GetInstance()->SetGroup(this, 1000);
            atn::EffectManager::GetInstance()->PlayEfp(mBs070aEfp, &mModel, atn::constant::VEC3_ZERO,
                                                       atn::constant::VEC3_ZERO, 1.0f, -1, -1, 1);
            mActionState++;
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= 58.9f) {
            atn::Vector3 position(0.0f, 0.0f, 20.0f);
            position.Transform(*mModel.GetNodeMatrix("head"));
            SetLaserPosition(position);
            atn::EffectManager::GetInstance()->SetGroup(this, 1000);
            atn::EffectManager::GetInstance()->PlayEx(&mBs070e01Eff, -1, 5, &mLaserMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
            atn::SE::Play("SE_EM211_009_2", 1.0f, 0, -1);
            mLaserExplodeCount = 0;
            mLaserExplodeHitId = BattleTask::Order()->GetHitId();
            mActionState++;
        }
    } else if (mActionState == 2) {
        if (mModel.GetMotionFrame(0) <= 80.1f) {
            atn::Vector3 position(0.0f, 0.0f, 20.0f);
            position.Transform(*mModel.GetNodeMatrix("head"));
            SetLaserPosition(position);
            Bullet* bullet = BattleTask::Order()->GetFreeBullet();
            if (bullet != 0) {
                BulletParam param;
                param.mForce = BattleTask::Order()->CalcForce(mLaserSkill->mEffect.mKnockBackPower, 0);
                param.mEff = BattleEffSe::GetBulletEff(mLaserSkill->mEffectId);
                param.mExplodeEfp = BattleEffSe::GetExplodeEfp(mLaserSkill->mEffectId);
                param.mSkill = mLaserSkill;
                param.mWaitFrame = 0;
                param.mDistanceMax = 0.0f;
                bullet->Shoot(param, position, mLaserDirection, this, mHitId, 0, -1.0f);
            }
            float distance =
                atn::Lerp(100.0f, 500.0f, MAX(0.0f, MIN(1.0f, (mModel.GetMotionFrame(0) - 60.0f) / 20.0f)));
            atn::Vector3 target = mPosition + GetDirection() * distance;
            if (!mLaserExplosions.full()) {
                LaserExplosion point;
                point.mTimer = 25.0f;
                point.mPosition = target;
                mLaserExplosions.push_back(point);
            }
        } else {
            atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
            mActionState++;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

// Jumps and comes down with a shock wave.
void EnemyQuarkStand::UpdateShockWave() {
    if (mActionState == 0) {
        MoveAttackWay(1);
        mPosition.y = MIN(90.0f, 5.0f + mPosition.y);
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01C) {
            mActionState++;
            StartMotion(MOTION_ID::CH_IMS06A, 0, 1.0f);
            atn::eff::nbEffGroup(this, 1002);
            atn::EffectManager::instance_->PlayEfp(mBs058aEfp, &mModel, 1.0f);
            mActionTimer = 0;
        }
    } else if (mActionState == 1) {
        if (mActionTimer >= mSonicSkill->mCastTime) {
            mActionState++;
            mModel.SetMotion(0, MOTION_ID::CH_IMS06C, 0.0f, 0, 0, 0.1f, 1);
            atn::EffectManager::instance_->GroupClear(this, 1002, 0);
            atn::eff::nbEffGroup(this, 1001);
            atn::EffectManager::instance_->PlayEfp(mBs058cEfp, &mModel, 1.0f);
        }
        mPosition.y = MIN(90.0f, 5.0f + mPosition.y);
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_IMS06A && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_IMS06B, 1.0f, 1, 0, 0.1f, 1);
        }
    } else if (mActionState == 2) {
        mPosition.y = atn::Lerp(90.0f, 0.0f, MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 45.0f) / 4.0f)));
        GameTask* task = GameTask::instance_;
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

// Fires homing bullets at every player.
void EnemyQuarkStand::UpdateHomingBullets() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 35.0f) {
            atn::static_vector<CharaTask*, 8> targets;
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
            for (int i = 0; i < 8; i++) {
                CharaTask* target = targets[i % targets.size()];
                atn::Vector3 direction(0.0f, 1.0f, 0.0f);
                float angle = (float)M_PI * ((i + 0.5f) / 8.0f) - (float)M_PI / 2.0f;
                direction.Transform(atn::EulerMatrixYXZ(0.0f, mRotation.y, angle));
                atn::Vector3 position = mModel.GetNodeMatrix("spine")->GetTranslation();
                HomingParam param;
                param.mTarget = target;
                param.mStraightTime = 12.0f;
                param.mAcceleration = 0.3f;
                param.mSpeedAddMax = 8.0f;
                param.mHomingTime = 300.0f;
                param.mTurnAngleMax = 0.62831855f;
                param.mHitId = BattleTask::Order()->GetHitId();
                BattleTask::Order()->Throw(this, mHomingSkill, position, direction, &param,
                                           Bullet::FLAG_STAY | Bullet::FLAG_GUARDABLE, 0, 0.0f, 1.0f);
            }
            atn::SE::Play("SE_EM211_012", 1.0f, 0, -1);
            mActionState++;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

void EnemyQuarkStand::UpdateSingleAttack() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) < 15.0f) {
            TurnToTargetAngle(1.0f);
        }
        if (mModel.GetMotionFrame(0) >= 21.0f) {
            BattleTask::Order()->Attack(this, mAttackSkill[1], BattleTask::Order()->GetHitId(), 0.0f, 30,
                                              -1);
            GameTask::Order()->SetShake(10, 1.0f, 1.0f);
            mActionState++;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

void EnemyQuarkStand::UpdateDoubleAttack() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) < 25.0f) {
            TurnToTargetAngle(1.0f);
        }
        if (mModel.GetMotionFrame(0) >= 33.0f) {
            BattleTask::Order()->Attack(this, mAttackSkill[0], BattleTask::Order()->GetHitId(), 0.0f, 30,
                                              -1);
            GameTask::Order()->SetShake(10, 2.0f, 3.0f);
            mActionState++;
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) > 40.0f && mModel.GetMotionFrame(0) < 50.0f) {
            TurnToTargetAngle(1.0f);
        }
        if (mModel.GetMotionFrame(0) >= 61.0f) {
            BattleTask::Order()->Attack(this, mAttackSkill[1], BattleTask::Order()->GetHitId(), 0.0f, 30,
                                              -1);
            GameTask::Order()->SetShake(10, 2.0f, 3.0f);
            mActionState++;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

// Sets where the attack moves to, on the ground.
inline void EnemyQuarkStand::SetWay(atn::Vector3 target) {
    mAttackWay.mTarget = target;
    mAttackWay.mTarget.y = 0.0f;
    mAttackWay.mRotation = atn::GetRotationFromDirection(target - mPosition);
    mAttackWay.mDirection = target - mPosition;
    mAttackWay.mDirection.y = 0.0f;
    mAttackWay.mDirection.Normalize();
    mAttackWay.mStart = mPosition;
    mInertia = 0.0f;
}

// Tackle.
void EnemyQuarkStand::UpdateTackle() {
    if (mActionState == 0) {
        TurnToTargetAngle(1.0f);
        if (mModel.GetMotionFrame(0) >= 24.0f) {
            atn::Vector3 target = mTarget->GetPosition();
            SetWay(target);
            atn::Vector3 offset(0.0f, 0.0f, 50.0f);
            offset.Transform(atn::RotMatrix('y', mAttackWay.mRotation.y));
            mAttackWay.mTarget -= offset;
            mActionState++;
        }
    } else if (mActionState == 1) {
        float rate = MAX(0.0f, MIN(1.0f, (mModel.GetMotionFrame(0) - 24.0f) / 6.0f));
        mPosition = atn::Lerp(mAttackWay.mStart, mAttackWay.mTarget, rate);
        if (mModel.GetMotionFrame(0) >= 30.0f) {
            BattleTask::Order()->Attack(this, mTackleSkill[0], BattleTask::Order()->GetHitId(), 0.0f, 30,
                                              -1);
            GameTask::Order()->SetShake(10, 1.0f, 1.0f);
            mAttackWay.mStart = mPosition;
            mAttackWay.mTarget += GetDirection() * 10.0f;
            mActionState++;
        }
    } else if (mActionState == 2) {
        float rate = MAX(0.0f, MIN(1.0f, (mModel.GetMotionFrame(0) - 30.0f) / 9.0f));
        mPosition = atn::Lerp(mAttackWay.mStart, mAttackWay.mTarget, rate);
        if (mModel.GetMotionFrame(0) >= 39.0f) {
            BattleTask::Order()->Attack(this, mTackleSkill[1], BattleTask::Order()->GetHitId(), 0.0f, 30,
                                              -1);
            GameTask::Order()->SetShake(10, 1.0f, 1.0f);
            mActionState++;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

// Strikes the player on the sword.
void EnemyQuarkStand::UpdateStickAttack() {
    GameCamera* camera = &GameTask::Order()->GetCamera();
    if (mActionState == 0) {
        if (mStickChara == 0) {
            StartWait();
        } else if (mModel.GetMotionFrame(0) >= 27.0f) {
            if (!(mStickChara->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
                  mStickChara->GetCtrlModeSub() == CTRL_SUB_STICK_BY_QUARK)) {
                mStickChara->StartStickByQuark(this);
            }
            static_cast<chr::ControlStickByQuark*>(mStickChara->mControl.get())->StartStrike();
            mActionState++;
        }
    } else if (mActionState == 1) {
        if (mStickChara != 0 && mStickChara->IsPlayer()) {
            if (camera->mTarget == 0) {
                GameCamera::Param param = camera->GetDefaultParam();
                param.mPitch = 0.2617994f;
                param.mAngleOfView = 0.9599311f;
                param.mLength = 25.0f;
                param.mOffsetY = 10.0f;
                camera->SetTargetChara(this);
                camera->StartParamChange(param, 0.05f);
                atn::Vector3 position = mModel.GetNodeMatrix("rightarm")->GetTranslation();
                camera->StartAttention(position);
                mHasCamera = true;
            } else {
                camera->SetTargetChara(this);
                camera->GetAttention().mPosition = mModel.GetNodeMatrix("rightarm")->GetTranslation();
                mHasCamera = true;
            }
        }
        mModel.SetMotionSpeed(0, mModel.GetMotionFrame(0) < 60.0f ? 0.5f : 1.0f);
        atn::EffectManager::instance_->GroupSetStepScale(&mBs078cEfp, 0, mModel.GetMotionSpeed(0));
        if (mModel.GetMotionFrame(0) >= 88.0f) {
            GameTask::Order()->SetShake(10, 4.0f, 5.0f);
            if (mStickChara != 0 && !mIsStickReleased) {
                atn::Vector3 position = mStickChara->GetPosition() - GetDirection() * 0.5f;
                BattleTask::Order()->Explode(this, mStickSkill, BattleTask::Order()->GetHitId(),
                                               position, mRotation, 0.0f, 0, 30,
                                               -1, -1, 1.0f);
            }
            mActionState++;
        }
    } else {
        ReleaseCamera();
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
            ReleaseStickChara();
        }
    }
    if (mActionState < 2 && mAttakedInStick <= mStickAttackedCount) {
        ResetAction();
        SetControlMode(CONTROL_MODE_ACTION);
        mActionMode = ACTION_MODE_FALL;
        StartMotion(MOTION_ID::CH_DMA00, 0, 1.0f);
        ReleaseCamera();
        ReleaseStickChara();
        mStickAttackedCount = 0;
    }
}

// Moves to the target of mAttackWay.
void EnemyQuarkStand::MoveAttackWay(int isHorizontal) {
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
        TurnToTargetAngle(1.0f);
    }
    atn::Vector3 move = mAttackWay.mDirection * mInertia;
    mPosition += move;
}

// Flies up and lets bullets rain down.
void EnemyQuarkStand::UpdateBulletRain() {
    if (mActionState == 0) {
        mPosition.y += 120.0f / mModel.GetMotionEndFrame(0);
        MoveAttackWay(1);
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01C) {
            mActionState++;
            mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
            atn::Vector3 position = mPosition + GetDirection() * 35.0f;
            position.y += 30.0f;
            mLaserMatrix = atn::TransMatrix(position);
            mLaserMatrix.Scale(0.1f, 0.1f, 0.1f);
            atn::eff::nbEffGroup(this, 1007);
            atn::EffectManager::instance_->PlayEx(&mBs051bEff, -1, 5, &mLaserMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
            atn::SE::Play("SE_EM211_028", 1.0f, 0, -1);
        }
    } else if (mActionState == 1) {
        atn::Vector3 position = mPosition + GetDirection() * 35.0f;
        position.y += 30.0f;
        float scale = atn::Lerp(0.1f, 4.0f, mModel.GetMotionFrame(0) / 35.0f);
        if (mModel.GetMotionFrame(0) >= 35.0f) {
            scale = atn::Lerp(4.0f, 0.01f, (mModel.GetMotionFrame(0) - 35.0f) / 35.0f);
            for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                for (int i = 0; i < 4; i++) {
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
                atn::EffectManager::instance_->GroupClear(this, 1007, 0);
            }
        }
        mLaserMatrix = atn::TransMatrix(position);
        mLaserMatrix.Scale(scale, scale, scale);
    } else if (mActionState == 2) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 1.0f) {
            mActionState++;
            atn::EffectManager::instance_->GroupClear(this, 1007, 0);
            mModel.SetMotion(0, MOTION_ID::CH_SK01C, 0.0f, 0, 0, 0.1f, 1);
        }
    } else {
        mPosition.y -= 120.0f / mModel.GetMotionEndFrame(0);
        if (mPosition.y < 0.0f) {
            mPosition.y = 0.0f;
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartWait();
            mPosition.y = 0.0f;
        }
    }
}

// Jumps to the target of mAttackWay.
void EnemyQuarkStand::UpdateJump() {
    TurnToTargetAngle(1.0f);
    float rate = MAX(0.0f, MIN(1.0f, (mModel.GetMotionFrame(0) - 15.0f) / 25.0f));
    mPosition = atn::Lerp(mAttackWay.mStart, mAttackWay.mTarget, rate);
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 10.0f) {
        if (mStickChara != 0) {
            StartStickAttack();
        } else {
            StartWait();
        }
        mAttackWaitTimer = mAttackWaitTime;
    }
}

// Lightning strikes around this character and every player.
void EnemyQuarkStand::AddThunders() {
    Thunder thunder;
    for (int i = 0; i < 4; i++) {
        atn::Vector3 offset(0.0f, 0.0f, GetRandomFloat(50.0f, 100.0f));
        offset.Transform(atn::RotMatrix('y', GetRandomFloat(-(float)M_PI, (float)M_PI)));
        thunder.mPosition = mPosition + offset;
        thunder.mTimer = 20.0f + 30.0f * RANDOM_RATE();
        thunder.mEffectStarted = 0;
        thunder.mEffectGroup = mThunderNo++;
        if (!mThunders.full()) {
            mThunders.push_back(thunder);
        }
    }
    for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
        atn::Vector3 position = player->GetPosition() + player->GetDirection() * 0.1f;
        if (player->IsPlayer() || player == mTarget) {
            thunder.mPosition = position + player->GetDirection() * 0.1f;
            thunder.mTimer = 20.0f + 30.0f * RANDOM_RATE();
            thunder.mEffectStarted = 0;
            thunder.mEffectGroup = mThunderNo++;
            if (!mThunders.full()) {
                mThunders.push_back(thunder);
            }
        }
        for (int i = 0; i < 2; i++) {
            atn::Vector3 offset(GetRandomFloat(-90.0f, 90.0f), 0.0f, GetRandomFloat(-90.0f, 90.0f));
            thunder.mPosition = position + offset;
            thunder.mTimer = 20.0f + 30.0f * RANDOM_RATE();
            thunder.mEffectStarted = 0;
            thunder.mEffectGroup = mThunderNo++;
            if (!mThunders.full()) {
                mThunders.push_back(thunder);
            }
        }
    }
}

void EnemyQuarkStand::UpdateThunderAttack() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) < 25.0f) {
            TurnToTargetAngle(0.3f);
        }
        if (mModel.GetMotionFrame(0) >= 60.0f) {
            mActionState++;
            AddThunders();
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= 90.0f) {
            mActionState++;
            AddThunders();
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

// Moves with another character, with a camera from a file.
void EnemyQuarkStand::UpdatePairMotion() {
    int isEnd = 0;
    if (mActionState == 0) {
        if (mPairChara->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            mPairChara->GetCtrlModeSub() == CTRL_SUB_THRUST_FOR_QUARK_STAND) {
            chr::ControlBase* control = mPairChara->mControl.get();
            if (control != 0 && control->IsHitDone()) {
                mActionState = 1;
            }
        } else {
            isEnd = 1;
        }
    }
    if (mPairCameraActive) {
        atn::XSCameraAnimation* anim;
        if (mPairKind != 2) {
            anim = mCameraFile0.GetXsca()->GetInstance(0);
        } else {
            anim = mCameraFile1.GetXsca()->GetInstance(0);
        }
        atn::Vector3 position;
        atn::Vector3 target;
        anim->GetKeyAnimVectorValue(position, atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_X,
                                    atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_Y,
                                    atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_Z, mModel.GetMotionFrame(0));
        anim->GetKeyAnimVectorValue(target, atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_X,
                                    atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_Y,
                                    atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_Z, mModel.GetMotionFrame(0));
        atn::Matrix3x4 matrix = atn::TransMatrix(mPairKind != 2 ? mPosition : mPairChara->GetPosition());
        matrix.RotateYXZ(0.0f, mRotation.y, 0.0f);
        position.Transform(matrix);
        target.Transform(matrix);
        GameCamera* gameCamera = &GameTask::Order()->GetCamera();
        atn::Camera camera = gameCamera->GetCamera();
        camera.SetPosition(position);
        camera.SetTarget(target);
        float angle = atn::math::DegreeToRadian(
            anim->GetKeyAnim(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW, mModel.GetMotionFrame(0)));
        float aspectRate = camera.mAspectRate;
        camera.SetAngleOfView(2.0f * (float)atan((float)tan(0.5f * angle) / aspectRate));
        camera.CalcMatrix();
        atn::RenderManager::Order()->SetCamera(camera);
        if (isEnd || mModel.GetMotionFrame(0) >= anim->GetEndFrame()) {
            GameTask::Order()->GetCamera().StartInterpolation(camera, 0.05f);
            mPairCameraActive = false;
        }
    }
    mRotation = mPairRotation;
    if (mPairKind == 2) {
        mModel.SetMotionSpeed(0, mPairChara->GetModel()->GetMotionSpeed(0));
        if (mModel.GetMotionFrame(0) >= 87.0f && !GameTask::Order()->GetLocalFlag(136)) {
            GameTask::Order()->SetLocalFlag(136, 1);
        }
    }
    if (isEnd || mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

// Falls until the ground.
inline void EnemyQuarkStand::Fall() {
    mVelocity.y += -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    mPosition.y += mVelocity.y;
    if (mPosition.y < 0.0f) {
        mPosition.y = 0.0f;
        mVelocity.y = 0.0f;
    }
}

void EnemyQuarkStand::UpdateFall() {
    Fall();
    if (mActionTimer >= 150 || mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

// Is down.
void EnemyQuarkStand::UpdateDown() {
    Fall();
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartMotion(MOTION_ID::CH_DMA04B, 1, 1.0f);
            mActionState++;
            mActionTimer = 0;
            mDownHitCount = 0;
        }
    } else if (mActionState == 1) {
        if (mActionTimer >= mDownCount || mDownHitCount > mStundUpDamageCount) {
            StartMotion(MOTION_ID::CH_DMA04C, 0, 1.0f);
            mActionState++;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
}

// Falls down with an explosion and then waits for the player to come close.
void EnemyQuarkStand::UpdateBattleEnd() {
    Fall();
    GameCamera* camera = &GameTask::Order()->GetCamera();
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 10.0f) {
            mActionState++;
            mActionTimer = 0;
            mModel.SetMotionSpeed(0, 0.2f);
            atn::eff::nbEffGroup(this, 1006);
            atn::EffectManager::instance_->PlayEfp(mBd009aEfp, &mModel, 1.0f);
            PlayerTask* player = PlayerManager::Order()->GetLeader();
            BattleTask::Order()->Explode(player, db::GetSkill(db::SKILL_ID_QUARK_EVENT_HEAL),
                                         BattleTask::Order()->GetHitId(),
                                               mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
            mManamia->GetStatus()->SetTensionRate(1.0f);
        }
    } else if (mActionState == 1) {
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
            mHasCamera = true;
        } else {
            camera->SetTargetChara(this);
            camera->GetAttention().mPosition = mModel.GetNodeMatrix("spine1")->GetTranslation();
            mHasCamera = true;
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartMotion(MOTION_ID::CH_DMA03B, 1, 0.5f);
            mActionTimer = 0;
            mActionState++;
        }
    } else {
        ReleaseCamera();
        CharaTask* player = PlayerManager::Order()->GetLeader();
        atn::Vector3 difference(player->GetPosition().x - mPosition.x, 0.0f, player->GetPosition().z - mPosition.z);
        float distance = difference.GetLength();
        if (mActionTimer >= 1800 && distance < 80.0f) {
            int isEnabled = player->IsNormalMode(0);
            if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_ATTACK) {
                isEnabled = 1;
            }
            difference.Normalize();
            if (difference.Dot(GetDirection()) < 0.0f) {
                isEnabled = 0;
            }
            if (isEnabled) {
                if (GameUI::instance_ != 0) {
                    GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_RIDE);
                    help.mReactionIndex = 1;
                    GameUI::instance_->mButtonRHelp = help;
                }
                if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE)) {
                    player->SetSkill(mHoneSlashSkill);
                    player->SetProgramControl(new (MEMORY_TAG_3, "", "", 0)
                                                  chr::ControlThrustForQuarkStand(player, this, 2));
                    GameTask::Order()->SetLocalFlag(111, 1);
                    StartPairMotion(player, 2);
                    if (GameUI::instance_ != 0) {
                        GameUI::instance_->ClearButtonHelp();
                    }
                    if (atn::SoundManager::instance_ != 0) {
                        atn::SoundManager::instance_->StopAll(90, 0);
                    }
                    if (GameVoice::instance_ != 0) {
                        GameVoice::instance_->StopAll(15, 0);
                        GameVoice::instance_->RemoveBattleVoices(0);
                    }
                    atn::SE::Play("SE_DG040_107", 1.0f, 0, -1);
                    mAIData.mBattleMode = 0;
                }
            }
        }
    }
}

// Clears the state of the action.
void EnemyQuarkStand::ResetAction() {
    mActionState = 0;
    mActionTimer = 0;
    mAttackWaitTimer = 0;
    mStickAttackedCount = 0;
    mHitId = BattleTask::Order()->GetHitId();
    atn::EffectManager::instance_->GroupClear(this, 1002, 1);
    atn::EffectManager::instance_->GroupClear(this, 1000, 1);
    atn::EffectManager::instance_->GroupClear(this, 1005, 1);
    atn::EffectManager::instance_->GroupClear(this, 1007, 1);
}

// Waits for the next action.
void EnemyQuarkStand::StartWait() {
    ResetAction();
    mAttackWaitTimer += 30 - rand() % 60;
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_NORMAL;
    StartMotion(MOTION_ID::CH_WTN00, 1, 1.0f);
}

// Starts the laser.
void EnemyQuarkStand::StartLaser() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_LASER;
    atn::eff::nbEffGroup(this, 1000);
    StartMotion(MOTION_ID::CH_SK03C, 0, 1.0f);
    atn::EffectManager::instance_->PlayEfp(mBs070dEfp, &mModel, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                           1.0f);
    atn::Vector3 target = mTarget->GetModel()->GetNodeMatrix("spine")->GetTranslation();
    atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
    mLaserDirection = target - position;
    mLaserDirection.Normalize();
    atn::SE::Play("SE_EM211_009_1", 1.0f, 0, -1);
}

// Starts the shock wave.
void EnemyQuarkStand::StartShockWave() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_SHOCK_WAVE;
    mSonicRadius = 0.0f;
    mSonicActive = false;
    ReleaseStickChara();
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

// Starts the homing bullets at the point that is farther from the player.
void EnemyQuarkStand::StartHomingBullets() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_HOMING;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_SK05A, 0, 0.7f);
    atn::Vector3 target = GetFarPoint();
    SetWay(target);
}

void EnemyQuarkStand::StartSingleAttack() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_SINGLE_ATTACK;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_ATS01, 0, 1.0f);
    atn::Vector3 target = mTarget->GetPosition();
    SetWay(target);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(this, db::VoiceTable::VOICE_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

void EnemyQuarkStand::StartDoubleAttack() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_DOUBLE_ATTACK;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_ATS00, 0, 1.0f);
    atn::Vector3 target = mTarget->GetPosition();
    SetWay(target);
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(this, db::VoiceTable::VOICE_ATTACK_1, 0, 1.0f, 10.0f);
    }
}

// Starts the tackle.
void EnemyQuarkStand::StartTackle() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_TACKLE;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_SK02A, 0, 1.0f);
    atn::Vector3 target = mTarget->GetPosition();
    SetWay(target);
}

// Starts the attack against the player on the sword.
void EnemyQuarkStand::StartStickAttack() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_STICK_ATTACK;
    mHitId = BattleTask::Order()->GetHitId();
    StartMotion(MOTION_ID::CH_SK04A, 0, 1.0f);
    mModel.SetMotionFrame(0, 5.0f);
    mTarget = mStickChara;
    mAIData.mTarget = mStickChara;
    mIsStickReleased = false;
    mStickDirection = rand() % 2;
    atn::Vector3 start = mStickChara->GetPosition();
    start.y += 5.0f;
    atn::Vector3 end = start;
    if (mStickDirection == 0) {
        end = start + mAttackWay.mDirection.GetNormalize().Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) * 20.0f;
    } else {
        end = start - mAttackWay.mDirection.GetNormalize().Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) * 20.0f;
    }
    if (atn::ColliList::GetInstance()->FindSegmentHit(0, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        mStickDirection = !mStickDirection;
    }
    atn::eff::nbEffGroup(&mBs078cEfp, 0);
    atn::EffectManager::instance_->PlayEfp(mBs078cEfp, &mModel, 1.0f);
    atn::EffectManager::instance_->GroupSkip(&mBs078cEfp, 0, 5);
}

// Starts the rain of bullets at the point that is farther from the player.
void EnemyQuarkStand::StartBulletRain() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_BULLET_RAIN;
    StartMotion(MOTION_ID::CH_SK01A, 0, 1.0f);
    atn::Vector3 target = GetFarPoint();
    SetWay(target);
}

// Starts the jump to a place before the target.
void EnemyQuarkStand::StartJumpToTarget(int isShort) {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_JUMP;
    StartMotion(MOTION_ID::CH_SK02B, 0, 1.5f);
    if (mStickChara != 0) {
        mTarget = mStickChara;
    }
    float distance = isShort ? mShortRange - 10.0f : mLongRange - 10.0f;
    atn::Vector3 direction = mCenterPosition - mTarget->GetPosition();
    direction.y = 0.0f;
    if (direction.GetSquareLength() < 0.0001f) {
        direction = mTarget->GetDirection();
    } else {
        direction.Normalize();
    }
    atn::Vector3 target = mTarget->GetPosition() + direction * distance;
    target.y = mCenterPosition.y;
    SetWay(target);
    atn::eff::nbEffGroup(&mBs080aEfp, 0);
    atn::EffectManager::instance_->PlayEfp(mBs080aEfp, &mModel, 1.0f);
    atn::EffectManager::instance_->GroupSetStepScale(&mBs080aEfp, 0, mModel.GetMotionSpeed(0));
}

// Starts the lightning.
void EnemyQuarkStand::StartThunderAttack() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_THUNDER_ATTACK;
    StartMotion(MOTION_ID::CH_SK02C, 0, 1.0f);
    mThunderExplodeCount = 0;
    mThunderNo = 0;
}

// Starts to move with another character. The equipment of the player Quark goes to the inventory.
void EnemyQuarkStand::StartPairMotion(CharaTask* chara, int kind) {
    mPairChara = chara;
    mPairKind = kind;
    mPairCameraActive = true;
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_PAIR_MOTION;
    if (kind == 2) {
        StartMotion(MOTION_ID::CH_DMA03B02, 0, 1.0f);
        mPairRotation = chara->GetPosition() - mPosition;
        mPairRotation.y = 0.0f;
        mPairRotation.Normalize();
        atn::DirectionToRotation(mPairRotation);
        atn::EffectManager::instance_->GroupClear(this, 1006, 1);
    } else {
        StartMotion(kind == 0 ? MOTION_ID::CH_DMA02 : MOTION_ID::CH_DMA01_02, 0, 1.0f);
        mPairRotation = chara->GetPosition() - mPosition;
        mPairRotation.y = 0.0f;
        mPairRotation.Normalize();
        atn::DirectionToRotation(mPairRotation);
    }
    mPosition.y = 0.0f;
    const PlayerEquipInfo* equip = &Inventory::instance_->GetEquipInfo(db::PLAYER_TYPE_QUARK);
    for (int i = 0; i < 2; i++) {
        const ArmsParam* weapon = GetArmsParam(0, equip->mWeapon[i].mNumber);
        if (weapon != 0) {
            Inventory::instance_->AddItem(GetItemIdByWeapon(weapon), 1, 1, 0, 0, 1, 0);
        }
    }
    for (int i = 0; i < 2; i++) {
        const EquipParam* armor = db::GetEquipParam(i, equip->mArmor[i].mNumber);
        if (armor != 0) {
            Inventory::instance_->AddItem(db::GetItemIdByArmor(armor), 1, 1, 0, 0, 1, 0);
        }
    }
}

// Starts the end of the battle.
void EnemyQuarkStand::StartBattleEnd() {
    ResetAction();
    SetControlMode(CONTROL_MODE_ACTION);
    mActionMode = ACTION_MODE_BATTLE_END;
    StartMotion(MOTION_ID::CH_DMA03A, 0, 0.25f);
    mIsDefeated = 1;
    if (!GameTask::Order()->GetLocalFlag(201)) {
        GameTask::Order()->SetLocalFlag(201, 1);
    }
    GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_FRIENDS_HOLD_BACK, 1, 0);
    mShowHateLine = 0;
    atn::SE::Play("SE_DG040_109", 1.0f, 0, -1);
}

// Shock wave: a circle of explosions that grows.
void EnemyQuarkStand::UpdateShockWaveHit() {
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
        atn::EffectManager::instance_->GroupClear(this, 1001, 0);
        mSonicActive = false;
    }
    mSonicRadius += mShockExpandSonicWave;
}

void EnemyQuarkStand::StartMotion(int motionNo, int loop, float speed) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, speed);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
}

// The points that the laser hit explode after a time.
void EnemyQuarkStand::UpdateLaserExplosions() {
    LaserExplosion* point = mLaserExplosions.begin();
    while (point != mLaserExplosions.end()) {
        if (point->mTimer > 0.0f) {
            point->mTimer -= atn::RenderConfig::instance_->GetFrameStep();
            if (point->mTimer <= 0.0f) {
                BattleTask::Order()->Explode(this, mLaserExplodeSkill, mLaserExplodeHitId, point->mPosition,
                                             atn::constant::VEC3_ZERO, 0.0f, 0, 30, -1, -1, 1.0f);
                mLaserExplodeCount++;
                if (mLaserExplodeCount % 4 == 0) {
                    atn::SE::Play("SE_MB003_003", point->mPosition, 1.0f, 0, -1);
                    GameTask::Order()->SetShake(3, 0.0f, 1.0f);
                }
            }
            point++;
        } else {
            mLaserExplosions.erase(point);
        }
    }
}

// The points of the lightning.
void EnemyQuarkStand::UpdateThunders() {
    Thunder* thunder = mThunders.begin();
    while (thunder != mThunders.end()) {
        if (thunder->mTimer > 0.0f) {
            thunder->mTimer -= atn::RenderConfig::instance_->GetFrameStep();
            if (thunder->mTimer <= 20.0f && !thunder->mEffectStarted) {
                thunder->mEffectStarted = 1;
                atn::eff::nbEffGroup(&mBs049eEfp, thunder->mEffectGroup);
                atn::EffectManager::instance_->PlayEfp(mBs049eEfp, thunder->mPosition, atn::constant::VEC3_ZERO, 1.0f);
            }
            if (thunder->mTimer <= 0.0f) {
                atn::EffectManager::instance_->GroupClear(&mBs049eEfp, thunder->mEffectGroup, 1);
                BattleTask::Order()->Explode(this, mThunderSkill, BattleTask::Order()->GetHitId(),
                                               thunder->mPosition, atn::constant::VEC3_ZERO, 0.0f, 0, 30, -1, -1, 1.0f);
                mThunderExplodeCount++;
                if (mThunderExplodeCount % 3 == 0) {
                    atn::SE::Play("SE_EM203_004", thunder->mPosition, 1.0f, 0, -1);
                    GameTask::Order()->SetShake(3, 0.0f, 1.0f);
                }
            }
            thunder++;
        } else {
            mThunders.erase(thunder);
        }
    }
}

// Turns towards the target.
void EnemyQuarkStand::TurnToTargetAngle(float rate) {
    float angle = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
    float difference = atn::NormalizeAngle(angle - mRotation.y);
    float limit = 12.0f * rate;
    float length = ABS(difference);
    limit = atn::math::DegreeToRadian(limit);
    if (length <= limit) {
        mModel.ClearMotion(1, 0.0f);
        mRotation.y = angle;
    } else if (difference <= 0.0f) {
        mRotation.y -= limit;
    } else {
        mRotation.y += limit;
    }
}

// Damages the gimmicks in front of this character.
void EnemyQuarkStand::DamageGimmicks(int damage, float range, float angle, int isBreak) {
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

void EnemyQuarkStand::HideDirectionUi() {
    mUiDirectionL->FreezeTask();
    mUiDirectionR->FreezeTask();
}

bool EnemyQuarkStand::GetWallSlashTarget(atn::Vector3& target) const {
    if (mIsDefeated == 1 && mActionMode == ACTION_MODE_BATTLE_END && mActionState >= 2) {
        target = mModel.GetNodeMatrix("spine")->GetTranslation();
        return true;
    }
    return false;
}

boost::function<void()> EnemyQuarkStand::GetSpecialWallSlashFunc(CharaTask* chara) {
    if (mIsDefeated == 1) {
        GameTask::Order()->SetLocalFlag(111, 1);
        StartPairMotion(chara, 2);
        chara->SetSkill(mHoneSlashSkill);
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->StopAll(90, 0);
        }
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->StopAll(15, 0);
        }
        atn::SE::Play("SE_DG040_107", 1.0f, 0, -1);
        mAIData.mBattleMode = 0;
        return boost::bind(&CharaTask::SetProgramControl, chara,
                           new (MEMORY_TAG_0, "", "", 0) chr::ControlThrustForQuarkStand(chara, this, 2));
    }
    return 0;
}

// Adds the values of this enemy to the debug menu.
void EnemyQuarkStand::CreateMindows() {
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

// Looks for a player that was knocked down and can be put on the sword.
void EnemyQuarkStand::UpdateStickChara() {
    if (mStickChara == 0) {
        if (mIsDefeated == 0 && mTarget != 0 && !mTarget->GetAttractHate()) {
            float nearest = 1.0e16f;
            for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0;
                 player = player->GetNext()) {
                if (player->GetCtrlModeSub() != CTRL_SUB_KNOCKDOWN || !player->IsLiving()) {
                    continue;
                }
                if (GetCenterDistance(player->GetPosition()) >= 380.0f) {
                    continue;
                }
                if (mTarget == player) {
                    mStickChara = player;
                    break;
                }
                if (atn::Abs(player->GetPosition().y - mPosition.y) < 30.0f) {
                    float distance = (player->GetPosition() - GetPosition()).GetLengthXZ();
                    if (distance < nearest) {
                        nearest = distance;
                        mStickChara = player;
                    }
                }
            }
        }
        if (mStickChara != 0 && mStickChara->mControl.get() != 0) {
            static_cast<chr::ControlKnockdown*>(mStickChara->mControl.get())
                ->SetNextFunction(boost::bind(&CharaTask::StartStickByQuark, mStickChara, this));
        }
    } else if (!(mStickChara->IsLiving() && mStickChara->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
                 (mStickChara->GetCtrlModeSub() == CTRL_SUB_STICK_BY_QUARK ||
                  mStickChara->GetCtrlModeSub() == CTRL_SUB_KNOCKDOWN))) {
        mStickChara = 0;
    }
    BattleTask::HateStruct* hate = BattleTask::Order()->GetHateStruct(this);
    if (mStickChara != 0) {
        for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
            int index = hate->GetCharaIndex(player);
            if (player == mStickChara) {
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

int EnemyQuarkStand::IsAttackingFrame() const {
    if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_LASER:
            return mModel.GetMotionFrame(0) >= 23.0f && mModel.GetMotionFrame(0) <= 24.0f;
        case ACTION_MODE_SHOCK_WAVE:
            return mModel.GetMotionFrame(0) >= 43.0f && mModel.GetMotionFrame(0) <= 45.0f;
        case ACTION_MODE_SINGLE_ATTACK:
            return mModel.GetMotionFrame(0) >= 61.0f && mModel.GetMotionFrame(0) <= 63.0f;
        case ACTION_MODE_TACKLE:
            return mModel.GetMotionFrame(0) >= 7.0f && mModel.GetMotionFrame(0) <= 9.0f;
        }
    }
    return false;
}

// Gives the camera back.
void EnemyQuarkStand::ReleaseCamera() {
    if (mHasCamera) {
        GameTask* task = GameTask::Order();
        task->GetCamera().SetTargetChara(0);
        task->GetCamera().GetActionParamChange()->End();
        task->GetCamera().StopAttention(0);
        mHasCamera = false;
    }
}

// Lets the player on the sword go.
void EnemyQuarkStand::ReleaseStickChara() {
    if (mStickChara != 0) {
        mStickChara->StartGetUp();
        mStickChara = 0;
    }
}

void EnemyQuarkStand::PlayModelEfp() {
    if (!IsVisible()) {
        return;
    }
    if (mModelEfpPlaying) {
        return;
    }
    mModel.SetNodeVisible("op_01_horn_l", 0);
    mModel.SetNodeVisible("op_01_hornlight_l", 0);
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
    atn::eff::nbEffGroup(mEfp.get(), 0);
    atn::EffectManager::instance_->PlayEfp(*mEfp, &mModel, 1.0f);
    atn::EffectManager::instance_->PlayEfp(mBd008bEfp, &mModel, 1.0f);
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    mModelEfpPlaying = 1;
}

void EnemyQuarkStand::StopModelEfp(unsigned int stop) {
    if (mModelEfpPlaying) {
        atn::EffectManager::instance_->GroupClear(mEfp.get(), 0, stop);
        mModelEfpPlaying = 0;
    }
}

// Starts the appearance.
void EnemyQuarkStand::StartAppearance() {
    mIsAppearing = true;
    SetVisible(0);
    mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA09A, 0.0f, 0, 1, 0.1f, 1);
    mModel.SetMotionSpeed(0, 0.01f);
}

atn::Vector3 EnemyQuarkStand::GetMeteorCameraTargetPosition(float rotationY) const {
    atn::Vector3 result = mPosition + atn::Vector3(0.0f, 0.6f * GetCollisionHeight(), 0.0f);
    result += atn::Vector3(9.0f, 8.0f, 0.0f) * atn::RotMatrix('y', rotationY);
    return result;
}

atn::Vector3 EnemyQuarkStand::GetKagenuiTargetPosition(const CharaTask* attacker) const {
    atn::Vector3 result = mModel.GetNodeMatrix("head")->GetTranslation();
    result.y += 5.0f;
    result += GetDirection() * 5.0f;
    return result;
}

float EnemyQuarkStand::GetKagenuiTargetRotate(const atn::Vector3& direction) const {
    return 1.5707964f + mRotation.y;
}

float EnemyQuarkStand::GetKagenuiCameraAddScale() const {
    return 0.7f;
}

float EnemyQuarkStand::GetMeteorCameraAddScale() const {
    return 1.0f;
}

EnemyQuarkStand::~EnemyQuarkStand() {}
