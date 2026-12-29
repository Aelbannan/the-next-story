#include "ChaserGuard.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ChaseManager.h"
#include "Config.h"
#include "EnemyManager.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameMessage.h"
#include "GameUI.h"
#include "MiniMapTask.h"
#include "PlayerManager.h"
#include "SpecialEnemyBase.h"
#include "TownTask.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "gs/NpcSetPoint.h"

static const char* sStateNames[] = {"START", "CHASE", "DETECT", "CAUGHT", "LOST", "SEARCH", "CLEAR"};

// Inferred: inlined in ChaserGuard::UpdateCaught, whose registers ask for a function. The name is descriptive.
static inline bool IsCaught(const CharaTask* chara) {
    return chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHASE_CAUGHT ||
           chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHASE_HELD;
}

// Vector from a position to the player of the chase. Always inlined, the name is descriptive.
static inline atn::Vector3 GetTargetDirection(const atn::Vector3& position) {
    return ChaseManager::sInstance->GetTargetPlayer(position)->GetPosition() - position;
}

inline bool ChaserGuard::IsHearing() const {
    PlayerTask* player = ChaseManager::sInstance->GetTargetPlayer(mPosition);
    if (player == 0) {
        return false;
    }
    float squareLength = (player->GetPosition() - mPosition).GetSquareLength();
    bool walking = player->mInertia <= 0.6f;
    float distance = Config::instance_->mChase.mHearRun;
    if (walking) {
        distance = Config::instance_->mChase.mHearWalk;
    }
    return squareLength < distance * distance;
}

inline void ChaserGuard::TurnHead() {
    const Config::ChaseConfig& chase = Config::Order()->GetChase();
    atn::Vector3 offset(0.0f, mHeadTurnSide * chase.mScanRate, 0.0f);
    atn::Vector3 target = mSightControl.mRotation + offset;
    mSightControl.SetTargetRotation(target, 0.3f);
    if (fabsf(target.y) > mSightControl.mMaxAngle.y) {
        mHeadTurnSide *= -1.0f;
    }
}

