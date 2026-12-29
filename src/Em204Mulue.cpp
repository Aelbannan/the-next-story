#include "Em204Mulue.h"
#include "ApplySkill.h"
#include "SpecialEnemyBase.h"

#include <macros.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "Bullet.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "Random.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// Inferred: inlined twice in Em204Mulue::Execute, whose registers ask for a function. The name is descriptive.
static inline void Attack(CharaTask* attacker, const db::Skill* skill, int hitId) {
    BattleTask::instance_->Attack(0, 0, attacker, skill, hitId, 0.0f, 30, -1);
}

inline void Em204Mulue::SetCapsuleEnable(int enable) {
    mLeftArmCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    mRightArmCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    mLeftLegCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    mRightLegCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    mTailCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
}

inline void Em204Mulue::StartMotion(int motionNo, int loop, float speed) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, speed);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
}

inline void Em204Mulue::ClearEffects() {
    atn::EffectManager::instance_->GroupClear(this, 101, 0);
    atn::EffectManager::instance_->GroupClear(this, 102, 0);
    atn::EffectManager::instance_->GroupClear(this, 103, 0);
    mSpinSound.Stop(0, 0);
}

inline void Em204Mulue::ResetAction() {
    mActionMode = ACTION_MODE_MOVE;
    SetControlMode(CONTROL_MODE_ACTION);
    ClearEffects();
    SetCapsuleEnable(1);
}

inline void Em204Mulue::ReleaseTarget() {
    if (mCaughtPlayer != 0) {
        mCaughtPlayer->StartRelease(-1);
        mCaughtPlayer = 0;
    }
}

// Ends the catch when the caught player is free again.
inline void Em204Mulue::UpdateRelease() {
    if (mCaughtPlayer != 0 && mCaughtPlayer->GetCtrlModeSub() != CTRL_SUB_CAUGHT &&
        mCaughtPlayer->GetCtrlMode() == CONTROL_MODE_PROGRAM) {
        mCaughtPlayer->StartRelease(-1);
        mCaughtPlayer = 0;
        mModel.ClearMotion(0, 0.0f);
        mCatchDamage = 0;
        ResetAction();
    }
}

inline void Em204Mulue::StartDrain() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_DRAIN;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_SK04C, 0, 0.5f);
}

inline void Em204Mulue::StartSpinEnd() {
    mSpinSound.Stop(0, 0);
    mActionTimer = 0;
    mActionMode = ACTION_MODE_SPIN_END;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_SK01C, 0, 1.0f);
}

inline void Em204Mulue::StartSpinTackle() {
    mActionTimer = 0;
    mActionState = 0;
    mActionMode = ACTION_MODE_SPIN_TACKLE;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    StartMotion(MOTION_ID::CH_SK01B, 1, 1.0f);
    SetCapsuleEnable(0);
    mSpinTackleRound = 0;
    mTacklePointIndex = -1;
    mGoalPosition = GetHomePosition();
}

inline void Em204Mulue::StartStand() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_STAND;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_DMA04B, 0, 1.0f);
}

inline void Em204Mulue::StartThrust() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_THRUST;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_DMA04A, 0, 0.0f);
    mModel.SetMotionSpeed(0, 0.0f);
    if (mCommentary) {
        GameTask::instance_->SetLocalFlag(mThrustFlag, 1);
    }
}

inline void Em204Mulue::StartDamage() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_DAMAGE;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    atn::EffectManager::instance_->GroupClear(this, 103, 0);
    StartMotion(MOTION_ID::CH_DMA03A, 0, 1.0f);
    ReleaseTarget();
}

inline void Em204Mulue::Turn() {
    mRotation.y += mTurnPositive ? 2.0f * (float)M_PI / 180.0f : -2.0f * (float)M_PI / 180.0f;
    mTurnFrame -= 1.0f;
}

// Degrees from the direction the character looks in to the target.
inline float Em204Mulue::GetTargetAngle(const atn::Vector3& target) const {
    atn::Vector3 difference = target - mPosition;
    return atn::NormalizeDegree(
        atn::RadToDeg(atn::GetRotationFromDirection(difference.GetNormalize()).y - mRotation.y));
}

inline void Em204Mulue::SelectTacklePoint() {
    mFirstTacklePointIndex = rand() % mTacklePoint.size();
    mTacklePointIndex = mFirstTacklePointIndex;
    mGoalPosition = mTacklePoint[mTacklePointIndex]->mPosition;
}

inline void Em204Mulue::NextTacklePoint() {
    mTacklePointIndex++;
    if ((int)mTacklePoint.size() <= mTacklePointIndex) {
        mTacklePointIndex = 0;
    }
    if (mTacklePointIndex == mFirstTacklePointIndex) {
        mTacklePointIndex = -1;
    }
    if (mTacklePointIndex == -1) {
        mGoalPosition = GetHomePosition();
    } else {
        mGoalPosition = mTacklePoint[mTacklePointIndex]->mPosition;
    }
}

Em204Mulue::Em204Mulue(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mActionState(0), mMoveTime(600), mActionTimer(0), mHalfHPState(1),
      mCatchDamage(0), mAttackCount(0), mDamageSum(0), mFirstTacklePointIndex(-1), mTacklePointIndex(-1),
      mSpinTackleHpRate(0.5f), mSpinTackleCount(0), mSpinTackleMax(0), mSpinCountSinceTackle(0), mSpinTackleInterval(0),
      mSpinTackleRound(0), mAttackType(ATTACK_NONE), mMoveDistMax(1.0e16f), mAfterSpinTimer(0), mTurnFrame(0.0f),
      mTurnPositive(1), mDefaultShellColor(1.0f, 1.0f, 1.0f, 1.0f), mShellColor(1.0f, 1.0f, 1.0f, 1.0f),
      mCaughtPlayer(0), mStaggerHitCount(1), mSpinTackleID(0), mStunFlag(100), mThrustFlag(101), mHintFlag(0),
      mDebugDisp(0), mCommentary(0) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mCatchMatrix.SetIdentity();
    mSk015aEfp.LoadRequest("ef_sk015a.efp");
    mSk002bEff.LoadRequest("ef_sk002b.eff");
    mSk008dEfp.LoadRequest("ef_sk008d.efp");
    mUc011Efp.LoadRequest("ef_uc011.efp");
    mCm009Efp.LoadRequest("ef_cm009.efp");
    mSc012Efp.LoadRequest("ef_sc012.efp");
    Event::String path("database/chara/special/");
    Event::String name("db_em204_00_00.csv");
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
}

