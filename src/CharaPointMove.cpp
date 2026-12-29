#include "CharaPointMove.h"

#include "AIManager.h"
#include "CharaTask.h"
#include "Config.h"
#include "Event/Manager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"

// The scene of the game or, while there is no game, of the event viewer. Inlined at every use; the name is descriptive.
static inline GameScene* GetCurrentScene() {
    if (GameTask::instance_ != 0) {
        return GameTask::instance_->GetCurrentScene();
    }
    if (Event::Manager::s_Instance != 0) {
        return Event::Manager::s_Instance->mScene;
    }
    return 0;
}

inline atn::Vector3 CharaPointMove::GetPointPosition(int no) const {
    GameScene* scene = GetCurrentScene();
    if (HasFlag(FLAG_EXACT_POINT)) {
        return scene->mMovePointList[no - 1].mPosition;
    }
    if (HasFlag(FLAG_BESIDE_WAY)) {
        atn::Vector3 up(0.0f, 1.0f, 0.0f);
        atn::Vector3 side = mMoveVector.Cross(up);
        if (0.0f == side.GetSquareLength()) {
            side = up;
        } else {
            side = side.GetNormalize();
        }
        return scene->GetRandomMovePosition(no, side);
    }
    return scene->GetRandomMovePosition(no);
}

CharaPointMove::CharaPointMove()
    : mHide(0), mIsStopped(1), mMovePointType(0), mOwner(0) {
    mPath.mLine.mOrigin.Set(0.0f, 0.0f, 0.0f);
    mPath.mLine.mDirection.Set(0.0f, 0.0f, 1.0f);
    mPath.mStartRadius = 0.0f;
    mPath.mEndRadius = 0.0f;
    Reset();
    mIsStopped = 1;
}

void CharaPointMove::Reset() {
    if (mIsStopped == 0) {
        GameScene* scene = GetCurrentScene();
        if (scene != 0 && mHide > 0) {
            scene->mHidePointList[mHide - 1].mIsUsed = 0;
        }
    }
    mMoveKind = MOVE_NONE;
    mFlags = 0;
    mHideMoveFrame = 0;
    mLastPosition = atn::constant::VEC3_ZERO;
    mStuckFrame = 0;
    mUsePoints = 1;
    mNow = mNext = mDest = mHide = 0;
    mHidePosition = atn::constant::VEC3_ZERO;
    mHideSide = HIDE_SIDE_NONE;
    mWarpPointId = 0;
    mTarget = 0;
    mGoalDistance = 0.0f;
    mIsStopped = 0;
}

bool CharaPointMove::IsValid() const {
    GameScene* scene = GetCurrentScene();
    if (scene == 0) {
        return false;
    }
    if ((mNext > 0 && mNext <= scene->mMovePointNum && scene->mMovePointList[mNext - 1].mEnable == 0) ||
        (mDest > 0 && mDest <= scene->mMovePointNum && scene->mMovePointList[mDest - 1].mEnable == 0) ||
        (mHide > 0 && mHide <= scene->mHidePointNum && scene->mHidePointList[mHide - 1].mEnable == 0)) {
        return false;
    }
    if (mDest <= 0) {
        return false;
    }
    if (mMoveKind == MOVE_POINT && mNext <= 0) {
        return false;
    }
    if (mMoveKind == MOVE_HIDE_POINT && mHide <= 0) {
        return false;
    }
    if ((mMoveKind == MOVE_TARGET || mMoveKind == MOVE_TARGET_DISTANCE || mMoveKind == MOVE_TARGET_ANGLE) &&
        mTarget == 0) {
        return false;
    }
    return true;
}