ChaserGuard::ChaserGuard(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mState(STATE_START),
      mTarget(0),
      mLastSeenPosition(0.0f, 0.0f, 0.0f),
      mSeeFrame(0),
      mLoseFrame(0),
      mSlowTime(0),
      mPointIndex(0),
      mIsReturning(0),
      mHeadTurnSide(1.0f),
      mIsSeeing(0),
      mChaseFrame(0),
      mGatherPosition(0.0f, 0.0f, 0.0f) {
    atn::Csv csv(point->mUserData, strlen(point->mUserData));
    for (const char* cell = csv.GetNextCell(); cell != 0 && strcmp("", cell) != 0; cell = csv.GetNextCell()) {
        mPoints.push_back(GameTask::instance_->mScene->GetMovePointNo(atn::atoi(cell)));
    }
    mStartPosition = point->mPosition;
    mStartRotation = point->mRotationY;
    mSightEnabled = 0;
    mTargetMode = TARGET_MODE_NONE;
}

ChaserGuard::~ChaserGuard() {
    if (TownTask::instance_ != 0) {
        TownTask::instance_->mMiniMap->RemoveCharaIcon(this);
    }
}

void ChaserGuard::Execute() {
    if (ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED &&
        PlayerManager::instance_->GetCharaTop() != 0 && !PlayerManager::instance_->GetCharaTop()->IsDead()) {
        if (mCtrlMode == CONTROL_MODE_PROGRAM) {
            ControlAction();
            Update();
        } else if (ChaseManager::sInstance->GetState() != ChaseManager::STATE_PAUSED) {
            UpdateState();
            Update();
        }
    }
}

void ChaserGuard::Draw() {
    DrawRegister();
}

void ChaserGuard::UpdateState() {
    mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
    mAIData.mPick.mShownState = PickData::STATE_NONE;
    if (ChaseManager::sInstance->GetState() == ChaseManager::STATE_STOPPED && mState != STATE_CAUGHT &&
        mState != STATE_SEARCH) {
        SetState(STATE_SEARCH);
        return;
    }
    if (ChaseManager::sInstance->GetState() == ChaseManager::STATE_STOPPED) {
        mSeeFrame = 0;
    }
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    switch (mState) {
    case STATE_START:
        SetState(STATE_SEARCH);
        break;
    case STATE_SEARCH:
        UpdateSearch();
        break;
    case STATE_DETECT:
        mAIData.mPick.mShownState = PickData::STATE_FOUND;
        CheckPlayer();
        mLoseFrame = 0;
        if (++mSeeFrame > Config::instance_->mChase.mChaseDelay) {
            ResetControl(0, 0, 0);
            SetState(STATE_CHASE);
        }
        break;
    case STATE_CHASE:
        UpdateChase();
        break;
    case STATE_CAUGHT:
        UpdateCaught();
        break;
    case STATE_LOST:
        UpdateLost();
        break;
    }
    if (mState != STATE_CHASE) {
        mIsSeeing = 0;
    }

    float distance = Config::instance_->mChase.mVisSearchDistance;
    if (Config::instance_->mChase.mDrawDebugInfo == 0) {
        return;
    }
    wchar_t text[0x100];
    atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);
    switch (mState) {
    case STATE_CHASE:
    case STATE_DETECT:
        distance = Config::instance_->mChase.mVisChaseDistance;
        color = atn::Color(1.0f, 1.0f, 0.0f, 1.0f);
        atn::DrawHelper::instance_->DrawLine(mPosition + atn::Vector3(0.0f, 5.0f, 0.0f),
                                             mLastSeenPosition + atn::Vector3(0.0f, 5.0f, 0.0f), 0.0f,
                                             atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb());
        atn::DrawHelper::instance_->DrawCylinder(mPosition.x, mPosition.y, mPosition.z, 0.0f,
                                                 Config::instance_->mChase.mCatchDistance, 10.0f, 12, color.ToArgb());
        break;
    case STATE_CAUGHT:
        color = atn::Color(1.0f, 0.0f, 0.0f, 1.0f);
        atn::DrawHelper::instance_->DrawCylinder(mPosition.x, mPosition.y, mPosition.z, 0.0f,
                                                 Config::instance_->mChase.mCatchDistance, 10.0f, 12, color.ToArgb());
        break;
    case STATE_LOST:
        color = atn::Color(0.0f, 0.0f, 1.0f, 1.0f);
        atn::DrawHelper::instance_->DrawLine(mPosition + atn::Vector3(0.0f, 5.0f, 0.0f),
                                             mLastSeenPosition + atn::Vector3(0.0f, 5.0f, 0.0f), 0.0f,
                                             atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb());
        atn::DrawHelper::instance_->DrawLine(
            mPosition + atn::Vector3(0.0f, 5.0f, 0.0f),
            GameTask::instance_->GetCurrentScene()->GetMovePointByNo(mAIData.mPointMove.mDest)->mPosition +
                atn::Vector3(0.0f, 5.0f, 0.0f),
            0.0f, atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb());
        atn::DrawHelper::instance_->DrawCylinder(mPosition.x, mPosition.y, mPosition.z, 0.0f,
                                                 Config::instance_->mChase.mHearWalk, 10.0f, 12,
                                                 atn::Color(0.5f, 0.5f, 0.0f, 1.0f).ToArgb());
        atn::DrawHelper::instance_->DrawCylinder(mPosition.x, mPosition.y, mPosition.z, 0.0f,
                                                 Config::instance_->mChase.mHearRun, 10.0f, 12,
                                                 atn::Color(0.1f, 0.1f, 0.0f, 1.0f).ToArgb());
        break;
    case STATE_SEARCH:
        color = atn::Color(0.0f, 1.0f, 0.0f, 1.0f);
        atn::DrawHelper::instance_->DrawCylinder(
            mPosition.x, mPosition.y, mPosition.z, 0.0f, Config::instance_->mChase.mHearWalk, 10.0f, 12,
            (IsHearing() ? atn::Color(1.0f, 0.5f, 0.0f, 1.0f) : atn::Color(0.5f, 0.5f, 0.0f, 1.0f)).ToArgb());
        atn::DrawHelper::instance_->DrawCylinder(
            mPosition.x, mPosition.y, mPosition.z, 0.0f, Config::instance_->mChase.mHearRun, 10.0f, 12,
            (IsHearing() ? atn::Color(1.0f, 0.5f, 0.0f, 1.0f) : atn::Color(0.1f, 0.1f, 0.0f, 1.0f)).ToArgb());
        break;
    }
    float direction = mRotation.y;
    float sight = direction + mSightControl.mRotation.y;
    atn::DrawHelper::instance_->DrawFan(mPosition.x, 15.0f + mPosition.y, mPosition.z, sight, 0.0f, distance,
                                        Config::instance_->mChase.mVisAngle, 12, color.ToArgb());
    atn::Vector3 screen =
        atn::RenderManager::instance_->GetScreenPosition(mPosition + atn::Vector3(0.0f, 25.0f, 0.0f));
    if (screen.z > 0.0f && screen.z < 1.0f) {
        atn::Font::Order()->ConvertUnicode(text, sStateNames[mState], 0x100);
        atn::DrawHelper::instance_->DrawFontU(screen.x, screen.y, 0.0f, 12.0f, 12.0f, text, color.ToArgb(), true, 1,
                                              0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
    }
}

void ChaserGuard::UpdateChase() {
    mAIData.mPick.mShownState = PickData::STATE_FOUND;
    mChaseFrame++;
    if (CheckPlayer()) {
        mLoseFrame = 0;
        mIsSeeing = 1;
        PlayerTask* player = ChaseManager::sInstance->GetTargetPlayer(mPosition);
        if (player == 0 ||
            (player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_CHASE_RELEASE)) {
            SetState(STATE_CAUGHT);
            atn::Vector3 direction =
                player != 0 ? (mPosition - player->GetPosition()).GetNormalize() : atn::Vector3(0.0f, 0.0f, 1.0f);
            direction *= 3.0f;
            StartKnockdown(direction, MOTION_ID::CH_DMA03A, 0);
            mModel.SetMotionSpeed(0, 0.5f);
            mTarget = 0;
        } else {
            float distance = Config::instance_->mChase.mCatchDistance;
            if (ChaseManager::sInstance->GetFoundPlayer() != 0) {
                distance *= 1.8f;
            }
            distance *= distance;
            if ((player->GetPosition() - mPosition).GetSquareLength() < distance) {
                ChaseManager::sInstance->FoundPlayer(this, player);
                SetState(STATE_CAUGHT);
                mTarget = player;
                return;
            }
        }
    } else {
        mIsSeeing = 0;
        mLoseFrame++;
        const Config::ChaseConfig& chase = Config::instance_->mChase;
        if (mLoseFrame > chase.mLoseTime) {
            SetState(STATE_LOST);
            return;
        }
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy != this && enemy->IsActiveChara() &&
                enemy->GetCharaIdTable()->mSpecialType == SpecialEnemyBase::TYPE_CHASER) {
                ChaserGuard* guard = static_cast<ChaserGuard*>(enemy);
                if (guard->mIsSeeing != 0 && (guard->GetPosition() - mPosition).GetSquareLength() < 1600.0f) {
                    mLoseFrame = 0;
                    mLastSeenPosition = guard->mLastSeenPosition;
                    break;
                }
            }
        }
    }
    mAIData.mPointMove.SetPosition(mLastSeenPosition, mPosition, 0.0f, CharaPointMove::FLAG_ANY_ROTATION);
    mAIData.mPointMove.Start();
    MoveOnPath();
}