Em204Mulue::~Em204Mulue() {}

bool Em204Mulue::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mSk015aEfp.IsLoading() &&
        !mSk002bEff.IsLoading() && !mSk008dEfp.IsLoading() && !mUc011Efp.IsLoading() && !mCm009Efp.IsLoading() &&
        !mSc012Efp.IsLoading() && !mParamFile.IsLoading()) {
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
        mLeftArmCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mLeftArmCapsule.SetOwner(this);
        mRightArmCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mRightArmCapsule.SetOwner(this);
        mLeftLegCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mLeftLegCapsule.SetOwner(this);
        mRightLegCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mRightLegCapsule.SetOwner(this);
        mTailCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mTailCapsule.SetOwner(this);
        UpdatePartsColli();
        mTacklePoint.clear();
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "StaggTime") == 0) {
                    mStaggTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "DownTime") == 0) {
                    mDownTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "MoveTime") == 0) {
                    mMoveTime = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ReleaseDamage") == 0) {
                    mReleaseDamage = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "TacklePoint") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(id);
                        if (point != 0) {
                            mTacklePoint.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "SpinPoint") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(id);
                        if (point != 0) {
                            mSpinPoint.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "TackleID") == 0) {
                    mTackleID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "BackID") == 0) {
                    mBackID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "BiteID") == 0) {
                    mBiteID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "PressID") == 0) {
                    mPressID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "WaveID") == 0) {
                    mWaveID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "StingID") == 0) {
                    mStingID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "SpinTackleID") == 0) {
                    mSpinTackleID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "Commentary") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mCommentary = 1;
                    }
                } else if (strcmp(cell, "StunFlag") == 0) {
                    mStunFlag = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "ThrustFlag") == 0) {
                    mThrustFlag = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "HintFlag") == 0) {
                    mHintFlag = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "MoveDistMax") == 0) {
                    mMoveDistMax = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "SpinTackleHpRate") == 0) {
                    mSpinTackleHpRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "SpinTackleMax") == 0) {
                    mSpinTackleMax = atn::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "SpinTackleInterval") == 0) {
                    mSpinTackleInterval = atn::atoi(csv.GetNextCell());
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mCharaFlags |= CHARA_FLAG_PASS_WALLS;
        if (mSpinPoint.size() != 0) {
            mHomePosition = mSpinPoint[0]->mPosition;
        }
        mDefaultShellColor = atn::Color(mModel.FindMaterial("em204_koura")->GetMatColor());
        atn::MindowsFolder* folder = mMindows.CreateFolder("em204");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        folder->AddBool("Commentary", &mCommentary, 0, 0);
        folder->AddInt("ToStaggTime", &mToStaggTime, 5, 100, 1, 0, 0);
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em204Mulue::Execute() {
    SetBaseMotion(BASE_MOTION_GUARD_WALK_FORWARD, MOTION_ID::CH_WKN00);
    SetBaseMotion(BASE_MOTION_GUARD_WALK_BACK, MOTION_ID::CH_GMS01);
    SetBaseMotion(BASE_MOTION_GUARD_WALK_LEFT, MOTION_ID::CH_GMS01);
    SetBaseMotion(BASE_MOTION_GUARD_WALK_RIGHT, MOTION_ID::CH_GMS01);
    mGuardMotionSpeed = 0.7f;
    switch (mActionMode) {
        case ACTION_MODE_BITE:
        case ACTION_MODE_CATCH:
        case ACTION_MODE_HOLD:
        case ACTION_MODE_DRAIN:
        case ACTION_MODE_THROW:
        case ACTION_MODE_TURN:
            break;
        default:
            mTarget = mAIData.mTarget;
            break;
    }
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        mModel.ClearMotion(0, 0.0f);
        StartMotion(MOTION_ID::CH_WTN00, 1, 1.0f);
        ResetAction();
    } else if (mTarget != 0) {
        switch (mActionMode) {
            case ACTION_MODE_TACKLE:
                UpdateTackle();
                break;
            case ACTION_MODE_BACK_TACKLE:
                UpdateBackTackle();
                break;
            case ACTION_MODE_BITE:
                if (IsAttackEnd()) {
                    SetCapsuleEnable(1);
                    atn::ColliList::GetInstance()->UpdateActives();
                    ResetAction();
                }
                if (mModel.GetMotionFrame(0) >= 23.0f && mModel.GetMotionFrame(0) <= 27.0f) {
                    Attack(this, mBiteID, mHitId);
                }
                break;
            case ACTION_MODE_CATCH:
                UpdateCatch();
                break;
            case ACTION_MODE_CATCH_MISS:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    ResetAction();
                }
                break;
            case ACTION_MODE_HOLD:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    StartDrain();
                }
                UpdateRelease();
                break;
            case ACTION_MODE_DRAIN:
                UpdateDrain();
                break;
            case ACTION_MODE_THROW:
                UpdateThrow();
                break;
            case ACTION_MODE_PRESS:
                UpdatePress();
                break;
            case ACTION_MODE_BEFORE_SPIN:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    switch (mAfterSpinAction) {
                        case 0:
                            StartSpinBack(2);
                            break;
                        case 2:
                            StartSpinTackle();
                            break;
                        default:
                            StartSpin();
                            break;
                    }
                }
                break;
            case ACTION_MODE_SPIN:
                if (mActionTimer > 35.0f) {
                    atn::EffectManager::instance_->GroupClear(this, 102, 0);
                    if (mStaggerHitCount != 1 || mActionTimer > 70.0f) {
                        StartSpinEnd();
                        break;
                    }
                }
                if (mStaggerHitCount > 0 && mActionTimer <= 35.0f) {
                    ShootStings(mActionTimer % 10 == 5, mStaggerHitCount >= 1);
                }
                break;
            case ACTION_MODE_SPIN_TACKLE:
                UpdateSpinTackle();
                break;
            case ACTION_MODE_SPIN_END:
                if (mModel.GetMotionFrame(0) >= 15.0f) {
                    StartStagger();
                }
                break;
            case ACTION_MODE_STAGGER:
                if (mActionState == 0) {
                    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                        StartMotion(MOTION_ID::CH_DMA02, 0, 0.5f);
                        mActionState = 1;
                        mActionTimer = 0;
                    }
                } else if (mActionState == 1) {
                    if (mActionTimer > mStaggTime && (mStaggerHitCount != 0 || mActionTimer > mStaggTime * 2)) {
                        ResetAction();
                        mAfterSpinTimer = 0;
                    }
                }
                break;
            case ACTION_MODE_DAMAGE:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mActionTimer = 0;
                    mActionMode = ACTION_MODE_DOWN;
                    SetControlMode(CONTROL_MODE_PROGRAM);
                    mCtrlModeSub = CTRL_SUB_ATTACK;
                    mHitId = BattleTask::instance_->GetHitId();
                    StartMotion(MOTION_ID::CH_DMA03B, 1, 1.0f);
                    wchar_t text[256];
                    memset(text, 0, sizeof(text));
                    const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_MULUE_DOWN);
                    atn::swprintf(text, format, mIdTable->mName);
                    BattleTask::instance_->AddLogMessage(text);
                }
                break;
            case ACTION_MODE_DOWN:
                if (mActionTimer > mDownTime) {
                    StartStand();
                }
                break;
            case ACTION_MODE_THRUST:
                mModel.SetMotionFrame(0, mThrustPlayer->GetModel()->GetMotionFrame(0));
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) ||
                    mThrustPlayer->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
                    mThrustPlayer->GetCtrlModeSub() != CTRL_SUB_THRUST) {
                    StartStand();
                }
                break;
            case ACTION_MODE_STAND:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    ResetAction();
                    mAfterSpinTimer = 0;
                }
                break;
            case ACTION_MODE_TURN:
                if (mTurnFrame < 0.0f) {
                    ResetAction();
                } else {
                    Turn();
                }
                break;
            case ACTION_MODE_SPIN_BACK:
                UpdateSpinBack();
                break;
            case ACTION_MODE_DEATH:
                ControlDead();
                break;
            default:
                Move();
                break;
        }
    }
    mAfterSpinTimer++;
    UpdateStatus();
    Update();
    UpdatePartsColli();
    if (mActionMode == ACTION_MODE_HOLD || mActionMode == ACTION_MODE_DRAIN || mActionMode == ACTION_MODE_THROW) {
        atn::Matrix3x4 matrix(*mModel.GetNodeMatrix("catchpoint"));
        atn::Vector3 position = matrix.GetTranslation();
        matrix.m[0][3] = 0.0f;
        matrix.m[1][3] = 0.0f;
        matrix.m[2][3] = 0.0f;
        atn::Vector3 scale(1.0f / mScale.x, 1.0f / mScale.y, 1.0f / mScale.z);
        matrix.Scale(scale);
        mCatchMatrix = matrix;
        mCatchMatrix.SetTranslation(position);
    }
    if (mActionMode == ACTION_MODE_DOWN) {
        CharaTask* player = PlayerManager::instance_->GetCharaTop();
        atn::Vector3 difference = mPosition - player->GetPosition();
        if (difference.GetLength() < 50.0f && !player->GetCrouch() && !player->GetHide() &&
            (player->GetCtrlMode() != CONTROL_MODE_PROGRAM || player->GetCtrlModeSub() == CTRL_SUB_ATTACK)) {
            if (GameUI::instance_ != 0) {
                GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_RIDE);
                help.mReactionIndex = 1;
                GameUI::instance_->mButtonRHelp = help;
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                player->StartThrustControl(this, atn::Vector3(0.0f, 24.0f, -20.0f));
                mThrustPlayer = player;
                StartThrust();
                atn::SE::Play("SE_UICOM_011", 1.0f, 0, -1);
                if (GameUI::instance_ != 0) {
                    GameUI::instance_->ClearButtonHelp();
                }
            }
        }
    }
}

