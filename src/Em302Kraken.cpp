#include "Em302Kraken.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "Em303KrakenFoot.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "boost/bind.hpp"
#include "chr/ControlStickByQuark.h"
#include "db/CharaParam.h"
#include "db/Database.h"
#include "db/Skill.h"
#include "gmk/ScriptParam.h"
#include "gs/NpcSetPoint.h"

// Names of the orders in the "act_command" lines.
struct FootActionName {
    char mName[0x40];  // +0x00
    int mActionMode;   // +0x40
};

static const FootActionName sFootActionNames[] = {
    {"swing", Em303KrakenFoot::ACTION_MODE_SWING}, {"pound", Em303KrakenFoot::ACTION_MODE_POUND}, {"stick",
        Em303KrakenFoot::ACTION_MODE_STICK}, {"wait", Em303KrakenFoot::ACTION_MODE_WAIT}, {0, -1},
};

static KrakenFootOrder sCatchOrder = {8, 0};

// Offsets of the effects of ACTION_MODE_SHADES_ATTACK from the place of the attack.
static const atn::Vector3 sEffectOffsets[] = {atn::Vector3(0.0f, 6.0f, 0.0f)};
static const int EFFECT_OFFSET_COUNT = sizeof(sEffectOffsets) / sizeof(sEffectOffsets[0]);

// Action mode of a foot for a name, -1 if there is none.
static int GetFootActionMode(const char* name) {
    for (int i = 0; sFootActionNames[i].mActionMode >= 0; i++) {
        if (strcmp(name, sFootActionNames[i].mName) == 0) {
            return sFootActionNames[i].mActionMode;
        }
    }
    return -1;
}

inline void Em302Kraken::ResetAction() {
    mUnk14C8 = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

inline void Em302Kraken::SetAction(int mode) {
    ResetAction();
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em302Kraken::StopCharge() {
    mChargeSound.Stop(0, 0);
    atn::EffectManager::instance_->GroupClear(this, 100, 1);
    atn::EffectManager::instance_->GroupClear(this, 101, 1);
}

inline void Em302Kraken::EndAction() {
    SetAction(ACTION_MODE_NORMAL);
    StopCharge();
}

inline void Em302Kraken::SetState(int state) {
    mPrevBattleState = mBattleState;
    mBattleState = state;
    mBattleStateTimer = 0;
}

inline void Em302Kraken::SetEnable(int enable) {
    mAIData.mBattleMode = enable;
    if (enable) {
        mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
    } else {
        mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
    }
}

inline void Em302Kraken::UpdatePosition() {
    if (mCurrentAppearPoint != 0) {
        mPosition = mCurrentAppearPoint->mPosition;
        mRotation.y = (float)M_PI + mCurrentAppearPoint->mRotationY;
    }
    mPosition += mPositionOffset;
    mPosition.y += mPosYOffset;
    if (mBattleState == BATTLE_STATE_HIDDEN) {
        mPosition.y -= 1000.0f;
    }
}

inline void Em302Kraken::MoveWait() {
    atn::Vector3 rotation = mRotation;
    float speed = 0.0f;
    float rate = 1.0f;
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 0);
}

inline void Em302Kraken::UpdateWait() {
    SetControlMode(CONTROL_MODE_ACTION);
    MoveWait();
    UpdatePhase();
}

// Number of feet that are alive and take part in the battle.
inline int Em302Kraken::GetFootCount() const {
    int count = 0;
    for (unsigned int i = 0; i < mFootChara.size(); i++) {
        if (!mFootChara[i]->IsDead() && mFootChara[i]->GetAIData()->mBattleMode == 1) {
            count++;
        }
    }
    return count;
}

// Breaks a pillar. The number is an index in mPillarId.
inline GimmickCommon* Em302Kraken::BreakPillar(int no) {
    if (mPillarId.empty()) {
        return 0;
    }
    GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(28118, mPillarId[no]);
    if (gimmick != 0) {
        gmk::ScriptParam param(1);
        gimmick->ScriptTrigger(&param);
        return gimmick;
    }
    return 0;
}

// Repairs all pillars but one.
inline void Em302Kraken::RepairPillars(int no) {
    for (unsigned int i = 0; i < mPillarId.size(); i++) {
        GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(28118, mPillarId[i]);
        if (gimmick != 0) {
            int state = gimmick->GetState();
            if (i != no && state == 1) {
                gmk::ScriptParam param(2);
                gimmick->ScriptTrigger(&param);
            }
        }
    }
}

Em302Kraken::Em302Kraken(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mQueryStep(0),
      mUnk14B4(0),
      mBattleState(BATTLE_STATE_CALL_ENEMIES),
      mPrevBattleState(BATTLE_STATE_CALL_ENEMIES),
      mBattleStateTimer(0),
      mActionTimer(0),
      mUnk14C8(0),
      mPosYOffset(-70.0f),
      mAttackCount(0),
      mSinceAttackTimer(0),
      mUnk14D8(10),
      mCallKind(-1),
      mShadesSkillId(db::SKILL_ID_LESSER_SHADE_SHADES),
      mAbsorbRate(0.5f),
      mAbsorbHeadPosition(0.0f, 0.0f, 0.0f),
      mHidden(0),
      mAppearType(0),
      mEndBattleState(0),
      mLaserSkillId(db::SKILL_ID_KRAKEN_FOOT_SWING),
      mPositionOffset(0.0f, 0.0f, 0.0f),
      mChargePoint(0),
      mGimmickOffTimer(-1),
      mExplodeCenter(1420.0f, 20.0f, -1720.0f),
      mThrustFoot(0),
      mShootThunder(0),
      mThunderSkillId(db::SKILL_ID_KRAKEN_THUNDER),
      mTarget(0),
      mCurrentAppearPoint(0),
      mAppearPointIndex(0),
      mBrokenPillar(0),
      mPillarCameraTimer(0),
      mCameraActive(0),
      mCatchWaitTimer(0),
      mDebugDisp(0) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION | CharaParamBase::FLAG_NO_WATER_EFFECT);
    Event::String path("database/chara/special/");
    Event::String name("db_em302_00_00.csv");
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
    mBs033aEfp.LoadRequest("/effect/ef_bs033a.efp");
    mBs033cEfp.LoadRequest("/effect/ef_bs033c.efp");
    mBs030cEfp.LoadRequest("/effect/ef_bs030c.efp");
    mBd004Efp.LoadRequest("/effect/ef_bd004.efp");
    mBs034b01Eff.LoadRequest("/effect/ef_bs034b_01.eff");
    mBs034cEfp.LoadRequest("/effect/ef_bs034c.efp");
    mBs034aEfp.LoadRequest("/effect/ef_bs034a.efp");
    mBs034eEfp.LoadRequest("/effect/ef_bs034e.efp");
    mBu022Efp.LoadRequest("/effect/ef_bu022.efp");
    mBu023Efp.LoadRequest("/effect/ef_bu023.efp");
    mBs028Efp.LoadRequest("/effect/ef_bs028.efp");
    mBs029aEfp.LoadRequest("/effect/ef_bs029a.efp");
    mBs029cEfp.LoadRequest("/effect/ef_bs029c.efp");
    mBd005Efp.LoadRequest("/effect/ef_bd005.efp");
    mBs081aEfp.LoadRequest("/effect/ef_bs081a.efp");
    mBs081bEfp.LoadRequest("/effect/ef_bs081b.efp");
    mBs049cEfp.LoadRequest("/effect/ef_bs049c.efp");
    mAbsorbCharas.clear();
    mAppearPoint.clear();
    mPillarId.clear();
    mReinforcePoint.clear();
    mReinforceChara.clear();
    mFootChara.clear();
    mActCommand.clear();
    mUnk15BC.clear();
    mActCommandIndex = 0;
}

