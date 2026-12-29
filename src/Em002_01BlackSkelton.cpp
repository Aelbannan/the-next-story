#include "Em002_01BlackSkelton.h"

#include <math.h>

#include "BattleTask.h"
#include "FriendManager.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "PlayerTask.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "chr/ControlBase.h"
#include "db/CharaParam.h"
#include "gmk/Coffin.h"

// Local flag that is set to the id of the character. The names are descriptive.
struct CharaFlag {
    int mFlag;     // +0x00
    int mCharaId;  // +0x04
};

static const CharaFlag sCharaFlags[3][6] = {
    {{200, db::CHARA_ID_YURIS},
     {201, db::CHARA_ID_QUARK},
     {202, 0},
     {203, db::CHARA_ID_LOTTA},
     {204, db::CHARA_ID_JACKAL},
     {205, 0}},
    {{200, 0},
     {201, db::CHARA_ID_YURIS},
     {202, db::CHARA_ID_QUARK},
     {203, 0},
     {204, db::CHARA_ID_LOTTA},
     {205, db::CHARA_ID_JACKAL}},
    {{200, db::CHARA_ID_JACKAL},
     {201, 0},
     {202, db::CHARA_ID_YURIS},
     {203, db::CHARA_ID_QUARK},
     {204, 0},
     {205, db::CHARA_ID_LOTTA}},
};

inline void Em002_01BlackSkelton::ChangeAction(int action) {
    mActionState = 0;
    mUnk14B4 = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = action;
}

inline void Em002_01BlackSkelton::StartWait() {
    ChangeAction(ACTION_MODE_NORMAL);
    mDeadDone = 1;
    mInactive = 1;
    mSearchTimer = 60;
}

Em002_01BlackSkelton::Em002_01BlackSkelton(atn::Task* parent, int charaId)
    : EnemyTask(parent, charaId), mDragTargetPlayer(0), mSearchTimer(0) {
    mDraggedPlayers.clear();
    mUc023Efp.LoadRequest("/effect/ef_uc023.efp");
}

Em002_01BlackSkelton::~Em002_01BlackSkelton() {}

bool Em002_01BlackSkelton::Query() {
    if (!IsLoading() && !mUc023Efp.IsLoading()) {
        StartWait();
        mShowHateLine = 0;
        mDraggedPlayers.clear();
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
        mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS;
        mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
        mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
        mStatus.mImmuneCondition |= CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
        mCharaFlags |= CHARA_FLAG_NO_SLIP;
        return true;
    }
    return false;
}

void Em002_01BlackSkelton::Execute() {
    UpdateStatus();
    int visible = 0;
    if (mAIData.mBattleMode == 0) {
        mPosition = atn::Vector3(0.0f, 1000.0f, 0.0f);
        CalcBaseMatrix();
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(CONTROL_MODE_NONE);
        mDraggedPlayers.clear();
    } else if (mAIData.mBattleMode == 1) {
        switch (mActionMode) {
        case ACTION_MODE_NORMAL:
            UpdateSearch();
            break;
        case ACTION_MODE_APPEAR:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) && mDragTargetPlayer != 0) {
                ChangeAction(ACTION_MODE_DRAG);
                StartDragging(mDragTargetPlayer);
                switch (db::GetPlayerTypeFromCharaId(mDragTargetPlayer->GetCharaId())) {
                case db::PLAYER_TYPE_QUARK:
                    GameTask::instance_->SetLocalFlag(240, 1);
                    break;
                case db::PLAYER_TYPE_JACKAL:
                    GameTask::instance_->SetLocalFlag(241, 1);
                    break;
                case db::PLAYER_TYPE_YURIS:
                    GameTask::instance_->SetLocalFlag(242, 1);
                    break;
                case db::PLAYER_TYPE_LOTTA:
                    GameTask::instance_->SetLocalFlag(243, 1);
                    break;
                }
            }
            visible = 1;
            break;
        case ACTION_MODE_DRAG:
            UpdateDrag();
            visible = 1;
            break;
        case ACTION_MODE_ENTER_COFFIN:
            UpdateEnterCoffin();
            visible = 1;
            break;
        case ACTION_MODE_VANISH:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                if (mDeadTime > 0) {
                    mDeadTime--;
                    if (mDeadTime == 15) {
                        BattleTask::instance_->PlayVanishEfp(&mModel);
                        StopModelEfp(1);
                    }
                } else {
                    StartWait();
                }
            }
            visible = 1;
            break;
        }
    }
    mStatus.ClearCondition(CharaStatus::COND_DEAD);
    GameTask::instance_->SetLocalFlag(7, visible);
    if (visible) {
        mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
    } else {
        mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
    }
    std::vector<PlayerTask*>::iterator it = mDraggedPlayers.begin();
    while (it != mDraggedPlayers.end()) {
        if (!(*it)->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            it = mDraggedPlayers.erase(it);
        } else {
            ++it;
        }
    }
    Update();
}