void Em204Mulue::Draw() {
    if (mModel.FindMaterial("em204_koura") != 0) {
        atn::Color color = mDefaultShellColor;
        if (mActionMode == ACTION_MODE_SPIN_TACKLE) {
            color = atn::Color(0.95f, 0.1f, 0.1f, 1.0f);
        }
        mShellColor = atn::Lerp(mShellColor, color, 0.1f);
        mModel.FindMaterial("em204_koura")->SetMatColor(atn::ToGXColor(mShellColor));
    }
    DrawRegister();
}

void Em204Mulue::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_DAMAGE) {
        return;
    }
    info.mForce = atn::constant::VEC3_ZERO;
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    if (mActionMode != ACTION_MODE_STAGGER && mActionMode != ACTION_MODE_THRUST && mActionMode != ACTION_MODE_DOWN &&
        !mStatus.IsDefenseDown()) {
        info.mIsGuarded = 1;
    }
    if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_THRUST_MURUU) {
        info.mIgnoreFlags |= AttackInfo::FLAG_CRITICAL;
    }
    ApplyDamage(info);
    DamagedSub(info);
    if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_THRUST_MURUU) {
        info.mResultFlags |= AttackInfo::FLAG_CRITICAL;
    }
}

void Em204Mulue::DamagedSub(AttackInfo& info) {
    if (info.mResult.mAmount != 0) {
        mDamageSum += info.mResult.mAmount;
        if (mActionMode == ACTION_MODE_STAGGER) {
            if (info.mAttacker != 0 && info.mAttacker->IsPlayer()) {
                StartDamage();
                mStaggerHitCount++;
            }
        } else if (mActionMode == ACTION_MODE_HOLD || mActionMode == ACTION_MODE_DRAIN) {
            mCatchDamage += info.mResult.mAmount;
            if (mCatchDamage > mReleaseDamage && mCaughtPlayer != 0) {
                mCaughtPlayer->StartRelease(-1);
                mCaughtPlayer = 0;
                mCatchDamage = 0;
                mModel.ClearMotion(0, 0.0f);
                ResetAction();
            }
        }
        if (mDamageSum >= mStatus.GetMaxHP() / 2 && mHalfHPState == 1) {
            mHalfHPState = 3;
            mAttackCount = 0;
        }
        if (mStatus.mHP <= 0.0f && (mActionMode == ACTION_MODE_DRAIN || mActionMode == ACTION_MODE_CATCH) &&
            mCaughtPlayer != 0) {
            mCaughtPlayer->StartRelease(-1);
            mCaughtPlayer = 0;
            mCatchDamage = 0;
        }
    }
    if (IsDead()) {
        StartDeath();
    }
}

