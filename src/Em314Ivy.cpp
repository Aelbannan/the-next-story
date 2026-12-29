#include "Em314Ivy.h"

#include <float.h>
#include <macros.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "Inventory.h"
#include "PlayerManager.h"
#include "Random.h"
#include "atn/Color.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlCaught.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// Action after it was hit: it hides at once if it holds nobody that has to be thrown away.
inline int Em314Ivy::GetReleaseMode() const {
    if (mCaughtChara == 0 || (mCaughtChara->IsLiving() && mRandomPosition)) {
        return ACTION_MODE_HIDE;
    }
    return ACTION_MODE_RELEASE;
}

inline void Em314Ivy::UpdateColliCapsule(const char* nodeName) {
    atn::Vector3 position = mPosition;
    const atn::Matrix3x4* reference = mModel.GetNodeMatrix(nodeName);
    if (reference != 0) {
        position = reference->GetTranslation();
    }
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = position + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
}

atn::SoundHandle PlaySe(int no, const atn::Vector3& position) {  // 0x80310314, name descriptive
    static const char* const names[] = {"SE_EM314_004"};
    return atn::SE::Play(names[no], position, 1.0f, 0, -1);
}

Em314Ivy::Em314Ivy(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point),
      mSetPointRotation(0.0f, point->mRotationY, 0.0f),
      mTargetSquareDistance(1e16f),
      mCaughtChara(0),
      mSkillId(0),
      mHideWaitFrame(0),
      mReleaseWaitFrame(0),
      mHoldDamageInterval(0),
      mReleaseForce(0.0f),
      mAppearDistance(0.0f),
      mHideDistance(0.0f),
      mCatchDistance(0.0f),
      mActionWaitFrame(0),
      mRandomPosition(1),
      mIsHit(0),
      mResetInBattle(0),
      mStrong(0),
      mDebugDisp(0) {
    char name[0x100];
    char path[0x100];
    // Both texts end with two zeros in the pool, here and in the same constructor of the other special enemies.
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_em314_00_00.csv\0");
    }
    mDbFile.LoadRequest(path);
}

Em314Ivy::~Em314Ivy() {}

bool Em314Ivy::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mDbFile.IsLoading()) {
        return false;
    }
    ReadParameter(mDbFile.GetBuffer(), mDbFile.GetSize());
    if (mGimmick != 0) {
        mGimmick->SetTaskPause(0);
        mGimmick->FreezeTask();
    }
    ReadParameter(mDbFile.GetBuffer(), mDbFile.GetSize());
    StartIdle();

    // Collects the points of the scene that are connected with the nearest one, then the neighbours of those.
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene != 0) {
        int no = scene->FindMovePoint(mPosition, 0, 0, mAIData.mPointMove.mMovePointType, -1.0f, 1);
        if (no > 0) {
            int count = scene->mMovePointNum;
            mAppearPoints.push_back(&scene->mMovePointList[no - 1]);
            for (int i = 1; i <= count; i++) {
                if (mAppearPoints.full()) {
                    break;
                }
                if (i == scene->mPointConnectList[no - 1].GetNextNo(i - 1)) {
                    mAppearPoints.push_back(&scene->mMovePointList[i - 1]);
                }
            }
            atn::static_vector<const gs::MovePoint*, 32> neighbors;
            for (unsigned int i = 0; i < mAppearPoints.size(); i++) {
                const gs::MovePoint* from = mAppearPoints[i];
                // BUG: leaves out the last point; the loop above goes up to count.
                for (int j = 1; j < count; j++) {
                    if (neighbors.full()) {
                        break;
                    }
                    const gs::MovePoint* point = &scene->mMovePointList[j - 1];
                    int found = 0;
                    for (unsigned int k = 0; k < mAppearPoints.size(); k++) {
                        if (mAppearPoints[k] == point) {
                            found = 1;
                            break;
                        }
                    }
                    if (!found && j == scene->mPointConnectList[from->mNumber - 1].GetNextNo(j - 1)) {
                        neighbors.push_back(point);
                    }
                }
            }
            for (unsigned int i = 0; i < neighbors.size(); i++) {
                if (mAppearPoints.full()) {
                    break;
                }
                mAppearPoints.push_back(neighbors[i]);
            }
        }
    }
    mTargetMode = TARGET_MODE_NONE;
    mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO |
                                CharaStatus::COND_CHARM;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
    mShowHateLine = 0;
    StartIdle();
    StoreDamageSpheres();
    return true;
}