void ChaserGuard::UpdateCaught() {
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    if (mTarget != 0) {
        if (IsCaught(mTarget)) {
            mLoseFrame++;
            if (mFoundGuard != 0) {
                if (mModel.GetMotionNo(0) != MOTION_ID::CH_CHASE_00) {
                    atn::Vector3 direction = mGatherPosition - mPosition;
                    if (direction.GetSquareLength() <= 9.0f) {
                        mModel.PlayMotion(MOTION_ID::CH_CHASE_00, 1, 1.5f);
                        ClearTwist();
                        if (ChaseManager::sInstance->GetTargetPlayer(mPosition) != 0) {
                            atn::Vector3 rotation = GetTargetDirection(GetPosition());
                            atn::DirectionToRotation(rotation);
                            mRotation = rotation;
                        }
                    } else {
                        mPosition += direction.GetNormalize() * 3.0f;
                        mRotation.y = atn::GetRotationFromDirection(direction).y;
                    }
                }
            } else if (mModel.GetMotionNo(0) == MOTION_ID::CH_PMN_12A_01 &&
                       mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mModel.PlayMotion(MOTION_ID::CH_PMN_12B_01, 1, 1.0f);
            }
        } else {
            mTarget = 0;
            if (ChaseManager::sInstance->GetFoundGuard() == this) {
                ChaseManager::sInstance->ResetFound();
            }
            if (mModel.GetMotionNo(0) == MOTION_ID::CH_PMN_12B_01) {
                StartOneMotion(MOTION_ID::CH_PMN_12C_01, 0, 0, -1.0f, -1.0f);
                mModel.SetMotionSpeed(0, 0.7f);
            } else if (ChaseManager::sInstance->GetTargetPlayer(mPosition) != 0) {
                atn::Vector3 direction =
                    mPosition - ChaseManager::sInstance->GetTargetPlayer(mPosition)->GetPosition();
                if (direction.GetSquareLength() > 0.01f) {
                    direction.Normalize();
                    direction *= 3.0f;
                } else {
                    direction.Set(0.0f, 0.0f, 1.0f);
                }
                StartKnockdown(direction, MOTION_ID::CH_DMA03A, 0);
                mModel.SetMotionSpeed(0, 0.5f);
            }
        }
    }
    if (mTarget == 0) {
        if (mCtrlMode != CONTROL_MODE_AI) {
            ControlAction();
        } else {
            GameTask::instance_->mIsChased = 0;
            if (++mSeeFrame > Config::instance_->mChase.mCatchDelay) {
                mSlowTime = 45;
                SetState(STATE_CHASE);
            }
        }
    }
}

