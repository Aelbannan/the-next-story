#include "Em302KrakenMp.h"

#include <math.h>
#include <string.h>

#include "ApplySkill.h"
#include "AttackInfo.h"
#include "BattleTask.h"
#include "Em303KrakenFootMp.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MP/Manager2.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "boost/bind.hpp"
#include "chr/ControlWall.h"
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
    {"swing", Em303KrakenFootMp::ACTION_MODE_SWING}, {"pound", Em303KrakenFootMp::ACTION_MODE_POUND}, {"wait",
        Em303KrakenFootMp::ACTION_MODE_WAIT}, {0, -1},
};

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

inline void Em302KrakenMp::ResetAction() {
    mUnk14EC = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

inline void Em302KrakenMp::SetAction(int mode) {
    ResetAction();
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em302KrakenMp::StopCharge() {
    mChargeSound.Stop(0, 0);
    atn::EffectManager::instance_->GroupClear(this, 100, 1);
    atn::EffectManager::instance_->GroupClear(this, 101, 1);
}

inline void Em302KrakenMp::EndAction() {
    SetAction(ACTION_MODE_NORMAL);
    StopCharge();
}

inline void Em302KrakenMp::SetState(int state) {
    mPrevBattleState = mBattleState;
    mBattleState = state;
    mBattleStateTimer = 0;
}

// Chooses the enemies to call.
inline void Em302KrakenMp::SelectReinforce() {
    mReinforceType = mNextReinforceType;
    if (mStatus.mHP / mStatus.GetMaxHP() < 0.4f) {
        mNextReinforceType = 4;
    } else {
        int next = 1;
        if (mNextReinforceType == 1) {
            next = 2;
        }
        mNextReinforceType = next;
    }
}

inline void Em302KrakenMp::UpdatePosition() {
    if (mCurrentAppearPoint != 0) {
        mPosition = mCurrentAppearPoint->mPosition;
        mRotation.y = (float)M_PI + mCurrentAppearPoint->mRotationY;
    } else {
        mPosition = atn::Vector3(0.0f, -1000.0f, 0.0f);
    }
    mPosition += mPositionOffset;
    mPosition.y += mPosYOffset;
    if (mBattleState == BATTLE_STATE_HIDDEN && mActionMode != ACTION_MODE_DISAPPEAR) {
        mPosition.y -= 1000.0f;
    }
}

inline void Em302KrakenMp::MoveWait() {
    atn::Vector3 rotation = mRotation;
    float speed = 0.0f;
    float rate = 1.0f;
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 0);
}

inline void Em302KrakenMp::UpdateWait() {
    SetControlMode(CONTROL_MODE_ACTION);
    MoveWait();
    UpdatePhase();
}

inline void Em302KrakenMp::UpdateDisappear() {
    if (mModel.GetMotionFrame(0) <= 0.0f) {
        StopModelEfp(1);
        mHidden = 1;
        EndAction();
    }
}

// Number of feet that are not hidden.
inline int Em302KrakenMp::GetFootCount() const {
    int count = 0;
    for (unsigned int i = 0; i < mFootChara.size(); i++) {
        if (mFootChara[i]->GetActionMode() != Em303KrakenFootMp::ACTION_MODE_HIDDEN) {
            count++;
        }
    }
    return count;
}

// Breaks a pillar. The number is an index in mPillarId.
inline GimmickCommon* Em302KrakenMp::BreakPillar(int no) {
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
inline void Em302KrakenMp::RepairPillars(int no) {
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

Em302KrakenMp::Em302KrakenMp(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point),
      mQueryStep(0),
      mBattleState(BATTLE_STATE_DISAPPEAR),
      mPrevBattleState(BATTLE_STATE_DISAPPEAR),
      mBattleStateTimer(0),
      mActionTimer(0),
      mUnk14EC(0),
      mPosYOffset(-70.0f),
      mAttackCount(0),
      mSinceAttackTimer(0),
      mBattleTimer(0),
      mShadesSkillId(db::SKILL_ID_LESSER_SHADE_SHADES),
      mHidden(0),
      mAppearType(0),
      mEndBattleState(0),
      mReinforceType(0),
      mPrevReinforceType(0),
      mNextReinforceType(1),
      mGimmickOffToggle(0),
      mPrevGimmickOffToggle(0),
      mPillarCommand(PILLAR_NONE),
      mPrevPillarCommand(0),
      mLaserSkillId(db::SKILL_ID_KRAKEN_FOOT_SWING),
      mPositionOffset(0.0f, 0.0f, 0.0f),
      mChargePoint(0),
      mGimmickOffTimer(-1),
      mExplodeCenter(1420.0f, 20.0f, -1720.0f),
      mUnk15D8(0),
      mUnk15DC(0),
      mCurrentAppearPoint(0),
      mAppearPointIndex(0),
      mUnk1608(0),
      mReinforceCount(0),
      mLeaderCommandUsed(0),
      mDeathStarted(false),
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
    mBs030cEfp.LoadRequest("/effect/ef_bs030c.efp");
    mBu022Efp.LoadRequest("/effect/ef_bu022.efp");
    mBu023Efp.LoadRequest("/effect/ef_bu023.efp");
    mBs028Efp.LoadRequest("/effect/ef_bs028.efp");
    mBs029aEfp.LoadRequest("/effect/ef_bs029a.efp");
    mBs029cEfp.LoadRequest("/effect/ef_bs029c.efp");
    mBd005Efp.LoadRequest("/effect/ef_bd005.efp");
    mAppearPoint.clear();
    mPillarId.clear();
    mFootChara.clear();
    mReinforcePoint.clear();
    mReinforceChara.clear();
    mActCommand.clear();
    mUnk1644 = 0;
}

bool Em302KrakenMp::Query() {
    if (mQueryStep == 0) {
        if (!(IsLoading() || mBs030cEfp.IsLoading() || mBu022Efp.IsLoading() || mBu023Efp.IsLoading() ||
              mBd005Efp.IsLoading() || mBs028Efp.IsLoading() || mBs029aEfp.IsLoading() || mBs029cEfp.IsLoading() ||
              mParamFile.IsLoading())) {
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
                    } else if (strcmp(cell, "pillar_id") == 0) {
                        int id = 0;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            if (id != 0) {
                                mPillarId.push_back(id);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "foot_chara") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            Em303KrakenFootMp* foot =
                                static_cast<Em303KrakenFootMp*>(EnemyManager::Order()->FindByScriptId(id));
                            if (id != 0 && foot != 0) {
                                mFootChara.push_back(foot);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "reinforce_chara") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            CharaTask* chara = EnemyManager::Order()->FindByScriptId(id);
                            if (id != 0 && chara != 0) {
                                mReinforceChara.push_back(chara);
                            }
                        } while (id != 0);
                    } else if (strcmp(cell, "reinforce_point") == 0) {
                        int id;
                        do {
                            id = atn::atoi(csv.GetNextCell());
                            const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
                            if (id != 0 && point != 0) {
                                mReinforcePoint.push_back(point);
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
                            KrakenFootMpOrder order;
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
                    } else if (strcmp(cell, "pos_y_offset") == 0) {
                        mPosYOffset = atn::atof(csv.GetNextCell());
                    } else if (strcmp(cell, "explode_center") == 0) {
                        mExplodeCenter.x = atn::atof(csv.GetNextCell());
                        mExplodeCenter.y = atn::atof(csv.GetNextCell());
                        mExplodeCenter.z = atn::atof(csv.GetNextCell());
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

void Em302KrakenMp::Execute() {
    if (mReinforceType != mPrevReinforceType) {
        if (mReinforceType == 1) {
            GameTask::instance_->SetLocalFlag(11, 1);
            mReinforceCount++;
        } else if (mReinforceType == 2) {
            GameTask::instance_->SetLocalFlag(10, 1);
            mReinforceCount++;
        } else if (mReinforceType == 3) {
            GameTask::instance_->SetLocalFlag(11, 1);
            mReinforceCount++;
        } else if (mReinforceType == 4) {
            GameTask::instance_->SetLocalFlag(10, 1);
            mReinforceCount++;
        }
        mPrevReinforceType = mReinforceType;
    }
    if (mGimmickOffToggle != mPrevGimmickOffToggle) {
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            if (gimmick->GetId() == 1092) {
                gmk::ScriptParam param;
                gimmick->ScriptTrigger(&param);
            }
        }
        mPrevGimmickOffToggle = mGimmickOffToggle;
    }
    if (mPillarCommand != mPrevPillarCommand) {
        if (mPillarCommand == PILLAR_BREAK) {
            BreakPillar(mAppearPointIndex);
        } else if (mPillarCommand == PILLAR_REPAIR) {
            RepairPillars(mAppearPointIndex);
        }
        mPrevPillarCommand = mPillarCommand;
    }
    if (!mRemote) {
        if (mAIData.mTarget == 0) {
            mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
        }
        if (IsLiving() && mActionMode != ACTION_MODE_NORMAL && mBattleState != BATTLE_STATE_HIDDEN && !CanFight()) {
            SetActionMode(ACTION_MODE_NORMAL);
        }
        if (mLeaderCommandUsed == 0 && mReinforceCount > 3) {
            mLeaderCommandUsed = 1;
            Battle::ApplyResult result;
            Battle::ApplySkillChara(&result, db::GetSkill(db::SKILL_ID_MP_LEADER_COMMAND), this, this, 0,
                                    Battle::gNullFactor, 0, 0);
        }
        UpdateActionMode();
        UpdatePosition();
    } else if (mActionMode == ACTION_MODE_DEAD) {
        ControlDead();
    }
    mAIData.mBattleMode = mBattleState != BATTLE_STATE_HIDDEN;
    SetUntargetable(mBattleState == BATTLE_STATE_HIDDEN);
    mBattleTimer++;
    UpdateStatus();
    Update();
}

void Em302KrakenMp::Draw() {
    if (mHidden == 0) {
        DrawRegister();
    }
}

void Em302KrakenMp::StartIdle() {
    EndAction();
}

void Em302KrakenMp::StartShades() {
    SetAction(ACTION_MODE_SHADES_ATTACK);
    atn::SE::Play("SE_EM302_013", mColliSphere.mCenter, 1.0f, 0, -1);
}

void Em302KrakenMp::SetActionMode(int mode) {
    if (mAIData.mTarget == 0) {
        return;
    }
    switch (mode) {
    case ACTION_MODE_DISAPPEAR:
        StartDisappear();
        break;
    case ACTION_MODE_SHADES_ATTACK:
        StartShades();
        break;
    case ACTION_MODE_LASER_CHARGE:
        StartLaserCharge();
        break;
    case ACTION_MODE_LASER:
        StartLaser();
        break;
    case ACTION_MODE_DEAD:
        StartDeath();
        break;
    default:
        EndAction();
        break;
    }
}

void Em302KrakenMp::UpdateActionMode() {
    if (mAIData.mBattleMode == 0 || mAIData.mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!IsDead() && mBattleState != BATTLE_STATE_FIGHT) {
            UpdatePhase();
        }
        if (mActionMode == ACTION_MODE_DISAPPEAR) {
            UpdateDisappear();
        } else if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        }
    } else {
        if (mGimmickOffTimer > 0) {
            mGimmickOffTimer--;
            if (mGimmickOffTimer == 0) {
                mGimmickOffToggle = !mGimmickOffToggle;
            }
        }
        mActionTimer++;
        switch (mActionMode) {
        case ACTION_MODE_APPEAR:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                EndAction();
            }
            break;
        case ACTION_MODE_DISAPPEAR:
            UpdateDisappear();
            break;
        case ACTION_MODE_SHADES_ATTACK:
            UpdateShadesAttack();
            break;
        case ACTION_MODE_LASER_CHARGE:
            if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK03A) {
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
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
}

void Em302KrakenMp::UpdateAction() {}

void Em302KrakenMp::Damaged(AttackInfo& info, int unused) {
    if (mBattleState == BATTLE_STATE_HIDDEN) {
        info.mResult.mAmount = 0;
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
        info.mIsPopupShown = 0;
        if (!mRemote) {
            DamagedSub(info);
        } else {
            DamagedSubRemote(info);
        }
        return;
    }
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    info.mForce *= 0.0f;
    ApplyDamage(info);
    if (!mRemote) {
        DamagedSub(info);
    } else {
        DamagedSubRemote(info);
    }
}

void Em302KrakenMp::DamagedSub(AttackInfo& info) {
    if (IsDead() && !mDeathStarted) {
        StartDeath();
    }
}

void Em302KrakenMp::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = mCollisionRadius - 5.0f;
    sphere.mPosition = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em302KrakenMp::UpdateDamageSphere() {
    if (!mDamageSpheres.empty()) {
        mDamageSpheres[0].mPosition = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    }
}

void Em302KrakenMp::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius - 3.0f;
    mColliSphere.mCenter = mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += mCollisionHeight;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

bool Em302KrakenMp::GetWallSlashTarget(atn::Vector3& target) const {
    if (mBattleState != BATTLE_STATE_FIGHT) {
        return false;
    }
    target = mDamageSpheres[0].mPosition + atn::Vector3(0.0f, 1.0f, 0.0f) * mColliCapsule.GetShape().mRadius * 0.6f;
    return true;
}

boost::function<void()> Em302KrakenMp::GetSpecialWallSlashFunc(CharaTask* chara) {
    atn::Vector3 target =
        mDamageSpheres[0].mPosition + atn::Vector3(0.0f, 1.0f, 0.0f) * mColliCapsule.GetShape().mRadius * 0.6f;
    return boost::bind(&CharaTask::SetProgramControl, chara,
                       new (MEMORY_TAG_0, "", "", 0) chr::ControlWallSlash(chara, target, 0));
}

// Chooses the next attack; 0 when the state ends.
int Em302KrakenMp::UpdateFight() {
    if (mBattleStateTimer > 300) {
        SetState(BATTLE_STATE_HIDDEN);
        return 0;
    }
    if (mSinceAttackTimer > 0) {
        StartShades();
        mSinceAttackTimer = 0;
        mAttackCount++;
    }
    return 1;
}

void Em302KrakenMp::UpdatePhase() {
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
            SelectReinforce();
            return;
        }
        if (!UpdateFight()) {
            return;
        }
        break;
    case BATTLE_STATE_DISAPPEAR:
        if (mBattleStateTimer == 0) {
            StartDisappear();
        }
        if (mBattleStateTimer == 1) {
            SelectReinforce();
            SetState(BATTLE_STATE_HIDDEN);
            return;
        }
        break;
    case BATTLE_STATE_HIDDEN:
        if (GetFootCount() <= 0) {
            mCurrentAppearPoint = 0;
            SetState(BATTLE_STATE_APPEAR);
            return;
        }
        if (!UpdateHiddenWait()) {
            return;
        }
        break;
    case BATTLE_STATE_LASER:
        if (mBattleStateTimer == 0 && mPrevBattleState == BATTLE_STATE_HIDDEN) {
            StartAppearAction(1);
        }
        if (mBattleStateTimer == 1) {
            GameTask::instance_->SetLocalFlag(204, 1);
            StartLaserCharge();
        }
        if (mBattleStateTimer == 2) {
            if (mStatus.mHP / mStatus.GetMaxHP() < 0.4f) {
                mReinforceType = mNextReinforceType;
                mNextReinforceType = 3;
            }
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

int Em302KrakenMp::UpdateHiddenWait() {
    if (mBattleStateTimer == 0) {
        StartDisappear();
        return 1;
    }
    int count = 0;
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (enemy->IsEnemy() && enemy != this && !enemy->IsFreezeTask()) {
            count++;
        }
    }
    if (count <= 0) {
        mBattleStateTimer += 4;
    }
    if (mBattleStateTimer > 900) {
        mCurrentAppearPoint = 0;
        SetState(BATTLE_STATE_APPEAR);
        return 0;
    }
    return 1;
}

void Em302KrakenMp::UpdateShadesAttack() {
    const db::Skill* skill = db::GetSkill(mShadesSkillId);
    if (mActionTimer > 120) {
        EndAction();
    }
    if (mActionTimer == 15) {
        mAttackPosition = mAIData.mTarget->GetPosition();
        mAttackPosition.y += 0.1f;
        atn::Vector3 end = mAttackPosition;
        end.y -= 100.0f;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, mAttackPosition, end, 0,
                                                      mAIData.mTarget->GetColliCapsule(), 0)) {
            mAttackPosition = entry.mPosition;
        }
        mAttackPosition.x += 0.3f;
        mAttackPosition.z += 0.3f;
        for (int i = 0; i < EFFECT_OFFSET_COUNT; i++) {
            BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_MP_KRAKEN_SHADES_SIGN), 0,
                                         mAttackPosition + sEffectOffsets[i], mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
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

void Em302KrakenMp::UpdateLaser() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) && mActionTimer > 180) {
        EndAction();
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
    }
    if (mActionTimer >= 100 && mActionTimer < 115) {
        const db::Skill* skill = db::GetSkill(mLaserSkillId);
        BattleTask::instance_->Explode(this, skill, mHitId, mExplodeCenter, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        atn::Vector3 position(1530.0f, 20.0f, -1760.0f);
        BattleTask::instance_->Explode(this, skill, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        position.Set(1400.0f, 20.0f, -1810.0f);
        BattleTask::instance_->Explode(this, skill, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        mPillarCommand = PILLAR_REPAIR;
    }
}

void Em302KrakenMp::UpdateThrustDamage() {
    if (mActionTimer == 50) {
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

void Em302KrakenMp::ControlDead() {
    mDeathTimer--;
    if (mModel.GetMotionFrame(0) <= 0.0f || mDeathTimer < 0) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        NotifyDefeat();
        mDeadDone = 1;
        Deactivate();
    }
}

void Em302KrakenMp::StartAppearAction(int type) {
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
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mBu022Efp, position, atn::constant::VEC3_ZERO, 1.0f);
    if (MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_APPEAR);
    }
}

void Em302KrakenMp::StartDisappear() {
    ResetAction();
    mActionMode = ACTION_MODE_DISAPPEAR;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, -2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_APA01, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
    atn::SE::Play("SE_EM302_014", mColliSphere.mCenter, 1.0f, 0, -1);
    atn::Vector3 position = mPosition + atn::Vector3(0.0f, 70.0f, 0.0f);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mBu023Efp, position, atn::constant::VEC3_ZERO, 1.0f);
    if (mBattleTimer >= 150 && MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_DISAPPEAR);
    }
}

void Em302KrakenMp::StartLaserCharge() {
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

void Em302KrakenMp::StartLaser() {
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
    mPillarCommand = PILLAR_BREAK;
}

void Em302KrakenMp::StartDeath() {
    mDeathStarted = true;
    ResetAction();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_KNOCKDOWN;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, -0.5f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
    mDeathTimer = (int)mModel.GetMotionEndFrame(0) + 30;
    for (unsigned int i = 0; i < mFootChara.size(); i++) {
        Em303KrakenFootMp* foot = mFootChara[i];
        foot->SetDead();
        foot->StartDeath(3);
    }
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mBd005Efp, &mModel, 1.0f);
    StopCharge();
    if (GameTask::instance_ != 0 && GameTask::instance_->IsBattle() && mType == TYPE_ENEMY) {
        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_DEAD, this, 0, 0);
    }
    atn::SE::Play("SE_EM302_020", 1.0f, 0, -1);
    AddDefeatExp();
}

