#include "Em308InvertCrab.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "Arms.h"
#include "BattleTask.h"
#include "Config.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "SkillEffectManager.h"
#include "atn/MathConstant.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/ColliAttrTable.h"
#include "db/Skill.h"
#include "Event/CommonData.h"
#include "gs/NpcSetPoint.h"

inline int Em308InvertCrab::GetWaitTime() const {
    return mNeedleSkill != 0 ? mNeedleSkill->mEffect.mInterval : 90;
}

inline void Em308InvertCrab::ResetAction() {
    mActionState = 0;
    mNeedleTimer = GetWaitTime();
    mHitId = BattleTask::instance_->GetHitId();
}

inline void Em308InvertCrab::ChangeActionMode(int mode) {
    ResetAction();
    mActionMode = mode;
}

inline void Em308InvertCrab::StartWait() {
    ChangeActionMode(ACTION_MODE_WAIT);
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em308InvertCrab::StartApproach(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_APPROACH)) {
        ChangeActionMode(ACTION_MODE_APPROACH);
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
        mLastActionTarget = mTarget;
    }
}

inline void Em308InvertCrab::StartKeepDistance(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_KEEP_DISTANCE)) {
        ChangeActionMode(ACTION_MODE_KEEP_DISTANCE);
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
        mTackleTimer = mTackleSkill != 0 ? mTackleSkill->mEffect.mInterval : 60;
        mLastActionTarget = mTarget;
    }
}

inline void Em308InvertCrab::UpdateJump() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
            StartWait();
        } else {
            atn::Vector3 prevPosition = mPosition;
            mPosition += mAppearSpeed;
            mAppearSpeed.y += -98.1f / (float)(Config::instance_->mFrameRate * Config::instance_->mFrameRate);
        }
    }
}

// Comes back to life and walks until there is no water below, then it falls.
inline void Em308InvertCrab::StartRecover() {
    mStatus.ClearCondition(CharaStatus::COND_DEAD);
    mStatus.mHP = 1.0f;
    ChangeActionMode(ACTION_MODE_RECOVER);
    mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.5f);
    mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
}

// Lies on its back.
inline void Em308InvertCrab::StartDown() {
    ChangeActionMode(ACTION_MODE_DOWN);
    mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK04C, 0.0f, 1, 0, 0.1f, 1);
    mWasDown = 1;
    mDownTimer = 0;
}