int CharaPointMove::Start() {
    if (mOwner->CheckFlag(CharaTask::CHARA_FLAG_NEAR)) {
        mFlags |= FLAG_BESIDE_WAY;
    }
    if (IsValid()) {
        if (mOwner->GetHide()) {
            mOwner->EndHide();
        }
        if (mOwner->GetCrouch()) {
            mOwner->SetCrouch(0);
        }
        GameScene* scene = GetCurrentScene();
        mDestKind = mMoveKind;
        if (!HasFlag(FLAG_BEGIN_WITH_POINTS) && CanGoStraight()) {
            GoToDestination();
        } else {
            switch (mMoveKind) {
            case MOVE_POINT:
                mNextPosition = GetPointPosition(mNext);
                break;
            case MOVE_HIDE_POINT:
                if (mNext > 0) {
                    mMoveKind = MOVE_POINT;
                    mNextPosition = GetPointPosition(mNext);
                } else {
                    mNextPosition = mHidePosition;
                    mUsePoints = 0;
                }
                break;
            case MOVE_WARP_POINT:
                if (mNext > 0) {
                    mMoveKind = MOVE_POINT;
                    mNextPosition = GetPointPosition(mNext);
                } else {
                    mNextPosition = scene->FindPoint(mWarpPointId)->mPosition;
                    mUsePoints = 0;
                }
                break;
            case MOVE_TARGET:
                if (mNext > 0) {
                    mMoveKind = MOVE_POINT;
                    mNextPosition = GetPointPosition(mNext);
                } else {
                    mNextPosition = mTarget->GetPosition();
                    mUsePoints = 0;
                }
                break;
            case MOVE_TARGET_DISTANCE:
                if (mNext > 0) {
                    mMoveKind = MOVE_POINT;
                    mNextPosition = GetPointPosition(mNext);
                } else {
                    mNextPosition = mOwner->GetPosition();
                    mUsePoints = 0;
                }
                break;
            case MOVE_POSITION:
                if (mNext > 0) {
                    mMoveKind = MOVE_POINT;
                    mNextPosition = GetPointPosition(mNext);
                } else {
                    mNextPosition = mTargetPosition;
                    mUsePoints = 0;
                }
                break;
            case MOVE_TARGET_ANGLE:
                if (mNext > 0) {
                    mMoveKind = MOVE_POINT;
                    mNextPosition = GetPointPosition(mNext);
                } else {
                    mNextPosition = mTarget->GetPosition();
                    atn::Vector3 offset = mTarget->GetDirection();
                    offset.Transform(atn::RotMatrixY(mTargetOffsetAngle));
                    mNextPosition += offset * 15.0f;
                    mUsePoints = 0;
                }
                break;
            }
            mMoveVector = mNextPosition - mOwner->GetPosition();
        }
        mPath = FindPath(mNow, mNext);
        return 1;
    }
    mIsStopped = 1;
    return 0;
}

