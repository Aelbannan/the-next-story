#include "Em206CocoonMp.h"

#include <macros.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "GameBgm.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "MP/Manager2.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include <boost/tokenizer.hpp>
#include "chr/ControlBase.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"
#include "std/vector.h"

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

// Nodes and radius of one damage sphere. The names are descriptive.
struct DamageSphereNode {
    const char* mStart;
    const char* mEnd;
    const char* mMaterial;
    int mUnk0C;
    int mFlag;  // local flag that is set when the player aims at the sphere
    float mRadius;
    int mUnk18;
};

static const DamageSphereNode sDamageSphereNodes[3] = {
    {"reference", "", "", -1, -1, 17.5f, 0},
    {"head", "", "em206_body_l", 100, 200, 8.4f, 1000},
    {"spine1", "", "", -1, -1, 21.0f, 1000},
};

// Nodes and radius of one capsule. The names are descriptive.
struct CapsuleNode {
    const char* mStart;
    const char* mEnd;
    float mRadius;
};

static const CapsuleNode sCapsuleNodes[11] = {
    {"neck", "ef_eye", 5.6f},
    {"spine", "neck", 14.0f},
    {"rightleg", "rightfoot", 7.0f},
    {"rightupleg", "rightleg", 7.0f},
    {"leftleg", "leftfoot", 7.0f},
    {"leftupleg", "leftleg", 7.0f},
    {"righthand", "rightmiddle3", 7.0f},
    {"rightarm", "righthand", 7.0f},
    {"lefthand", "leftmiddle1", 7.0f},
    {"leftarm", "lefthand", 7.0f},
    {"tail1", "tail3", 10.5f},
};

inline void Em206CocoonMp::ResetAction(int action) {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = action;
}

inline void Em206CocoonMp::EndAction() {
    ResetAction(ACTION_MODE_NORMAL);
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em206CocoonMp::StartDead() {
    ResetAction(ACTION_MODE_DEAD);
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_KNOCKDOWN;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.5f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.025f, 1);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mUc015Efp, &mModel, 1.0f);
    mVelocity = atn::constant::VEC3_ZERO;
    GameTask::instance_->SetLocalFlag(0x65, 1);
    BattleTask* battle = BattleTask::Order();
    battle->Explode(PlayerManager::instance_->GetCharaTop(), db::GetSkill(db::SKILL_ID_MP_COCOON_KILL_HELPERS),
                    battle->GetHitId(), mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    mDeathStarted = 1;
}

inline void Em206CocoonMp::StartDamage() {
    ResetAction(ACTION_MODE_DAMAGE);
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA00, 1.0f, 0, 1, 0.025f, 1);
}

inline void Em206CocoonMp::StartDamage2() {
    ResetAction(ACTION_MODE_DAMAGE_2);
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA00, 0.0f, 0, 1, 0.025f, 1);
}

inline void Em206CocoonMp::StartSwing(atn::Vector3 direction) {
    ResetAction(ACTION_MODE_SWING);
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS00, 0.0f, 0, 1, 0.025f, 1);
    mAttackDirection = direction;
}

inline void Em206CocoonMp::StartJumpAttack(atn::Vector3 direction) {
    ResetAction(ACTION_MODE_JUMP_ATTACK);
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 1, 0.025f, 1);
    mAttackDirection = direction;
}

inline void Em206CocoonMp::StartThrow() {
    ResetAction(ACTION_MODE_THROW);
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 1, 0.025f, 1);
}

inline void Em206CocoonMp::StartCall() {
    ResetAction(ACTION_MODE_CALL);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.025f, 1);
}

inline void Em206CocoonMp::ApplyRage() {
    Battle::ApplyResult damage;
    Battle::ApplySkillChara(&damage, db::GetSkill(db::SKILL_ID_MP_COCOON_RAGE), this, this, 0, Battle::gNullFactor, 0,
                            0);
}

inline void Em206CocoonMp::StartRage() {
    ResetAction(ACTION_MODE_RAGE);
    mIsRaging = 1;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.025f, 1);
    ApplyRage();
    if (MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_WARNING);
    }
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->ChangeBgm(0x8B8, 1.0f, 15, 1, 0);
    }
}

inline void Em206CocoonMp::StartRoll() {
    ResetAction(ACTION_MODE_ROLL);
    mIsRolled = 1;
    mRollTimer = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATD00, 0.0f, 0, 0, 0.025f, 1);
    mModel.SetMotionSpeed(0, -2.0f);
    mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
    if (MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_TRANSFORM);
    }
}

inline void Em206CocoonMp::StartDash() {
    ResetAction(ACTION_MODE_DASH);
    mDashTimer = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATD02, 0.0f, 1, 0, 0.025f, 1);
    mModel.SetMotionSpeed(0, 1.8f);
    CharaTask* target = mAIData.mTarget;
    mDashDirection = target->GetPosition() - mPosition;
    mDashDirection.y = 0.0f;
    if (mDashDirection.GetSquareLength() > 0.0001f) {
        mDashDirection.Normalize();
    } else {
        mDashDirection.Set(0.0f, 0.0f, 1.0f);
    }
    mRotation = atn::GetRotationFromDirection(mDashDirection);
}

