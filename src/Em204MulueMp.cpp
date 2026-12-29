#include "Em204MulueMp.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Bullet.h"
#include "GameBgm.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "MP/Manager2.h"
#include "PlayerManager.h"
#include "Random.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// Colors of one material by mColorType of Em204MulueMp, sizeof 0x34. The name is descriptive.
struct MaterialColor {
    const char* mName;    // +0x00
    atn::Color mNormal;   // +0x04
    atn::Color mRed;      // +0x14
    atn::Color mBlue;     // +0x24
};

static MaterialColor sMaterialColors[6] = {
    {"em204_accessory", atn::Color(1.0f, 1.0f, 1.0f, 1.0f), atn::Color(0.78f, 0.24f, 0.24f, 1.0f),
     atn::Color(0.39f, 0.59f, 1.0f, 1.0f)},
    {"em204_skin", atn::Color(1.0f, 1.0f, 1.0f, 1.0f), atn::Color(0.78f, 0.24f, 0.24f, 1.0f),
     atn::Color(0.39f, 0.59f, 1.0f, 1.0f)},
    {"em204_armor", atn::Color(0.9f, 0.9f, 0.9f, 1.0f), atn::Color(0.78f, 0.24f, 0.24f, 1.0f),
     atn::Color(0.39f, 0.59f, 1.0f, 1.0f)},
    {"em204_hair", atn::Color(1.0f, 1.0f, 1.0f, 1.0f), atn::Color(0.78f, 0.24f, 0.24f, 1.0f),
     atn::Color(0.39f, 0.59f, 1.0f, 1.0f)},
    {"em204_eye", atn::Color(1.0f, 1.0f, 1.0f, 1.0f), atn::Color(0.5f, 0.5f, 0.5f, 1.0f),
     atn::Color(0.5f, 0.5f, 0.5f, 1.0f)},
    {"em204_koura", atn::Color(1.0f, 1.0f, 1.0f, 1.0f), atn::Color(0.59f, 0.24f, 0.24f, 1.0f),
     atn::Color(0.39f, 0.59f, 1.0f, 1.0f)},
};

static inline void ChangeBattleBgm() {
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->ChangeBgm(2232, 1.0f, 15, 1, 0);
    }
}

inline void Em204MulueMp::SetCapsuleEnable(int enable) {
    mLeftArmCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    mRightArmCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    mLeftLegCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    mRightLegCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    mTailCapsule.SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
}

inline void Em204MulueMp::StartMotion(int motionNo, int loop, float speed) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, speed);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
}

inline void Em204MulueMp::ClearEffects() {
    atn::EffectManager::instance_->GroupClear(this, 101, 0);
    atn::EffectManager::instance_->GroupClear(this, 102, 0);
    atn::EffectManager::instance_->GroupClear(this, 103, 0);
}

inline void Em204MulueMp::ResetAction() {
    mActionMode = ACTION_MODE_MOVE;
    SetControlMode(CONTROL_MODE_ACTION);
    ClearEffects();
    mCapsuleActive = 1;
    mPosition.y = 0.0f;
}

inline void Em204MulueMp::StartDead() {
    mActionTimer = 0;
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEATH;
    StartMotion(MOTION_ID::CH_DDA00A, 0, 1.0f);
    ClearEffects();
    mCapsuleActive = 1;
}

inline void Em204MulueMp::StartColorSpin(int mode, int color) {
    mActionTimer = 0;
    mActionState = 0;
    mActionMode = mode;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    StartMotion(MOTION_ID::CH_SK01B, 1, 1.0f);
    mCapsuleActive = 0;
    if (mColorType != color && MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_ELEMENT_CHANGE);
    }
    mColorType = color;
}

// Degrees from the direction the character looks in to the target.
inline float Em204MulueMp::GetTargetAngle(const atn::Vector3& target) const {
    atn::Vector3 difference = target - mPosition;
    return atn::NormalizeDegree(
        atn::RadToDeg(atn::GetRotationFromDirection(difference.GetNormalize()).y - mRotation.y));
}