void CharaPointMove::Update() {
    if (!IsValid()) {
        Stop(0, 0, 0);
        return;
    }
    GameScene* scene = GetCurrentScene();
    mMoveVector = mNextPosition - mOwner->GetPosition();
    switch (mMoveKind) {
    case MOVE_POINT:
        if (mDestKind == MOVE_TARGET) {
            mDest = scene->FindMovePoint(mTarget->GetPosition(), mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1);
        } else if (mDestKind == MOVE_POSITION) {
            mDest = scene->FindMovePoint(mTargetPosition, mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1);
        } else if (mDestKind == MOVE_TARGET_ANGLE) {
            atn::Vector3 position = mTarget->GetPosition();
            atn::Vector3 offset = mTarget->GetDirection();
            offset.Transform(atn::RotMatrixY(mTargetOffsetAngle));
            position += offset * 15.0f;
            mDest = scene->FindMovePoint(position, mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1);
        }
        if (mMoveVector.GetSquareLength() < 100.0f) {
            mHideMoveFrame = 0;
            if (mNext == mDest || CanGoStraight()) {
                GoToDestination();
            } else {
                mNow = mNext;
                mNext = scene->GetNextPoint(mNext, mDest);
                if (mNext > 0) {
                    mNextPosition = GetPointPosition(mNext);
                } else {
                    mNextPosition = mOwner->GetPosition();
                }
                mMoveVector = mNextPosition - mOwner->GetPosition();
            }
        } else if (mDestKind == MOVE_TARGET) {
            atn::Vector3 difference = mTarget->GetPosition() - mOwner->GetPosition();
            if (fabsf(difference.y) > 30.0f) {
                difference.y = 0.0f;
            }
            if (difference.GetSquareLength() < mGoalDistance * mGoalDistance) {
                Stop(0, 0, 0);
            }
        } else if (mDestKind == MOVE_POSITION) {
            if ((mOwner->GetPosition() - mTargetPosition).GetSquareLength() < mGoalDistance * mGoalDistance) {
                GoToDestination();
            }
        } else if (mDestKind == MOVE_TARGET_DISTANCE) {
            if ((mOwner->GetPosition() - mTarget->GetPosition()).GetSquareLength() < mGoalDistance * mGoalDistance) {
                GoToDestination();
            }
        }
        break;
    case MOVE_HIDE_POINT: {
        float radius = mOwner->GetCollisionRadius();
        if (mMoveVector.GetSquareLength() < radius * 2.0f * radius * 2.0f ||
            (fabsf(mMoveVector.y) < 10.0f &&
             mMoveVector.GetSquareLengthXZ() <
                 mOwner->GetCollisionRadius() * 1.5f * mOwner->GetCollisionRadius() * 1.5f)) {
            GameScene::HideWall wall;
            if (GameTask::instance_->FindHideWall(&wall, mOwner, 0, mHide)) {
                mOwner->StartHide(wall, 0);
                if (mHideSide == HIDE_SIDE_OVER) {
                    Stop(1, 0, 0);
                } else {
                    if (mHideSide == HIDE_SIDE_START) {
                        mOwner->mHideForward = 1;
                    } else {
                        mOwner->mHideForward = 0;
                    }
                    mNextPosition = scene->mHidePointList[mHide - 1].mPosition;
                    mMoveVector = mHideSide == HIDE_SIDE_START ? wall.mDirection : -wall.mDirection;
                    mMoveKind = MOVE_HIDE_SIDE;
                }
            }
        }
        break;
    }
    case MOVE_HIDE_SIDE:
        mHideMoveFrame++;
        if ((mMoveVector.GetSquareLength() < 2.0f && mHideMoveFrame > 1) || mHideMoveFrame > 90) {
            Stop(1, 0, 0);
        }
        break;
    case MOVE_WARP_POINT:
        if (mMoveVector.GetSquareLength() < mGoalDistance * mGoalDistance) {
            const gs::WarpPoint* point = scene->FindPoint(mWarpPointId);
            float angle = atn::NormalizeAngle(point->mRotationY - mOwner->GetRotation().y);
            if (HasFlag(FLAG_ANY_ROTATION) || fabsf(angle) < (float)M_PI / 15.0f) {
                Stop(0, 0, 0);
            } else {
                mNextPosition = mOwner->GetPosition();
                atn::Vector3 offset(0.0f, 0.0f, 0.1f);
                offset.Transform(atn::RotMatrixY(point->mRotationY));
                mNextPosition += offset;
                mMoveVector = mNextPosition - mOwner->GetPosition();
            }
        }
        break;
    case MOVE_TARGET:
        if (mMoveVector.GetSquareLength() < mGoalDistance * mGoalDistance ||
            (fabsf(mMoveVector.y) > 30.0f && mMoveVector.GetSquareLengthXZ() < mGoalDistance * mGoalDistance)) {
            Stop(0, 0, 0);
        } else {
            mNextPosition = mTarget->GetPosition();
            mMoveVector = mNextPosition - mOwner->GetPosition();
        }
        break;
    case MOVE_POSITION:
        if (mMoveVector.GetSquareLength() < mGoalDistance * mGoalDistance) {
            float angle = atn::NormalizeAngle(mTargetRotationY - mOwner->GetRotation().y);
            if (HasFlag(FLAG_ANY_ROTATION) || fabsf(angle) < (float)M_PI / 15.0f) {
                Stop(0, 0, 0);
            } else {
                mNextPosition = mOwner->GetPosition();
                atn::Vector3 offset(0.0f, 0.0f, 0.1f);
                offset.Transform(atn::RotMatrixY(mTargetRotationY));
                mNextPosition += offset;
                mMoveVector = mNextPosition - mOwner->GetPosition();
            }
        } else {
            mNextPosition = mTargetPosition;
            mMoveVector = mNextPosition - mOwner->GetPosition();
        }
        break;
    case MOVE_TARGET_DISTANCE:
        mMoveVector = atn::constant::VEC3_ZERO;
        if ((mOwner->GetPosition() - mTarget->GetPosition()).GetSquareLength() >=
            mGoalDistance * mGoalDistance * 1.2f * 1.2f) {
            int no = scene->FindMovePoint(mTarget->GetPosition(), mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1);
            if (no != mDest) {
                Restart();
            }
        }
        break;
    case MOVE_TARGET_ANGLE:
        if (mMoveVector.GetSquareLength() < mGoalDistance * mGoalDistance) {
            Stop(0, 0, 0);
        } else {
            mNextPosition = mTarget->GetPosition();
            atn::Vector3 offset = mTarget->GetDirection();
            offset.Transform(atn::RotMatrixY(mTargetOffsetAngle));
            mNextPosition += offset * 15.0f;
            mMoveVector = mNextPosition - mOwner->GetPosition();
        }
        break;
    }
    mPath = FindPath(mNow, mNext);
    if (!HasFlag(FLAG_NO_STUCK_TEST)) {
        if ((mLastPosition - mOwner->GetPosition()).GetSquareLength() < mOwner->mVelocity.GetSquareLength() * 0.25f) {
            if (++mStuckFrame > 30) {
                Restart();
            }
        } else {
            mStuckFrame = 0;
        }
    }
    mLastPosition = mOwner->GetPosition();
}