Em302Kraken::~Em302Kraken() {}

bool Em302Kraken::Query() {
    if (mQueryStep == 0) {
        if (!(IsLoading() || mBs033aEfp.IsLoading() || mBs033cEfp.IsLoading() || mBs030cEfp.IsLoading() ||
              mBd004Efp.IsLoading() || mBs034b01Eff.IsLoading() || mBs034cEfp.IsLoading() || mBs034aEfp.IsLoading() ||
              mBs034eEfp.IsLoading() || mBu022Efp.IsLoading() || mBu023Efp.IsLoading() || mBd005Efp.IsLoading() ||
              mBs028Efp.IsLoading() || mBs029aEfp.IsLoading() || mBs029cEfp.IsLoading() || mBs081aEfp.IsLoading() ||
              mBs081bEfp.IsLoading() || mBs049cEfp.IsLoading() || mParamFile.IsLoading())) {
            if (mParamFile.GetBuffer() != 0 && GameTask::Order() != 0 &&
                GameTask::Order()->GetCurrentScene() != 0) {
                atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
                do {
                    const char* cell = csv.GetNextCell();
                    if (strcmp(cell, "appear_point") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                            if (point != 0) {
                                mAppearPoint.push_back(point);
                            }
                        } while (id != 0);
                        if (!mAppearPoint.empty()) {
                            mCurrentAppearPoint = mAppearPoint[mAppearPointIndex];
                        }
                    } else if (strcmp(cell, "reinforce_point") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                            if (point != 0) {
                                mReinforcePoint.push_back(point);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "pillar_id") == 0) {
                        int id = 0;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            if (id != 0) {
                                mPillarId.push_back(id);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "reinforce_chara") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            CharaTask* chara = EnemyManager::Order()->FindByScriptId(id);
                            if (chara != 0) {
                                mReinforceChara.push_back(chara);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "absorb_rate") == 0) {
                        mAbsorbRate = atn::atof(csv.GetNextCell());
                    } else if (strcmp(cell, "foot_chara") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            Em303KrakenFoot* foot =
                                static_cast<Em303KrakenFoot*>(EnemyManager::Order()->FindByScriptId(id));
                            if (foot != 0) {
                                mFootChara.push_back(foot);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "act_command") == 0) {
                        while (csv.NextLine()) {
                            cell = csv.GetNextCell();
                            if (cell[0] == ';' || cell[0] == '#') {
                                continue;
                            }
                            if (strcmp(cell, "/act_command") == 0) {
                                break;
                            }
                            KrakenFootOrder order;
                            order.mActionMode = GetFootActionMode(cell);
                            if (order.mActionMode > 0) {
                                order.mTime = atn::atoi(csv.GetNextCell());
                                mActCommand.push_back(order);
                            }
                        }
                    } else if (strcmp(cell, "charge_point") == 0) {
                        int id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                        if (point != 0) {
                            mChargePoint = point;
                        }
                    } else if (strcmp(cell, "shades_skill_id") == 0) {
                        mShadesSkillId = atn::atoi(csv.GetNextCell());
                    } else if (strcmp(cell, "laser_skill_id") == 0) {
                        mLaserSkillId = atn::atoi(csv.GetNextCell());
                    } else if (strcmp(cell, "thunder_skill_id") == 0) {
                        mThunderSkillId = atn::atoi(csv.GetNextCell());
                    } else if (strcmp(cell, "shoot_thunder") == 0) {
                        mShootThunder = atn::atoi(csv.GetNextCell());
                    } else if (strcmp(cell, "pos_y_offset") == 0) {
                        mPosYOffset = atn::atof(csv.GetNextCell());
                    } else if (strcmp(cell, "explode_center") == 0) {
                        mExplodeCenter.x = atn::atof(csv.GetNextCell());
                        mExplodeCenter.y = atn::atof(csv.GetNextCell());
                        mExplodeCenter.z = atn::atof(csv.GetNextCell());
                    } else if (strcmp(cell, "week_param") == 0) {
                        CharaParam* param = db::GetCharaParam(csv.GetNextCell());
                        if (param != 0) {
                            mWeekParam = param;
                        }
                    } else if (strcmp(cell, "anger_efp") == 0) {
                        mAngerEfp.LoadRequest(csv.GetNextCell());
                    }
                } while (csv.NextLine());
            }
            mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
            mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
            mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                        CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW |
                                        CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
            mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP |
                                        CharaStatus::COND_SLIP;
            for (unsigned int i = 0; i < mFootChara.size(); i++) {
                mFootChara[i]->SetKraken(this);
            }
            CreateMindows();
            mQueryStep = 1;
            mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
        }
    } else if (mQueryStep == 1) {
        if (!mAngerEfp.IsLoading()) {
            mQueryStep = 2;
            return true;
        }
    } else if (mQueryStep == 2) {
        return true;
    }
    return false;
}