inline void Em204MulueMp::ReturnHome() {
    mSpinTackleRound = 0;
    mTacklePointIndex = -1;
    mGoalPosition = mHomePosition;
}

inline void Em204MulueMp::StartSpinEnd() {
    atn::EffectManager::instance_->GroupClear(this, 102, 0);
    mActionTimer = 0;
    mActionMode = ACTION_MODE_SPIN_END;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_SK01C, 0, 1.0f);
}

inline void Em204MulueMp::SelectTacklePoint() {
    mFirstTacklePointIndex = rand() % mTacklePoint.size();
    mTacklePointIndex = mFirstTacklePointIndex;
    mGoalPosition = mTacklePoint[mTacklePointIndex]->mPosition;
}

inline void Em204MulueMp::NextTacklePoint() {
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

Em204MulueMp::Em204MulueMp(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mActionState(0), mActionTimer(0), mHalfHPState(1), mAttackCount(0),
      mDamageSum(0), mFirstTacklePointIndex(0), mTacklePointIndex(0), mSpinTackleHpRate(0.5f), mSameSpinCount(0),
      mSpinTackleMax(0), mSpinCount(0), mSpinTackleInterval(0), mSpinTackleRound(0), mAttackType(ATTACK_NONE),
      mColorType(COLOR_NORMAL),
      mMoveTime(600), mMoveDistMax(1.0e16f), mAfterSpinTimer(0), mTurnFrame(0.0f), mTurnPositive(1), mUnk1604(18000),
      mSecondHalfMusic(0), mSpinTackleID(0), mDebugDisp(0) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mSk002bEff.LoadRequest("ef_sk002b.eff");
    mSk008dEfp.LoadRequest("ef_sk008d.efp");
    mUc011Efp.LoadRequest("ef_uc011.efp");
    for (int i = 0; i < 6; i++) {
        mColor[i] = sMaterialColors[i].mNormal;
    }
    Event::String path("database/chara/special/");
    Event::String name("db_em204_02_00.csv");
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
    mTackleID = 0;
    mBackID = 0;
    mBiteID = 0;
    mPressID = 0;
    mWaveID = 0;
    mStingID = 0;
    mSpinTackleID = 0;
    mSpinIceID = 0;
    mSpinIceWeakID = 0;
    mParamFile.LoadRequest(fileName.c_str());
}

bool Em204MulueMp::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mSk002bEff.IsLoading() &&
        !mSk008dEfp.IsLoading() && !mUc011Efp.IsLoading() && !mParamFile.IsLoading()) {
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
            unsigned int size = mParamFile.GetSize();
            atn::Csv csv(mParamFile.GetBuffer(), size);
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "MoveTime") == 0) {
                    mMoveTime = atn::atoi(csv.GetNextCell());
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
                } else if (strcmp(cell, "SpinIceID") == 0) {
                    mSpinIceID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "SpinIceWeakID") == 0) {
                    mSpinIceWeakID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "SpinFrareID") == 0) {
                    mSpinFrareID = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "SpinFrareWeakID") == 0) {
                    mSpinFrareWeakID = db::GetSkill(::atoi(csv.GetNextCell()));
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
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_WEAK_SLOW;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE | CharaStatus::COND_SLEEP | CharaStatus::COND_LEVEL_DOWN |
                                    CharaStatus::COND_BETOBETO | CharaStatus::COND_GUARD_BREAK |
                                    CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_SLIP;
        mCharaFlags |= CHARA_FLAG_PASS_WALLS;
        if (mSpinPoint.size() != 0) {
            mHomePosition = mSpinPoint[0]->mPosition;
        }
        mMindows.CreateFolder("em204")->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em204MulueMp::Execute() {
    SetCapsuleEnable(mCapsuleActive);
    if (!mRemote) {
        if (IsLiving() && mActionMode != ACTION_MODE_MOVE && !CanFight()) {
            SetActionMode(ACTION_MODE_MOVE);
        }
        UpdateActionMode();
    } else if (mActionMode == ACTION_MODE_DEATH) {
        ControlDead();
    }
    UpdateStatus();
    Update();
    UpdatePartsColli();
    for (int i = 0; i < db::SkillBase::ELEMENT_NUM; i++) {
        mStatus.mBaseParam.mAttributeResists[i] = 0.0f;
    }
    if (mColorType == COLOR_RED) {
        mStatus.mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_FIRE] = 4.0f;
        mStatus.mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_ICE] = -4.0f;
    } else if (mColorType == COLOR_BLUE) {
        mStatus.mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_FIRE] = -4.0f;
        mStatus.mBaseParam.mAttributeResists[db::SkillBase::ELEMENT_ICE] = 4.0f;
    }
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK01B) {
        if (!mSpinSound.IsAttachedSound()) {
            mSpinSound = atn::SE::Play("SE_EM204_003", mPosition, 1.0f, 0, -1);
        } else {
            mSpinSound.SetPosition(mPosition);
        }
    } else if (mSpinSound.IsAttachedSound()) {
        mSpinSound.Stop(0, 0);
    }
}

