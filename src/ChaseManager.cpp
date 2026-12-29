#include "ChaseManager.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EnvSeManager.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "MiniMapTask.h"
#include "PlayerManager.h"
#include "SpecialEnemyBase.h"
#include "TownTask.h"
#include "atn/EffectManager.h"
#include "atn/IRender.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/Vector3.h"
#include "db/CharaParam.h"

#include <math.h>
#include <revolution/MTX.h>

ChaseManager* ChaseManager::sInstance;

static inline MiniMapTask* GetMiniMap() {
    return TownTask::instance_ != 0 ? TownTask::instance_->mMiniMap : 0;
}

// Inferred: this one and the next are inlined in ChaseManager::Execute, whose registers ask for functions. The names
// are descriptive.
static inline atn::Vector3 GetViewDirection(const atn::RenderManager* render) {
    return (render->GetCamera().GetTarget() - render->GetCamera().GetPosition()).GetNormalize();
}

static inline void SetRotation(atn::Vector3& rotation, const atn::Vector3& direction) {
    rotation = direction;
    atn::DirectionToRotation(rotation);
}

inline void ChaseManager::StopDirectionEff() {
    atn::EffectManager::instance_->GroupClear(this, 0, 0);
}

inline void ChaseManager::PlayDirectionEff(const atn::EffFile& eff, const atn::Matrix3x4& matrix) {
    atn::EffectManager::instance_->PlayEx(&eff, -1, 5, &matrix, 0, 0, 1.0f, 0, 0, -1, 1);
}

inline void ChaseManager::SetDirectionType(int type) {
    if (mDirectionType != type) {
        StopDirectionEff();
    }
    mDirectionType = type;
    switch (mDirectionType) {
    case 0:
        Config::instance_->mChase.mDirectionOffset.Set(0.0f, 11.5f, 8.0f);
        Config::instance_->mChase.mDirectionAngle = 0.0f;
        break;
    case 1:
        Config::instance_->mChase.mDirectionOffset.Set(0.0f, 30.0f, 0.0f);
        Config::instance_->mChase.mDirectionAngle = 0.0f;
        break;
    }
}

inline void ChaseManager::AddMiniMapIcon() {
    MiniMapTask* miniMap = GetMiniMap();
    if (miniMap != 0 && mTargetPointId > 0) {
        mMiniMapIconNo = miniMap->AddIcon(mTargetPosition, atn::Color(1.0f, 0.7843138f, 0.0f, 1.0f), 1.0f);
    }
}

inline void ChaseManager::RemoveMiniMapIcon() {
    MiniMapTask* miniMap = GetMiniMap();
    if (miniMap != 0 && mMiniMapIconNo >= 0) {
        miniMap->RemoveIcon(mMiniMapIconNo);
    }
    mMiniMapIconNo = -1;
}

ChaseManager* ChaseManager::SetTask(atn::Task* parent) {
    if (parent != 0 && sInstance == 0) {
        sInstance = new (MEMORY_TAG_3, "", "", 0) ChaseManager(parent);
    }
    return sInstance;
}

ChaseManager::ChaseManager(atn::Task* parent)
    : atn::Task(parent), mState(STATE_STOPPED), mLostGuardNum(0), mChaseGuardNum(0), mCaughtGuardNum(0), mFrame(0),
      mTargetPointId(0), mTargetPosition(0.0f, 0.0f, 0.0f), mFoundGuard(0), mFoundPlayer(0),
      mUnk1A4(1.0f, 1.0f, 1.0f, 1.0f), mEffFrame(-1.0f), mDirectionDraw(0), mDirectionType(0), mMiniMapIconNo(-1) {
    mMarkEffs[0].LoadRequest("ef_ui009a.eff");
    mArrowEffs[0].LoadRequest("ef_ui010b.eff");
    mNearEffs[0].LoadRequest("ef_ui010c.eff");
    mMarkEffs[1].LoadRequest("ef_ui009a.eff");
    mArrowEffs[1].LoadRequest("ef_ui009b.eff");
    mNearEffs[1].LoadRequest("ef_ui010c.eff");
    SetDirectionType(0);
}

ChaseManager::~ChaseManager() {
    sInstance = 0;
    if (PlayerManager::instance_ != 0 && PlayerManager::instance_->GetCharaTop() != 0) {
        PlayerManager::instance_->GetCharaTop()->SetCommonMotions();
    }
    if (EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->SetMusicStopFlags(1, 8, 60);
    }
}