void Em002_01BlackSkelton::Draw() {
    if (mActionMode != ACTION_MODE_NORMAL) {
        DrawRegister();
    }
}

void Em002_01BlackSkelton::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_NORMAL || mActionMode == ACTION_MODE_ENTER_COFFIN ||
        mActionMode == ACTION_MODE_VANISH) {
        return;
    }
    info.mIsPopupShown = 0;
    info.mHitEffectType = -1;
    info.mEffectKind = AttackInfo::EFFECT_KIND_HIT;
    DamagedSub(info);
}

void Em002_01BlackSkelton::DamagedSub(AttackInfo& info) {
    StartVanish(1);
}

void Em002_01BlackSkelton::SaveDraggedChara(CharaTask* chara) {
    int index = GameTask::instance_->GetLocalFlag(206);
    if (index < 0) {
        index = 0;
    }
    if (index > 2) {
        index = 2;
    }
    int charaId = chara->GetCharaId();
    const CharaFlag* flags = sCharaFlags[index];
    bool found = false;
    for (int i = 0; i < 6; i++) {
        if (charaId == flags[i].mCharaId) {
            GameTask::instance_->SetLocalFlag(flags[i].mFlag, charaId);
            found = true;
            break;
        }
    }
    if (found) {
        int count = GameTask::instance_->GetLocalFlag(35);
        if (count == 0) {
            for (int i = 0; i < 6; i++) {
                if (charaId != flags[i].mCharaId) {
                    GameTask::instance_->SetLocalFlag(flags[i].mFlag, 0);
                }
                // BUG: the empty entries of sCharaFlags are 0, so this is never true.
                if (flags[i].mCharaId < 0) {
                    GameTask::instance_->SetLocalFlag(flags[i].mFlag, 25);
                }
            }
        }
        GameTask::instance_->SetLocalFlag(35, count + 1);
    }
}

void Em002_01BlackSkelton::UpdateSearch() {
    mPosition = atn::Vector3(0.0f, 1000.0f, 0.0f);
    CalcBaseMatrix();
    if (mSearchTimer > 0) {
        mSearchTimer--;
        return;
    }
    PlayerTask* target = 0;
    for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
        bool dragged = false;
        for (unsigned int i = 0; i < mDraggedPlayers.size(); i++) {
            if (mDraggedPlayers[i] == chara) {
                dragged = true;
            }
        }
        if (!dragged && chara->IsRunning() &&
            !chara->IsUntargetable() && chara->GetAiNo() != 0 &&
            chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) && chara->IsControlEnd()) {
            target = chara;
            break;
        }
    }
    if (target != 0) {
        GimmickCommon* nearest = 0;
        float nearestSquareLength = 1.0e16f;
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            if (gimmick->IsActive() && gimmick->GetKind() == GimmickCommon::KIND_SKELTONS_MIRROR) {
                float squareLength = (gimmick->GetPosition() - target->GetPosition()).GetSquareLength();
                if (squareLength < nearestSquareLength) {
                    nearest = gimmick;
                    nearestSquareLength = squareLength;
                }
            }
        }
        if (nearest != 0) {
            StartAppearBefore(target, nearest);
        }
    }
}