void Em302KrakenMp::CreateMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("Em302KrakenMp");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
}

void Em302KrakenMp::GetSyncState(SyncState* state) {
    KrakenSyncState* kraken = static_cast<KrakenSyncState*>(state);
    kraken->mActionMode = mActionMode;
    kraken->mActionState = mAction.mState;
    kraken->mHidden = mHidden;
    kraken->mBattleState = mBattleState;
    kraken->mReinforceType = mReinforceType;
    kraken->mGimmickOffToggle = mGimmickOffToggle;
    kraken->mPillarCommand = mPillarCommand;
    kraken->mAppearPointIndex = mAppearPointIndex;
}

void Em302KrakenMp::SetSyncState(const SyncState* state) {
    const KrakenSyncState* kraken = static_cast<const KrakenSyncState*>(state);
    if (kraken->mActionMode == ACTION_MODE_LASER && mActionMode != ACTION_MODE_LASER) {
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mBs029aEfp, &mModel, 1.0f);
        GameTask::instance_->SetShake(140, 1.0f, 1.0f);
    }
    if (kraken->mActionMode == ACTION_MODE_DEAD && !mDeathStarted) {
        SetDead();
        StartDeath();
        return;
    }
    if (kraken->mActionMode == ACTION_MODE_APPEAR && mActionMode != ACTION_MODE_APPEAR &&
        MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_APPEAR);
    }
    if (kraken->mActionMode == ACTION_MODE_DISAPPEAR && mActionMode != ACTION_MODE_DISAPPEAR && mBattleTimer >= 150 &&
        MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_DISAPPEAR);
    }
    mActionMode = kraken->mActionMode;
    mAction.mState = kraken->mActionState;
    mHidden = kraken->mHidden;
    mBattleState = kraken->mBattleState;
    mReinforceType = kraken->mReinforceType;
    mGimmickOffToggle = kraken->mGimmickOffToggle;
    mPillarCommand = kraken->mPillarCommand;
    mAppearPointIndex = kraken->mAppearPointIndex;
}