void ChaseManager::Start() {
    ResetFound();
    mFrame = 0;
    for (unsigned int i = 0; i < mPlayers.size(); i++) {
        if (mPlayers[i] != PlayerManager::instance_->GetCharaTop()) {
            mPlayers[i]->StartChaseFollow();
        }
    }
    if (EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->SetMusicStopFlags(0, 8, 60);
    }
}

void ChaseManager::FoundPlayer(ChaserGuard* guard, PlayerTask* player) {
    if (mFoundGuard == 0) {
        mFoundGuard = guard;
        mFoundFrame = 0;
        mState = STATE_FOUND;
        mFoundPlayer = player;
        player->StartChaseCaught(guard, Config::instance_->mChase.mReleaseSwingCount,
                                 Config::instance_->mChase.mCapturedTime);
        GameTask::instance_->mIsChased = 1;
        for (unsigned int i = 0; i < mPlayers.size(); i++) {
            if (mPlayers[i] != mFoundPlayer) {
                mPlayers[i]->StartChaseAssist();
            }
        }
    }
    if (!mGuards.full()) {
        mGuards.push_back(guard);
    }
}

void ChaseManager::ResetFound() {
    mFoundGuard = 0;
    mFoundPlayer = 0;
    mState = STATE_RUNNING;
    mGuards.clear();
}

void ChaseManager::End() {
    if (mFoundPlayer != 0) {
        mFoundPlayer->mAttachMatrix = 0;
    }
    mFoundGuard = 0;
    mFoundPlayer = 0;
    mState = STATE_STOPPED;
    mFoundFrame = 0;
    mGuards.clear();
    mFrame = 0;
    mPlayers.clear();
    if (PlayerManager::instance_ != 0 && PlayerManager::instance_->GetCharaTop() != 0) {
        PlayerManager::instance_->GetCharaTop()->SetCommonMotions();
    }
    if (EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->SetMusicStopFlags(1, 8, 60);
    }
}

bool ChaseManager::Query() {
    return !mMarkEffs[0].IsLoading() && !mArrowEffs[0].IsLoading() && !mMarkEffs[1].IsLoading() &&
           !mArrowEffs[1].IsLoading() && !mNearEffs[0].IsLoading() && !mNearEffs[1].IsLoading();
}