void Em002_01BlackSkelton::UpdateDrag() {
    if (mActionState == 0) {
        if (mControl && mControl->Execute()) {
            mControl.reset();
        }
        if (mControl.get() == 0) {
            if (mCoffin != 0 && mDragTarget != 0) {
                mActionState = 1;
                atn::Vector3 position(0.0f, 0.0f, 5.0f);
                position.Transform(atn::RotMatrix('y', mCoffin->mRotation.y));
                position += mCoffin->GetPosition();
                MoveToPosition(position, 0, -1.0f * mCoffin->mRotation.y, -1.0f);
            } else {
                StartVanish(0);
            }
        }
    } else if (mActionState == 1) {
        atn::Vector3 rotation = mRotation;
        mPointMove.Update();
        atn::Vector3 velocity = mPointMove.GetMoveVector();
        float speed = velocity.GetLength();
        if (speed > 1.0f) {
            rotation = atn::GetRotationFromDirection(velocity.GetNormalize());
            ControlActionSub(speed, rotation, 1.0f, 0);
        } else {
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            ChangeAction(ACTION_MODE_ENTER_COFFIN);
            gmk::ScriptParam param(gmk::Coffin::STATE_OPENING);
            mCoffin->ScriptTrigger(&param);
        }
    }
}

void Em002_01BlackSkelton::UpdateEnterCoffin() {
    atn::Vector3 position(0.0f, 0.0f, -50.0f);
    position.Transform(atn::RotMatrix('y', mCoffin->mRotation.y));
    position += mCoffin->GetPosition();
    atn::Vector3 move(position.x - mPosition.x, 0.0f, position.z - mPosition.z);
    float length = move.GetLength();
    if (length > 0.0001f) {
        if (length > 0.4f) {
            move.Normalize();
            move *= 0.4f;
        }
        mPosition += move;
        mRotation = atn::GetRotationFromDirection(move.GetNormalize());
        mRotation.y += M_PI;
    } else {
        mDragTarget->GetStatus()->ResetHpMp();
        switch (db::GetPlayerTypeFromCharaId(mDragTarget->GetCharaId())) {
        case db::PLAYER_TYPE_QUARK:
            GameTask::instance_->SetLocalFlag(30, 1);
            break;
        case db::PLAYER_TYPE_JACKAL:
            GameTask::instance_->SetLocalFlag(31, 1);
            break;
        case db::PLAYER_TYPE_YURIS:
            GameTask::instance_->SetLocalFlag(32, 1);
            break;
        case db::PLAYER_TYPE_LOTTA:
            GameTask::instance_->SetLocalFlag(33, 1);
            break;
        }
        SaveDraggedChara(mDragTarget);
        StartVanish(0);
    }
}

void Em002_01BlackSkelton::StartAppearBefore(PlayerTask* chara, GimmickCommon* gimmick) {
    if (chara == 0) {
        return;
    }
    ChangeAction(ACTION_MODE_APPEAR);
    mDragTargetPlayer = chara;
    mCoffin = gimmick;
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    mDeadDone = 0;
    mInactive = 0;
    mStatus.ResetHpMp();
    atn::Vector3 offset(0.0f, 0.0f, 12.0f);
    offset.Transform(atn::RotMatrix('y', chara->GetRotation().y));
    mRotation = chara->GetRotation();
    mRotation.y += M_PI;
    mPosition = chara->GetPosition() + offset;
    Update();
    gmk::ScriptParam param(gmk::Coffin::STATE_OPEN_START);
    mCoffin->ScriptTrigger(&param);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_APA00A, 1.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, 1.0f);
    atn::EffectManager::instance_->PlayEfp(mUc023Efp, &mModel, 1.0f);
}

void Em002_01BlackSkelton::StartVanish(int damaged) {
    ChangeAction(ACTION_MODE_VANISH);
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mLookTarget = 0;
    mDeadTime = 30;
    if (damaged && GameTask::instance_ != 0 && GameTask::instance_->IsBattle()) {
        BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_ENEMY_DEAD, this, 0, 0);
    }
    if (mDragTarget != 0) {
        ReleaseDragged();
        if (mDragTargetPlayer != 0) {
            mDraggedPlayers.push_back(mDragTargetPlayer);
        }
    }
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, 1.0f);
    gmk::ScriptParam param(gmk::Coffin::STATE_OPEN_REQUEST);
    mCoffin->ScriptTrigger(&param);
    mDragTargetPlayer = 0;
    mCoffin = 0;
}