inline void Em206CocoonMp::StartTurn() {
    ResetAction(ACTION_MODE_TURN);
    mDashTimer = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATD01, 0.0f, 1, 0, 0.025f, 1);
    mModel.SetMotionSpeed(0, 1.0f);
}

inline void Em206CocoonMp::StartJump() {
    ResetAction(ACTION_MODE_JUMP);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATD03, 0.0f, 0, 0, 0.025f, 1);
    mModel.SetMotionSpeed(0, 1.0f);
    mMoveStart = mPosition;
    mMoveEnd = GameTask::instance_->GetCurrentScene()->FindPoint(500)->mPosition;
}

inline void Em206CocoonMp::StartRollEnd() {
    ResetAction(ACTION_MODE_ROLL_END);
    mIsRolled = 0;
    mRollTimer = 0;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATD00, 0.0f, 0, 0, 0.025f, 1);
    mModel.SetMotionSpeed(0, 1.0f);
    if (MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_TRANSFORM);
    }
}

Em206CocoonMp::Em206CocoonMp(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mActionState(0), mActionTimer(0), mUnk14E4(0), mGlowTimer(0), mIsRolled(0),
      mRollTimer(0), mCallToggle(0), mPrevCallToggle(0), mAttackCount(5), mTargetSphere1(0), mCallWait(900),
      mIsRaging(0), mRageColorRate(1.0f), mRageWait(18000), mDeathStarted(0), mHateTimer(0), mDebugDisp(0),
      mUnk1930(40.0f) {
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_last_cocoon.csv");
    Event::String text(point->mUserData);
    Tokenizer tokens(text, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        }
    }
    Event::String fileName(path + name);
    mUc015Efp.LoadRequest("/effect/ef_uc015.efp");
    mParamFile.LoadRequest(fileName.c_str());
    mUseHateLinePosition = 1;
}

bool Em206CocoonMp::Query() {
    if (!IsLoading() && !mParamFile.IsLoading() && !mUc015Efp.IsLoading()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLEEP | CharaStatus::COND_STONE |
                                    CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM | CharaStatus::COND_STOP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_WEAK_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_SLIP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
        atn::MindowsFolder* folder = mMindows.CreateFolder("Em206CocoonMp");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        mTurnRate = 0.05f;
        mCollisionRadius = 17.5f;
        mCollisionHeight = 84.0f;
        for (int i = 0; i < 11; i++) {
            mCapsules[i].SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
            mCapsules[i].SetOwner(this);
            mCapsules[i].ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
        }
        UpdateCollision();
        return true;
    }
    return false;
}

void Em206CocoonMp::Execute() {
    if (mCallToggle != mPrevCallToggle) {
        GameTask::instance_->SetLocalFlag(10, 1);
        mPrevCallToggle = mCallToggle;
    }
    if (!mRemote || !IsLiving()) {
        if (mCallWait > 0) {
            mCallWait--;
        }
        if (IsLiving() && mActionMode != ACTION_MODE_NORMAL && !CanFight()) {
            SetActionMode(ACTION_MODE_NORMAL);
        }
        mRollTimer++;
        mRageWait--;
        UpdateActionMode();
    }
    UpdateStatus();
    Update();
    UpdateMaterialColor();
}

void Em206CocoonMp::Damaged(AttackInfo& info, int unused) {
    info.mForce *= 0.0f;
    if (!mStatus.IsDefenseDown() && !info.mSkill->mCondition.Check(CharaStatus::COND_GUARD_BREAK)) {
        info.mFlags |= AttackInfo::FLAG_GUARDED;
    }
    if (info.mDamageSphereNo == 1) {
        if (info.mKind == AttackInfo::KIND_ATTACK) {
            info.mDamageSphereNo = 0;
        } else {
            info.mFlags |= AttackInfo::FLAG_HEAD_SHOT;
            info.mFlags &= ~AttackInfo::FLAG_GUARDED;
        }
    }
    if (mIsRolled != 0 && mActionMode == ACTION_MODE_DOWN) {
        info.mFlags &= ~AttackInfo::FLAG_GUARDED;
    }
    ApplyDamage(info);
    if (!mRemote) {
        DamagedSub(info);
    } else {
        DamagedSubRemote(info);
    }
}

void Em206CocoonMp::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        if (mDeathStarted == 0) {
            StartDead();
        }
    } else if (mIsRolled != 0 && (mActionMode == ACTION_MODE_DASH || mActionMode == ACTION_MODE_TURN) &&
               info.mSkill->mCondition.Check(CharaStatus::COND_DIZZY)) {
        StartDown();
    }
}

atn::Vector3 Em206CocoonMp::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind == 0) {
        position = mPosition;
    } else if (mTargetSphere1 != 0) {
        position = mDamageSpheres[1].mPosition;
    }
    return position;
}

void Em206CocoonMp::StartIdle() {
    EndAction();
}

