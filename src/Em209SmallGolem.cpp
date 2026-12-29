#include "Em209SmallGolem.h"
#include "Event/CommonData.h"

#include <float.h>
#include <math.h>
#include <string.h>

#include <boost/tokenizer.hpp>

#include "Arms.h"
#include "BattleTask.h"
#include "Config.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/NodeChunk.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// Colors of the core. The names are descriptive.
static atn::Color sDeadColor(0.03f, 0.08f, 0.04f, 1.0f);
static atn::Color sFriendColor(0.14f, 0.56f, 0.7f, 1.0f);
static atn::Color sEnemyColor(0.8f, 0.28f, 0.085f, 1.0f);

Em209SmallGolem::Em209SmallGolem(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mTarget(0), mUnk14BC(0), mActionTimer(0), mUnk14C4(0), mHeadTurned(0),
      mStoneColor(sDeadColor),
      mAIType(0), mAttackSkill(db::SKILL_ID_SMALL_GOLEM_SWEEP), mNeedleSkill(db::SKILL_ID_SMALL_GOLEM_SPEAR_THROW),
      mAttackDistance(10.0f), mNeedleDistance(30.0f),
      mAttackInterval(60), mNeedleInterval(150),
      mDefaultParam(0), mFriendsParam(0), mCanRevive(false), mEnemyReboot(false), mWakeUpPlayer(0),
      mDebugDisp(0) {
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_KYORO);
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_OTTOTTO);
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_FALL);
    mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
    Event::String path("database/chara/special/");
    Event::String name("db_last_cocoon.csv");
    Event::String data(point->mUserData);
    boost::tokenizer<boost::char_separator<char> > tokens(data, boost::char_separator<char>(";"));
    for (boost::tokenizer<boost::char_separator<char> >::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        } else if (strcmp(it->c_str(), "enemy_reboot") == 0) {
            mEnemyReboot = true;
        }
    }
    Event::String fileName = path + name;
    mParamFile.LoadRequest(fileName.c_str());
    mUc058Efp.LoadRequest("/effect/ef_uc058.efp");
    mUc051aEfp.LoadRequest("/effect/ef_uc051a.efp");
}

Em209SmallGolem::~Em209SmallGolem() {}

bool Em209SmallGolem::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mParamFile.IsLoading() &&
        !mUc058Efp.IsLoading() && !mUc051aEfp.IsLoading()) {
        atn::MindowsFolder* folder = mMindows.CreateFolder("Em209SmallGolem");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        folder->AddColorRGB("StoneColor", &mStoneColor, 0.0f, 1.0f, 0.01f, 0, 0);
        mDefaultParam = mParam;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP | CharaStatus::COND_STONE |
                                    CharaStatus::COND_PARALYSIS | CharaStatus::COND_WEAK_SLOW |
                                    CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        if (mParamFile.GetBuffer() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "AttackSkill") == 0) {
                    mAttackSkill = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleSkill") == 0) {
                    mNeedleSkill = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AttackDistance") == 0) {
                    mAttackDistance = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleDistance") == 0) {
                    mNeedleDistance = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "AttackInterval") == 0) {
                    mAttackInterval = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleInterval") == 0) {
                    mNeedleInterval = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AIType") == 0) {
                    mAIType = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "FriendsParam") == 0) {
                    mFriendsParam = db::GetCharaParam(csv.GetNextCell());
                } else if (strcmp(cell, "NoneRevive") == 0) {
                    mCanRevive = atn::atoi(csv.GetNextCell()) == 0;
                }
            } while (csv.NextLine());
        }
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em209SmallGolem::StartWait() {
    ResetCounter();
    mActionMode = ACTION_MODE_NORMAL;
    SetControlMode(CONTROL_MODE_ACTION);
}

void Em209SmallGolem::StartRevive(CharaTask* chara) {
    ResetCounter();
    mActionMode = ACTION_MODE_REVIVE;
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK05A, 0);
    PlayModelEfp();
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    SetEnableExtraColli(1);
    mWakeUpPlayer = chara;
}

inline void Em209SmallGolem::ControlAppear() {
    if (mActionTimer >= 60) {
        mPosition = mAppearEnd;
        StartWait();
    } else {
        mPosition = atn::Lerp(mAppearStart, mAppearEnd, mActionTimer / 60.0f);
    }
}