void Em204MulueMp::Draw() {
    for (int i = 0; i < 6; i++) {
        if (mModel.FindMaterial(sMaterialColors[i].mName) != 0) {
            atn::Color color = sMaterialColors[i].mNormal;
            if (mColorType == COLOR_RED) {
                color = sMaterialColors[i].mRed;
            } else if (mColorType == COLOR_BLUE) {
                color = sMaterialColors[i].mBlue;
            }
            mColor[i] = atn::Lerp(mColor[i], color, 0.1f);
            mModel.FindMaterial(sMaterialColors[i].mName)->SetMatColor(atn::ToGXColor(mColor[i]));
        }
    }
    DrawRegister();
}

void Em204MulueMp::Damaged(AttackInfo& info, int unused) {
    info.mForce = atn::constant::VEC3_ZERO;
    info.mIgnoreFlags |= AttackInfo::FLAG_BACK;
    ApplyDamage(info);
    if (!mRemote) {
        DamagedSub(info);
    } else {
        DamagedSubRemote(info);
    }
}

void Em204MulueMp::DamagedSub(AttackInfo& info) {
    if (info.mResult.mAmount != 0) {
        mDamageSum += info.mResult.mAmount;
        if (mDamageSum >= mStatus.GetMaxHP() / 2 && mHalfHPState == 1) {
            mHalfHPState = 3;
            mAttackCount = 0;
        }
    }
    if (IsDead()) {
        StartDead();
    }
}

void Em204MulueMp::StartIdle() {
    ResetAction();
    if ((mPosition - mHomePosition).GetLengthXZ() > 130.0f) {
        mPosition = mHomePosition;
    }
}