float CharaPointMove::GetDistance() const {
    switch (mMoveKind) {
    case MOVE_POINT:
        if (mDestKind == MOVE_TARGET) {
            return (mTarget->GetPosition() - mOwner->GetPosition()).GetLength();
        } else if (mDestKind == MOVE_POSITION) {
            return (mTargetPosition - mOwner->GetPosition()).GetLength();
        } else if (mDestKind == MOVE_TARGET_ANGLE) {
            atn::Vector3 position = mTarget->GetPosition();
            atn::Vector3 offset = mTarget->GetDirection();
            offset.Transform(atn::RotMatrixY(mTargetOffsetAngle));
            position += offset * 15.0f;
            return (position - mOwner->GetPosition()).GetLength();
        }
        return (GetPointPosition(mDest) - mOwner->GetPosition()).GetLength();
    case MOVE_HIDE_POINT:
    case MOVE_HIDE_SIDE:
    case MOVE_WARP_POINT:
    case MOVE_TARGET:
    case MOVE_POSITION:
    case MOVE_TARGET_ANGLE:
        return mMoveVector.GetLength();
    case MOVE_TARGET_DISTANCE:
        return (mTarget->GetPosition() - mOwner->GetPosition()).GetLength();
    }
    return -1.0f;
}

void CharaPointMove::Stop(int keepHide, int keepGuard, int keepChant) {
    mNextPosition = mOwner->GetPosition();
    mMoveVector = atn::constant::VEC3_ZERO;
    if (mOwner->IsLiving()) {
        mOwner->ResetControl(keepHide, keepGuard, keepChant);
    }
    mIsStopped = 1;
    if (!mOwner->GetHide() && mDestKind == MOVE_HIDE_POINT) {
        int no = mHide;
        if (no > 0) {
            GameScene* scene = GetCurrentScene();
            if (scene != 0 && scene->mHidePointList[no - 1].mIsUsed != 0) {
                scene->mHidePointList[no - 1].mIsUsed = 0;
            }
        }
    }
}

bool CharaPointMove::StopUnlessKept() {
    bool isStopped = !HasFlag(FLAG_KEEP);
    if (isStopped) {
        Stop(0, 0, 0);
        return true;
    }
    return false;
}

void CharaPointMove::Restart() {
    switch (mDestKind) {
    case MOVE_POINT:
        SetPoint(mDest, mOwner->GetPosition(), mFlags);
        break;
    case MOVE_HIDE_POINT:
        SetHidePoint(mHide, mOwner->GetPosition(), mFlags);
        break;
    case MOVE_HIDE_SIDE:
        return;
    case MOVE_WARP_POINT:
        SetWarpPoint(mWarpPointId, mOwner->GetPosition(), mFlags);
        break;
    case MOVE_TARGET:
        SetTarget(mTarget, mOwner->GetPosition(), mFlags);
        break;
    case MOVE_POSITION:
        SetPosition(mTargetPosition, mOwner->GetPosition(), mTargetRotationY, mFlags);
        break;
    case MOVE_TARGET_DISTANCE:
        SetTargetDistance(mTarget, mOwner->GetPosition(), mGoalDistance, mFlags);
        break;
    case MOVE_TARGET_ANGLE:
        SetTargetAngle(mTarget, mOwner->GetPosition(), mTargetOffsetAngle, mFlags);
        break;
    }
    Start();
}