void Em302Kraken::Execute() {
    if (mActionMode != ACTION_MODE_SHADES_ATTACK) {
        mAIData.mPrevTarget = mAIData.mTarget;
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player->GetAttractHate() &&
            !(player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_CAUGHT)) {
            mTargetMode = TARGET_MODE_NONE;
            mTarget = player;
        } else {
            mTargetMode = TARGET_MODE_AUTO;
            mTarget = mAIData.mTarget;
        }
        mAIData.mTarget = mTarget;
    }
    if (mPillarCameraTimer > 0) {
        mPillarCameraTimer--;
        if (mBrokenPillar != 0) {
            GameCamera& camera = GameTask::instance_->GetCamera();
            if (mPillarCameraTimer > 0) {
                atn::Vector3 position = mBrokenPillar->GetPosition();
                position.y += 20.0f;
                if (mCameraActive == 0) {
                    camera.SetTargetChara(this);
                    camera.StartAttention(position);
                    mCameraActive = 1;
                } else {
                    camera.SetTargetChara(this);
                    camera.GetAttention().mPosition = position;
                }
            } else if (mCameraActive != 0) {
                camera.SetTargetChara(0);
                camera.StopAttention(0);
                mCameraActive = 0;
            }
        }
    }
    if (mAIData.mBattleMode == 0 || mAIData.mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mActionMode == ACTION_MODE_DISAPPEAR && mBattleState == BATTLE_STATE_HIDDEN) {
            UpdatePhase();
        }
    } else {
        if (mGimmickOffTimer > 0) {
            mGimmickOffTimer--;
            if (mGimmickOffTimer == 0) {
                for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                     gimmick = gimmick->GetNext()) {
                    if (gimmick->GetId() == 1092) {
                        gmk::ScriptParam param;
                        gimmick->ScriptTrigger(&param);
                    }
                }
            }
        }
        if (mCatchWaitTimer > 0) {
            mCatchWaitTimer--;
        }
        mActionTimer++;
        switch (mActionMode) {
        case ACTION_MODE_APPEAR:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                EndAction();
            }
            break;
        case ACTION_MODE_DISAPPEAR:
            if (mModel.GetMotionFrame(0) <= 0.0f) {
                StopModelEfp(1);
                mHidden = 1;
                EndAction();
            }
            break;
        case ACTION_MODE_SHADES_ATTACK:
            UpdateShadesAttack();
            break;
        case ACTION_MODE_ABSORB:
            UpdateAbsorb();
            break;
        case ACTION_MODE_CALL_ENEMIES:
            UpdateCallEnemies();
            break;
        case ACTION_MODE_LASER_CHARGE:
            if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK03A) {
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
                GameTask::instance_->SetLocalFlag(91, 1);
            } else if (mActionTimer < 20) {
                // The game computes a value here and does not use it. Its 15.0f is known only from the constant order.
                float height = mActionTimer / 20.0f * 15.0f;
            } else if (mActionTimer >= 45) {
                StartLaser();
            }
            break;
        case ACTION_MODE_LASER:
            UpdateLaser();
            break;
        case ACTION_MODE_THUNDER_CHARGE:
            UpdateThunderCharge();
            break;
        case ACTION_MODE_THUNDER:
            UpdateThunder();
            break;
        case ACTION_MODE_THRUST_DAMAGE:
            UpdateThrustDamage();
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        default:
            UpdateWait();
            break;
        }
    }
    mSinceAttackTimer++;
    UpdatePosition();
    UpdateStatus();
    Update();
    mRainRate -= 0.1f;
    if (mRainRate < 0.0f) {
        mRainRate = 0.0f;
    }
    if (!IsDead()) {
        CharaTask* player = PlayerManager::instance_->GetCharaTop();
        if (mActionMode == ACTION_MODE_LASER && mActionTimer > 45) {
            mRainRate += 0.5f;
        }
        for (unsigned int i = 0; i < mFootChara.size(); i++) {
            mRainRate += mFootChara[i]->GetCameraShake();
        }
        mRainRate = MIN(mRainRate, 1.0f);
        atn::RenderConfig::Rain effect = atn::RenderConfig::instance_->mRain;
        effect.mEnabled = 1;
        effect.mRate = mRainRate;
        effect.mWarp = 5.0f;
        if (player->GetInertia() > 1.0f) {
            effect.mRate += 0.1f;
        }
        atn::RenderConfig::instance_->mRain = effect;
    }
}