void ChaseManager::Execute() {
    if (mState != STATE_STOPPED && PlayerManager::instance_ != 0 && PlayerManager::instance_->GetCharaTop() != 0) {
        mFrame++;
        GameTask::instance_->SetCameraTarget(0);
        if (PlayerManager::instance_->GetCharaTop()->GetBaseMotions(CharaTask::BASE_MOTION_RUN) !=
            MOTION_ID::CH_RNM00) {
            PlayerManager::instance_->GetCharaTop()->SetBaseMotion(CharaTask::BASE_MOTION_RUN, MOTION_ID::CH_RNM00);
            PlayerManager::instance_->GetCharaTop()->SetBaseMotion(CharaTask::BASE_MOTION_SLOW_RUN,
                                                                   MOTION_ID::CH_RSM00);
        }
        mLostGuardNum = mChaseGuardNum = mCaughtGuardNum = 0;
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy->IsLiving() && enemy->GetCharaIdTable()->mSpecialType == SpecialEnemyBase::TYPE_CHASER) {
                switch (((ChaserGuard*)enemy)->GetState()) {
                case ChaserGuard::STATE_CAUGHT:
                    mCaughtGuardNum++;
                    mChaseGuardNum++;
                    break;
                case ChaserGuard::STATE_CHASE:
                case ChaserGuard::STATE_DETECT:
                    mChaseGuardNum++;
                    break;
                case ChaserGuard::STATE_LOST:
                    mLostGuardNum++;
                    break;
                }
            }
        }
    }
    if (mState == STATE_FOUND) {
        mFoundFrame++;
        GameTask::instance_->SetCameraTarget(mFoundPlayer);
    }

    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (mDirectionDraw != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_PLAY &&
        GetTargetPointId() > 0 &&
        !player->GetCrouch() && !player->IsHidingAtSide()) {
        atn::Vector3 position = player->GetPosition();
        atn::Vector3 direction = mTargetPosition - position;
        float distance = direction.GetLength();
        direction.Normalize();
        if (GetDirectionType() == 1) {
            direction.y = 0.0f;
        }
        atn::Vector3 offset = Config::Order()->mChase.mDirectionOffset;
        atn::Vector3 rotation;
        atn::Vector3 axis;
        atn::Vector3 offsetRotation;
        SetRotation(offsetRotation, direction);
        atn::Matrix3x4 axisMatrix;
        atn::Matrix3x4 offsetMatrix = atn::RotMatrixY(offsetRotation.y);
        offset.Transform(offsetMatrix);
        position += offset;

        SetRotation(rotation, direction);
        if (mDirectionType == 0) {
            position.y += (float)sin(atn::math::DegreeToRadian(3.0f * mEffFrame)) * 0.5f;
            position.y += 5.0f * -(float)sin(rotation.x);
            if (player->GetInWater()) {
                position.y += 5.0f;
            }
        }

        atn::Vector3 view = GetViewDirection(atn::RenderManager::instance_);
        atn::Vector3 up(0.0f, 1.0f, 0.0f);
        PSVECCrossProduct((const Vec*)&view, (const Vec*)&up, (Vec*)&axis);
        PSMTXRotAxisRad(axisMatrix.m, (const Vec*)&axis, Config::instance_->mChase.mDirectionAngle);
        mMarkMatrix = axisMatrix.GetPreMultiplied(atn::TransMatrix(position));
        mArrowMatrix =
            atn::EulerMatrix(rotation).GetPreMultiplied(axisMatrix).GetPreMultiplied(atn::TransMatrix(position));

        atn::EffectManager::instance_->GroupClrFlag(this, 0, atn::eff::NB_EMIT::FLAG_STOPPED);
        if (distance < 15.0f) {
            if (mEffFrame > 0.5f) {
                if (atn::EffectManager::instance_->GroupCheck(this, 0)) {
                    StopDirectionEff();
                }
                atn::eff::nbEffGroup(0, 0);
                PlayDirectionEff(mNearEffs[mDirectionType], mArrowMatrix);
                mEffFrame = 0.0f;
            }
        } else if (!atn::EffectManager::instance_->GroupCheck(this, 0)) {
            atn::eff::nbEffGroup(this, 0);
            if (mDirectionType != 0) {
                PlayDirectionEff(mMarkEffs[mDirectionType], mMarkMatrix);
            }
            PlayDirectionEff(mArrowEffs[mDirectionType], mArrowMatrix);
            mEffFrame = 1.0f;
        } else {
            mEffFrame += 1.0f;
        }
    } else if (atn::EffectManager::instance_->GroupCheck(this, 0)) {
        StopDirectionEff();
    }
}

void ChaseManager::Draw() {}

void ChaseManager::AddPlayer(int id) {
    if (id == 0) {
        mPlayers.push_back(PlayerManager::instance_->GetCharaTop());
    } else {
        PlayerTask* player = PlayerManager::instance_->FindByScriptId(id);
        mPlayers.push_back(player);
        player->StartChaseFollow();
    }
}

void ChaseManager::SetTarget(int pointId) {
    RemoveMiniMapIcon();
    const gs::WarpPoint* point = GameTask::instance_->FindPoint(pointId);
    if (point != 0) {
        mTargetPointId = pointId;
        mTargetPosition = point->mPosition;
        if (mDirectionDraw != 0) {
            AddMiniMapIcon();
        }
    } else {
        mTargetPointId = 0;
    }
}

void ChaseManager::SetDirectionDraw(int enable) {
    mDirectionDraw = enable;
    if (enable != 0 && mTargetPointId > 0) {
        AddMiniMapIcon();
    } else {
        RemoveMiniMapIcon();
    }
}

PlayerTask* ChaseManager::GetTargetPlayer(const atn::Vector3& position) {
    if (mFoundPlayer != 0) {
        return mFoundPlayer;
    }
    PlayerTask* nearest = 0;
    float minSquareDistance = 10000000000.0f;
    for (unsigned int i = 0; i < mPlayers.size(); i++) {
        PlayerTask* player = mPlayers[i];
        float squareDistance = (position - player->GetPosition()).GetSquareLength();
        if (squareDistance < minSquareDistance) {
            nearest = player;
            minSquareDistance = squareDistance;
        }
    }
    return nearest;
}

void ChaseManager::Pause() {
    if (mState != STATE_STOPPED) {
        mState = STATE_PAUSED;
    }
}

void ChaseManager::Restart() {
    if (mState != STATE_STOPPED) {
        mState = STATE_RUNNING;
        Start();
    }
}