Em308InvertCrab::Em308InvertCrab(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mUnk14B0(0), mNeedleChargeTime(60), mNeedleDist(70.0f), mNeedleTheta(180.0f),
      mAttackDist(30.0f), mGuardTheta(180.0f), mTurnProgress(0), mTurnStartRotation(0.0f), mTurnEndRotation(0.0f),
      mDamagedCount(0), mEnableActions(0), mTarget(0), mLastActionTarget(0), mUnk158C(0), mActionState(0), mWasDown(0),
      mDownTimer(0), mTackleTimer(90), mNeedleTimer(90), mDebugDisp(0) {
    Event::String path("database/chara/special/");
    Event::String name("db_em308_00_00.csv");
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
    mMoveSpeed = 0.5f;
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
    mTackleSkill = db::GetSkill(db::SKILL_ID_PALM_CRAB_CHARGE);
    mNeedleSkill = db::GetSkill(db::SKILL_ID_PALM_CRAB_NEEDLE);
    mBuildUpSkill = db::GetSkill(db::SKILL_ID_PALM_CRAB_REGENERATION);
    mMoveOption = 10;
    mUc001Efp.LoadRequest("/effect/ef_uc001.efp");
    mSk002dEfp.LoadRequest("/effect/ef_sk002d.efp");
    mUc007Efp.LoadRequest("/effect/ef_uc007.efp");
    mSp00801Eff.LoadRequest("/effect/ef_sp008_01.eff");
}

Em308InvertCrab::~Em308InvertCrab() {}

bool Em308InvertCrab::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mUc001Efp.IsLoading() &&
        !mSk002dEfp.IsLoading() && !mUc007Efp.IsLoading() && !mSp00801Eff.IsLoading() && !mParamFile.IsLoading()) {
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "NormalAttack") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mEnableActions |= ENABLE_NORMAL_ATTACK;
                    }
                } else if (strcmp(cell, "Needle") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mEnableActions |= ENABLE_NEEDLE;
                    }
                } else if (strcmp(cell, "Recover") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mEnableActions |= ENABLE_RECOVER;
                    }
                } else if (strcmp(cell, "BasePoints") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::instance_->FindPoint(id);
                        if (point != 0) {
                            mBasePoints.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "NeedleChargeTime") == 0) {
                    mNeedleChargeTime = ::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AttackDist") == 0) {
                    mAttackDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleDist") == 0) {
                    mNeedleDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "EscapeCount") == 0) {
                    mEscapeCount = ::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "EscapeSpeed") == 0) {
                    mEscapeSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "GuardTheta") == 0) {
                    mGuardTheta = atn::atof(csv.GetNextCell());
                    if (atn::Abs(mGuardTheta - 180.0f) < FLT_EPSILON) {
                        mGuardTheta = 179.0f;
                    }
                } else if (strcmp(cell, "NeedleTheta") == 0) {
                    mNeedleTheta = (float)M_PI / 180.0f * atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "TackleID") == 0) {
                    mTackleSkill = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "NeedleID") == 0) {
                    mNeedleSkill = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "BuildUpSkillId") == 0) {
                    mBuildUpSkill = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "NeedleChargeSE") == 0) {
                    sprintf(mNeedleChargeSE, "%s", csv.GetNextCell());
                } else if (strcmp(cell, "MoveSE") == 0) {
                    sprintf(mMoveSE, "%s", csv.GetNextCell());
                } else if (strcmp(cell, "EffectCharaScale") == 0) {
                    mSkillEffectScale = atn::atof(csv.GetNextCell());
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW |
                                    CharaStatus::COND_DIZZY;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mTackleTimer += rand() % 60;
        mPointMove.SetMovePointType(2);
        atn::MindowsFolder* folder = mMindows.CreateFolder("em308_ParmCrab");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em308InvertCrab::Execute() {
    mTarget = mAIData.mTarget;
    if (mTarget == 0) {
        mTarget = PlayerManager::instance_->GetCharaTop();
    }
    if (mLastActionTarget == 0) {
        mLastActionTarget = mTarget;
    }
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        } else {
            UpdateMove();
        }
    } else {
        switch (mActionMode) {
        case ACTION_MODE_TACKLE:
            if (IsAttackEnd()) {
                StartWait();
            }
            if (mModel.GetMotionFrame(0) >= 12.0f && mModel.GetMotionFrame(0) <= 17.0f) {
                CalcBaseMatrix();
                BattleTask::instance_->Attack(0, 0, this, mTackleSkill, mHitId, 0.0f, 30, -1);
            }
            break;
        case ACTION_MODE_NEEDLE:
            UpdateNeedle();
            break;
        case ACTION_MODE_DEAD:
            ControlDead();
            break;
        case ACTION_MODE_TURN:
            UpdateTurn();
            break;
        case ACTION_MODE_APPROACH:
            UpdateApproach();
            break;
        case ACTION_MODE_KEEP_DISTANCE:
            UpdateKeepDistance();
            break;
        case ACTION_MODE_ESCAPE:
            UpdateEscape();
            break;
        case ACTION_MODE_JUMP:
            UpdateJump();
            break;
        case ACTION_MODE_RECOVER:
            if (IsOverWater()) {
                if (GameTask::instance_->FindPoint(601) != 0) {
                    if (mCtrlMode != CONTROL_MODE_POINT_MOVE) {
                        mCtrlMode = CONTROL_MODE_ACTION;
                        MoveToWarpPoint(601, mMoveOption);
                    }
                    UpdateMove();
                } else {
                    StartWait();
                }
            } else {
                ChangeActionMode(ACTION_MODE_FALL);
                mVelocity = atn::constant::VEC3_ZERO;
                mModel.ClearMotion(0, 0.0f);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 1, 0, 0.1f, 1);
            }
            break;
        case ACTION_MODE_FALL:
            UpdateFall();
            break;
        case ACTION_MODE_FALL_END:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                StartDown();
            }
            break;
        case ACTION_MODE_DOWN:
            mDownTimer++;
            if (mDownTimer > 600) {
                StartDeath();
            }
            break;
        case ACTION_MODE_FINISHED:
            UpdateFinished();
            break;
        default:
            if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
                mCtrlMode = CONTROL_MODE_ACTION;
                MoveToChara(mTarget, -1.0f, mMoveOption);
            }
            UpdateMove();
            SelectAction();
            break;
        }
    }
    if ((mEnableActions & ENABLE_RECOVER) == ENABLE_RECOVER && !IsDead() && IsOverWater() &&
        !SkillEffectManager::instance_->HasEffect(mBuildUpSkill, this)) {
        if (mBuildUpSkill->mType >= db::Skill::TYPE_MAGIC_CIRCLE &&
            mBuildUpSkill->mType <= db::Skill::TYPE_SUPPORT_CIRCLE) {
            SkillEffectManager::instance_->Play(mBuildUpSkill, this, this, mPosition, mRotation, 1.0f);
        } else {
            Battle::ApplyResult result;
            ApplySkill(&result, mBuildUpSkill, &mStatus, &mStatus, 0, &Battle::gNullFactor);
        }
    }
    UpdateStatus();
    Update();
    if (mActionMode == ACTION_MODE_DOWN) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if ((mPosition - player->GetPosition()).GetLength() < 40.0f && !player->GetCrouch() &&
            !player->GetHide() &&
            (player->mCtrlMode != CONTROL_MODE_PROGRAM || player->mCtrlModeSub == CTRL_SUB_ATTACK)) {
            if (GameUI::instance_ != 0) {
                GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_RIDE);
                help.mReactionIndex = 1;
                GameUI::instance_->mButtonRHelp = help;
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                player->StartThrustForCrab(this);
                ChangeActionMode(ACTION_MODE_FINISHED);
                mModel.ClearMotion(0, 0.0f);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 0.5f);
                mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
                atn::SE::Play("SE_UICOM_011", 1.0f, 0, -1);
            }
        }
    }
}