void Em302Kraken::Draw() {
    if (mHidden == 0) {
        DrawRegister();
    }
}

void Em302Kraken::Damaged(AttackInfo& info, int unused) {
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    info.mForce *= 0.0f;
    ApplyDamage(info);
    DamagedSub(info);
}

void Em302Kraken::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        StartDeath();
    }
}

void Em302Kraken::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em302Kraken::UpdateDamageSphere() {
    if (!mDamageSpheres.empty()) {
        mDamageSpheres[0].mPosition = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    }
}

void Em302Kraken::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += mCollisionHeight;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

bool Em302Kraken::GetWallSlashTarget(atn::Vector3& target) const {
    if (mBattleState != BATTLE_STATE_FIGHT) {
        return false;
    }
    target = mDamageSpheres[0].mPosition + atn::Vector3(0.0f, 1.0f, 0.0f) * mColliCapsule.GetShape().mRadius * 0.6f;
    return true;
}

boost::function<void()> Em302Kraken::GetSpecialWallSlashFunc(CharaTask* chara) {
    StartThrustDamage(0);
    return boost::bind(&CharaTask::SetProgramControl, chara,
                       new (MEMORY_TAG_0, "", "", 0) chr::ControlThrustForKraken(chara, this, chara->GetPosition()));
}

void Em302Kraken::GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const {
    atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    positions[0] = position + atn::Vector3(16.0f, 15.0f, 16.0f) * atn::RotMatrix('y', mRotation.y);
    positions[1] = position + atn::Vector3(-12.0f, 15.0f, 12.0f) * atn::RotMatrix('y', mRotation.y);
    positions[2] = position + atn::Vector3(20.0f, 15.0f, 12.0f) * atn::RotMatrix('y', mRotation.y);
    positions[3] = position + atn::Vector3(-16.0f, 15.0f, 16.0f) * atn::RotMatrix('y', mRotation.y);
}

atn::Vector3 Em302Kraken::GetMeteorCameraTargetPosition(float rotationY) const {
    atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    position.y += 25.0f;
    return position;
}

atn::Vector3 Em302Kraken::GetKagenuiTargetPosition(const CharaTask* attacker) const {
    atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    position.y += 18.0f;
    return position;
}

// Chooses the next attack; 0 when the state ends.
int Em302Kraken::UpdateFight() {
    if (mBattleStateTimer > 300) {
        SetEnable(1);
        SetState(BATTLE_STATE_HIDDEN);
        return 0;
    }
    if (mSinceAttackTimer > 0) {
        SetAction(ACTION_MODE_SHADES_ATTACK);
        atn::SE::Play("SE_EM302_013", mColliSphere.mCenter, 1.0f, 0, -1);
        mSinceAttackTimer = 0;
        mAttackCount++;
    }
    return 1;
}

// Waits while it is hidden; 0 when the state ends.
int Em302Kraken::UpdateHidden() {
    SetEnable(0);
    if (mBattleStateTimer == 0) {
        StartDisappear();
    }
    if (mBattleStateTimer > 900) {
        SetEnable(1);
        SetState(BATTLE_STATE_APPEAR);
        return 0;
    }
    return 1;
}

// Starts ACTION_MODE_CALL_ENEMIES.
void Em302Kraken::StartReinforce() {
    ResetAction();
    mActionMode = ACTION_MODE_CALL_ENEMIES;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
}

// Starts ACTION_MODE_THUNDER_CHARGE.
void Em302Kraken::StartThunderCharge() {
    ResetAction();
    mActionMode = ACTION_MODE_THUNDER_CHARGE;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    atn::eff::nbEffGroup(this, 100);
    atn::EffectManager::instance_->PlayEfp(mBs081aEfp, &mModel, 1.0f);
    atn::SE::Play("SE_SP016_001", 1.0f, 0, -1);
}