void Em206CocoonMp::SetActionMode(int mode) {
    if (mAIData.mTarget == 0) {
        return;
    }
    atn::Vector3 target = mAIData.mTarget->GetPosition();
    atn::Vector3 direction = target - mPosition;
    direction.Normalize();
    // BUG: tests the present mode, the argument is never used.
    switch (mActionMode) {
    case ACTION_MODE_DAMAGE:
        StartDamage();
        break;
    case ACTION_MODE_DAMAGE_2:
        StartDamage2();
        break;
    case ACTION_MODE_SWING:
        StartSwing(direction);
        break;
    case ACTION_MODE_JUMP_ATTACK:
        StartJumpAttack(direction);
        break;
    case ACTION_MODE_THROW:
        StartThrow();
        break;
    case ACTION_MODE_CALL:
        StartCall();
        break;
    case ACTION_MODE_DEAD:
        StartDead();
        break;
    default:
        EndAction();
        if (mCtrlMode != CONTROL_MODE_PROGRAM) {
            SelectAction();
        }
        break;
    }
}

void Em206CocoonMp::UpdateActionMode() {
    mActionTimer++;
    if (mAIData.mTarget == 0) {
        mAIData.mTarget = PlayerManager::Order()->GetLeader();
    }
    if (mAIData.mBattleMode == 0 || mAIData.mTarget == 0) {
        if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        } else {
            SetControlMode(CONTROL_MODE_ACTION);
        }
        return;
    }
    if (mAIData.mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_DAMAGE:
            UpdateDamage();
            break;
        case ACTION_MODE_SWING:
            UpdateSwing();
            break;
        case ACTION_MODE_JUMP_ATTACK:
            UpdateJumpAttack();
            break;
        case ACTION_MODE_THROW:
            UpdateThrow();
            break;
        case ACTION_MODE_CALL:
            UpdateCall();
            break;
        case ACTION_MODE_ROLL:
            UpdateRoll();
            break;
        case ACTION_MODE_DASH:
            UpdateDash();
            break;
        case ACTION_MODE_TURN:
            UpdateTurn();
            break;
        case ACTION_MODE_DOWN:
            UpdateDown();
            break;
        case ACTION_MODE_JUMP:
            UpdateJump();
            break;
        case ACTION_MODE_ROLL_END:
            UpdateRollEnd();
            break;
        case ACTION_MODE_RAGE:
            UpdateRage();
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        case ACTION_MODE_NORMAL:
        default:
            UpdateApproach();
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                SelectAction();
            }
            break;
        }
    }
    if (mActionMode == ACTION_MODE_DASH || mActionMode == ACTION_MODE_TURN) {
        mHateTimer++;
        if (mHateTimer > 120) {
            mHateTimer = 0;
            BattleTask::HateStruct* hate = BattleTask::Order()->GetHateStruct(this);
            std::vector<CharaTask*> targets;
            for (CharaTask* chara = PlayerManager::Order()->GetCharaTop(); chara != 0;
                 chara = static_cast<PlayerTask*>(chara)->GetNext()) {
                if (chara != mAIData.mTarget) {
                    targets.push_back(chara);
                }
                hate->mHateRate[hate->GetCharaIndex(chara)] = 0.2f;
            }
            for (CharaTask* chara = EnemyManager::Order()->GetCharaTop(); chara != 0;
                 chara = static_cast<EnemyTask*>(chara)->GetNext()) {
                if (!chara->IsEnemy()) {
                    if (chara != mAIData.mTarget) {
                        targets.push_back(chara);
                    }
                    hate->mHateRate[hate->GetCharaIndex(chara)] = 0.2f;
                }
            }
            if (!targets.empty()) {
                int index = hate->GetCharaIndex(targets[rand() % targets.size()]);
                hate->mHateRate[index] = 1.0f;
            }
        }
    } else {
        mHateTimer = 0;
        BattleTask::HateStruct* hate = BattleTask::Order()->GetHateStruct(this);
        for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
            hate->mHateRate[hate->GetCharaIndex(player)] = 1.0f;
        }
        for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (!enemy->IsEnemy()) {
                hate->mHateRate[hate->GetCharaIndex(enemy)] = 1.0f;
            }
        }
    }
}

void Em206CocoonMp::UpdateAction() {}

void Em206CocoonMp::InitDamageSphere() {
    DamageSphere sphere;
    for (int i = 0; i < 3; i++) {
        const atn::Matrix3x4* start = mModel.GetNodeMatrix(sDamageSphereNodes[i].mStart);
        const atn::Matrix3x4* end = mModel.GetNodeMatrix(sDamageSphereNodes[i].mEnd);
        if (start != 0) {
            if (end != 0) {
                sphere.mPosition = atn::Lerp(start->GetTranslation(), end->GetTranslation(), 0.6f);
            } else {
                sphere.mPosition = start->GetTranslation();
            }
            sphere.mRadius = sDamageSphereNodes[i].mRadius;
            mDamageSpheres.push_back(sphere);
        }
    }
    mHasBodyDamageSphere = 0;
}

