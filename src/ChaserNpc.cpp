#include "ChaserNpc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Config.h"
#include "GameScene.h"
#include "GameTask.h"
#include "PlayerManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "gs/NpcSetPoint.h"

ChaserNpc* ChaserNpc::sInstance;

ChaserNpc* ChaserNpc::GetInstance() {
    return sInstance;
}

// Distance to the player.
inline float ChaserNpc::GetPlayerDistance() const {
    return (PlayerManager::instance_->GetCharaTop()->GetPosition() - mPosition).GetLength();
}

ChaserNpc::ChaserNpc(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId),
      mState(STATE_NONE),
      mPointIndex(-1),
      mSpeed(1.0f),
      mRunFrame(0),
      mLostFrame(0),
      mCatchRestFrame(0) {
    atn::Csv csv(point->mUserData, strlen(point->mUserData));
    for (const char* cell = csv.GetNextCell(); cell != 0 && strcmp("", cell) != 0; cell = csv.GetNextCell()) {
        mPoints.push_back(atn::atoi(cell));
    }
    mSightEnabled = 0;
    sInstance = this;
}

ChaserNpc::~ChaserNpc() {
    sInstance = 0;
}

void ChaserNpc::Execute() {
    mMoveSpeed = 1.0f;
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mState != STATE_NONE && mState != STATE_CAUGHT && mCatchRestFrame == 0 &&
            PlayerManager::instance_->GetCharaTop()->GetCtrlModeSub() != CTRL_SUB_CHASE_HOLD &&
            GetPlayerDistance() < Config::instance_->mChaseNpc.catchDistance) {
            SetState(STATE_CAUGHT);
        } else {
            ControlAction();
            Update();
        }
    } else {
        UpdateState();
        Update();
    }
}

void ChaserNpc::Draw() {
    DrawRegister();
}

void ChaserNpc::UpdateState() {
    mAIData.mTarget = 0;
    mAIData.mPick.mShownState = PickData::STATE_NONE;
    mCatchRestFrame = MAX(0, mCatchRestFrame - 1);
    switch (mState) {
    case STATE_NONE:
        ControlAction();
        break;
    case STATE_WAIT:
        if (GetPlayerDistance() < Config::instance_->mChaseNpc.catchDistance && mCatchRestFrame == 0 &&
            PlayerManager::instance_->GetCharaTop()->GetCtrlModeSub() != CTRL_SUB_CHASE_HOLD) {
            SetState(STATE_CAUGHT);
        } else {
            mSpeed = 1.0f;
            mRunFrame = MAX(0, mRunFrame - 1);
        }
        break;
    case STATE_RUN:
        UpdateRun();
        break;
    case STATE_WALK:
        UpdateWalk();
        break;
    case STATE_CAUGHT:
        mCatchRestFrame = Config::instance_->mChaseNpc.catchRest;
        SetState(STATE_RUN);
        break;
    case STATE_STOP:
        mRunFrame = 0;
        break;
    }

    if (Config::instance_->mChaseNpc.drawDebugInfo == 0) {
        return;
    }
    atn::Vector3 screen =
        atn::RenderManager::instance_->GetScreenPosition(mPosition + atn::Vector3(0.0f, 25.0f, 0.0f));
    if (screen.z > 0.0f && screen.z < 1.0f) {
        static const char* stateNames[] = {"START", "STAY", "WALK", "RUN", "CAUGHT", "END"};
        char text[0x100];
        float y = screen.y - 12.0f;
        sprintf(text, "%s", stateNames[mState]);
        atn::DrawHelper::instance_->DrawFont(screen.x, y, 0.0f, 12.0f, 12.0f, text,
                                             atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb(), true, 1, 0.0f, false);
        sprintf(text, "W %d, V %f", mPointIndex >= 0 ? mPoints[mPointIndex] : -1, mSpeed / 1.32f);
        y += 12.0f;
        atn::DrawHelper::instance_->DrawFont(screen.x, y, 0.0f, 12.0f, 12.0f, text,
                                             atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb(), true, 1, 0.0f, false);
        y += 12.0f;
        sprintf(text, "S %d, R %d, D %f", mRunFrame, mCatchRestFrame,
                (PlayerManager::instance_->GetCharaTop()->GetPosition() - mPosition).GetLength());
        atn::DrawHelper::instance_->DrawFont(screen.x, y, 0.0f, 12.0f, 12.0f, text,
                                             atn::Color(1.0f, 1.0f, 1.0f, 1.0f).ToArgb(), true, 1, 0.0f, false);
    }
}