void Em302Kraken::UpdatePhase() {
    switch (mBattleState) {
    case BATTLE_STATE_APPEAR:
        if (mBattleStateTimer == 0) {
            if (!mAppearPoint.empty()) {
                mAppearPointIndex++;
                if ((int)mAppearPoint.size() <= mAppearPointIndex) {
                    mAppearPointIndex = 0;
                }
                mCurrentAppearPoint = mAppearPoint[mAppearPointIndex];
                UpdatePosition();
            }
            StartAppearAction(0);
        }
        if (mBattleStateTimer == 1) {
            SetState(BATTLE_STATE_LASER);
            mSinceAttackTimer = 0;
            return;
        }
        break;
    case BATTLE_STATE_FIGHT:
        if (mEndBattleState != 0 || mAttackCount >= 5) {
            SetState(BATTLE_STATE_HIDDEN);
            ReviveFeet();
            return;
        }
        if (!UpdateFight()) {
            return;
        }
        break;
    case BATTLE_STATE_CALL_ENEMIES:
        if (mBattleStateTimer == 0) {
            int no = mCallKind + 1;  // always 0 in the end, there is only one kind
            if (no >= 1) {
                no = 0;
            }
            mCallKind = no;
            StartReinforce();
            StartDisappear();
        }
        if (mBattleStateTimer == 1) {
            ReviveFeet();
            SetState(BATTLE_STATE_HIDDEN);
            return;
        }
        break;
    case BATTLE_STATE_HIDDEN:
        if (GetFootCount() <= 0) {
            SetEnable(1);
            SetState(BATTLE_STATE_APPEAR);
            return;
        }
        if (!UpdateHidden()) {
            return;
        }
        break;
    case BATTLE_STATE_LASER:
        if (mBattleStateTimer == 0 && mPrevBattleState == BATTLE_STATE_HIDDEN) {
            StartAppearAction(1);
        }
        if (mBattleStateTimer == 1) {
            if (mShootThunder != 0) {
                StartThunderCharge();
            } else {
                GameTask::instance_->SetLocalFlag(204, 1);
                StartLaserCharge();
            }
        }
        if (mBattleStateTimer == 2) {
            SetState(BATTLE_STATE_FIGHT);
            mSinceAttackTimer = 0;
            mAttackCount = 0;
            mEndBattleState = 0;
            return;
        }
        break;
    }
    mBattleStateTimer++;
}

void Em302Kraken::UpdateShadesAttack() {
    const db::Skill* skill = db::GetSkill(mShadesSkillId);
    if (mActionTimer > 120) {
        EndAction();
    }
    if (mActionTimer == 15) {
        mAttackPosition = mTarget->GetPosition();
        mAttackPosition.y += 0.1f;
        atn::Vector3 end = mAttackPosition;
        end.y -= 100.0f;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, mAttackPosition, end, 0, mTarget->GetColliCapsule(), 0)) {
            mAttackPosition = entry.mPosition;
        }
        mAttackPosition.x += 0.3f;
        mAttackPosition.z += 0.3f;
        for (int i = 0; i < EFFECT_OFFSET_COUNT; i++) {
            atn::Vector3 position = mAttackPosition + sEffectOffsets[i];
            atn::eff::nbEffGroup(this, 10);
            atn::EffectManager::instance_->PlayEfp(mBs030cEfp, position, atn::constant::VEC3_ZERO, 1.0f);
            atn::eff::nbEffGroup(this, 500);
            atn::EffectManager::instance_->PlayEfp(mBu023Efp, mAttackPosition, atn::constant::VEC3_ZERO, 1.0f);
        }
    }
    if (mActionTimer == 30) {
        atn::EffectManager::instance_->GroupClear(this, 500, 1);
    }
    if (mActionTimer == 65) {
        for (int i = 0; i < EFFECT_OFFSET_COUNT; i++) {
            BattleTask::instance_->Explode(this, skill, mHitId, mAttackPosition + sEffectOffsets[i], mRotation, 0.0f, 0,
                                           30, -1, -1, 1.0f);
        }
        atn::SE::Play("SE_EM301_002", mAttackPosition, 1.0f, 0, -1);
    }
}