void Em206CocoonMp::UpdateDamageSphere() {
    if (!mDamageSpheres.empty()) {
        for (int i = 0; i < 3; i++) {
            if (i == 0) {
                mDamageSpheres[i].mPosition = mPosition - atn::GetFront(mRotation) * 3.0f;
                mDamageSpheres[i].mPosition.y += 0.5f * sDamageSphereNodes[i].mRadius;
            } else {
                const atn::Matrix3x4* start = mModel.GetNodeMatrix(sDamageSphereNodes[i].mStart);
                const atn::Matrix3x4* end = mModel.GetNodeMatrix(sDamageSphereNodes[i].mEnd);
                if (start != 0) {
                    if (end != 0) {
                        mDamageSpheres[i].mPosition = atn::Lerp(start->GetTranslation(), end->GetTranslation(), 0.6f);
                    } else {
                        mDamageSpheres[i].mPosition = start->GetTranslation();
                    }
                }
            }
        }
    }
}

void Em206CocoonMp::TurnAndMove(float power, const atn::Vector3& rotation, float speed) {
    atn::Vector3 position = mPosition;
    atn::Vector3 newRotation = mRotation;
    mIsWalking = 0;
    float turn = atn::NormalizeAngle(rotation.y - newRotation.y);
    float time = atn::RenderConfig::instance_->GetFrameStep();
    float y = newRotation.y;
    float turnSpeed = mTurnRate;
    float rate = fabsf(turn / (float)M_PI);
    rate *= 0.75f;
    turnSpeed *= 1.0f + rate;
    float rotationSpeed = turn * turnSpeed;
    y += rotationSpeed;
    if (rotationSpeed < (float)M_PI / 180.0f * 2.0f) {
        mIsWalking = 1;
    }
    newRotation.y = y;
    atn::Vector3 move(0.0f, 0.0f, 1.0f);
    move.Transform(atn::RotMatrix('y', newRotation.y));
    if (power > 1.0f / 3.0f) {
        move *= 1.0f / 3.0f * speed;
        mIsWalking = 1;
    } else {
        move *= 0.0f;
    }
    if (mActionMode != ACTION_MODE_DAMAGE && mActionMode != ACTION_MODE_JUMP_ATTACK &&
        mActionMode != ACTION_MODE_DAMAGE_2) {
        ControlMotion();
    }
    move.y += 2.0f * (time * Config::instance_->GetGravity());
    move.x += mPushVelocity.x * MIN(1.0f, time);
    move.z += mPushVelocity.z * MIN(1.0f, time);
    move.y += mPushVelocity.y;
    mPushVelocity -= GetBrake(mPushVelocity, time);
    mPushVelocity.y = 0.0f;
    if (mPushVelocity.GetLength() < 0.1f) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    if (move.y < -12.0f) {
        move.y = -12.0f;
    }
    atn::ColliResult entry;
    atn::Vector3 oldPosition = position;
    atn::Sphere shape;
    shape = mColliSphere;
    unsigned int mask = atn::ColliList::QUERY_NO_CHARA;
    mask |= GetColliMask();
    atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius, mask, &mColliCapsule, 0);
    position = entry.mPosition;
    position -= mColliOffset;
    position.y -= shape.mRadius;
    mFloorAttribute = entry.mAttribute != 0 ? entry.mAttribute->mId : -1;
    atn::Vector3 moved = move + (position - oldPosition);
    float angle = 0.0f;
    if (moved.GetSquareLength() > 0.001f && power > 0.001f) {
        angle = atn::NormalizeAngle(atn::GetRotationFromDirection(moved.GetNormalize()).y - mRotation.y);
    }
    angle *= 2.0f;
    mLeanTwist = MAX(MIN(mLeanTwist - 0.5f * angle, (float)M_PI / 3.0f), -(float)M_PI / 3.0f);
    mPosition = position;
    mRotation = newRotation;
    mLeanTwist *= 0.9f;
    mRotation.x = atn::NormalizeAngle(mRotation.x);
    mRotation.y = atn::NormalizeAngle(mRotation.y);
    mRotation.z = atn::NormalizeAngle(mRotation.z);
    mVelocity = atn::Vector3(0.0f, 0.0f, 0.0f);
    mFallCount = 0;
    mNoCollisionCount = 0;
}

void Em206CocoonMp::ControlMotion() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl && !mControl->EnableControlMotion()) {
        return;
    }
    if (mIsWalking != 0) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.5f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.025f, 1);
    } else {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.5f);
        mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 0, 0.025f, 1);
    }
}