void Em204MulueMp::UpdateActionMode() {
    if (mAIData.mTarget == 0) {
        mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
    }
    if (mActionMode != ACTION_MODE_TURN && mActionMode != ACTION_MODE_BITE) {
        mTarget = mAIData.mTarget;
    }
    float rate;
    if (mStatus.GetMaxHP() > 0) {
        rate = mStatus.mHP / mStatus.GetMaxHP();
    } else {
        rate = 0.0f;
    }
    if (rate < 0.4f && mSecondHalfMusic == 0) {
        mSecondHalfMusic = 1;
        ChangeBattleBgm();
    }
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        mModel.ClearMotion(0, 0.0f);
        StartMotion(MOTION_ID::CH_WTN00, 1, 1.0f);
        ResetAction();
    } else if (mTarget != 0) {
        switch (mActionMode) {
            case ACTION_MODE_BITE:
                if (IsAttackEnd()) {
                    mCapsuleActive = 1;
                    atn::ColliList::GetInstance()->UpdateActives();
                    ResetAction();
                }
                if (mModel.GetMotionFrame(0) >= 23.0f && mModel.GetMotionFrame(0) <= 27.0f) {
                    BattleTask::instance_->Attack(0, 0, this, mBiteID, mHitId, 0.0f, 30, -1);
                }
                break;
            case ACTION_MODE_PRESS:
                UpdatePress();
                break;
            case ACTION_MODE_BEFORE_SPIN:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    switch (mAfterSpinAction) {
                        case 0:
                            StartSpin(2);
                            break;
                        case 2:
                            StartColorSpin(ACTION_MODE_SPIN_TACKLE, 1);
                            ReturnHome();
                            break;
                        case 3:
                            StartColorSpin(ACTION_MODE_ICE_SPIN, 2);
                            break;
                        case 4:
                            StartColorSpin(ACTION_MODE_SPIN_TACKLE_SHOOT, 1);
                            ReturnHome();
                            break;
                        case 5:
                            StartColorSpin(ACTION_MODE_SPIN_TACKLE_SHOOT, 2);
                            ReturnHome();
                            break;
                        default:
                            mActionTimer = 0;
                            mActionMode = ACTION_MODE_SPIN_STING;
                            SetControlMode(CONTROL_MODE_PROGRAM);
                            mCtrlModeSub = CTRL_SUB_ATTACK;
                            StartMotion(MOTION_ID::CH_SK01B, 1, 1.0f);
                            atn::EffectManager::instance_->mDirector.mFadeNear = 1;
                            atn::EffectManager::instance_->mDirector.mFadeFar = 1;
                            atn::eff::nbEffGroup(this, 102);
                            atn::EffectManager::instance_->PlayEfp(mSk008dEfp, &mModel, 1.0f);
                            atn::EffectManager::instance_->mDirector.mFadeNear = 0;
                            atn::EffectManager::instance_->mDirector.mFadeFar = 0;
                            mCapsuleActive = 0;
                            mColorType = COLOR_NORMAL;
                            break;
                    }
                }
                break;
            case ACTION_MODE_SPIN_STING:
                if (mActionTimer > 35.0f) {
                    StartSpinEnd();
                } else if (mActionTimer <= 35.0f) {
                    ShootStings(mActionTimer % 10 == 0, 0);
                }
                break;
            case ACTION_MODE_ICE_SPIN:
                UpdateIceSpin();
                break;
            case ACTION_MODE_SPIN_TACKLE:
                UpdateSpinTackle();
                break;
            case ACTION_MODE_SPIN_TACKLE_SHOOT:
                UpdateSpinTackleShoot();
                break;
            case ACTION_MODE_SPIN_END:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    ResetAction();
                }
                break;
            case ACTION_MODE_TURN:
                if (mTurnFrame < 0.0f) {
                    ResetAction();
                } else {
                    mRotation.y += mTurnPositive ? 2.0f * (float)M_PI / 180.0f : -2.0f * (float)M_PI / 180.0f;
                    mTurnFrame -= 1.0f;
                }
                break;
            case ACTION_MODE_SPIN:
                UpdateSpin();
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
}

// ACTION_MODE_SPIN.
void Em204MulueMp::UpdateSpin() {
    atn::Vector3 difference = mHomePosition - mPosition;
    float distance = difference.GetLength();
    if (difference.GetSquareLength() < 100.0f) {
        if (mActionTimer > 35.0f) {
            StartSpinEnd();
            return;
        }
    } else {
        atn::Vector3 direction = difference.GetNormalize();
        direction.y = 0.0f;
        mPosition += direction * 10.0f;
        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
        BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_MURUU_MOVE), 1000, position, mRotation, 0.0f, 0,
                                     30, -1, -1, 1.0f);
    }
    if (mActionTimer <= 35.0f) {
        ShootStings(mActionTimer % 10 == 0, 0);
    }
}

// ACTION_MODE_MOVE.
void Em204MulueMp::Move() {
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
    DamageGimmicks(center, GetDirection(), 100, 1.2f * mCollisionRadius, (float)M_PI);
    SelectAction();
}

void Em204MulueMp::SetActionMode(int mode) {}

void Em204MulueMp::UpdateAction() {}

void Em204MulueMp::UpdateMove() {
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
    mAction.mEnableControlMotion = 1;
    MoveWithTurn(distance, rotation, mMoveSpeed * moveRate, 1);
    SetCapsuleEnable(1);
    atn::ColliList::GetInstance()->UpdateActives();
}