void Em302Kraken::UpdateAbsorb() {
    if (mActionTimer == 10) {
        mAbsorbHeadPosition = GetModel()->GetNodeMatrix("head")->GetTranslation();
        atn::eff::nbEffGroup(this, 12);
        for (unsigned int i = 0; i < mAbsorbCharas.size(); i++) {
            mAbsorbCharas[i].mStartPosition =
                mAbsorbCharas[i].mChara->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            mAbsorbCharas[i].mPosition = mAbsorbCharas[i].mStartPosition;
            atn::EffectManager::instance_->PlayEx(&mBs034b01Eff, -1, 6, &mAbsorbCharas[i].mPosition, 0, 0, 1.0f, 0, 0,
                                                  -1, 1);
            atn::EffectManager::instance_->PlayEfp(mBs034cEfp, mAbsorbCharas[i].mChara->GetModel(), 1.0f);
        }
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GSHADE_ABSORB);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    }
    if (20 < mActionTimer && mActionTimer <= 90) {
        float rate = (mActionTimer - 20) / 70.0f;
        for (unsigned int i = 0; i < mAbsorbCharas.size(); i++) {
            mAbsorbCharas[i].mPosition = mAbsorbHeadPosition * (rate * rate) +
                                         mAbsorbCharas[i].mStartPosition * (1.0f - rate * rate);
            mAbsorbCharas[i].mPosition.y = mAbsorbHeadPosition.y * rate +
                                           (1.0f - rate) * mAbsorbCharas[i].mStartPosition.y;
        }
    }
    if (mActionTimer > 100) {
        // BUG: the effects were started in group 12.
        atn::EffectManager::instance_->GroupClear(this, 102, 0);
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mBs034eEfp, &mModel, 1.0f);
        CharaTask* chara;
        int total = 0;
        Battle::ApplyResult result;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        for (unsigned int i = 0; i < mAbsorbCharas.size(); i++) {
            chara = mAbsorbCharas[i].mChara;
            total -= (int)(mAbsorbRate * chara->GetStatus()->mHP) + 1;
            int damage = (int)chara->GetStatus()->mHP + 1;
            result.mAmount = damage;
            chara->GetStatus()->ApplyDamage(damage, 0, 0);
            BattleTask::instance_->PopupDamage(result, chara->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f), this,
                                               chara, 0, 0);
            BattleTask::instance_->StopBetrayEfp(chara->GetModel());
            atn::Vector3 direction;
            // BUG: takes the rotation of the character for a direction and the result for one too.
            direction = atn::GetRotationFromDirection(chara->GetRotation()) * -1.0f;
            direction.y = 0.0f;
            direction.Normalize();
            direction *= 0.01f;
            chara->StartKnockdown(direction, -1, 0);
        }
        if (total < 0) {
            result.mAmount = total;
            atn::Vector3 position = GetDamageSphere(0)->mPosition;
            position += atn::Vector3(0.0f, 15.0f, 0.0f);
            mStatus.ApplyDamage(total, 0, 0);
            BattleTask::instance_->PopupDamage(result, position, 0, this, 0, 0);
            wchar_t text[256];
            memset(text, 0, sizeof(text));
            const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GSHADE_RECOVER);
            atn::swprintf(text, format, mIdTable->mName);
            BattleTask::instance_->AddLogMessage(text);
        }
        EndAction();
    }
}

void Em302Kraken::UpdateCallEnemies() {
    if (mActionTimer == 3) {
        atn::EffectManager::instance_->PlayEfp(mBs033aEfp, &mModel, atn::Vector3(0.0f, 10.0f, 0.0f),
                                               atn::constant::VEC3_ZERO, 3.0f);
    }
    if (mActionTimer == 50) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            atn::eff::nbEffGroup(player, 1000);
            atn::EffectManager::instance_->PlayEfp(mBs033cEfp, player->GetModel(), 1.0f);
        }
    }
    if (mActionTimer > 60) {
        ReviveReinforcements(3.0f * (1.0f - mStatus.mHP / mStatus.GetMaxHP()));
        int count = 1;
        switch (mCallKind) {
        case 2:
            count = 3;
            break;
        case 0:
            count = 3;
            break;
        case 3:
            count = 1;
            break;
        }
        GivePlayersCondition(mCallKind, count);
        EndAction();
    }
}

void Em302Kraken::UpdateLaser() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) && mActionTimer > 180) {
        EndAction();
        mPillarCameraTimer = 45;
        GameTask::instance_->SetLocalFlag(201, 1);
    }
    if (mActionTimer == 20) {
        GameTask::instance_->SetShake(120, 1.0f, 1.0f);
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            if (gimmick->GetId() == 1092) {
                gmk::ScriptParam param(2);
                gimmick->ScriptTrigger(&param);
                mGimmickOffTimer = 300;
            }
        }
        if (GameTask::instance_->GetLocalFlag(204) == 0) {
            GameTask::instance_->SetLocalFlag(204, 1);
        }
    }
    if (mActionTimer >= 100 && mActionTimer < 115) {
        BattleTask::instance_->Explode(this, db::GetSkill(mLaserSkillId), mHitId, mExplodeCenter, mRotation, 0.0f, 0,
                                       30, -1, -1, 1.0f);
        RepairPillars(mAppearPointIndex);
    }
}

// Starts ACTION_MODE_THUNDER.
void Em302Kraken::StartThunder() {
    ResetAction();
    mActionMode = ACTION_MODE_THUNDER;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 offset(0.0f, 1.0f, 0.0f);
    atn::EffectManager::instance_->GroupClear(this, 100, 1);
    atn::eff::nbEffGroup(this, 101);
    atn::EffectManager::instance_->PlayEfp(mBs081bEfp, &mModel, offset, atn::constant::VEC3_ZERO, 1.0f);
    atn::SE::Play("SE_SP016_002", 1.0f, 0, -1);
}

void Em302Kraken::UpdateThunderCharge() {
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK03A && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
    }
    if (mActionTimer == 45) {
        atn::EffectManager::instance_->GroupClear(this, 100, 0);
        atn::eff::nbEffGroup(this, 100);
        atn::EffectManager::instance_->PlayEfp(mBs081aEfp, &mModel, 1.0f);
        atn::SE::Play("SE_SP016_001", 1.0f, 0, -1);
    } else if (mActionTimer >= 90) {
        StartThunder();
    }
}

void Em302Kraken::UpdateThunder() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) && mActionTimer > 200) {
        EndAction();
        mPillarCameraTimer = 45;
    }
    if (mActionTimer >= 20 && mActionTimer < 180) {
        if (mActionTimer == 23) {
            atn::Vector3 position = mPosition + atn::Vector3(0.0f, 70.0f, 0.0f);
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mBs049cEfp, position, atn::constant::VEC3_ZERO, 2.5f);
        }
        const db::Skill* skill = db::GetSkill(mThunderSkillId);
        atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
        BattleTask::instance_->Explode(this, skill, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    } else if (mActionTimer >= 180) {
        atn::EffectManager::instance_->GroupClear(this, 101, 1);
    }
}