void Em206CocoonMp::UpdateCollision() {
    int attribute = mIsRolled != 0 ? 0xE0 : 0;
    float radius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += radius;
    mColliSphere.mRadius = radius;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += 15.0f;
    mColliCapsule.Set(start, end, radius);
    if (mActionMode == ACTION_MODE_THROW) {
        attribute |= atn::ColliAttribute::FLAG_PASS_SHOT;
    }
    mColliCapsule.SetAttributeFlags(attribute);
    for (int i = 0; i < 11; i++) {
        float capsuleRadius = sCapsuleNodes[i].mRadius;
        start = mModel.GetNodeMatrix(sCapsuleNodes[i].mStart)->GetTranslation();
        end = mModel.GetNodeMatrix(sCapsuleNodes[i].mEnd)->GetTranslation();
        mCapsules[i].Set(start, end, capsuleRadius);
        mCapsules[i].SetAttributeFlags(attribute);
    }
    mHateLinePosition = mModel.GetNodeMatrix("head")->GetTranslation();
    mHateLineRadius = 13.0f;
}

void Em206CocoonMp::MoveToTarget() {
    float power = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (!mStatus.IsSlow()) {
        speed *= 2.0f;
    }
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        CharaTask* target = mAIData.mTarget;
        atn::Vector3 direction = (target->GetPosition() - mPosition).GetNormalize();
        if ((mAIData.mTarget->GetPosition() - mPosition).GetLength() < 50.0f) {
            power = 0.0f;
        } else {
            power = direction.GetLength();
        }
        rotation = atn::GetRotationFromDirection(direction);
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    TurnAndMove(power, rotation, mMoveSpeed * speed);
}

void Em206CocoonMp::SelectAction() {
    if (mAIData.mTarget == 0) {
        return;
    }
    if (mCallWait == 0) {
        StartCall();
        return;
    }
    int time = !mStatus.IsSlow() ? 60 : 120;
    if (mActionTimer <= time) {
        return;
    }
    if (mIsRaging == 0 && (mStatus.GetHPRate() < 0.4f || mRageWait <= 0)) {
        StartRage();
    } else if (mRollTimer > 1800) {
        StartRoll();
    } else if (mAttackCount >= 5 || mActionTimer > time * 2) {
        StartThrow();
        mAttackCount = 0;
    } else {
        atn::Vector3 target = mAIData.mTarget->GetPosition();
        atn::Vector3 direction = target - mPosition;
        float distance = direction.GetLength();
        direction.Normalize();
        // BUG: the angle is not converted to radians.
        if (atn::GetFront(mRotation).Dot(direction) >= (float)cos(60.0)) {
            if (distance < 50.0f) {
                StartSwing(direction);
                mAttackCount++;
            } else if (distance < 100.0f) {
                StartJumpAttack(direction);
                mAttackCount++;
            }
        }
    }
}

void Em206CocoonMp::UpdateMaterialColor() {
    float body;
    float rightArm;
    float leftArm;
    leftArm = rightArm = body = 0.6f * MIN(1.0f, 0.5f * sinf(atn::math::DegreeToRadian(4.0f * mGlowTimer)) + 0.5f) +
                                0.2f;
    switch (mActionMode) {
    case ACTION_MODE_SWING:
        if (mModel.GetMotionFrame(0) < 20.0f) {
            float rate = 1.0f - mModel.GetMotionFrame(0) / 20.0f;
            body *= rate;
            rightArm *= rate;
            leftArm *= rate;
        } else if (mModel.GetMotionFrame(0) < 86.0f) {
            if (mModel.GetMotionFrame(0) < 71.0f) {
                rightArm = MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 30.0f) / 20.0f));
            } else {
                rightArm = MIN(1.0f, MAX(0.0f, 1.0f - (mModel.GetMotionFrame(0) - 71.0f) / 15.0f));
            }
            body = rightArm;
            leftArm = 0.0f;
            mGlowTimer = 67;
        } else {
            float rate = MIN(1.0f, (mModel.GetMotionFrame(0) - 76.0f) / 30.0f);
            body *= rate;
            rightArm *= rate;
            leftArm *= rate;
            mGlowTimer = 67;
        }
        break;
    case ACTION_MODE_JUMP_ATTACK:
        if (mModel.GetMotionFrame(0) < 20.0f) {
            float rate = 1.0f - mModel.GetMotionFrame(0) / 20.0f;
            body *= rate;
            rightArm *= rate;
            leftArm *= rate;
        } else if (mModel.GetMotionFrame(0) < 65.0f) {
            if (mModel.GetMotionFrame(0) < 50.0f) {
                rightArm = MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 20.0f) / 20.0f));
            } else {
                rightArm = MIN(1.0f, MAX(0.0f, 1.0f - (mModel.GetMotionFrame(0) - 50.0f) / 15.0f));
            }
            body = rightArm;
            leftArm = rightArm;
            mGlowTimer = 67;
        } else {
            float rate = MIN(1.0f, (mModel.GetMotionFrame(0) - 65.0f) / 15.0f);
            body *= rate;
            rightArm *= rate;
            leftArm *= rate;
            mGlowTimer = 67;
        }
        break;
    case ACTION_MODE_DAMAGE:
    case ACTION_MODE_DAMAGE_2:
        leftArm = rightArm = body =
            0.6f * MIN(1.0f, 0.5f * sinf(atn::math::DegreeToRadian(16.0f * mGlowTimer)) + 0.5f) + 0.2f;
        break;
    }
    atn::Color bodyColor(body, body, body, 1.0f);
    atn::Color rightArmColor(rightArm, rightArm, rightArm, 1.0f);
    atn::Color leftArmColor(leftArm, leftArm, leftArm, 1.0f);
    if (mIsRaging != 0) {
        mRageColorRate = MAX(mRageColorRate - 0.01f, 0.2f);
        bodyColor.Set(body, body * mRageColorRate, body * mRageColorRate, 1.0f);
        rightArmColor.Set(rightArm, rightArm * mRageColorRate, rightArm * mRageColorRate, 1.0f);
        leftArmColor.Set(leftArm, leftArm * mRageColorRate, leftArm * mRageColorRate, 1.0f);
    }
    atn::Color white(1.0f, 1.0f, 1.0f, 1.0f);
    mModel.SetMaterialColor("em206_body_l", bodyColor, white, white);
    mModel.SetMaterialColor("em206_tail_l", bodyColor, white, white);
    mModel.SetMaterialColor("em206_rarm_l", rightArmColor, white, white);
    mModel.SetMaterialColor("em206_larm_l", leftArmColor, white, white);
    mGlowTimer++;
}