void Em308InvertCrab::Draw() {
    DrawRegister();
}

void Em308InvertCrab::UpdateCollision() {
    atn::Vector3 position = mPosition;
    atn::Vector3 offset(0.0f, 0.0f, 0.0f);
    if (mActionMode == ACTION_MODE_NEEDLE) {
        offset = GetDirection() * 10.0f;
    }
    position += offset;
    mColliSphere.mCenter = position;
    mColliSphere.mRadius = 0.7f * mCollisionRadius;
    mColliSphere.mCenter.y -= 0.7f * mCollisionRadius;
    atn::Vector3 end = position;
    end.y = mPosition.y - 0.7f * mCollisionRadius;
    mColliCapsule.Set(position, end, mColliSphere.mRadius);
}

bool Em308InvertCrab::IsOverWater() {
    bool result = false;
    atn::Vector3 end;
    atn::Vector3 start;
    start = mPosition;
    start.y += 5.0f;
    end = mPosition;
    end.y -= 100.0f;
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_ONLY_TREE, 0, 0) &&
        entry.mAttribute != 0) {
        unsigned int attribute = entry.mAttribute->mId;
        if (attribute == COLLI_ATTR_WATER || attribute == COLLI_ATTR_MUDDY_WATER ||
            (attribute >= COLLI_ATTR_UNDERWATER && attribute <= COLLI_ATTR_WATER_WAIST)) {
            result = true;
        }
    }
    return result;
}