void Em302Kraken::UpdateThrustDamage() {
    if (mActionTimer == 50) {
        GameTask::instance_->SetLocalFlag(92, 1);
        atn::SE::Play("SE_EM302_019", mColliSphere.mCenter, 1.0f, 0, -1);
    }
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK05A) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mEndBattleState = 1;
            EndAction();
        }
    } else if (mActionTimer > 45) {
        StopCharge();
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em302Kraken::ControlDead() {
    if (mModel.GetMotionFrame(0) <= 0.0f) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        NotifyDefeat();
        mDeadDone = 1;
        Deactivate();
    }
}

void Em302Kraken::StartAppearAction(int type) {
    ResetAction();
    mActionMode = ACTION_MODE_APPEAR;
    SetControlMode(CONTROL_MODE_ACTION);
    mAppearType = type;
    PlayModelEfp();
    mHidden = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    switch (mAppearType) {
    case 0:
        mModel.SetMotion(0, MOTION_ID::CH_APA00A, 0.0f, 0, 0, 0.1f, 1);
        break;
    case 1:
        mModel.SetMotion(0, MOTION_ID::CH_APA01, 0.0f, 0, 0, 0.1f, 1);
        break;
    }
    mPositionOffset = atn::constant::VEC3_ZERO;
    atn::Vector3 position = mPosition + atn::Vector3(0.0f, 70.0f, 0.0f);
    atn::eff::nbEffGroup(this, 20);
    atn::EffectManager::instance_->PlayEfp(mBu022Efp, position, atn::constant::VEC3_ZERO, 1.0f);
}

void Em302Kraken::StartDisappear() {
    ResetAction();
    mActionMode = ACTION_MODE_DISAPPEAR;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, -1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_APA01, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
    atn::SE::Play("SE_EM302_014", mColliSphere.mCenter, 1.0f, 0, -1);
    atn::Vector3 position = mPosition + atn::Vector3(0.0f, 70.0f, 0.0f);
    atn::eff::nbEffGroup(this, 21);
    atn::EffectManager::instance_->PlayEfp(mBu023Efp, position, atn::constant::VEC3_ZERO, 1.0f);
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GSHADE_INVISIBLE);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

void Em302Kraken::StartLaserCharge() {
    ResetAction();
    mActionMode = ACTION_MODE_LASER_CHARGE;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    mChargeSound = atn::SE::Play("SE_EM302_011", mColliSphere.mCenter, 1.0f, 0, -1);
    atn::eff::nbEffGroup(this, 100);
    atn::EffectManager::instance_->PlayEfp(mBs028Efp, &mModel, 1.0f);
    atn::eff::nbEffGroup(this, 101);
    atn::EffectManager::instance_->PlayEfp(mAngerEfp, &mModel, 1.0f);
    mPositionOffset = atn::constant::VEC3_ZERO;
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GSHADE_CHARGE);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

void Em302Kraken::StartLaser() {
    ResetAction();
    mActionMode = ACTION_MODE_LASER;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
    atn::SE::Play("SE_EM302_012", mColliSphere.mCenter, 1.0f, 0, -1);
    mChargeSound.Stop(0, 0);
    atn::EffectManager::instance_->GroupClear(this, 100, 1);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mBs029aEfp, &mModel, 1.0f);
    mBrokenPillar = BreakPillar(mAppearPointIndex);
}

void Em302Kraken::StartThrustDamage(Em303KrakenFoot* foot) {
    ResetAction();
    mActionMode = ACTION_MODE_THRUST_DAMAGE;
    SetControlMode(CONTROL_MODE_ACTION);
    mThrustFoot = foot;
}

void Em302Kraken::StartDeath() {
    ResetAction();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, -0.5f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
    for (unsigned int i = 0; i < mFootChara.size(); i++) {
        Em303KrakenFoot* foot = mFootChara[i];
        foot->SetDead();
        foot->StartDeath(3);
    }
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mBd005Efp, &mModel, 1.0f);
    StopCharge();
    if (GameTask::instance_ != 0 && GameTask::instance_->IsBattle() && mType == TYPE_ENEMY) {
        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_DEAD, this, 0, 0);
    }
    atn::RenderConfig::Rain effect = atn::RenderConfig::instance_->mRain;
    effect.mEnabled = 0;
    effect.mRate = mRainRate;
    atn::RenderConfig::instance_->mRain = effect;
    atn::SE::Play("SE_EM302_020", 1.0f, 0, -1);
    AddDefeatExp();
}

// Is it one of the actions of a foot that catch a character? The name is a guess.
inline bool IsCatchMode(int mode) {
    return mode == Em303KrakenFoot::ACTION_MODE_CATCH || mode == Em303KrakenFoot::ACTION_MODE_CATCH_MISS ||
           mode == Em303KrakenFoot::ACTION_MODE_HOLD_END || mode == Em303KrakenFoot::ACTION_MODE_HOLD;
}