void Em314Ivy::ReadParameter(const char* data, unsigned int size) {
    atn::Csv csv(data, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "SkillId") == 0) {
            mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "HideWaitFrame") == 0) {
            mHideWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "ReleaseWaitFrame") == 0) {
            mReleaseWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "HoldDamageInterval") == 0) {
            mHoldDamageInterval = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "ReleaseForce") == 0) {
            mReleaseForce = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "AppearDistance") == 0) {
            mAppearDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "HideDistance") == 0) {
            mHideDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "CatchDistance") == 0) {
            mCatchDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "RandomPosition") == 0) {
            mRandomPosition = atoi(csv.GetNextCell()) == 1;
        } else if (strcmp(cell, "Strong") == 0) {
            mStrong = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "CatchNotifyFlag") == 0) {
            ReadEventFlag(mCatchNotifyFlag, csv);
        }
    } while (csv.NextLine());
}

void Em314Ivy::Execute() {
    FindTargetPlayer();
    UpdateActionMode();
    UpdateStatus();
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
    UpdateColliCapsule("reference");
}

void Em314Ivy::Draw() {
    DrawRegister();
    if (mDebugDisp) {
        for (unsigned int i = 0; i < mAppearPoints.size(); i++) {
            const gs::MovePoint* point = mAppearPoints[i];
            atn::DrawHelper::instance_->DrawCylinder(point->mPosition.x, point->mPosition.y, point->mPosition.z, 0.0f,
                                                     point->mRadius, 5.0f, 16, i == 0 ? 0xFFFFAA00 : 0xFFFFFF00);
        }
    }
}

int Em314Ivy::PreDamaged(AttackInfo& info) {
    if (mActionMode == ACTION_MODE_APPEAR || mActionMode == ACTION_MODE_HIDE || mActionMode == ACTION_MODE_HIDDEN) {
        return false;
    }
    if ((info.mSkill->mFlags & db::Skill::FLAG_IGNORE_GUARD) != db::Skill::FLAG_IGNORE_GUARD &&
        info.mKind == AttackInfo::KIND_BULLET) {
        return false;
    }
    info.mForce *= 0.0f;
    return true;
}

void Em314Ivy::DamagedSub(AttackInfo& info) {
    if (mStrong == 0 || (mCaughtChara != 0 && !mCaughtChara->IsPlayer()) || info.mResult.mDefeated ||
        IsDead()) {
        if (mActionMode == ACTION_MODE_CATCH || mActionMode == ACTION_MODE_RELEASE) {
            mIsHit = 1;
        } else {
            SetActionMode(GetReleaseMode());
            mIsHit = 1;
        }
    }
    if (IsDead()) {
        mStatus.ResetHpMp();
        mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
    }
}

// While it hides nothing can hit it.
void Em314Ivy::StoreDamageSpheres() {
    if (!mDamageSpheres.empty()) {
        mHiddenDamageSpheres.clear();
        for (unsigned int i = 0; i < mDamageSpheres.size(); i++) {
            mHiddenDamageSpheres.push_back(mDamageSpheres[i]);
        }
        mDamageSpheres.clear();
    }
}

void Em314Ivy::RestoreDamageSpheres() {
    if (!mHiddenDamageSpheres.empty()) {
        mDamageSpheres.clear();
        for (unsigned int i = 0; i < mHiddenDamageSpheres.size(); i++) {
            mDamageSpheres.push_back(mHiddenDamageSpheres[i]);
        }
        mHiddenDamageSpheres.clear();
    }
}