void Em308InvertCrab::Damaged(AttackInfo& info, int unused) {
    if (info.mSkill->mId != db::SKILL_ID_THRUST_SPIDER && mActionMode >= ACTION_MODE_RECOVER &&
        mActionMode <= ACTION_MODE_FINISHED) {
        info.mResult.mAmount = 0;
        info.mIsHateAdded = 0;
        info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
        info.mIsPopupShown = 0;
        return;
    }
    bool isHelpless = mStatus.IsDefenseDown();
    if (!isHelpless) {
        if (mActionMode == ACTION_MODE_NEEDLE) {
            info.mForce = atn::constant::VEC3_ZERO;
        }
        if (!(atn::Abs(mGuardTheta) < FLT_EPSILON) && info.mSkill->mId != db::SKILL_ID_THRUST_SPIDER) {
            atn::Vector3 direction = (info.mHitPosition - mPosition).GetNormalize();
            if (mActionMode == ACTION_MODE_NEEDLE) {
                direction *= -1.0f;
            }
            if (info.mSkill->mType != db::Skill::TYPE_MAGIC) {
                float cosine = direction.Dot(GetDirection());
                if (cosine < (float)cos((float)M_PI / 180.0f * (mGuardTheta / 2.0f))) {
                    info.mIsGuarded = 1;
                    info.mForce = atn::constant::VEC3_ZERO;
                }
            }
        }
    }
    if (info.mIsGuarded == 0 && mActionMode == ACTION_MODE_NEEDLE && mActionState == 1) {
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
        mNeedleChargeSound.Stop(0, 0);
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em308InvertCrab::DamagedSub(AttackInfo& info) {
    mDamagedCount++;
    if (mCtrlMode == CONTROL_MODE_PROGRAM && (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
        mActionMode = ACTION_MODE_WAIT;
        ResetAction();
        mNeedleChargeSound.Stop(15, 0);
    }
    if (IsDead()) {
        if (info.mSkill->mId != db::SKILL_ID_THRUST_SPIDER) {
            StartRecover();
        } else if (mDebugDisp != 0) {
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
            mStatus.mHP = 1.0f;
            StartDown();
        } else {
            StartDeath();
        }
    }
}

// Jumps from position by offset; the jump takes as long as the motion.
inline void Em308InvertCrab::StartJump(const atn::Vector3& position, const atn::Vector3& offset) {
    ChangeActionMode(ACTION_MODE_JUMP);
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00C, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 end = position + offset;
    float time = mModel.GetMotionEndFrame(0);
    mAppearSpeed = (end - mPosition) / time;
    mAppearSpeed.y -= 0.5f * (time * (-98.1f / (float)(Config::instance_->mFrameRate * Config::instance_->mFrameRate)));
    mTackleTimer = 0;
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
}

void Em308InvertCrab::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    StartJump(position, offset);
}

int Em308InvertCrab::GetAttackedSpecialType(CharaTask* attacker) {
    return false;
}

void Em308InvertCrab::StartAttackedSpecialType(int type, CharaTask* attacker) {}

void Em308InvertCrab::UpdateMove() {
    float power = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move = mPointMove.GetMoveVector();
        power = move.GetLength();
        if (power > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
        move = mTarget->GetPosition() - mPosition;
        move.y = 0.0f;
        move.Normalize();
        atn::DirectionToRotation(move);
        mRotation.y = move.y;
        if (mActionMode == ACTION_MODE_ESCAPE) {
            speed *= mEscapeSpeed;
        }
        MoveWithoutTurn(power, rotation, mMoveSpeed * speed);
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    MoveWithTurn(power, rotation, mMoveSpeed * speed, 0);
}

void Em308InvertCrab::SelectAction() {
    mNeedleTimer--;
    if (mDamagedCount >= mEscapeCount && mBasePoints.size() != 0) {
        StartEscape(mTarget);
    }
    if (mTarget != mLastActionTarget) {
        SetControlMode(CONTROL_MODE_ACTION);
        mNeedleTimer = GetWaitTime();
        if (StartTurn(mTarget, ACTION_MODE_WAIT)) {
            return;
        }
    }
    atn::Vector3 diff = mTarget->GetPosition() - mPosition;
    float distance = diff.GetLengthXZ();
    if (mNeedleTimer < 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (distance <= mNeedleDist) {
            if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
                StartNeedle(mTarget);
            }
        } else {
            mNeedleTimer = GetWaitTime();
        }
    } else {
        atn::Vector3 move(0.0f, -3.0f, 0.0f);
        if (atn::ColliList::instance_->FindSphereHitPosition(0, mPosition, move, 3.0f, atn::ColliList::QUERY_NO_CHARA,
                                                             0, 0)) {
            float range = 30.0f;
            if (mTackleSkill != 0) {
                range = mTackleSkill->mEffect.mRange;
            }
            if (distance < range) {
                SetControlMode(CONTROL_MODE_ACTION);
                StartKeepDistance(mTarget);
            } else if (distance < mAttackDist) {
                SetControlMode(CONTROL_MODE_ACTION);
                StartApproach(mTarget);
            }
        }
    }
}

void Em308InvertCrab::UpdateNeedle() {
    switch (mActionState) {
    case 0:
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState = 1;
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mSk002dEfp, &mModel, 1.0f);
            mNeedleChargeSound = atn::SE::Play(mNeedleChargeSE, mPosition, 1.0f, 0, -1);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 1, 0, 0.1f, 1);
        }
        break;
    case 1:
        mNeedleChargeFrame++;
        if (mNeedleChargeFrame >= mNeedleChargeTime) {
            mActionState = 2;
            mNeedleChargeFrame = 0;
            SetControlMode(CONTROL_MODE_PROGRAM);
            mCtrlModeSub = CTRL_SUB_ATTACK;
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
            mNeedleChargeSound.Stop(15, 0);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
            mModel.SetMotion(0, MOTION_ID::CH_SK02C, 0.0f, 0, 0, 0.1f, 1);
        }
        break;
    case 2:
        if (IsAttackEnd()) {
            StartWait();
        } else if (mModel.GetMotionFrame(0) >= 7.0f && mModel.GetMotionFrame(0) < 8.0f) {
            atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
            atn::Vector3 rotation = atn::GetRotationFromDirection(mTarget->GetDamageSphere(0)->mPosition - position);
            float angle = rotation.y - mRotation.y;
            // BUG: the limit is relative to mRotation.y, but is stored without it.
            if (angle >= mNeedleTheta / 2.0f) {
                rotation.y = mNeedleTheta / 2.0f;
            } else if (angle <= -mNeedleTheta / 2.0f) {
                rotation.y = -mNeedleTheta / 2.0f;
            }
            atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
            atn::Vector3 direction(0.0f, 0.0f, 1.0f);
            direction.Transform(matrix);
            if (mNeedleSkill != 0) {
                BattleTask::instance_->Throw(this, mNeedleSkill, position, direction, 0, 0, 0, 0.0f, 1.0f);
            }
        }
        break;
    }
}