void ChaserNpc::Start() {
    SetState(STATE_WAIT);
    PlayerManager::instance_->GetCharaTop()->SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNM00);
    PlayerManager::instance_->GetCharaTop()->SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSM00);
    SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNM00);
    SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSM00);
}

void ChaserNpc::Move() {
    SetState(STATE_RUN);
}

void ChaserNpc::UpdateRun() {
    mAIData.mPick.mShownState = PickData::STATE_FOUND;
    float distance = GetPlayerDistance();
    const Config* config = Config::instance_;
    if (distance < config->mChaseNpc.catchDistance && mCatchRestFrame == 0 &&
        PlayerManager::instance_->GetCharaTop()->GetCtrlModeSub() != CTRL_SUB_CHASE_HOLD) {
        SetState(STATE_CAUGHT);
        return;
    }
    mRunFrame++;
    if (distance > config->mChaseNpc.runToWalkDistance &&
        atn::ColliList::instance_->FindSegmentHit(0, mPosition, PlayerManager::instance_->GetCharaTop()->GetPosition(),
                                                  atn::ColliList::QUERY_NO_CHARA, 0,
                                     0)) {
        if (++mLostFrame > config->mChaseNpc.runToWalkFrames) {
            SetState(STATE_WALK);
            return;
        }
    } else {
        mLostFrame = 0;
    }
    mSpeed /= 1.32f;
    if (distance > 100.0f) {
        mSpeed = MAX(mSpeed - config->mChaseNpc.acceleration, config->mChaseNpc.minSpeed);
    } else if (distance < 60.0f) {
        mSpeed = MIN(mSpeed + config->mChaseNpc.acceleration, config->mChaseNpc.maxSpeed);
    }
    float deceleration = config->mChaseNpc.deceleration * (mRunFrame / config->mChaseNpc.decelerationFrames);
    float maxSpeed = config->mChaseNpc.maxSpeed - deceleration;
    mSpeed = MIN(mSpeed, maxSpeed);
    mSpeed = MAX(mSpeed, config->mChaseNpc.minSpeed);
    mSpeed *= 1.32f;
    if (mAIData.mPointMove.IsStopped() != 0) {
        if (distance > config->mChaseNpc.runStopDistance) {
            SetState(STATE_WAIT);
            return;
        }
        ChooseNextPoint();
    }
    MoveOnPath();
}

void ChaserNpc::UpdateWalk() {
    const Config* config = Config::instance_;
    mSpeed = 1.32f * config->mChaseNpc.walkSpeed;
    float distance = GetPlayerDistance();
    if (distance < config->mChaseNpc.catchDistance && mCatchRestFrame == 0 &&
        PlayerManager::instance_->GetCharaTop()->GetCtrlModeSub() != CTRL_SUB_CHASE_HOLD) {
        SetState(STATE_CAUGHT);
        return;
    }
    if (mAIData.mPointMove.IsStopped() != 0) {
        SetState(STATE_WAIT);
        return;
    }
    if (distance < (CheckPlayer() ? config->mChaseNpc.seeRunDistance : config->mChaseNpc.minRunDistance)) {
        SetState(STATE_RUN);
        return;
    }
    MoveOnPath();
}

void ChaserNpc::SetState(int state) {
    switch (mState) {
    case STATE_WAIT:
        ChooseNextPoint();
        break;
    case STATE_RUN:
        mLostFrame = 0;
        break;
    case STATE_CAUGHT:
        ChooseNextPoint();
        break;
    }
    switch (state) {
    case STATE_RUN:
        atn::SE::Play("SE_UI001_020", 1.0f, 0, -1);
        PlayerManager::instance_->GetCharaTop()->SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNM00);
        PlayerManager::instance_->GetCharaTop()->SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSM00);
        SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNM00);
        SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSM00);
        if (mState == STATE_WALK || mState == STATE_NONE) {
            ChooseNextPoint();
        }
        break;
    case STATE_WAIT:
        mModel.PlayMotion(MOTION_ID::CH_ASN05_00, 1, 1.0f);
        break;
    case STATE_CAUGHT: {
        PlayerManager::instance_->GetCharaTop()->SetCommonMotions();
        SetCommonMotions();
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        atn::Vector3 front(0.0f, 0.0f, 1.0f);
        front.Transform(atn::RotMatrixY(player->GetRotation().y));
        mCatchMtx = ScaleMatrix(mScale);
        mCatchMtx.PreMultiply(atn::EulerMatrix(player->GetRotation()));
        mCatchMtx.SetTranslation(player->GetPosition() - front * 5.0f + atn::Vector3(0.0f, 0.5f, 0.0f));
        StartChaseCaught(player, -1, 0x96);
        player->StartChaseCatch(this);
        break;
    }
    }
    mState = state;
}