void Em314Ivy::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_HIDDEN);
}

void Em314Ivy::SetActionMode(int mode) {
    mAction.Clear();
    mActionMode = mode;
    switch (mode) {
    case ACTION_MODE_IDLE:
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_APPEAR:
        SetVisible(1);
        mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        PlayModelEfp();
        PlayMotion(MOTION_ID::CH_APA01, 1.0f, 1.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_HIDE:
        ClearConditionEffect();
        PlayMotion(MOTION_ID::CH_APA01, -1.0f, 0.0f, 0, 0);
        mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
        if (mCaughtChara != 0) {
            if (mCaughtChara->IsLiving()) {
                mCaughtChara->StartRelease(-1);
                mCaughtChara = 0;
            } else {
                ThrowCaughtChara();
            }
        }
        if (!CanFight() && IsUntargetable()) {
            mAIData.mBattleMode = 0;
        }
        StoreDamageSpheres();
        mIsHit = 0;
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_WAIT:
        mAction.mEnableControlMotion = 1;
        mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WAIT], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0) * RANDOM_RATE());
        mModel.UpdateMotion(1);
        break;
    case ACTION_MODE_HIDDEN: {
        ClearBufferedSkills();
        if (mAppearPoints.size() != 0 && mRandomPosition) {
            const GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
            if (scene != 0) {
                mPosition = scene->GetRandomMovePosition(mAppearPoints[rand() % mAppearPoints.size()]->mNumber);
            }
        }
        mAction.mEnableControlMotion = 1;
        break;
    }
    case ACTION_MODE_CATCH:
        PlayMotion(MOTION_ID::CH_SK01A, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_HOLD:
        PlayMotion(MOTION_ID::CH_SK01B, 1.0f, 0.0f, 1, 1);
        if (mCaughtChara != 0) {
            mCaughtChara->GetModel()->SetMotion(0, MOTION_ID::CH_DMA06B02, 0.0f, 1, 0, 0.1f, 1);
            chr::ControlCaught* control = static_cast<chr::ControlCaught*>(mCaughtChara->mControl.get());
            if (control != 0 && (mStrong == 0 || !mCaughtChara->IsPlayer())) {
                control->mLeverEnabled = true;
                control->mReleaseEnabled = mRandomPosition == 1;
            }
        }
        mAction.mEnableControlMotion = 0;
        break;
    case ACTION_MODE_RELEASE:
        PlayMotion(MOTION_ID::CH_SK01C, 1.0f, 0.0f, 0, 1);
        mAction.mEnableControlMotion = 0;
        break;
    }
}