void Em308InvertCrab::UpdateTurn() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        switch (mAfterTurnAction) {
        case ACTION_MODE_WAIT:
            StartWait();
            break;
        case ACTION_MODE_TACKLE:
            StartTackle(mTurnTarget);
            break;
        case ACTION_MODE_NEEDLE:
            StartNeedle(mTurnTarget);
            break;
        case ACTION_MODE_APPROACH:
            StartApproach(mTurnTarget);
            break;
        case ACTION_MODE_KEEP_DISTANCE:
            StartKeepDistance(mTarget);
            break;
        case ACTION_MODE_ESCAPE:
            StartEscape(mTarget);
            break;
        }
        BattleTask::HateStruct* hate = BattleTask::instance_->GetHateStruct(this);
        for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
            hate->mHateRate[i] = 1.0f;
        }
    } else if (5.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 16.0f) {
        mTurnProgress += 2;
        float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
        mRotation.y = atn::NormalizeAngle(mTurnStartRotation + mTurnProgress * angle / 12.0f);
    }
}

void Em308InvertCrab::UpdateApproach() {
    atn::Vector3 rotation;
    atn::Vector3 diff = mTarget->GetPosition() - mPosition;
    float distance = diff.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(diff);
    float range = 30.0f;
    if (mTackleSkill != 0) {
        range = mTackleSkill->mEffect.mRange;
    }
    if (mDamagedCount >= mEscapeCount && mBasePoints.size() != 0) {
        StartEscape(mTarget);
    }
    if (distance < range) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_KEEP_DISTANCE)) {
            StartKeepDistance(mTarget);
        }
    } else if (distance > mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else {
        if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
            mCtrlMode = CONTROL_MODE_ACTION;
            MoveToChara(mTarget, -1.0f, mMoveOption);
        }
        UpdateMove();
    }
}