void ChaserNpc::ChooseNextPoint() {
    GameScene* scene = GameTask::Order()->GetCurrentScene();
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    int index = -1;
    int playerPoint = scene->FindMovePoint(player->GetPosition(), player->GetColliMask(), 0, 0, -1.0f, 1);
    int start = scene->FindMovePoint(mPosition, GetColliMask(), 0, 0, -1.0f, 1);
    atn::Vector3 playerDirection = (player->GetPosition() - mPosition).GetNormalize();
    int count = 0;
    int best = -1;
    int i = rand() % mPoints.size();
    float bestAngle = 0.0f;
    while (index == -1) {
        int id = mPoints[i];
        const gs::WarpPoint* point = scene->FindPoint(id);
        int target = scene->FindMovePoint(point->mPosition, GetColliMask(), 0, 0, -1.0f, 1);
        bool found = true;
        count++;
        int next = scene->GetNextPoint(start, target);
        atn::Vector3 direction = scene->GetMovePointByNo(next)->GetPosition() - mPosition;
        float angle = acos(direction.GetNormalize().Dot(playerDirection));
        while (next != 0 && next != target) {
            if (next == playerPoint) {
                found = false;
                break;
            }
            next = scene->GetNextPoint(next, target);
        }
        if (found) {
            if (best == -1 || bestAngle < angle) {
                best = i;
                bestAngle = angle;
            }
            if (angle < (float)M_PI / 2.0f) {
                found = false;
            }
        }
        if (found) {
            index = i;
        } else if (count >= (int)mPoints.size()) {
            index = best;
            if (index == -1) {
                index = i;
            }
        }
        i = (i + 1) % mPoints.size();
    }
    mPointIndex = index;
    mAIData.mPointMove.SetWarpPoint(mPoints[mPointIndex], mPosition, CharaPointMove::FLAG_ANY_ROTATION);
    mAIData.mPointMove.Start();
}

void ChaserNpc::MoveOnPath() {
    CharaPointMove* pointMove = &mAIData.mPointMove;
    if (!pointMove->IsValid()) {
        GameScene* scene = GameTask::instance_->GetCurrentScene();
        int no = scene->FindMovePoint(mPosition, 0, 0, 0, -1.0f, 1);
        if (no != 0) {
            mPosition = scene->GetMovePointByNo(no)->GetPosition();
        } else {
            int index = mPointIndex;
            mPosition = scene->FindPoint(mPoints[index])->mPosition;
        }
        mAIData.mPointMove.SetWarpPoint(mPoints[mPointIndex], mPosition, CharaPointMove::FLAG_ANY_ROTATION);
        mAIData.mPointMove.Start();
    }
    pointMove->Update();
    atn::Vector3 direction = pointMove->GetMoveVector();
    atn::Vector3 rotation = mRotation;
    float speed = mSpeed;
    if (mAIData.mPointMove.IsStopped() == 0) {
        if (direction.GetSquareLength() > 0.01f) {
            direction.Normalize();
            rotation = atn::GetRotationFromDirection(direction);
        }
    } else {
        speed = 0.0f;
    }
    ControlActionSub(speed, rotation, mSpeed, 0);
}

bool ChaserNpc::CheckPlayer() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    float distance = (player->GetPosition() - mPosition).GetLength();
    float viewAngle = Config::instance_->mChaseNpc.nearVisAngle;
    if (distance < Config::instance_->mChaseNpc.nearVisDistance) {
        bool result = false;
        atn::Vector3 offset(0.0f, 20.0f, 0.0f);
        atn::Vector3 start = mPosition + offset;
        atn::Vector3 end = player->GetPosition() + offset;
        atn::Vector3 direction = (end - start).GetNormalize();
        atn::Vector3 front(0.0f, 0.0f, 1.0f);
        front.Transform(atn::RotMatrixY(mRotation.y + mSightControl.mRotation.y));
        if ((float)acos(front.GetNormalize().Dot(direction)) < 0.5f * viewAngle) {
            atn::ColliResult entry;
            result =
                !atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0);
            if (Config::instance_->mChaseNpc.drawDebugInfo != 0) {
                if (!result) {
                    atn::DrawHelper::instance_->DrawLine(start, entry.mContact, 0.0f, 0xFFFFFF00);
                    atn::DrawHelper::instance_->DrawLine(entry.mContact, end, 0.0f, 0xFF4D4D00);
                } else {
                    atn::DrawHelper::instance_->DrawLine(start, end, 0.0f, 0xFF4D4D00);
                }
            }
        }
        return result;
    }
    return false;
}