void Em314Ivy::UpdateActionMode() {
    mAction.mTimer++;
    if (GameTask::instance_ != 0 && !GameTask::instance_->IsBattle() &&
        (mActionMode == ACTION_MODE_HIDE || mActionMode == ACTION_MODE_HIDDEN) &&
        (mPointFlags & gs::NpcSetPoint::FLAG_SUMMONED) == gs::NpcSetPoint::FLAG_SUMMONED) {
        mResetInBattle = 1;
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ENEMY_CIRCLE) == SKILL_EFFECT_ENEMY_CIRCLE && !IsUntargetable()) {
        mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
        if (mActionMode == ACTION_MODE_CATCH || mActionMode == ACTION_MODE_RELEASE) {
            mIsHit = 1;
        } else {
            SetActionMode(GetReleaseMode());
            mIsHit = 1;
        }
    }
    switch (mActionMode) {
    case ACTION_MODE_IDLE:
        UpdateAction();
        break;
    case ACTION_MODE_APPEAR:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_WAIT);
            RestoreDamageSpheres();
        }
        UpdateAction();
        break;
    case ACTION_MODE_HIDE:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_HIDDEN);
            mActionWaitFrame = mHideWaitFrame;
        }
        UpdateAction();
        break;
    case ACTION_MODE_WAIT:
        if (mAction.mIsEnd) {
            SetActionMode(mAction.mNextMode);
        }
        UpdateAction();
        break;
    case ACTION_MODE_HIDDEN:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_APPEAR);
            mActionWaitFrame = 0;
        }
        UpdateAction();
        break;
    case ACTION_MODE_CATCH:
        if (mAction.mIsEnd) {
            SetActionMode(mAction.mNextMode);
            if (mAction.mNextMode == ACTION_MODE_WAIT) {
                mActionWaitFrame = 0;
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_HOLD:
        if (mAction.mIsEnd) {
            SetActionMode(mAction.mNextMode);
            mIsHit = 0;
        }
        UpdateAction();
        break;
    case ACTION_MODE_RELEASE:
        if (mAction.mIsEnd) {
            if (mStrong == 0) {
                SetActionMode(ACTION_MODE_WAIT);
                mActionWaitFrame = mReleaseWaitFrame;
            } else {
                mStatus.SetDead();
                SetActionMode(ACTION_MODE_HIDE);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_DEAD:
        UpdateDead();
        break;
    default:
        SetActionMode(ACTION_MODE_IDLE);
        break;
    }
}

void Em314Ivy::UpdateAction() {
    float distance = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation = mRotation;
    float motionSpeed = MAX(mStatus.GetMotionSpeedRate(), 0.5f);
    int enable = 0;
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
        case ACTION_MODE_APPEAR:
            mModel.SetMotionSpeed(0, motionSpeed);
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            break;
        case ACTION_MODE_HIDE:
            mModel.SetMotionSpeed(0, -motionSpeed);
            if (mModel.GetMotionFrame(0) <= 0.0f) {
                mAction.mIsEnd = 1;
            }
            break;
        case ACTION_MODE_WAIT:
            mModel.SetMotionSpeed(0, motionSpeed);
            if (!CanFight() || mIsHit || mTargetSquareDistance > mHideDistance * mHideDistance) {
                mAction.mIsEnd = 1;
                mAction.mNextMode = ACTION_MODE_HIDE;
            } else if (mAction.mTimer > mActionWaitFrame && mTargetSquareDistance < mCatchDistance * mCatchDistance) {
                mAction.mIsEnd = 1;
                mAction.mNextMode = ACTION_MODE_CATCH;
                mActionWaitFrame = 0;
            }
            break;
        case ACTION_MODE_HIDDEN:
            SetVisible(0);
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            if (mModelEfpPlaying) {
                StopModelEfp(1);
            }
            if (CanFight() && mAction.mTimer > mActionWaitFrame &&
                mTargetSquareDistance < mAppearDistance * mAppearDistance) {
                mAction.mIsEnd = 1;
                mActionWaitFrame = 0;
            }
            if (mAIData.mBattleMode && IsUntargetable() && mResetInBattle && GameTask::instance_ != 0 &&
                GameTask::instance_->IsBattle()) {
                mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
                mIsHit = 0;
                mResetInBattle = 0;
            }
            return;
        case ACTION_MODE_CATCH: {
            mModel.SetMotionSpeed(0, motionSpeed);
            if (mStrong && mCaughtChara != 0 && mCaughtChara->IsPlayer() && GameTask::instance_ != 0) {
                GameTask::instance_->mBattleViewButtonTime = 2;
            }
            float frame = mModel.GetMotionFrame(0);
            if (mCaughtChara == 0 && 22.0f <= frame && frame <= 30.0f) {
                if (mAIData.mTarget != 0) {
                    mTargetSquareDistance = (mAIData.mTarget->GetPosition() - mPosition).GetSquareLength();
                }
                if (mTargetSquareDistance < mCatchDistance * mCatchDistance) {
                    CatchChara(mAIData.mTarget);
                }
            }
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
                if (mCaughtChara != 0) {
                    mAction.mNextMode = ACTION_MODE_HOLD;
                } else {
                    mAction.mNextMode = ACTION_MODE_WAIT;
                }
            }
            if (mCaughtChara == 0 && mAIData.mTarget != 0) {
                atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
                if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                rotation = atn::GetRotationFromDirection(direction);
            } else {
                rotation = mSetPointRotation;
            }
            break;
        }
        case ACTION_MODE_HOLD: {
            mModel.SetMotionSpeed(0, motionSpeed);
            if (mStrong && mCaughtChara != 0 && mCaughtChara->IsPlayer() && GameTask::instance_ != 0) {
                GameTask::instance_->mBattleViewButtonTime = 2;
            }
            if (mAction.mTimer > (int)(mHoldDamageInterval / mStatus.GetMotionSpeedRate())) {
                mAction.mTimer = 0;
                BattleTask* battle = BattleTask::instance_;
                if (battle != 0 && mSkillId > 0) {
                    battle->ApplySkillHit(0, mCaughtChara, db::GetSkill(mSkillId), battle->GetHitId(), 0, 30);
                    if (mCaughtChara != 0 && GameVoice::instance_ != 0 && rand() % 2 == 0) {
                        GameVoice::instance_->PlayBattleVoice(mCaughtChara, db::VoiceTable::VOICE_PAIN, 0, 1.0f, 10.0f);
                    }
                    if (mCaughtChara != 0 && mCaughtChara->IsPlayer() && mStrong &&
                        Inventory::instance_ != 0) {
                        Inventory::instance_->SubMoney(10);
                        BattleTask::Order()->PlayExplodeEfp(9005, 0, 0, 0, mCaughtChara->GetCapsuleCenter(),
                                                            atn::constant::VEC3_ZERO, 1.0f,
                                                            atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_LOST_MONEY, 0, 10, 0);
                    }
                }
            }
            int rest = 9999;
            if (mCaughtChara != 0) {
                chr::ControlCaught* control = static_cast<chr::ControlCaught*>(mCaughtChara->mControl.get());
                if (control != 0) {
                    rest = control->mRestSwingCount;
                }
            }
            if (mCaughtChara == 0 || !mCaughtChara->IsLiving() || mCaughtChara->IsUntargetable() ||
                mCaughtChara->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
                mCaughtChara->GetCtrlModeSub() != CTRL_SUB_CAUGHT || !CanFight() || mIsHit || rest <= 0) {
                mAction.mIsEnd = 1;
                mAction.mNextMode = GetReleaseMode();
            }
            rotation = mSetPointRotation;
            break;
        }
        case ACTION_MODE_RELEASE:
            mModel.SetMotionSpeed(0, motionSpeed);
            if (mCaughtChara != 0 && mModel.GetMotionFrame(0) >= 23.0f) {
                ThrowCaughtChara();
            }
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            rotation = mSetPointRotation;
            break;
        }
    } else {
        UpdateAutoMove();
        return;
    }
    if (enable && mLookTarget != 0) {
        MoveLockOn(distance, rotation, mMoveSpeed * speed);
    } else {
        MoveWithTurn(distance, rotation, mMoveSpeed * speed, 0);
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_EVENT && mCaughtChara != 0) {
        if (mCaughtChara->mAttachMatrix == mCatchPointMatrix) {
            mCaughtChara->mAttachMatrix = 0;
        }
        mCaughtChara = 0;
        if (mActionMode == ACTION_MODE_CATCH && mModel.GetMotionFrame(0) <= 30.0f) {
            mModel.SetMotionFrame(0, 31.0f);
        }
    }
}