void Em206CocoonMp::SetEnableExtraColli(int enable) {
    for (int i = 0; i < 11; i++) {
        if (enable != 0) {
            mCapsules[i].SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            mCapsules[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
    }
}

void Em206CocoonMp::UpdateApproach() {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        SetControlMode(CONTROL_MODE_ACTION);
        MoveToChara(mAIData.mTarget, -1.0f, 0);
    }
    MoveToTarget();
}

void Em206CocoonMp::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        for (int i = 0; i < 11; i++) {
            mCapsules[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        mDeadDone = 1;
        Deactivate();
    }
}

void Em206CocoonMp::UpdateDamage() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
}

void Em206CocoonMp::UpdateSwing() {
    mModel.SetMotionSpeed(0, mStatus.GetMotionSpeedRate());
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    } else if (mModel.GetMotionFrame(0) >= 57.0f && mModel.GetMotionFrame(0) <= 65.0f) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_MP_COCOON_SWING);
        CalcBaseMatrix();
        BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
        if (mDebugDisp != 0) {
            atn::DrawHelper::instance_->DrawLineSphere(mPosition, mStatus.mBaseParam.mRange + skill->mEffect.mRange,
                                                       0.0f, 0xFFFF0000);
        }
    }
}

void Em206CocoonMp::UpdateJumpAttack() {
    mModel.SetMotionSpeed(0, mStatus.GetMotionSpeedRate());
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
    if (mModel.GetMotionFrame(0) >= 28.0f && mModel.GetMotionFrame(0) <= 58.0f) {
        float time = mModel.GetMotionSpeed(0) * atn::RenderConfig::instance_->GetFrameStep();
        atn::Vector3 front(0.0f, 0.0f, 1.0f);
        front.Transform(atn::RotMatrix('y', mRotation.y));
        atn::Vector3 rotation = atn::GetRotationFromDirection(mAttackDirection);
        float turn = time * (0.15f * (rotation.y - mRotation.y));
        mRotation.y = atn::NormalizeAngle(mRotation.y + turn);
        if (mModel.GetMotionFrame(0) >= 35.0f && mModel.GetMotionFrame(0) <= 46.0f) {
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_MP_COCOON_TACKLE);
            CalcBaseMatrix();
            BattleTask::instance_->Attack(this, skill, mHitId, 0.0f, 30, -1);
        }
        TurnAndMove(1.0f, atn::GetRotationFromDirection(front), 1.5f * (3.75f * time));
    }
}

void Em206CocoonMp::UpdateThrow() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 104.0f) {
            mActionState = 1;
            mSpreadReduction = 0.4f;
            atn::Vector3 position = mModel.GetNodeMatrix("righthand")->GetTranslation();
            atn::Vector3 target = mAIData.mTarget->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            atn::Vector3 direction = (target - position).GetNormalize();
            BattleTask::Order()->Throw(this, db::GetSkill(db::SKILL_ID_MP_COCOON_SWORD), position, direction, 0, 0, 0,
                                       0.0f, 1.0f);
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
}

void Em206CocoonMp::UpdateCall() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
    if (mModel.GetMotionFrame(0) >= 55.1f && mCallWait == 0) {
        if (GameTask::instance_->GetLocalFlag(150) == 0) {
            GameTask::instance_->SetLocalFlag(150, 1);
        }
        mCallToggle = !mCallToggle;
        BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_COCOON_CALL_FRIENDS), mHitId, mPosition, mRotation,
                                     0.0f, 0, 30, -1, -1, 1.0f);
        mCallWait = 900;
    }
}

void Em206CocoonMp::UpdateRoll() {
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_ATD04) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            StartDash();
        }
    } else if (mModel.GetMotionFrame(0) <= 2.0f) {
        mModel.SetMotion(0, MOTION_ID::CH_ATD04, 0.0f, 0, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
    }
}