void Em204Mulue::StartGuarded(int noPush) {}

void Em204Mulue::UpdateMove() {
    atn::Vector3 rotation = mRotation;
    float distance = 0.0f;
    float moveRate = 1.0f;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        atn::Vector3 difference = mTarget->GetPosition() - mPosition;
        distance = difference.GetLength();
        if (distance < 0.0001f) {
            rotation = mRotation;
        } else {
            rotation = atn::GetRotationFromDirection(difference.GetNormalize());
        }
        moveRate = 0.5f;
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    SetCapsuleEnable(0);
    atn::ColliList::GetInstance()->UpdateActives();
    MoveWithTurn(distance, rotation, mMoveSpeed * moveRate, 1);
    SetCapsuleEnable(1);
    atn::ColliList::GetInstance()->UpdateActives();
}

void Em204Mulue::SelectAction() {
    if (mTarget == 0) {
        return;
    }
    atn::Vector3 move = mPosition - mHomePosition;
    if (move.GetLength() >= mMoveDistMax) {
        mAttackType = ATTACK_SPIN;
        mAfterSpinTimer = 0;
        StartSelectedAction();
    } else {
        atn::Vector3 target(mTarget->GetPosition());
        atn::Vector3 difference = target - mPosition;
        float distance = difference.GetLength();
        float angle = atn::NormalizeDegree(
            atn::RadToDeg(atn::GetRotationFromDirection(difference.GetNormalize()).y - GetRotation().y));
        CharaTask* player = PlayerManager::instance_->GetCharaTop();
        if (mAfterSpinTimer >= 60 && (player->HasBufferedSkill(db::SKILL_ID_DIFFUSE_HOLY_WEAK, 0) ||
                                      player->HasBufferedSkill(db::SKILL_ID_DIFFUSE_SHINING_WEAK, 0))) {
            if (!GameTask::instance_->GetLocalFlag(220)) {
                GameTask::instance_->SetLocalFlag(220, 1);
            }
            mAttackType = ATTACK_SPIN;
            mAfterSpinTimer = 0;
        } else if (mAfterSpinTimer < mMoveTime) {
            switch (mAttackCount % 5) {
                case 0:
                    if (70.0f < distance && distance < mMoveDistMax) {
                        mAttackType = ATTACK_CATCH;
                    } else {
                        mAttackType = ATTACK_BITE;
                    }
                    break;
                case 1:
                case 2:
                case 4:
                    mAttackType = ATTACK_BITE;
                    break;
                case 3:
                    mAttackType = ATTACK_PRESS;
                    break;
            }
        } else {
            mAttackType = ATTACK_SPIN;
            mAfterSpinTimer = 0;
        }
        StartSelectedAction();
    }
}

void Em204Mulue::UpdatePartsColli() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    float radius;
    atn::Vector3 start;
    atn::Vector3 end;
    start = mColliSphere.mCenter;
    end = mModel.GetNodeMatrix("head")->GetTranslation();
    end.y -= 1.0f;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
    radius = 7.0f;
    start = mModel.GetNodeMatrix("leftforearm")->GetTranslation();
    end = mModel.GetNodeMatrix("leftmiddle1")->GetTranslation();
    mLeftArmCapsule.Set(start, end, radius);
    radius = 7.0f;
    start = mModel.GetNodeMatrix("rightforearm")->GetTranslation();
    end = mModel.GetNodeMatrix("rightmiddle1")->GetTranslation();
    mRightArmCapsule.Set(start, end, radius);
    radius = 5.0f;
    start = mModel.GetNodeMatrix("leftleg")->GetTranslation();
    end = mModel.GetNodeMatrix("leftfoot")->GetTranslation();
    mLeftLegCapsule.Set(start, end, radius);
    radius = 5.0f;
    start = mModel.GetNodeMatrix("rightleg")->GetTranslation();
    end = mModel.GetNodeMatrix("rightfoot")->GetTranslation();
    mRightLegCapsule.Set(start, end, radius);
    radius = 9.0f;
    start = mModel.GetNodeMatrix("joint2")->GetTranslation();
    end = mModel.GetNodeMatrix("joint4")->GetTranslation();
    mTailCapsule.Set(start, end, radius);
}

void Em204Mulue::UpdateDamageSphere() {
    if (mDamageSpheres.size() == 0) {
        return;
    }
    atn::Vector3 position = mModel.GetNodeMatrix("spine1")->GetTranslation();
    mDamageSpheres[0].mRadius = 1.5f * mCollisionRadius;
    mDamageSpheres[0].mPosition = position + mColliOffset;
    mDamageSpheres[0].mPosition.y = mPosition.y + mDamageSpheres[0].mRadius;
}