void Em314Ivy::FindTargetPlayer() {
    if (mActionMode != ACTION_MODE_WAIT && mActionMode != ACTION_MODE_HIDDEN) {
        return;
    }
    mAIData.mTarget = 0;
    mTargetSquareDistance = 1e16f;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->IsLiving() || player->IsUntargetable()) {
            continue;
        }
        if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM) {
            switch (player->GetCtrlModeSub()) {
            case CTRL_SUB_CAUGHT:
            case 0x12:
            case CTRL_SUB_RELEASE:
            case CTRL_SUB_STONE:
            case CTRL_SUB_PARALYZED:
            case CTRL_SUB_DRAGGING_START:
            case CTRL_SUB_DRAGGED_START:
            case CTRL_SUB_DRAGGED:
            case CTRL_SUB_SLEEP:
            case CTRL_SUB_MAT_HOLD:
            case CTRL_SUB_THREAD_CATCH:
            case CTRL_SUB_THREAD_CATCH_2:
            case CTRL_SUB_THREAD_DEAD:
                continue;
            }
        }
        float squareDistance = (player->GetPosition() - mPosition).GetSquareLength();
        if (squareDistance < mTargetSquareDistance) {
            mAIData.mTarget = player;
            mTargetSquareDistance = squareDistance;
        }
        if (player->mProvoking) {
            mAIData.mTarget = player;
            mTargetSquareDistance = squareDistance;
            break;
        }
    }
}