void Em308InvertCrab::UpdateKeepDistance() {
    float distance;
    float speed = 1.0f;
    atn::Vector3 rotation;
    atn::Vector3 diff = mTarget->GetPosition() - mPosition;
    distance = diff.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(diff);
    if (mDamagedCount >= mEscapeCount && mBasePoints.size() != 0) {
        StartEscape(mTarget);
        return;
    }
    if (distance > mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else if (distance > 0.8f * mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_APPROACH)) {
            StartApproach(mTarget);
        }
    } else if (mTackleTimer < 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_TACKLE)) {
            StartTackle(mTarget);
        }
    } else {
        float range = 30.0f;
        if (mTackleSkill != 0) {
            range = mTackleSkill->mEffect.mRange;
        }
        if (distance >= 0.8f * range && distance <= 1.2f * range) {
            mActionState = 1;
        } else if (distance < 0.8f * range) {
            mActionState = 0;
        } else if (distance > 1.2f * range) {
            mActionState = 2;
        }
        if (mActionState == 0) {
            distance = range * (1.0f - distance / range);
            rotation = distance <= 0.0f ? mRotation : atn::GetRotationFromDirection(diff.GetNormalize());
            rotation.y -= (float)M_PI;
        } else if (mActionState == 1) {
            distance = 0.0f;
        } else if (mActionState == 2) {
            distance *= distance / range;
        }
        mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
        MoveWithoutTurn(distance, rotation, mMoveSpeed * speed);
        mTackleTimer--;
    }
}

void Em308InvertCrab::UpdateEscape() {
    atn::Vector3 rotation;
    atn::Vector3 diff = mEscapePosition - mPosition;
    float distance = diff.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(diff);
    if (distance < 20.0f) {
        SetControlMode(CONTROL_MODE_ACTION);
        mDamagedCount = 0;
        if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else {
        if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
            mCtrlMode = CONTROL_MODE_ACTION;
            MoveToWarpPoint(mEscapePoint->mId, mMoveOption);
        }
        UpdateMove();
        if (mDebugDisp != 0) {
            atn::DrawHelper::instance_->DrawLineSphere(mEscapePosition, 20.0f, 100000.0f, 0xFFFF0000);
        }
    }
}

void Em308InvertCrab::UpdateFall() {
    bool isHit = false;
    atn::Vector3 velocity = mVelocity;
    atn::ColliResult entry;
    velocity.y += -98.1f / (float)(Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    atn::Sphere shape = GetColliSphere(mPosition);
    atn::Vector3 next = mPosition + velocity;
    if (next.y <= shape.mRadius) {
        isHit = true;
        entry.mPosition = atn::Vector3(next.x, next.y, next.z);
        entry.mPosition.y = shape.mRadius;
    }
    if (isHit) {
        mPosition = entry.mPosition;
        mPosition.y += shape.mRadius;
        ChangeActionMode(ACTION_MODE_FALL_END);
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 0, 0, 0.1f, 1);
        atn::SE::Play("SE_EM308_005", mPosition, 1.0f, 0, -1);
    } else {
        mPosition += velocity;
        mVelocity = velocity;
    }
}

void Em308InvertCrab::UpdateFinished() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 29) {
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mUc001Efp, &mModel, 1.0f);
                StopModelEfp(1);
                AddDefeatExp();
            }
        } else {
            mDeadDone = 1;
            Deactivate();
        }
    } else {
        mDeadTime = 30;
    }
}