atn::Vector3 Em204Mulue::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind == 0) {
        position = mModel.GetNodeMatrix("spine1")->GetTranslation();
        position.y = mPosition.y;
    } else {
        position = mPosition;
    }
    return position;
}

int Em204Mulue::GetAttackedSpecialType(CharaTask* attacker) {
    return false;
}

void Em204Mulue::StartAttackedSpecialType(int type, CharaTask* attacker) {
    if (type == 2 && mActionMode != ACTION_MODE_THRUST) {
        StartThrust();
    }
}

// ACTION_MODE_MOVE.
void Em204Mulue::Move() {
    switch (mCtrlMode) {
        case CONTROL_MODE_PROGRAM:
        case CONTROL_MODE_POINT_MOVE:
            break;
        default:
            SetControlMode(CONTROL_MODE_ACTION);
            MoveToChara(mTarget, -1.0f, 0);
            break;
    }
    UpdateMove();
    atn::Vector3 center = GetCapsuleCenter();
    SpecialEnemyBase::DamageGimmicks(center, GetDirection(), 100, 1.2f * mCollisionRadius, (float)M_PI);
    SelectAction();
}

void Em204Mulue::UpdateTackle() {
    if (mActionState == 0) {
        if (mTurnFrame < 0.0f) {
            mActionState = 1;
            atn::eff::nbEffGroup(this, 101);
            atn::EffectManager::instance_->PlayEfp(mSk015aEfp, &mModel, 1.0f);
            mActionTimer = 0;
        } else {
            Turn();
        }
    } else if (mActionState == 1) {
        float moveRate = 0.8f;
        atn::Vector3 direction = mGoalPosition - mPosition;
        direction.y = 0.0f;
        float distance = direction.GetLength();
        direction.Normalize();
        atn::DirectionToRotation(direction);
        if (distance < 10.0f) {
            mGuardStance = 0;
            ResetAction();
        } else {
            mGuardStance = 1;
            SetCapsuleEnable(0);
            atn::ColliList::GetInstance()->UpdateActives();
            MoveWithoutTurn(distance, direction, mMoveSpeed * moveRate);
            SetCapsuleEnable(1);
            atn::ColliList::GetInstance()->UpdateActives();
        }
        atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
        BattleTask::instance_->Explode(this, mTackleID, 1000, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void Em204Mulue::UpdateBackTackle() {
    if (mActionState == 0) {
        if (mTurnFrame < 0.0f) {
            mActionState = 1;
            mActionTimer = 0;
        } else {
            Turn();
        }
    } else if (mActionState == 1) {
        float moveRate = 0.8f;
        atn::Vector3 direction = mGoalPosition - mPosition;
        direction.y = 0.0f;
        float distance = direction.GetLength();
        direction.Normalize();
        atn::DirectionToRotation(direction);
        if (distance < 10.0f) {
            mGuardStance = 0;
            ResetAction();
        } else {
            mGuardStance = 1;
            SetCapsuleEnable(0);
            atn::ColliList::GetInstance()->UpdateActives();
            MoveWithoutTurn(distance, direction, mMoveSpeed * moveRate);
            SetCapsuleEnable(1);
            atn::ColliList::GetInstance()->UpdateActives();
        }
        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
        BattleTask::instance_->Explode(this, mBackID, 1000, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void Em204Mulue::UpdateCatch() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        CharaTask* target = 0;
        float minimum = 1.0e16f;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (!player->IsLiving()) {
                continue;
            }
            atn::Vector3 difference = player->GetPosition() - mPosition;
            float angle = fmod(atn::RadToDeg(atn::GetRotationFromDirection(difference.GetNormalize()).y - mRotation.y),
                               360.0);
            if (angle > 180.0f) {
                angle -= 360.0f;
            }
            if (angle < -180.0f) {
                angle += 360.0f;
            }
            float squareDistance = difference.GetSquareLength();
            if (-50.0f < angle && angle < 50.0f && squareDistance < 2500.0f) {
                if (player == mTarget) {
                    target = mTarget;
                    break;
                }
                if (squareDistance < minimum) {
                    target = player;
                    minimum = squareDistance;
                }
            }
        }
        if (target != 0) {
            if (target->GetStatus()->CheckCondition(CharaStatus::COND_PARALYSIS)) {
                target->GetStatus()->ClearCondition(CharaStatus::COND_PARALYSIS);
                target->StartRestoreParalyzed();
            }
            target->StartCaught(&mCatchMatrix, 20, -1, -1);
            mCaughtPlayer = target;
            mTarget = target;
            mActionTimer = 0;
            mActionMode = ACTION_MODE_HOLD;
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_ATTACK;
            mHitId = BattleTask::instance_->GetHitId();
            StartMotion(MOTION_ID::CH_SK04B, 0, 0.5f);
            wchar_t text[256];
            memset(text, 0, sizeof(text));
            if (PlayerManager::instance_->GetCharaTop()->GetCtrlModeSub() == CTRL_SUB_CAUGHT) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_MULUE_SHAKEOFF), mIdTable->mName);
                BattleTask::instance_->AddLogMessage(text);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_MULUE_HELP), mIdTable->mName);
                BattleTask::instance_->AddLogMessage(text);
            }
        } else {
            mActionTimer = 0;
            mActionMode = ACTION_MODE_CATCH_MISS;
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_ATTACK;
            mHitId = BattleTask::instance_->GetHitId();
            ReleaseTarget();
            StartMotion(MOTION_ID::CH_SK03E, 0, 0.5f);
        }
    }
}