void Em209SmallGolem::Execute() {
    mTarget = mAIData.mTarget;
    if (IsDead() && mCanRevive && mActionMode == ACTION_MODE_DEAD && GameTask::instance_->GetLocalFlag(201) == 1) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        float distance = (mPosition - player->GetPosition()).GetLength();
        if (mEnemyReboot && GameTask::instance_->GetLocalFlag(200) == 1) {
            StartRevive(0);
        } else if (distance < 50.0f && player->IsNormalMode(0) && player->GetCtrlMode() != CONTROL_MODE_PROGRAM) {
            if (GameUI::instance_ != 0) {
                GameUI::instance_->mButtonRHelp = GameUI::IconInfo(GameUI::IconInfo::ICON_TALK,
                                                                   GameUI::IconInfo::ICON_SUB_REBOOT);
            }
            if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_INTERACT)) {
                StartRevive(player);
                atn::SE::Play("SE_UICOM_011", 1.0f, 0, -1);
                if (GameUI::instance_ != 0) {
                    GameUI::instance_->ClearButtonHelp();
                }
            }
        }
    }
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mActionMode == ACTION_MODE_REVIVE) {
            UpdateGetUp();
        } else if (mActionMode == ACTION_MODE_NEEDLE) {
            ControlNeedle();
        } else if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        } else if (mActionMode == ACTION_MODE_NORMAL_ATTACK) {
            mActionMode = ACTION_MODE_NORMAL;
        } else {
            UpdateMove();
        }
    } else if (mTarget != 0) {
        switch (mActionMode) {
        case ACTION_MODE_NEEDLE:
            ControlNeedle();
            break;
        case ACTION_MODE_REVIVE:
            UpdateGetUp();
            break;
        case ACTION_MODE_NORMAL_ATTACK:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                StartWait();
            }
            if (mModel.GetMotionFrame(0) >= 17.0f && mModel.GetMotionFrame(0) <= 19.0f) {
                CalcBaseMatrix();
                const db::Skill* skill = db::GetSkill(mAttackSkill);
                BattleTask::instance_->Attack(this, skill, mHitId, 0.0f, 30, -1);
            }
            if (mDebugDisp) {
                const db::Skill* skill = db::GetSkill(mAttackSkill);
                float radius = mStatus.mBaseParam.mRange + skill->mEffect.mRange;
                atn::DrawHelper::instance_->DrawLineSphere(mPosition, radius, 0.0f, 0xFFFF0000);
            }
            break;
        case ACTION_MODE_APPEAR:
            ControlAppear();
            break;
        case ACTION_MODE_APPEAR_END:
            if (mActionTimer > 1) {
                StartWait();
            }
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        default:
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                if (mAIType == 0) {
                    SetControlMode(CONTROL_MODE_ACTION);
                    MoveToChara(mTarget, -1.0f, 0);
                } else if (mAIType == 1) {
                    SetControlMode(CONTROL_MODE_MOTION);
                }
            }
            UpdateMove();
            if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                SelectAttack();
            }
            break;
        }
    }
    UpdateStatus();
    Update();
    const atn::Material* core = mModel.FindMaterial("em209_core");
    if (core != 0) {
        mModel.SetMaterialColor("em209_core", mStoneColor, atn::Color(core->GetSpecColor()),
                                atn::Color(core->GetAmbColor()));
    }
    const atn::Material* light = mModel.FindMaterial("em209_core_light");
    if (light != 0) {
        mModel.SetMaterialColor("em209_core_light", mStoneColor, atn::Color(light->GetSpecColor()),
                                atn::Color(light->GetAmbColor()));
    }
    if (IsLiving() && !IsUntargetable() && mAIData.mBattleMode != 0) {
        const PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player != 0) {
            // It fell down.
            atn::Vector3 difference = mPosition - player->GetPosition();
            if (difference.y < -400.0f) {
                SetDead();
                StartDead();
            }
        }
    }
}

void Em209SmallGolem::Draw() {
    DrawRegister();
}