void ChaserGuard::UpdateLost() {
    mAIData.mPick.mShownState = PickData::STATE_LOOK_AROUND;
    if (CheckPlayer()) {
        mLoseFrame = 0;
        mSeeFrame++;
        const Config::ChaseConfig& chase = Config::Order()->GetChase();
        if (mSeeFrame > chase.mFindTime) {
            ResetControl(0, 0, 0);
            SetState(STATE_CHASE);
            return;
        }
    } else {
        mSeeFrame = 0;
        mLoseFrame++;
        const Config::ChaseConfig& chase = Config::Order()->GetChase();
        if (mLoseFrame > chase.mWaitTime) {
            ResetControl(0, 0, 0);
            mIsReturning = 1;
            SetState(STATE_SEARCH);
            return;
        }
    }
    if (mAIData.mPointMove.IsStopped() != 0) {
        if (mModel.GetMotionNo(0) != MOTION_ID::CH_ASA00) {
            mModel.PlayMotion(MOTION_ID::CH_ASA00, 1, 1.0f);
        }
        TurnHead();
    } else {
        TurnHead();
        MoveOnPath();
    }
}

void ChaserGuard::UpdateSearch() {
    bool found = CheckPlayer();
    if (ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
        if (found) {
            if (++mSeeFrame > Config::instance_->mChase.mFindTime) {
                SetState(STATE_DETECT);
                return;
            }
        } else {
            mSeeFrame = 0;
        }
    }
    if (mAIData.mPointMove.IsStopped() != 0 && mPoints.size() != 0) {
        mIsReturning = 0;
        mPointIndex = (mPointIndex + 1) % mPoints.size();
        mAIData.mPointMove.SetPoint(mPoints[mPointIndex], mPosition, CharaPointMove::FLAG_ANY_ROTATION);
        mAIData.mPointMove.Start();
    }
    TurnHead();
    MoveOnPath();
}