void Em204Mulue::UpdateDrain() {
    if (mActionTimer > 160) {
        mActionTimer = 0;
        mActionMode = ACTION_MODE_THROW;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mHitId = BattleTask::instance_->GetHitId();
        StartMotion(MOTION_ID::CH_SK03D, 0, 0.5f);
        SetCapsuleEnable(0);
    }
    if (mCaughtPlayer != 0 && mActionTimer % 30 == 0) {
        CharaStatus* status = mCaughtPlayer->GetStatus();
        int damage = mStatus.mBaseParam.mLv * 20;
        int hp = (int)status->mHP;
        damage = MAX(0, MIN(damage, hp - 1));
        status->ApplyDamage(damage, 0, 0);
        atn::Vector3 position = mCaughtPlayer->GetDamageSphere(0)->mPosition;
        position += atn::Vector3(0.0f, 15.0f, 0.0f);
        Battle::ApplyResult result;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        result.mAmount = damage;
        BattleTask::instance_->PopupDamage(result, position, this, mCaughtPlayer, 0, 0);
    }
    UpdateRelease();
}

void Em204Mulue::UpdateThrow() {
    if (IsAttackEnd()) {
        ResetAction();
    }
    if (mCaughtPlayer != 0 && mModel.GetMotionFrame(0) > 31.0f && mModel.GetMotionFrame(0) <= 32.0f) {
        Battle::ApplyResult result;
        result.mKind = Battle::ApplyResult::KIND_HIT;
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_MURUU_SLAM);
        CalcBaseMatrix();
        Battle::ApplySkillChara(&result, skill, this, mTarget, 0, Battle::gNullFactor, 0, 0);
        atn::Vector3 position = mTarget->GetDamageSphere(0)->mPosition;
        position += atn::Vector3(0.0f, 15.0f, 0.0f);
        BattleTask::instance_->PopupDamage(result, position, this, mCaughtPlayer, 0, 0);
        atn::Vector3 direction(0.0f, 0.0f, 10.0f);
        direction.Transform(atn::RotMatrix('y', mRotation.y));
        atn::Vector3 start = mPosition;
        start.y += 3.0f;
        atn::Vector3 end = mCaughtPlayer->GetPosition();
        end.y += 3.0f;
        atn::ColliResult entry;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
            (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_TREE) == atn::ColliBase::FLAG_TREE) {
            entry.mPosition += entry.mNormal;
            mCaughtPlayer->SetPosition(entry.mPosition);
        }
        mCaughtPlayer->StartKnockdownDirection(direction);
        mCaughtPlayer = 0;
    }
}

void Em204Mulue::UpdatePress() {
    if (mActionState == 0) {
        if (mActionTimer > 60) {
            StartMotion(MOTION_ID::CH_WTS00, 1, 1.0f);
            mActionState = 1;
        } else {
            atn::Matrix3x4 matrix = atn::RotMatrix('y', mRotation.y);
            mPosition += matrix * atn::Vector3(0.0f, 0.0f, -0.25f);
        }
    } else if (mActionState == 1) {
        if (mActionTimer > 10) {
            StartMotion(MOTION_ID::CH_SK03A, 0, 0.5f);
            mActionState = 2;
        }
    } else if (mActionState == 2) {
        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
        if (IsAttackEnd()) {
            ResetAction();
        }
        if (mModel.GetMotionFrame(0) >= 17.0f && mModel.GetMotionFrame(0) <= 19.0f) {
            BattleTask::Order()->Explode(this, mPressID, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        }
        if (mModel.GetMotionFrame(0) >= 20.0f && mModel.GetMotionFrame(0) <= 22.0f) {
            BattleTask::Order()->Explode(this, mWaveID, mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        }
    }
}

void Em204Mulue::ShootStings(int aimed, int skipFriends) {
    if (mStingID == 0) {
        return;
    }
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
    atn::Vector3 playerDirection;
    PlayerTask* target = PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_KANAN);
    if (target != 0) {
        // BUG: the result stays unused, the loop below reads the variable outside, which nothing sets.
        atn::Vector3 targetPosition = target->GetPosition();
        atn::Vector3 playerDirection = targetPosition - position;
        playerDirection.y = 0.0f;
        playerDirection.Normalize();
    }
    if (aimed) {
        atn::SE::Play("SE_EM204_014", mPosition, 1.0f, 0, -1);
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (!player->IsLiving() || (skipFriends != 0 && player->IsFriend())) {
                continue;
            }
            atn::Vector3 playerPosition = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            atn::Vector3 direction = (playerPosition - position).GetNormalize();
            Bullet* bullet = BattleTask::instance_->GetFreeBullet();
            if (bullet == 0) {
                break;
            }
            BulletParam param;
            param.mForce = 2.0f;
            param.mEff = &mSk002bEff;
            param.mExplodeEfp = 0;
            param.mSkill = mStingID;
            bullet->Shoot(param, position, direction, this, -1, 0, -1.0f);
        }
    } else {
        for (int i = 0; i < mStingID->mEffect.mBulletNum; i++) {
            Bullet* bullet = BattleTask::instance_->GetFreeBullet();
            if (bullet == 0) {
                break;
            }
            float angle = (float)M_PI / 6.0f * (mModel.GetMotionFrame(0) - 17.0f);
            atn::Vector3 direction(0.0f, 0.0f, 1.0f);
            atn::Matrix3x4 matrixY = atn::RotMatrix('y', (float)M_PI / 6.0f * RANDOM_RATE());
            direction.Transform(matrixY);
            atn::Matrix3x4 matrixZ = atn::RotMatrix('z', 2.0f * (float)M_PI * RANDOM_RATE());
            direction.Transform(matrixZ);
            atn::Matrix3x4 matrixAngle = atn::RotMatrix('y', angle);
            direction.Transform(matrixAngle);
            direction.Transform(matrix);
            if (target != 0) {
                atn::Vector3 flat;
                flat = direction;
                flat.y = 0.0f;
                flat.Normalize();
                if (playerDirection.Dot(flat) > 0.9659258f) {
                    continue;
                }
            }
            BulletParam param;
            param.mForce = 2.0f;
            param.mEff = i % 3 != 1 ? 0 : &mSk002bEff;
            param.mExplodeEfp = 0;
            param.mSkill = mStingID;
            bullet->Shoot(param, position, direction, this, -1, 0, -1.0f);
        }
    }
}