void Em308InvertCrab::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 29) {
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mUc001Efp, &mModel, 1.0f);
                StopModelEfp(1);
                AddDefeatExp();
            }
        } else {
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else if (mWasDown == 0) {
        StartRecover();
    } else {
        mDeadTime = 30;
    }
}

void Em308InvertCrab::StartTackle(CharaTask* target) {
    if ((mEnableActions & ENABLE_NORMAL_ATTACK) != ENABLE_NORMAL_ATTACK) {
        if (!StartTurn(target, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
        return;
    }
    if (!StartTurn(target, ACTION_MODE_TACKLE)) {
        ChangeActionMode(ACTION_MODE_TACKLE);
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mHitId = BattleTask::instance_->GetHitId();
        atn::Vector3 position = target->GetPosition();
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em308InvertCrab::StartNeedle(CharaTask* target) {
    if ((mEnableActions & ENABLE_NEEDLE) != ENABLE_NEEDLE) {
        if (!StartTurn(target, ACTION_MODE_WAIT)) {
            StartWait();
        }
        return;
    }
    if (!StartTurn(target, ACTION_MODE_NEEDLE)) {
        mActionMode = ACTION_MODE_NEEDLE;
        SetControlMode(CONTROL_MODE_ACTION);
        ResetAction();
        atn::Vector3 position = target->GetPosition();
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mNeedleChargeFrame = 0;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
    }
}

bool Em308InvertCrab::StartTurn(CharaTask* target, int nextMode) {
    if (mActionMode == ACTION_MODE_TURN) {
        return false;
    }
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = atn::GetRotationFromDirection(target->GetPosition() - mPosition).y;
    float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
    if (-(float)M_PI / 8.0f < angle && angle < (float)M_PI / 8.0f) {
        return false;
    }
    mTurnProgress = 0;
    mAfterTurnAction = nextMode;
    mTurnTarget = target;
    BattleTask::HateStruct* hate = BattleTask::instance_->GetHateStruct(this);
    if (hate != 0) {
        int index = hate->GetCharaIndex(target);
        for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
            if (i != index) {
                hate->mHateRate[i] = 0.0f;
            }
        }
    }
    ChangeActionMode(ACTION_MODE_TURN);
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
    return true;
}

void Em308InvertCrab::StartDeath() {
    atn::EffectManager::instance_->GroupClear(this, 0, 0);
    mNeedleChargeSound.Stop(0, 0);
    ResetAction();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    const atn::ModelBase* model = player->GetMainArms()->GetModelBase();
    const atn::Matrix3x4* node = model->GetNodeMatrix("hit_top");
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    if (node != 0) {
        position = model->GetNodeMatrix("hit_top")->GetTranslation();
        position.y += 6.0f;
    } else {
        position = mPosition;
        position.y -= 5.0f;
    }
    atn::eff::nbEffGroup(this, 0);
    atn::EffectManager::instance_->PlayEx(&mSp00801Eff, &position, &player->mRotation, 1.0f);
    mPushVelocity = atn::constant::VEC3_ZERO;
}

void Em308InvertCrab::StartEscape(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_ESCAPE)) {
        ChangeActionMode(ACTION_MODE_ESCAPE);
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
        mLastActionTarget = mTarget;
        mEscapePoint = 0;
        int id = -1;
        float maxDistance = 0.0f;
        for (unsigned int i = 0; i < mBasePoints.size(); i++) {
            float distance = (mBasePoints[i]->mPosition - mPosition).GetLengthXZ();
            atn::Vector3 direction = mBasePoints[i]->mPosition - mPosition;
            float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction.GetNormalize()).y - mRotation.y);
            if (angle > (float)M_PI / 2.0f || angle < -(float)M_PI / 2.0f) {
                distance *= 2.0f;
            }
            if (distance > maxDistance) {
                maxDistance = distance;
                id = mBasePoints[i]->mId;
                mEscapePosition = mBasePoints[i]->mPosition;
                mEscapePoint = mBasePoints[i];
            }
        }
        if (mEscapePoint != 0) {
            MoveToWarpPoint(id, mMoveOption);
        } else {
            StartWait();
        }
    }
}