void Em209SmallGolem::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_REVIVE) {
        info.mResult.mKind = Battle::ApplyResult::KIND_NONE;
        info.mResult.mAmount = 0;
        info.mResult.mUnk08 = 0;
        info.mResult.mLevelChange = 0;
        info.mResult.mComboCount = 0;
        info.mResult.mElement = -1;
        info.mResult.mDefeated = 0;
        info.mResult.mGuardBroken = 0;
        info.mResult.mWeaponSPUsedUp = 0;
        info.mResult.mNoDamageCleared = 0;
        info.mResult.mWeaknessAttribute = -1;
        info.mResult.mKind = Battle::ApplyResult::KIND_BLOCKED;
        info.mIsPopupShown = 0;
        return;
    }
    if (mAIType == 1) {
        info.mForce *= 0.0f;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em209SmallGolem::DamagedSub(AttackInfo& info) {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
        mActionMode = ACTION_MODE_NORMAL;
    }
    if (IsDead()) {
        StartDead();
    }
}

void Em209SmallGolem::PlayModelEfp() {
    if (!mModelEfpPlaying) {
        if (mEfp) {
            atn::eff::nbEffGroup(mEfp.get(), 0);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
            atn::EffectManager::instance_->PlayEfp(*mEfp, &mModel, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        if (mMainArms != 0) {
            atn::eff::nbEffGroup(&mUc051aEfp, 0);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
            atn::EffectManager::instance_->PlayEfp(mUc051aEfp, mMainArms->GetModelBase(), 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        mModelEfpPlaying = 1;
    }
}

void Em209SmallGolem::StopModelEfp(unsigned int stop) {
    if (mModelEfpPlaying) {
        if (mEfp) {
            atn::EffectManager::instance_->GroupClear(mEfp.get(), 0, stop);
        }
        atn::EffectManager::instance_->GroupClear(&mUc051aEfp, 0, stop);
        mModelEfpPlaying = 0;
    }
}

void Em209SmallGolem::InitDamageSphere() {
    mDamageSpheres.clear();
    DamageSphere sphere;
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += sphere.mRadius;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 1;
}

void Em209SmallGolem::UpdateDamageSphere() {
    if (mDamageSpheres.size() != 0) {
        mDamageSpheres[0].mRadius = mCollisionRadius;
        mDamageSpheres[0].mPosition = mPosition + mColliOffset;
        mDamageSpheres[0].mPosition.y += mDamageSpheres[0].mRadius;
    }
}

inline void Em209SmallGolem::Appear(const atn::Vector3& position, const atn::Vector3& offset) {
    ResetCounter();
    mActionMode = ACTION_MODE_APPEAR;
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_WKN00, 1);
    mAppearStart = position;
    mAppearEnd = position + offset;
    mPosition = position;
}

void Em209SmallGolem::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    Appear(position, offset);
}

void Em209SmallGolem::StartAppearEnd(int motionNo, float frame) {
    ResetCounter();
    mActionMode = ACTION_MODE_APPEAR_END;
    SetControlMode(CONTROL_MODE_ACTION);
}

void Em209SmallGolem::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius / 2.0f;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    float radius = mCollisionRadius;
    atn::Vector3 start;
    atn::Vector3 end;
    end = start = mPosition + mColliOffset;
    float height = mCollisionHeight - 2.0f * radius;
    end.y += height > 1.0f ? height : 1.0f;
    mColliCapsule.Set(start, end, radius);
}

void Em209SmallGolem::UpdateMove() {
    float speed = 0.0f;
    float rate = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        atn::Vector3 distance = mTarget->GetPosition() - mPosition;
        atn::Vector3 direction = distance.GetNormalize();
        distance.y = 0.0f;
        if (distance.GetLength() < 0.8f * mAttackDistance) {
            speed = 0.0f;
        } else {
            speed = direction.GetLength();
        }
        rotation = atn::GetRotationFromDirection(direction);
    } else if (mCtrlMode == CONTROL_MODE_MOTION) {
        StartMotion(MOTION_ID::CH_WTN00, 1);
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * rate, 0);
}

void Em209SmallGolem::StartAttack() {
    ResetCounter();
    mActionMode = ACTION_MODE_NORMAL_ATTACK;
    SetControlMode(CONTROL_MODE_ACTION);
    StartMotion(MOTION_ID::CH_SK01A, 0);
    atn::Vector3 direction = mTarget->GetPosition() - mPosition;
    direction.y = 0.0f;
    if (!direction.IsZero()) {
        direction.Normalize();
    }
    mRotation = atn::GetRotationFromDirection(direction);
}