void Em204Mulue::UpdateSpinTackle() {
    atn::Vector3 difference = mGoalPosition - mPosition;
    float distance = difference.GetLength();
    if (difference.GetSquareLength() < 25.0f) {
        bool end = false;
        if (mActionState == 0) {
            if (mActionTimer > 60) {
                mActionTimer = 0;
                mActionState = 1;
                if ((int)mTacklePoint.size() >= 1) {
                    SelectTacklePoint();
                } else {
                    end = true;
                }
            }
        } else if (mTacklePointIndex == -1) {
            mSpinTackleRound++;
            if (mSpinTackleRound >= 2) {
                end = true;
            } else {
                SelectTacklePoint();
            }
        } else {
            NextTacklePoint();
        }
        if (end) {
            atn::EffectManager::instance_->GroupClear(this, 102, 0);
            StartSpinEnd();
        }
    } else {
        atn::Vector3 direction = difference.GetNormalize();
        direction.y = 0.0f;
        mPosition += direction * 10.0f;
        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
        BattleTask::Order()->Explode(this, mSpinTackleID, 1000, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
    mSpinSound.SetPosition(mPosition);
}

void Em204Mulue::UpdateSpinBack() {
    atn::Vector3 difference = mHomePosition - mPosition;
    float distance = difference.GetLength();
    if (difference.GetSquareLength() < 100.0f) {
        if (mActionTimer > 35.0f) {
            atn::EffectManager::instance_->GroupClear(this, 102, 0);
            if (mStaggerHitCount != 1 || mActionTimer > 70.0f) {
                StartSpinEnd();
                CharaTask* player = PlayerManager::instance_->GetCharaTop();
                if (player->HasBufferedSkill(db::SKILL_ID_DIFFUSE_HOLY_WEAK, 0) ||
                    player->HasBufferedSkill(db::SKILL_ID_DIFFUSE_SHINING_WEAK, 0)) {
                    if (!GameTask::instance_->GetLocalFlag(220)) {
                        GameTask::instance_->SetLocalFlag(220, 1);
                    }
                }
                return;
            }
        }
    } else {
        atn::Vector3 direction = difference.GetNormalize();
        direction.y = 0.0f;
        mPosition += direction * 10.0f;
        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
        BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_MURUU_MOVE), 1000, position, mRotation, 0.0f, 0,
                                     30, -1, -1, 1.0f);
    }
    if (mStaggerHitCount > 0 && mActionTimer <= 35.0f) {
        ShootStings(mActionTimer % 10 == 5, mStaggerHitCount >= 1);
    }
    mSpinSound.SetPosition(mPosition);
}

void Em204Mulue::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        SetCapsuleEnable(0);
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 30) {
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mUc011Efp, &mModel, 1.0f);
                atn::SoundHandle sound = atn::SE::Play("SE_BTCOM_023", mPosition, 1.2f, 0, -1);
                sound.SetPitch(0.5f, 0);
                StopModelEfp(1);
            }
        } else {
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else {
        mDeadTime = 55;
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_DDA00A) {
            if (mModel.GetMotionFrame(0) < 70.0f) {
                atn::Vector3 move(0.0f, 0.0f, -35.0f / mModel.GetMotionEndFrame(0));
                move.Transform(atn::RotMatrix('y', mRotation.y));
                mPosition += move;
            }
            GameCamera& camera = GameTask::instance_->GetCamera();
            if (mModel.GetMotionFrame(0) < 60.0f) {
                atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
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
}

void Em204Mulue::StartTackle() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_TACKLE;
    SetControlMode(CONTROL_MODE_ACTION);
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_WKN00, 1, 3.0f);
    mActionState = 0;
    atn::Vector3 target;
    target = mGoalPosition;
    float angle = GetTargetAngle(target);
    if (angle < 0.0f) {
        mTurnPositive = 0;
        mTurnFrame = -angle / 2.0f;
    } else {
        mTurnPositive = 1;
        mTurnFrame = angle / 2.0f;
    }
}

void Em204Mulue::StartBackTackle() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_BACK_TACKLE;
    SetControlMode(CONTROL_MODE_ACTION);
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_GMS01, 1, 3.0f);
    mActionState = 0;
    atn::Vector3 target;
    target = mGoalPosition;
    float angle = GetTargetAngle(target);
    if (angle < 0.0f) {
        mTurnPositive = 0;
        mTurnFrame = -angle / 2.0f;
    } else {
        mTurnPositive = 1;
        mTurnFrame = angle / 2.0f;
    }
}

void Em204Mulue::StartBite() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_BITE;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_ATS00, 0, 0.75f);
    SetCapsuleEnable(0);
    atn::ColliList::GetInstance()->UpdateActives();
}

void Em204Mulue::StartCatch() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_CATCH;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_SK04A, 0, 0.5f);
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_MULUE_HANG), mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

void Em204Mulue::StartPress() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_PRESS;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_GMS01, 1, 0.5f);
    mActionState = 0;
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_MULUE_PREAS), mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
}

void Em204Mulue::StartBeforeSpin(int next) {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_BEFORE_SPIN;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_SK01A, 0, 1.0f);
    mSpinSound = atn::SE::Play("SE_EM204_003", mPosition, 1.0f, 0, -1);
    mAfterSpinAction = next;
}

void Em204Mulue::StartSpin() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_SPIN;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    StartMotion(MOTION_ID::CH_SK01B, 1, 1.0f);
    if (mStaggerHitCount > 0) {
        atn::EffectManager::instance_->mDirector.mFadeNear = 1;
        atn::EffectManager::instance_->mDirector.mFadeFar = 1;
        atn::eff::nbEffGroup(this, 102);
        atn::EffectManager::instance_->PlayEfp(mSk008dEfp, &mModel, 1.0f);
        atn::EffectManager::instance_->mDirector.mFadeNear = 0;
        atn::EffectManager::instance_->mDirector.mFadeFar = 0;
        SetCapsuleEnable(0);
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_MULUE_STING), mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    }
}