void CharaPointMove::SetPoint(int no, const atn::Vector3& position, int flags) {
    GameScene* scene = GetCurrentScene();
    if (scene != 0 && no > 0) {
        Reset();
        int start = scene->FindMovePoint(position, mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1);
        if (start > 0) {
            mMoveKind = MOVE_POINT;
            mFlags = flags;
            mDest = no;
            mNow = start;
            mNext = scene->GetNextPoint(start, no);
            gs::MovePoint* point = &scene->mMovePointList[mNow - 1];
            if (mNext > 0) {
                if ((point->mPosition - position).GetSquareLength() >= point->mRadius * point->mRadius) {
                    const gs::MovePoint* next = &scene->mMovePointList[mNext - 1];
                    atn::Vector3 offset(0.0f, 10.0f, 0.0f);
                    atn::Vector3 from = position + offset;
                    atn::Vector3 to = next->mPosition + offset;
                    if (atn::ColliList::instance_->FindSegmentHitPosition(0, from, to, atn::ColliList::QUERY_NO_CHARA,
                                                                          0, 0)) {
                        mNext = mNow;
                    }
                }
            }
        }
    }
}

void CharaPointMove::SetHidePoint(int no, const atn::Vector3& position, int flags) {
    GameScene* scene = GetCurrentScene();
    if (scene != 0 && no > 0) {
        Reset();
        atn::Vector3 hidePosition;
        int side;
        int isFound = AIManager::Instance()->GetHidePosition(&hidePosition, &side, no, 0);
        if (isFound) {
            int point = scene->FindMovePoint(scene->mHidePointList[no - 1].mPosition, mOwner->GetColliMask(), 0,
                                             mMovePointType, -1.0f, 1);
            SetPoint(point, position, flags);
            scene->mHidePointList[no - 1].mIsUsed = 1;
            mHide = no;
            mHidePosition = hidePosition;
            mHideSide = side;
        }
        mMoveKind = MOVE_HIDE_POINT;
        mFlags = flags;
    }
}

void CharaPointMove::SetWarpPoint(int id, const atn::Vector3& position, int flags) {
    GameScene* scene = GetCurrentScene();
    if (scene != 0) {
        const gs::WarpPoint* point = scene->FindPoint(id);
        if (point != 0) {
            Reset();
            SetPoint(scene->FindMovePoint(point->mPosition, mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1),
                     position, flags);
            mMoveKind = MOVE_WARP_POINT;
            mFlags = flags;
            mWarpPointId = id;
            mGoalDistance = 3.0f;
        }
    }
}

void CharaPointMove::SetTarget(CharaTask* target, const atn::Vector3& position, int flags) {
    GameScene* scene = GetCurrentScene();
    if (scene == 0 || target == 0) {
        return;
    }
    Reset();
    SetPoint(scene->FindMovePoint(target->GetPosition(), mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1), position,
             flags);
    mMoveKind = MOVE_TARGET;
    mFlags = flags;
    mTarget = target;
    float distance = 5.0f + (mOwner->GetCollisionRadius() + target->GetCollisionRadius());
    mGoalDistance = 30.0f > distance ? 30.0f : distance;
}

void CharaPointMove::SetPosition(const atn::Vector3& target, const atn::Vector3& position, float rotationY, int flags) {
    GameScene* scene = GetCurrentScene();
    if (scene != 0) {
        Reset();
        SetPoint(scene->FindMovePoint(target, mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1), position, flags);
        mMoveKind = MOVE_POSITION;
        mFlags = flags;
        mTargetPosition = target;
        mTargetRotationY = rotationY;
        mGoalDistance = 3.0f;
    }
}

void CharaPointMove::SetTargetDistance(CharaTask* target, const atn::Vector3& position, float distance, int flags) {
    GameScene* scene = GetCurrentScene();
    if (scene == 0 || target == 0) {
        return;
    }
    Reset();
    SetPoint(scene->FindMovePoint(target->GetPosition(), mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1), position,
             flags);
    mMoveKind = MOVE_TARGET_DISTANCE;
    mFlags = flags;
    mTarget = target;
    mGoalDistance = distance;
}

void CharaPointMove::SetTargetAngle(CharaTask* target, const atn::Vector3& position, float offsetAngle, int flags) {
    GameScene* scene = GetCurrentScene();
    if (scene == 0 || target == 0) {
        return;
    }
    Reset();
    SetPoint(scene->FindMovePoint(target->GetPosition(), mOwner->GetColliMask(), 0, mMovePointType, -1.0f, 1), position,
             flags);
    mMoveKind = MOVE_TARGET_ANGLE;
    mFlags = flags;
    mTarget = target;
    mGoalDistance = 30.0f;
    mTargetOffsetAngle = offsetAngle;
}