void ChaserGuard::SetState(State state) {
    mTarget = 0;
    mSeeFrame = 0;
    mLoseFrame = 0;
    mSightControl.ClearTarget(0.3f);
    switch (state) {
    case STATE_LOST: {
        mAIData.mPointMove.SetPosition(mLastSeenPosition, mPosition, 0.0f, CharaPointMove::FLAG_ANY_ROTATION);
        mAIData.mPointMove.Start();
        mAIData.mBattleMode = 0;
        if (ChaseManager::sInstance->GetTargetPlayer(mPosition) != 0) {
            ChaseManager::sInstance->GetTargetPlayer(mPosition)->GetAIData()->mBattleMode--;
        }
        GameUI* ui = GameUI::instance_;
        if (ui != 0) {
            ui->OpenMessage(GameTask::instance_->GetCurrentScene()->GetMessage(10004), 0, 10.0f);
        }
        break;
    }
    case STATE_SEARCH: {
        if (mPoints.size() != 0) {
            mAIData.mPointMove.SetPoint(mPoints[mPointIndex], mPosition, CharaPointMove::FLAG_ANY_ROTATION);
        } else {
            mAIData.mPointMove.SetPosition(mStartPosition, mPosition, mStartRotation,
                                           CharaPointMove::FLAG_ANY_ROTATION);
        }
        mAIData.mPointMove.Start();
        GameUI* ui = GameUI::instance_;
        if (ui != 0 && ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED && mState == STATE_LOST) {
            ui->OpenMessage(GameTask::instance_->GetCurrentScene()->GetMessage(10005), 0, 10.0f);
        }
        break;
    }
    case STATE_CAUGHT: {
        mFoundGuard = 0;
        ChaserGuard* found = ChaseManager::sInstance->GetFoundGuard();
        if (found == this) {
            mModel.PlayMotion(MOTION_ID::CH_PMN_12A_01, 0, 1.0f);
            ClearTwist();
            GameUI* ui = GameUI::instance_;
            ui->OpenMessage(GameTask::instance_->GetCurrentScene()->GetMessage(10007), 0, 10.0f);
        } else {
            mFoundGuard = found;
            mGatherPosition = mPosition;
            if (mFoundGuard != 0) {
                float angle = 2.0f * (float)M_PI * (ChaseManager::sInstance->GetGuardCount() - 2) / 8.0f;
                for (int i = 0; i < 8; i++) {
                    atn::Vector3 direction = -mFoundGuard->GetDirection();
                    direction.Transform(atn::RotMatrixY(angle + 2.0f * (float)M_PI * i / 9.0f));
                    atn::Vector3 position = mFoundGuard->GetPosition() + direction * 20.0f;
                    atn::Vector3 start;
                    atn::Vector3 end;
                    start = mFoundGuard->GetPosition();
                    end = position;
                    start.y += 5.0f;
                    end.y += 5.0f;
                    atn::ColliResult entry;
                    if (!atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA,
                                                                   0, 0)) {
                        mGatherPosition = position - direction * 5.0f;
                        break;
                    }
                }
                mModel.PlayMotion(MOTION_ID::CH_RNN00, 1, 1.5f);
            }
        }
        PlayerTask* player = ChaseManager::sInstance->GetTargetPlayer(mPosition);
        if (mAIData.mBattleMode != 0) {
            mAIData.mBattleMode = 0;
            if (player != 0) {
                player->GetAIData()->mBattleMode--;
            }
        }
        if (player != 0) {
            mSightControl.SetTargetNode(player->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
        }
        break;
    }
    case STATE_DETECT: {
        mNoticeMarkTime = 10;
        atn::SE::Play("SE_UI001_020", 1.0f, 0, -1);
        PlayerTask* player = ChaseManager::sInstance->GetTargetPlayer(mPosition);
        if (player != 0) {
            mSightControl.SetTargetNode(player->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
        }
        mModel.PlayMotion(MOTION_ID::CH_WTN00, 1, 1.0f);
        mChaseFrame = 0;
        TownTask::instance_->mMiniMap->AddCharaIcon(this, atn::Color(1.0f, 0.0f, 0.0f, 1.0f));
        break;
    }
    case STATE_CHASE: {
        if (mState != STATE_DETECT) {
            mNoticeMarkTime = 10;
        }
        mAIData.mBattleMode = 1;
        PlayerTask* player = ChaseManager::sInstance->GetTargetPlayer(mPosition);
        if (player != 0) {
            player->GetAIData()->mBattleMode++;
            mSightControl.SetTargetNode(player->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
        }
        mAIData.mPointMove.SetPosition(mLastSeenPosition, mPosition, 0.0f, CharaPointMove::FLAG_ANY_ROTATION);
        mAIData.mPointMove.Start();
        GameUI* ui = GameUI::instance_;
        if (ui != 0) {
            if (mState == STATE_CAUGHT) {
                ui->OpenMessage(GameTask::instance_->GetCurrentScene()->GetMessage(10002), 0, 10.0f);
            } else {
                ui->OpenMessage(GameTask::instance_->GetCurrentScene()->GetMessage(10001), 0, 10.0f);
            }
        }
        break;
    }
    }
    mState = state;
}

bool ChaserGuard::CheckPlayer() {
    PlayerTask* player = ChaseManager::sInstance->GetTargetPlayer(mPosition);
    if (player == 0) {
        return false;
    }
    float squareLength = (player->GetPosition() - mPosition).GetSquareLength();
    float distance = Config::instance_->mChase.mVisSearchDistance;
    if (mState == STATE_CHASE) {
        distance = Config::instance_->mChase.mVisChaseDistance;
    }
    if (squareLength < distance * distance) {
        bool result = false;
        atn::Vector3 offset(0.0f, 20.0f, 0.0f);
        atn::Vector3 start = mPosition + offset;
        atn::Vector3 end = player->GetPosition() + offset;
        atn::Vector3 direction = (end - start).GetNormalize();
        atn::Vector3 front(0.0f, 0.0f, 1.0f);
        front.Transform(atn::RotMatrixY(mRotation.y + mSightControl.mRotation.y));
        if ((float)acos(front.GetNormalize().Dot(direction)) < 0.5f * Config::instance_->mChase.mVisAngle) {
            atn::ColliResult entry;
            result =
                !atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0);
            if (Config::instance_->mChase.mDrawDebugInfo != 0) {
                if (!result) {
                    atn::DrawHelper::instance_->DrawLine(start, entry.mContact, 0.0f, 0xFFFFFF00);
                    atn::DrawHelper::instance_->DrawLine(entry.mContact, end, 0.0f, 0xFF4D4D00);
                } else {
                    atn::DrawHelper::instance_->DrawLine(start, end, 0.0f, 0xFF4D4D00);
                }
            }
        }
        if (result) {
            mLastSeenPosition = player->GetPosition();
            mLastSeenOffset = mPosition - mLastSeenPosition;
        }
        return result;
    }
    return false;
}

void ChaserGuard::MoveOnPath() {
    CharaPointMove* pointMove = &mAIData.mPointMove;
    pointMove->Update();
    atn::Vector3 direction = pointMove->GetMoveVector();
    atn::Vector3 rotation = mRotation;
    float speed = 1.0f;
    if (mAIData.mPointMove.IsStopped() == 0) {
        if (direction.GetSquareLength() > 0.01f) {
            direction.Normalize();
            rotation = atn::GetRotationFromDirection(direction);
        }
    } else {
        speed = 0.0f;
    }
    if ((mState == STATE_LOST || mState == STATE_SEARCH) && IsHearing()) {
        if (ChaseManager::sInstance->GetTargetPlayer(mPosition) != 0) {
            atn::Vector3 target = GetTargetDirection(GetPosition());
            rotation = atn::GetRotationFromDirection(target);
        }
    }
    float moveSpeed = Config::instance_->mChase.mRunSpeed;
    if (mState == STATE_SEARCH) {
        if (mIsReturning != 0) {
            moveSpeed = Config::instance_->mChase.mReturnSpeed;
        } else {
            moveSpeed = Config::instance_->mChase.mWalkSpeed;
        }
    } else if (mState == STATE_LOST) {
        moveSpeed = Config::instance_->mChase.mLostSpeed;
    } else if (mState == STATE_CHASE) {
        if (mChaseFrame < 450) {
            moveSpeed *= 1.15f;
        } else if (mChaseFrame < 750) {
            moveSpeed *= 1.1f;
        } else if (mChaseFrame >= 1800) {
            if (mChaseFrame < 2700) {
                moveSpeed *= 0.9f;
            } else {
                moveSpeed *= 0.8f;
            }
        }
        if (mIsSeeing == 0) {
            moveSpeed *= 0.9f;
        }
        if (mSlowTime > 0) {
            mSlowTime--;
            moveSpeed *= 0.85f;
        }
        bool slow = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_RETRY) == 1;
        if (slow) {
            moveSpeed *= 0.9f;
        }
        if (ChaseManager::sInstance->GetFrame() > 4500) {
            moveSpeed *= slow ? 0.5f : 0.7f;
        } else if (ChaseManager::sInstance->GetFrame() > 3600) {
            moveSpeed *= slow ? 0.65f : 0.8f;
        } else if (ChaseManager::sInstance->GetFrame() > 2700) {
            moveSpeed *= slow ? 0.8f : 0.9f;
        }
    }
    ControlActionSub(speed, rotation, moveSpeed, 0);
}