void Em204Mulue::StartSpinBack(int unused) {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_SPIN_BACK;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    StartMotion(MOTION_ID::CH_SK01B, 1, 1.0f);
    if (mStaggerHitCount > 0) {
        atn::EffectManager::instance_->mDirector.mFadeNear = 1;
        atn::EffectManager::instance_->mDirector.mFadeFar = 1;
        atn::eff::nbEffGroup(this, 102);
        atn::EffectManager::instance_->PlayEfp(mSk008dEfp, &mModel, 1.0f);
        atn::EffectManager::instance_->mDirector.mFadeNear = 0;
        atn::EffectManager::instance_->mDirector.mFadeFar = 0;
        SetCapsuleEnable(0);
        wchar_t text[256];
        memset(text, 0, sizeof(text));
        const wchar_t* format = GameTextList::instance_->GetText(ID_LOG_ENSP_MULUE_STING);
        atn::swprintf(text, format, mIdTable->mName);
        BattleTask::instance_->AddLogMessage(text);
    }
    // UpdateSpinBack goes to mHomePosition and not to this point.
    mGoalPosition = mSpinPoint[rand() % mSpinPoint.size()]->mPosition;
    mUnk15E0 = 0;
}

void Em204Mulue::StartStagger() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_STAGGER;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    atn::EffectManager::instance_->GroupClear(this, 101, 0);
    atn::EffectManager::instance_->GroupClear(this, 102, 0);
    atn::eff::nbEffGroup(this, 103);
    atn::EffectManager::instance_->PlayEfp(mSc012Efp, &mModel, atn::Vector3(0.0f, -8.0f, 0.0f),
                                           atn::constant::VEC3_ZERO, 10.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA01, 0.0f, 0, 0, 0.03f, 1);
    mActionState = 0;
    GameTask::instance_->SetLocalFlag(80, 2);
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->PlayEfp(mCm009Efp, &mModel, 1.0f);
    wchar_t text[256];
    memset(text, 0, sizeof(text));
    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENSP_MULUE_STUN), mIdTable->mName);
    BattleTask::instance_->AddLogMessage(text);
    if (mCommentary) {
        GameTask::instance_->SetLocalFlag(mStunFlag, 1);
    }
    if (mHintFlag != 0 && !GameTask::instance_->GetLocalFlag(mHintFlag)) {
        GameTask::instance_->SetLocalFlag(mHintFlag, 1);
    }
    ReleaseTarget();
    atn::EffectManager::instance_->GroupClear(this, 101, 0);
    atn::EffectManager::instance_->GroupClear(this, 102, 0);
    mSpinSound.Stop(0, 0);
    SetCapsuleEnable(1);
}

void Em204Mulue::StartTurn(int unused) {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_TURN;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    atn::Vector3 target(mTarget->GetPosition());
    float angle = GetTargetAngle(target);
    if (angle < 0.0f) {
        mTurnPositive = 0;
        mTurnFrame = -angle / 2.0f;
    } else {
        mTurnPositive = 1;
        mTurnFrame = angle / 2.0f;
    }
}

void Em204Mulue::StartDeath() {
    int motionNo = MOTION_ID::CH_DDA00A;
    mActionTimer = 0;
    if (mActionMode == ACTION_MODE_THRUST) {
        motionNo = MOTION_ID::CH_DDA00B;
    }
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEATH;
    StartMotion(motionNo, 0, 1.0f);
    atn::EffectManager::instance_->GroupClear(this, 101, 0);
    atn::EffectManager::instance_->GroupClear(this, 102, 0);
    atn::EffectManager::instance_->GroupClear(this, 103, 0);
    mSpinSound.Stop(0, 0);
    SetCapsuleEnable(1);
    ReleaseTarget();
    AddDefeatExp();
}

void Em204Mulue::StartSelectedAction() {
    atn::Vector3 target(mTarget->GetPosition());
    atn::Vector3 difference = target - mPosition;
    float distance = difference.GetLength();
    float angle = atn::NormalizeDegree(
        atn::RadToDeg(atn::GetRotationFromDirection(difference.GetNormalize()).y - GetRotation().y));
    bool front = false;
    if (angle <= 22.5f && angle >= -22.5f) {
        front = true;
    }
    switch (mAttackType) {
        case ATTACK_BITE:
            if (distance < 40.0f) {
                if (front) {
                    StartBite();
                    mAttackCount++;
                } else {
                    StartTurn(1);
                }
            }
            break;
        case ATTACK_CATCH:
            if (distance < 80.0f) {
                if (front) {
                    StartCatch();
                    mAttackCount++;
                } else {
                    StartTurn(1);
                }
            }
            break;
        case ATTACK_PRESS:
            if (distance < 70.0f) {
                if (front) {
                    StartPress();
                    mAttackCount++;
                } else {
                    StartTurn(1);
                }
            }
            break;
        case ATTACK_SPIN_ONCE:
            StartBeforeSpin(1);
            break;
        case ATTACK_TACKLE:
            StartTackle();
            break;
        case ATTACK_BACK_TACKLE:
            StartBackTackle();
            break;
        case ATTACK_SPIN:
            if (mStatus.mHP / mStatus.mBaseParam.mMaxHP < mSpinTackleHpRate && mSpinTackleCount < mSpinTackleMax &&
                mSpinCountSinceTackle >= mSpinTackleInterval) {
                StartBeforeSpin(2);
                mSpinCountSinceTackle = 0;
                mSpinTackleCount++;
            } else {
                mSpinCountSinceTackle++;
                StartBeforeSpin(0);
            }
            break;
    }
}