const KrakenFootOrder* Em302Kraken::GetNextFootOrder() {
    if (mActCommand.empty()) {
        return 0;
    }
    int catchCount = 0;
    int attackCount = 0;
    for (unsigned int i = 0; i < mFootChara.size(); i++) {
        Em303KrakenFoot* foot = mFootChara[i];
        if (!foot->IsNotAttacking()) {
            attackCount++;
        }
        if (!foot->IsDead()) {
            if (IsCatchMode(foot->GetActionMode())) {
                catchCount++;
            } else if (IsCatchMode(foot->mOrderedActionMode)) {
                catchCount++;
            }
        }
    }
    int max;
    float rate = mStatus.mHP / mStatus.GetMaxHP();
    if (rate < 0.5f) {
        max = 8;
    } else if (rate < 0.8f) {
        max = 6;
    } else {
        max = 4;
    }
    if (attackCount >= max) {
        return 0;
    }
    if (catchCount < 1 && mCatchWaitTimer <= 0) {
        mCatchWaitTimer = 0;
        return &sCatchOrder;
    }
    if (mActCommand.size() <= mActCommandIndex) {
        mActCommandIndex = 0;
    }
    return &mActCommand[mActCommandIndex++];
}

void Em302Kraken::GivePlayersCondition(int type, int count) {
    static const int sOrder[] = {1, 3, 0, 2, 4};
    std::vector<PlayerTask*> players;
    players.clear();
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->GetStatus()->CheckCondition(CharaStatus::COND_POISON) &&
            !player->GetStatus()->CheckCondition(CharaStatus::COND_STONE) &&
            !player->GetStatus()->CheckCondition(CharaStatus::COND_SHADE) &&
            !player->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            players.push_back(player);
        }
    }
    int index = rand() % 5;
    int rest = MIN(count, (int)players.size());
    std::vector<PlayerTask*> targets;
    targets.clear();
    while (rest > 0) {
        if (sOrder[index] < (int)players.size()) {
            targets.push_back(players[sOrder[index]]);
            rest--;
        }
        index++;
        if (index >= 5) {
            index = 0;
        }
    }
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    switch (type) {
    case 2: {
        for (unsigned int i = 0; i < targets.size(); i++) {
            targets[i]->StartStoneTimer();
        }
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GSHADE_STONE);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
        break;
    }
    case 0: {
        for (unsigned int i = 0; i < targets.size(); i++) {
            targets[i]->GetStatus()->SetConditionWithTime(CharaStatus::COND_POISON, 900, 0);
            targets[i]->StartPoison();
        }
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GHSADE_POISON);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
        break;
    }
    case 3:
        for (unsigned int i = 0; i < targets.size(); i++) {
            targets[i]->GetStatus()->SetCondition(CharaStatus::COND_SHADE, 0);
            targets[i]->StartShade(1);
        }
        break;
    }
}

void Em302Kraken::ReviveReinforcements(int phase) {
    struct Rate {
        float mMin;
        float mMax;
    };
    static const Rate sRates[] = {{0.25f, 0.5f}, {0.3f, 0.75f}, {0.7f, 1.0f}};
    if (0 > phase || phase >= 3) {
        return;
    }
    float min = sRates[phase].mMin;
    float max = sRates[phase].mMax;
    float rate = GetRandom(min, max);
    int count = rate * mReinforceChara.size();
    if (count <= 0) {
        return;
    }
    std::vector<CharaTask*> charas;
    charas.clear();
    for (unsigned int i = 0; i < count; i++) {
        charas.push_back(mReinforceChara[i]);
    }
    std::vector<const gs::WarpPoint*> points;
    points.clear();
    for (unsigned int i = 0; i < count; i++) {
        if (mReinforcePoint.size() <= i) {
            break;
        }
        points.push_back(mReinforcePoint[i]);
    }
    for (unsigned int i = 0; i < charas.size(); i++) {
        if (points.size() <= i) {
            break;
        }
        const gs::WarpPoint* point = points[i];
        CharaTask* chara = charas[i];
        BattleTask::instance_->StopBetrayEfp(chara->GetModel());
        BattleTask::instance_->PlayBetrayEfp(chara->GetModel(), chara->GetModel());
        atn::eff::nbEffGroup(chara, 1000);
        atn::EffectManager::instance_->PlayEfp(mBs033cEfp, chara->GetModel(), 1.0f);
        chara->SetDeadDone(0);
        chara->MeltTask();
        chara->ResumeTask();
        chara->GetStatus()->ResetHpMp();
        chara->StoreActionMode(ACTION_MODE_NORMAL);
        chara->GetAIData()->mBattleMode = 1;
        chara->ClearAiAction(0, 1, 1, 1);
        chara->SetPosition(point->mPosition);
        chara->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
        chara->Update();
    }
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GSHADE_SUMMON);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

void Em302Kraken::ReviveFeet() {
    for (unsigned int i = 0; i < mFootChara.size(); i++) {
        Em303KrakenFoot* foot = mFootChara[i];
        if (foot->IsDead() || foot->GetAIData()->mBattleMode != 1) {
            foot->SetDeadDone(0);
            foot->MeltTask();
            foot->ResumeTask();
            foot->GetStatus()->ResetHpMp();
            foot->GetAIData()->mBattleMode = 1;
            foot->ClearAiAction(0, 1, 1, 1);
            foot->AppearAtBasePoint();
        }
    }
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_GSHADE_REG_REBIVE);
    atn::swprintf(text, format, mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

void Em302Kraken::CreateMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("Em302Kraken");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
}