void Em206CocoonMp::UpdateDash() {
    atn::Vector3 dashRotation = atn::GetRotationFromDirection(mDashDirection);
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    float rate = 1.0f;
    float speed = 2.0f;
    float time = atn::RenderConfig::instance_->GetFrameStep() * mModel.GetModelMotionSpeed();
    speed *= time;
    mInertia *= 0.85f;
    if (mInertia < 0.001f) {
        mInertia = 0.0f;
    }
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    if (rate > 0.4f) {
        rate = (rate - 0.4f) / 0.6f;
        rate *= speed;
        if (rate < 0.0f) {
            rate = 0.0f;
        }
    } else {
        rate = 0.0f;
    }
    mInertia += 0.26f * rate - 0.125f * mInertia;
    mVelocity.GetSquareLength();  // the result is not used
    mVelocity.x -= mVelocity.x * MIN(1.0f, 0.7f * time);
    mVelocity.z -= mVelocity.z * MIN(1.0f, 0.7f * time);
    atn::Vector3 move;
    move.x = mInertia * sinf(rotation.y);
    move.y = 0.0f;
    move.z = mInertia * cosf(rotation.y);
    move.x *= MIN(1.0f, time);
    move.y *= MIN(1.0f, time);
    move.z *= MIN(1.0f, time);
    mVelocity.y += time * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    if (mVelocity.y < 0.0f) {
        mVelocity.y = MIN(mVelocity.y, -0.4f);
    }
    move += mVelocity * time;
    if (move.y < -6.0f) {
        move.y = -6.0f;
    }
    atn::ColliResult entry;
    atn::Sphere shape = GetColliSphere(position);
    unsigned int mask = atn::ColliList::QUERY_NO_CHARA;
    mask |= GetColliMask();
    atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius, mask, &mColliCapsule, 0);
    position = entry.mPosition;
    position -= mColliOffset;
    position.y -= shape.mRadius;
    mFloorAttribute = entry.mAttribute != 0 ? entry.mAttribute->mId : -1;
    mPosition = position;
    mRotation = rotation;
    mVelocity = move;
    atn::Vector3 oldPosition = mPosition;
    mPosition -= atn::GetFront(mRotation) * 5.0f;
    int hitId = mHitId;
    BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_MP_COCOON_RUSH), hitId, 0.0f, 60, -1);
    mPosition = oldPosition;
    mDashTimer++;
    if (mDashTimer > 60) {
        atn::Vector3 direction(mAIData.mTarget->GetPosition().x - mPosition.x, 0.0f,
                               mAIData.mTarget->GetPosition().z - mPosition.z);
        if (direction.GetSquareLength() < 0.0001f) {
            direction.Set(0.0f, 0.0f, 1.0f);
        } else {
            direction.Normalize();
        }
        if (direction.Dot(atn::GetFront(mRotation)) < 0.70710677f || mDashTimer > 180) {
            StartTurn();
        }
    }
}

void Em206CocoonMp::UpdateTurn() {
    atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
    direction.y = 0.0f;
    if (direction.GetSquareLength() < 0.0001f) {
        direction.Set(0.0f, 0.0f, 1.0f);
    } else {
        direction.Normalize();
    }
    atn::Vector3 targetRotation = atn::GetRotationFromDirection(direction);
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    float rate = 1.0f;
    float speed = 0.01f;
    float angle = atn::NormalizeAngle(targetRotation.y - rotation.y);
    float time = atn::RenderConfig::instance_->GetFrameStep() * mModel.GetModelMotionSpeed();
    speed *= time;
    float y = rotation.y;
    float turnSpeed = 0.1f;
    float angleRate = fabsf(angle / (float)M_PI);
    angleRate *= 0.75f;
    turnSpeed *= 1.0f + angleRate;
    float rotationSpeed = angle * turnSpeed;
    y += rotationSpeed;
    rotation.y = y;
    mInertia *= 0.0085f;
    if (mInertia < 0.001f) {
        mInertia = 0.0f;
    }
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    rate *= speed;
    float limit = 0.25f;
    if (mInertia < 0.5f) {
        limit = 0.0f;
    }
    float over = fabsf(angle / (float)M_PI) - limit;
    if (over < 0.0f) {
        over = 0.0f;
    }
    over /= 1.0f - limit;
    rate *= 1.0f - 1.5f * over;
    if (rate < 0.0f) {
        rate = 0.0f;
    }
    mInertia += 0.26f * rate - 0.125f * mInertia;
    mVelocity.GetSquareLength();  // the result is not used
    mVelocity.x -= mVelocity.x * MIN(1.0f, 0.04f * time);
    mVelocity.z -= mVelocity.z * MIN(1.0f, 0.04f * time);
    atn::Vector3 move;
    move.x = mInertia * sinf(rotation.y);
    move.y = 0.0f;
    move.z = mInertia * cosf(rotation.y);
    move.x *= MIN(1.0f, time);
    move.y *= MIN(1.0f, time);
    move.z *= MIN(1.0f, time);
    mVelocity.y += time * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    if (mVelocity.y < 0.0f) {
        mVelocity.y = MIN(mVelocity.y, -0.4f);
    }
    move += mVelocity * time;
    if (move.y < -6.0f) {
        move.y = -6.0f;
    }
    atn::Vector3 oldPosition = position;
    atn::ColliResult entry;
    atn::Sphere shape = GetColliSphere(position);
    unsigned int mask = atn::ColliList::QUERY_NO_CHARA;
    mask |= GetColliMask();
    atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius, mask, &mColliCapsule, 0);
    position = entry.mPosition;
    position -= mColliOffset;
    position.y -= shape.mRadius;
    mFloorAttribute = entry.mAttribute != 0 ? entry.mAttribute->mId : -1;
    mPosition = position;
    mRotation = rotation;
    mVelocity = move;
    mDashTimer++;
    if (mDashTimer > 30 && (direction.Dot(atn::GetFront(mRotation)) > 0.9659258f || mDashTimer > 90)) {
        if (mRollTimer > 1200) {
            StartJump();
        } else {
            StartDash();
        }
    }
}