void Em204MulueMp::SelectAction() {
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
        if (mAfterSpinTimer < mMoveTime) {
            switch (mAttackCount % 5) {
                case 0:
                case 3:
                    mAttackType = ATTACK_PRESS;
                    break;
                case 1:
                case 2:
                case 4:
                    mAttackType = ATTACK_BITE;
                    break;
            }
        } else {
            mAttackType = ATTACK_SPIN;
            mAfterSpinTimer = 0;
        }
        StartSelectedAction();
    }
}

void Em204MulueMp::UpdatePartsColli() {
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

void Em204MulueMp::UpdateDamageSphere() {
    if (mDamageSpheres.size() == 0) {
        return;
    }
    atn::Vector3 position = mModel.GetNodeMatrix("spine1")->GetTranslation();
    mDamageSpheres[0].mRadius = 1.5f * mCollisionRadius;
    mDamageSpheres[0].mPosition = position + mColliOffset;
    mDamageSpheres[0].mPosition.y = mPosition.y + mDamageSpheres[0].mRadius;
}

atn::Vector3 Em204MulueMp::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind == 0) {
        position = mModel.GetNodeMatrix("spine1")->GetTranslation();
        position.y = mPosition.y;
    } else {
        position = mPosition;
    }
    return position;
}

void Em204MulueMp::UpdatePress() {
    if (mActionState == 0) {
        if (mActionTimer > 60) {
            StartMotion(MOTION_ID::CH_WTS00, 1, 1.0f);
            mActionState = 1;
        } else {
            mPosition += atn::Vector3(0.0f, 0.0f, -0.25f) * atn::RotMatrix('y', mRotation.y);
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

void Em204MulueMp::ShootStings(int fire, int unused) {
    if (mStingID == 0) {
        return;
    }
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
    if (fire != 0 && MP::Manager2::instance_ != 0) {
        atn::SE::Play("SE_EM204_014", mPosition, 1.0f, 0, -1);
        int num = MP::Manager2::instance_->GetPlayerNum();
        for (int i = 0; i < num; i++) {
            MP::PlayerInfo* player = MP::Manager2::Instance()->GetPlayer(i);
            if (player == 0 || player->mValid != 1 || player->mChara == 0) {
                continue;
            }
            atn::Vector3 target = player->mChara->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            atn::Vector3 direction = (target - position).GetNormalize();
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
    }
}

void Em204MulueMp::UpdateIceSpin() {
    atn::Vector3 target;
    target = mHomePosition;
    target.y += 40.0f;
    atn::Vector3 difference = target - mPosition;
    float distance = difference.GetLength();
    if (mActionState != 0 || difference.GetSquareLength() < 100.0f) {
        if (mActionState == 0) {
            if (mActionTimer > 60) {
                mActionTimer = 0;
                mActionState = 1;
            }
        } else if (mActionTimer > 35.0f) {
            StartSpinEnd();
        } else if (mActionTimer > 10) {
            mPosition.y -= 2.0f;
            if (mPosition.y < 0.0f) {
                mPosition.y = 0.0f;
            }
        } else {
            atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
            if (mActionTimer == 10) {
                atn::Vector3 direction(0.0f, -1.0f, 0.000001f);
                BattleTask::instance_->Throw(this, mSpinIceID, position, direction, 0, 0, 0, 0.0f, 1.0f);
            } else {
                atn::Vector3 direction(0.0f, -1.0f, 2.0f);
                direction.Transform(atn::RotMatrix('y', 2.0f * (float)M_PI / 10.0f * mActionTimer));
                direction.Transform(
                    atn::RotMatrix('x', GetRandomFloat(-1.5f * (float)M_PI / 100.0f, 1.5f * (float)M_PI / 100.0f)));
                direction.Normalize();
                BattleTask::instance_->Throw(this, mSpinIceWeakID, position, direction, 0, 0, 0, 0.0f, 1.0f);
            }
        }
    } else {
        atn::Vector3 direction = difference.GetNormalize();
        mPosition += direction * 10.0f;
        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
        BattleTask::Order()->Explode(this, db::GetSkill(db::SKILL_ID_MURUU_MOVE), 1000, position, mRotation, 0.0f, 0,
                                     30, -1, -1, 1.0f);
    }
}

void Em204MulueMp::UpdateSpinTackle() {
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
            StartSpinEnd();
        }
    } else {
        atn::Vector3 direction = difference.GetNormalize();
        direction.y = 0.0f;
        mPosition += direction * 10.0f;
        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
        BattleTask::Order()->Explode(this, mSpinTackleID, 1000, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void Em204MulueMp::UpdateSpinTackleShoot() {
    atn::Vector3 difference(0.0f, 0.0f, 0.0f);
    if (mActionState < 2) {
        difference = mGoalPosition - mPosition;
    } else {
        atn::Vector3 target;
        target = mHomePosition;
        target.y += 40.0f;
        difference = target - mPosition;
    }
    float distance = difference.GetLength();
    if (mActionState == 3 || difference.GetSquareLength() < 25.0f) {
        bool end = false;
        if (mActionState == 0) {
            if (mActionTimer > 60) {
                mActionTimer = 0;
                mActionState = 1;
                if ((int)mTacklePoint.size() >= 1) {
                    SelectTacklePoint();
                }
            }
        } else if (mActionState == 1) {
            if (mTacklePointIndex == -1) {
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
                mActionTimer = 0;
                mActionState = 2;
            }
        } else if (mActionState == 2) {
            if (mActionTimer > 30) {
                mActionTimer = 0;
                mActionState = 3;
            }
        } else if (mActionState == 3) {
            if (mActionTimer > 35.0f) {
                StartSpinEnd();
            } else if (mActionTimer > 10) {
                mPosition.y -= 2.0f;
                if (mPosition.y < 0.0f) {
                    mPosition.y = 0.0f;
                }
            } else {
                atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
                if (mActionTimer == 10) {
                    atn::Vector3 direction(0.0f, -1.0f, 0.000001f);
                    BattleTask::instance_->Throw(this, mColorType == COLOR_RED ? mSpinFrareID : mSpinIceID, position,
                                                 direction,
                                                 0, 0, 0, 0.0f, 1.0f);
                } else {
                    atn::Vector3 direction(0.0f, -1.0f, 2.0f);
                    direction.Transform(atn::RotMatrix('y', 2.0f * (float)M_PI / 10.0f * mActionTimer));
                    direction.Transform(
                        atn::RotMatrix('x', GetRandomFloat(-1.5f * (float)M_PI / 100.0f, 1.5f * (float)M_PI / 100.0f)));
                    direction.Normalize();
                    BattleTask::instance_->Throw(this, mColorType == COLOR_RED ? mSpinFrareWeakID : mSpinIceWeakID,
                                                 position,
                                                 direction, 0, 0, 0, 0.0f, 1.0f);
                }
            }
        }
    } else {
        atn::Vector3 direction = difference.GetNormalize();
        mPosition += direction * 10.0f;
        atn::Vector3 position = mModel.GetNodeMatrix("hips")->GetTranslation();
        BattleTask::Order()->Explode(this, mSpinTackleID, 1000, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void Em204MulueMp::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mCapsuleActive = 0;
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 30) {
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mUc011Efp, &mModel, 1.0f);
                StopModelEfp(1);
            }
        } else {
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else {
        mDeadTime = 55;
        if (mModel.GetMotionNo(0) == MOTION_ID::CH_DDA00A && mModel.GetMotionFrame(0) < 70.0f) {
            atn::Vector3 move(0.0f, 0.0f, -35.0f / mModel.GetMotionEndFrame(0));
            move.Transform(atn::RotMatrix('y', mRotation.y));
            mPosition += move;
        }
    }
}

void Em204MulueMp::StartBite() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_BITE;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_ATS00, 0, 0.75f);
    atn::ColliList::GetInstance()->UpdateActives();
}

void Em204MulueMp::StartPress() {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_PRESS;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_GMS01, 1, 0.5f);
    mActionState = 0;
}

void Em204MulueMp::StartBeforeSpin(int next) {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_BEFORE_SPIN;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    mHitId = BattleTask::instance_->GetHitId();
    StartMotion(MOTION_ID::CH_SK01A, 0, 1.0f);
    mAfterSpinAction = next;
}

void Em204MulueMp::StartSpin(int arg) {
    mActionTimer = 0;
    mActionMode = ACTION_MODE_SPIN;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_ATTACK;
    StartMotion(MOTION_ID::CH_SK01B, 1, 1.0f);
    atn::EffectManager::instance_->mDirector.mFadeNear = 1;
    atn::EffectManager::instance_->mDirector.mFadeFar = 1;
    atn::eff::nbEffGroup(this, 102);
    atn::EffectManager::instance_->PlayEfp(mSk008dEfp, &mModel, 1.0f);
    atn::EffectManager::instance_->mDirector.mFadeNear = 0;
    atn::EffectManager::instance_->mDirector.mFadeFar = 0;
    mCapsuleActive = 0;
    // UpdateSpin goes to mHomePosition and not to this point.
    mGoalPosition = mSpinPoint[rand() % mSpinPoint.size()]->mPosition;
    mUnk15F4 = 0;
    mUnk15F0 = arg;
    mColorType = COLOR_NORMAL;
}

void Em204MulueMp::StartTurn() {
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

void Em204MulueMp::StartSelectedAction() {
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
                    StartTurn();
                }
            }
            break;
        case ATTACK_PRESS:
            if (distance < 70.0f) {
                if (front) {
                    StartPress();
                    mAttackCount++;
                } else {
                    StartTurn();
                }
            }
            break;
        case ATTACK_SPIN_ONCE:
            StartBeforeSpin(1);
            break;
        case ATTACK_SPIN:
            mSpinCount++;
            if (mSpinCount < 3) {
                StartBeforeSpin(0);
                break;
            }
            mSameSpinCount++;
            if (mStatus.mHP / mStatus.mBaseParam.mMaxHP < 0.4f) {
                if (rand() % 2 == 0) {
                    StartBeforeSpin(4);
                } else {
                    StartBeforeSpin(5);
                }
                break;
            }
            switch (mColorType) {
                case COLOR_NORMAL:
                    StartBeforeSpin(2);
                    mSameSpinCount = 0;
                    break;
                case COLOR_RED:
                    if (mSameSpinCount < 3) {
                        StartBeforeSpin(2);
                    } else {
                        StartBeforeSpin(3);
                        mSameSpinCount = 0;
                    }
                    break;
                case COLOR_BLUE:
                    if (mSameSpinCount < 3) {
                        StartBeforeSpin(3);
                    } else {
                        StartBeforeSpin(2);
                        mSameSpinCount = 0;
                    }
                    break;
            }
            break;
    }
}