bool Em314Ivy::CanFight() {
    return mAIData.mBattleMode != 0 && IsLiving() && !IsUntargetable();
}

void Em314Ivy::CatchChara(CharaTask* chara) {
    mCaughtChara = chara;
    if (mCaughtChara == 0) {
        return;
    }
    mCatchPointMatrix = mModel.GetNodeMatrix("catch_point");
    if (mCatchPointMatrix != 0) {
        mCaughtChara->StartCaught(mCatchPointMatrix, 25, MOTION_ID::CH_DMA06B02, -1);
        chr::ControlCaught* control = static_cast<chr::ControlCaught*>(mCaughtChara->mControl.get());
        if (control != 0) {
            control->mLeverEnabled = false;
            control->mReleaseEnabled = false;
            if (mStrong) {
                control->mShowLever = false;
            }
        }
    }
    if (GameTask::instance_ != 0 && !mCaughtChara->IsEnemy()) {
        SetEventFlag(mCatchNotifyFlag, mCaughtChara->IsPlayer() ? -1 : mCaughtChara->GetScriptId());
    }
    PlaySe(0, mCaughtChara->GetPosition());
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mCaughtChara, db::VoiceTable::VOICE_PAIN, 0, 1.0f, 10.0f);
    }
}

void Em314Ivy::ThrowCaughtChara() {
    if (mCaughtChara == 0) {
        return;
    }
    if (mCaughtChara->IsPlayer() && mStrong && BattleTask::instance_ != 0 && Inventory::instance_ != 0) {
        int amount = Inventory::instance_->mMoney / 3;
        Inventory::instance_->SubMoney(amount);
        for (int i = 0; i < 5; i++) {
            BattleTask::Order()->PlayExplodeEfp(9005, 0, 0, 0, mCaughtChara->GetCapsuleCenter(),
                                                atn::constant::VEC3_ZERO, 1.0f, atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
        }
        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_LOST_MONEY, 0, amount, 0);
    }
    atn::Vector3 force = GetDirection();
    force *= mReleaseForce;
    force.y += 0.25f * mReleaseForce;
    int motionNo = -1;
    if (mCaughtChara->GetModel()->GetMotion(MOTION_ID::CH_DMA03A02)) {
        motionNo = MOTION_ID::CH_DMA03A02;
    }
    mCaughtChara->StartKnockdown(force, motionNo, 0);
    mCaughtChara->mAttachMatrix = 0;
    mCaughtChara = 0;
}

void Em314Ivy::SetMindows(atn::MindowsFolder* folder) {
    char name[0x100];
    sprintf(name, "Em314 Ivy[%d]\0", mScriptID);
    folder = mMindowsFolder.CreateFolder(folder, name);
    AddTransformMindows(folder);
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
}