void Em206CocoonMp::UpdateDown() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mStatus.ClearCondition(CharaStatus::COND_DIZZY);
        BattleTask::instance_->StopPiyoEfp(&mModel);
        if (mRollTimer > 1200) {
            StartJump();
        } else {
            StartDash();
        }
    }
}

void Em206CocoonMp::UpdateJump() {
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_ATD03) {
        float rate = MIN(1.0f, mModel.GetMotionFrame(0) / 22.0f);
        mPosition = atn::Lerp(mMoveStart, mMoveEnd, rate);
        mPosition.y += -160.0f * ((rate - 0.5f) * (rate - 0.5f)) + 40.0f;
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_ATD04, 0.0f, 0, 0, 0.1f, 1);
        }
        if (mActionState == 0 && mModel.GetMotionFrame(0) >= 21.0f) {
            BattleTask* battle = BattleTask::Order();
            battle->Explode(this, db::GetSkill(db::SKILL_ID_MP_COCOON_LANDING), battle->GetHitId(), mMoveEnd, mRotation,
                            0.0f, 0, 30, -1, -1, 1.0f);
            mActionState++;
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartRollEnd();
    }
}

void Em206CocoonMp::UpdateRollEnd() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
}

void Em206CocoonMp::UpdateRage() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
}

void Em206CocoonMp::StartDown() {
    ResetAction(ACTION_MODE_DOWN);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATT00, 0.0f, 0, 0, 0.025f, 1);
    mModel.SetMotionSpeed(0, 0.1f);
    BattleTask::Order()->PopupCondition(GetPopupDefaultPos(), CharaStatus::COND_DIZZY);
}

void Em206CocoonMp::GetSyncState(SyncState* state) {
    CocoonSyncState* cocoonState = static_cast<CocoonSyncState*>(state);
    cocoonState->mActionMode = mActionMode;
    cocoonState->mActionState = mAction.mState;
    cocoonState->mTargetSphere1 = mTargetSphere1;
    cocoonState->mCallWait = mCallWait;
    cocoonState->mIsRolled = mIsRolled;
    cocoonState->mIsRaging = mIsRaging;
    cocoonState->mCallToggle = mCallToggle;
}

void Em206CocoonMp::SetSyncState(const SyncState* state) {
    const CocoonSyncState* cocoonState = static_cast<const CocoonSyncState*>(state);
    if (cocoonState->mActionMode == ACTION_MODE_DEAD && mDeathStarted == 0) {
        SetDead();
        StartDead();
        return;
    }
    if (MP::Manager2::instance_ != 0) {
        if ((cocoonState->mActionMode == ACTION_MODE_ROLL && mActionMode != ACTION_MODE_ROLL) ||
            (cocoonState->mActionMode == ACTION_MODE_ROLL_END && mActionMode != ACTION_MODE_ROLL_END)) {
            MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_TRANSFORM);
        }
        if (cocoonState->mIsRaging != 0 && mIsRaging == 0) {
            MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_WARNING);
            ApplyRage();
            if (GameBgm::instance_ != 0) {
                GameBgm::instance_->ChangeBgm(0x8B8, 1.0f, 15, 1, 0);
            }
        }
        if (cocoonState->mActionMode == ACTION_MODE_DOWN && mActionMode != ACTION_MODE_DOWN) {
            BattleTask::Order()->PopupCondition(GetPopupDefaultPos(), CharaStatus::COND_DIZZY);
        }
    }
    mActionMode = cocoonState->mActionMode;
    mAction.mState = cocoonState->mActionState;
    mTargetSphere1 = cocoonState->mTargetSphere1;
    mCallWait = cocoonState->mCallWait;
    mIsRolled = cocoonState->mIsRolled;
    mIsRaging = cocoonState->mIsRaging;
    mCallToggle = cocoonState->mCallToggle;
}

bool Em206CocoonMp::IsAboutToAttack() {
    if (mActionMode == ACTION_MODE_THROW && 80.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 105.0f) {
        return true;
    }
    return false;
}