void Em204MulueMp::GetSyncState(SyncState* state) {
    MulueSyncState* mulueState = static_cast<MulueSyncState*>(state);
    mulueState->mActionMode = mActionMode;
    mulueState->mActionState = mAction.mState;
    mulueState->mColorType = mColorType;
    mulueState->mCapsuleActive = mCapsuleActive;
    mulueState->mSecondHalfMusic = mSecondHalfMusic;
}

void Em204MulueMp::SetSyncState(const SyncState* state) {
    const MulueSyncState* mulueState = static_cast<const MulueSyncState*>(state);
    int color = mColorType;
    if (mulueState->mActionMode == ACTION_MODE_DEATH && mActionMode != ACTION_MODE_DEATH) {
        StartDead();
    }
    if (mSecondHalfMusic == 0 && mulueState->mSecondHalfMusic != 0) {
        ChangeBattleBgm();
    }
    mActionMode = mulueState->mActionMode;
    mAction.mState = mulueState->mActionState;
    mColorType = mulueState->mColorType;
    mCapsuleActive = mulueState->mCapsuleActive;
    mSecondHalfMusic = mulueState->mSecondHalfMusic;
    if (color != mColorType && MP::Manager2::instance_ != 0) {
        MP::Manager2::instance_->ShowNotice(MP::NOTICE_BOSS_ELEMENT_CHANGE);
    }
}