void Em209SmallGolem::SelectAttack() {
    if (mTarget != 0) {
        if (mAIType == 0) {
            if (mActionTimer > mAttackInterval) {
                atn::Vector3 direction = mTarget->GetPosition() - mPosition;
                direction.y = 0.0f;
                float distance = direction.GetLength();
                if (distance < mAttackDistance) {
                    StartAttack();
                } else if (distance > mNeedleDistance && mActionTimer > mNeedleInterval) {
                    StartNeedle();
                }
            }
        } else if (mAIType == 1 && mActionTimer > mNeedleInterval) {
            StartNeedle();
        }
    }
}

void Em209SmallGolem::ControlNeedle() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartWait();
    }
    if (fabsf(mModel.GetMotionFrame(0) - 28.0f) < FLT_EPSILON) {
        atn::Vector3 position = mModel.GetNodeMatrix("rightwepoint")->GetTranslation();
        mNeedleDirection = (mNeedleGoal - position).GetNormalize();
        BattleTask* battle = BattleTask::instance_;
        battle->Throw(this, db::GetSkill(mNeedleSkill), position, mNeedleDirection, 0, 0, 0, 0.0f, 1.0f);
    }
}

void Em209SmallGolem::UpdateGetUp() {
    bool enemy = true;
    if (mWakeUpPlayer != 0 && !mWakeUpPlayer->IsEnemy()) {
        enemy = false;
    }
    float rate = mModel.GetMotionFrame(0) / mModel.GetMotionEndFrame(0);
    if (enemy) {
        mStoneColor = atn::Lerp(sDeadColor, sEnemyColor, rate);
    } else {
        mStoneColor = atn::Lerp(sDeadColor, sFriendColor, rate);
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        BattleTask::instance_->SetHate(0, this, 0);
        ClearAiAction(0, 1, 1, 1);
        mAIData.mTarget = 0;
        if (enemy) {
            SetTeam(1);
        } else {
            SetTeam(0);
            if (mFriendsParam != 0) {
                SetParam(mFriendsParam);
            }
        }
        mStatus.ResetHpMp();
        mStatus.mLife = mStatus.mBaseParam.mMaxLife;
        StartWait();
    }
}

void Em209SmallGolem::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (mDeadTime > 0) {
            if (mDeadTime == 30) {
                AddDefeatExp();
            } else if (mDeadTime == 15) {
                atn::EffectManager::instance_->mDirector.mFadeNear = 1;
                atn::EffectManager::instance_->PlayEfp(mUc058Efp, &mModel, 1.0f);
                atn::EffectManager::instance_->mDirector.mFadeNear = 0;
                StopModelEfp(1);
            }
            mDeadTime--;
        } else {
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    }
}

void Em209SmallGolem::ResetCounter() {
    mUnk14BC = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

void Em209SmallGolem::StartNeedle() {
    ResetCounter();
    mActionMode = ACTION_MODE_NEEDLE;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 direction = mTarget->GetPosition() - mPosition;
    direction.y = 0.0f;
    if (!direction.IsZero()) {
        direction.Normalize();
    }
    mRotation = atn::GetRotationFromDirection(direction);
    const atn::Matrix3x4* hips = mTarget->GetModel()->GetNodeMatrix("hips");
    mNeedleGoal = mTarget->GetPosition();
    if (hips != 0) {
        mNeedleGoal = hips->GetTranslation();
    }
}

int Em209SmallGolem::CalcMatrixStackCallbackSub(atn::Matrix3x4* matrix, const atn::NodeChunk& node,
                                                const atn::ModelNodeCallbackContext& context) {
    if (mHeadTurned == 1 && strcmp(node.mName, "head") == 0) {
        atn::Matrix3x4 rotation;
        rotation = atn::RotMatrix('y', -0.87266463f);
        rotation.PreMultiply(atn::RotMatrix('z', 3.1415927f));
        atn::Vector3 position = matrix->GetTranslation();
        matrix->ClearTranslation();
        *matrix = *matrix * rotation;
        matrix->m[0][3] = position.x;
        matrix->m[1][3] = position.y;
        matrix->m[2][3] = position.z;
        return 1;
    }
    return 0;
}