bool CharaPointMove::CanGoStraight() const {
    if (Config::instance_->mEnableGoStraight == 0) {
        return false;
    }
    if (HasFlag(FLAG_EXACT_POINT) || HasFlag(FLAG_NOT_STRAIGHT)) {
        return false;
    }
    GameScene* scene = GetCurrentScene();
    atn::Vector3 offset(0.0f, mOwner->GetCollisionRadius(), 0.0f);
    atn::Vector3 from = mOwner->GetPosition() + offset;
    atn::Vector3 to;
    switch (mDestKind) {
    case MOVE_HIDE_POINT:
        to = mHidePosition + offset;
        break;
    case MOVE_WARP_POINT:
        to = scene->FindPoint(mWarpPointId)->mPosition + offset;
        break;
    case MOVE_TARGET:
    case MOVE_TARGET_ANGLE:
        if (mNext <= 0) {
            return true;
        }
        return false;
    case MOVE_POSITION:
        to = mTargetPosition + offset;
        break;
    default:
        return false;
    }
    atn::Vector3 direction = to - from;
    if (direction.GetSquareLength() < 0.0001f) {
        return true;
    }
    direction.Normalize();
    atn::Vector3 side = direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
    if (fabsf(side.GetSquareLength()) < FLT_EPSILON) {
        side = direction.Cross(atn::Vector3(0.0f, 0.0f, -1.0f));
        if (fabsf(side.GetSquareLength()) < FLT_EPSILON) {
            return true;
        }
    }
    side.Normalize();
    side *= mOwner->GetCollisionRadius();
    if (atn::ColliList::instance_->FindSegmentHitPosition(0, from + side, to + side, atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0) ||
        atn::ColliList::instance_->FindSegmentHitPosition(0, from - side, to - side, atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0)) {
        return false;
    }
    return true;
}

void CharaPointMove::GoToDestination() {
    GameScene* scene = GetCurrentScene();
    switch (mDestKind) {
    case MOVE_HIDE_POINT:
        mNow = mDest;
        mNextPosition = mHidePosition;
        mMoveVector = mNextPosition - mOwner->GetPosition();
        break;
    case MOVE_WARP_POINT:
        mNow = mDest;
        mNextPosition = scene->FindPoint(mWarpPointId)->mPosition;
        mMoveVector = mNextPosition - mOwner->GetPosition();
        break;
    case MOVE_TARGET:
    case MOVE_TARGET_DISTANCE:
    case MOVE_TARGET_ANGLE:
        if (mOwner->GetAIData()->mAreaID > 0 && mTarget->GetAIData()->mAreaID > 0 &&
            mOwner->GetAIData()->mAreaID != mTarget->GetAIData()->mAreaID) {
            Stop(0, 0, 0);
        } else {
            mNow = mDest;
            mNextPosition = mTarget->GetPosition();
            mMoveVector = mNextPosition - mOwner->GetPosition();
        }
        if (mDestKind == MOVE_TARGET_DISTANCE) {
            mFlags |= FLAG_NO_STUCK_TEST;
        }
        break;
    case MOVE_POSITION:
        mNow = mDest;
        mNextPosition = mTargetPosition;
        mMoveVector = mNextPosition - mOwner->GetPosition();
        break;
    default:
        Stop(0, 0, 0);
        break;
    }
    mMoveKind = mDestKind;
    mUsePoints = 0;
}

Path CharaPointMove::FindPath(int start, int end) {
    GameScene* scene = GetCurrentScene();
    Path path;
    if (start > 0 && end > 0 && start != end) {
        path.mLine.mOrigin = scene->mMovePointList[start - 1].mPosition;
        path.mLine.mDirection = scene->mMovePointList[end - 1].mPosition - path.mLine.mOrigin;
        path.mStartRadius = scene->mMovePointList[start - 1].mRadius;
        path.mEndRadius = scene->mMovePointList[end - 1].mRadius;
    } else if (end > 0) {
        path.mLine.mOrigin = mOwner->GetPosition();
        path.mLine.mDirection = scene->mMovePointList[end - 1].mPosition - path.mLine.mOrigin;
        path.mStartRadius = scene->mMovePointList[end - 1].mRadius;
        path.mEndRadius = scene->mMovePointList[end - 1].mRadius;
    } else {
        path.mLine.mOrigin = mPath.mLine.mOrigin;
        path.mLine.mDirection = mPath.mLine.mDirection;
        path.mStartRadius = mPath.mStartRadius;
        path.mEndRadius = mPath.mEndRadius;
    }
    return path;
}
