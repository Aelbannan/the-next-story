#include "Em316LastLaser.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "Event/CommonData.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include <boost/tokenizer.hpp>
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

Em316LastLaser::Em316LastLaser(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mUnk14BC(0), mActionTimer(0), mUnk14C4(0),
      mAppearStartPosition(0.0f, 0.0f, 0.0f), mAppearPosition(0.0f, 0.0f, 0.0f), mAppearMoveRate(0.25f),
      mLaserDirection(0.0f, 0.0f, 0.0f), mLaserTargetPosition(0.0f, 0.0f, 0.0f), mUnk1518(0.0f, 0.0f, 0.0f),
      mAttackWaitTimer(90), mDebugDisp(1), mDebugLog(0), mUnk15C8(4), mUnk15CC(8) {
    GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    Event::String path("database/chara/special/");
    Event::String name("db_em601_00_00.csv");
    typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;
    Event::String userData(point->mUserData);
    Tokenizer tokens(userData, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        }
    }
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mSk043f01Eff.LoadRequest("ef_sk043f_01.eff");
    mSk043c01Eff.LoadRequest("ef_sk043c_01.eff");
    mSk043aEfp.LoadRequest("ef_sk043a.efp");
    mSk043dEfp.LoadRequest("ef_sk043d.efp");
    mSk043eEfp.LoadRequest("ef_sk043e.efp");
    mUc066Efp.LoadRequest("ef_uc066.efp");
    mHomePosition = atn::constant::VEC3_ZERO;
}

Em316LastLaser::~Em316LastLaser() {
    mLaserTrace.Clear();
}

bool Em316LastLaser::Query() {
    if (!IsLoading() && !mParamFile.IsLoading() && !mSk043f01Eff.IsLoading() && !mSk043c01Eff.IsLoading() &&
        !mSk043aEfp.IsLoading() && !mSk043dEfp.IsLoading() && !mSk043eEfp.IsLoading() && !mUc066Efp.IsLoading()) {
        atn::MindowsFolder* folder = mMindows.CreateFolder("Bit");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        folder->AddBool("DebugLog", &mDebugLog, 0, 0);
        folder->AddFloat("AppearMoveRate", &mAppearMoveRate, 0.01f, 0.99f, 0.1f, 0, 0);
        folder->AddInt("ActionMode", &mActionMode, 1, 100, 1, 0, 0);
        folder->AddVector3("Pos", &mPosition, 1.0f, 100.0f, 1.0f, 0, 0);
        if (mParamFile.GetBuffer() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                if (strcmp(csv.GetNextCell(), "LaserID") == 0) {
                    mLaser = db::GetSkill(atoi(csv.GetNextCell()));
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_KYORO);
        mCharaFlags |= CHARA_FLAG_PASS_WALLS;
        mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_OTTOTTO | CharaParamBase::FLAG_NO_FALL);
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GUARD_BREAK | CharaStatus::COND_GATHERING_SLOW |
                                    CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mLaserTrace.mLineEffect = &mSk043f01Eff;
        mLaserTrace.mEndEffect = &mSk043c01Eff;
        mHomePosition = mPosition;
        return true;
    }
    return false;
}

inline atn::Vector3 Em316LastLaser::GetNodePosition(CharaTask* chara, const char* nodeName) {
    const atn::Matrix3x4* node = chara->GetModel()->GetNodeMatrix(nodeName);
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    if (node != 0) {
        position = node->GetTranslation();
    } else {
        position = chara->GetPosition();
        position.y += 10.0f;
    }
    return position;
}

inline float Em316LastLaser::GetDistance(CharaTask* chara, const char* nodeName) {
    atn::Vector3 position = GetNodePosition(chara, nodeName);
    return (mPosition - position).GetLength();
}

inline void Em316LastLaser::UpdateColliCapsule() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start;
    atn::Vector3 end;
    start = end = mPosition;
    end.y += 0.1f;
    mColliCapsule.Set(start, end, mCollisionRadius);
}

// The names of the next three are descriptive.
inline PlayerTask* Em316LastLaser::GetNearestPlayer() const {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    PlayerTask* nearest = 0;
    float nearestSquareLength = 1.0e16f;
    for (; player != 0; player = player->GetNext()) {
        if (player->IsLiving()) {
            float squareLength = (player->GetPosition() - mPosition).GetSquareLength();
            if (squareLength < nearestSquareLength) {
                nearest = player;
                nearestSquareLength = squareLength;
            }
        }
    }
    return nearest;
}

inline void Em316LastLaser::TurnTo(CharaTask* chara) {
    atn::Vector3 position(chara->GetPosition());
    mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
}

inline void Em316LastLaser::TurnToTarget() {
    if (mTarget != 0) {
        TurnTo(mTarget);
    }
}

void Em316LastLaser::Execute() {
    mAIData.mPrevTarget = mAIData.mTarget;
    if (mActionMode < ACTION_MODE_CHARGE || mActionMode > ACTION_MODE_LASER_END) {
        mTarget = GetNearestPlayer();
        mShowHateLine = 1;
    } else {
        mShowHateLine = 0;
    }
    mTargetMode = TARGET_MODE_NONE;
    mAIData.mTarget = mTarget;
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mLaserTrace.mActive) {
            mLaserTrace.Clear();
        }
        atn::EffectManager::instance_->GroupClear(this, 1000, 0);
        atn::EffectManager::instance_->GroupClear(this, 101, 0);
        atn::EffectManager::instance_->GroupClear(this, 102, 0);
    } else if (mTarget != 0) {
        mAttackWaitTimer--;
        switch (mActionMode) {
            case ACTION_MODE_DEAD:
                ControlDead();
                break;
            case ACTION_MODE_APPEAR:
                if (mActionTimer >= 60) {
                    StartDefaultMode();
                    mAttackWaitTimer = rand() % 90 + 15;
                }
                break;
            case ACTION_MODE_CHARGE:
                if (mActionTimer >= 60) {
                    atn::EffectManager::instance_->GroupClear(this, 101, 0);
                    StartLaser();
                }
                break;
            case ACTION_MODE_LASER:
                UpdateLaser();
                break;
            case ACTION_MODE_LASER_END:
                if (mActionTimer > 50) {
                    StartDefaultMode();
                    atn::EffectManager::instance_->GroupClear(this, 102, 0);
                }
                break;
            default:
                TurnToTarget();
                if (mTarget != 0) {
                    float distance = GetDistance(mTarget, "spine1");
                    if (mAttackWaitTimer < 0) {
                        StartLaser();
                    }
                }
                break;
        }
    }
    UpdateStatus();
    Update();
    UpdateColliCapsule();
    if (mLaserTrace.mActive) {
        atn::Vector3 direction(0.0f, 0.0f, 10000.0f);
        direction.Transform(atn::EulerMatrix(mRotation));
        atn::Vector3 end = mPosition + direction;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, mPosition, end,
                                                      atn::ColliAttribute::FLAG_PASS_SHOT |
                                                      atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0)) {
            end = entry.mPosition;
            mLaserTrace.MoveEnd(entry.mPosition, entry.mNormal);
        }
    }
    mLaserTrace.Update();
}

void Em316LastLaser::Draw() {
    DrawRegister();
}

void Em316LastLaser::Damaged(AttackInfo& info, int unused) {
    ApplyDamage(info);
    DamagedSub(info);
}

inline void Em316LastLaser::StartFall() {
    ClearCounter();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::EffectManager::instance_->GroupClear(this, 1000, 0);
    mFallMove = mPushVelocity.GetNormalize() * 2.0f;
    mFallMove.y *= 0.5f;
    if (mFallMove.y > 0.0f) {
        mFallMove.y = 0.0f;
    }
    mFallAcceleration = Config::instance_->GetGravity() * atn::RenderConfig::instance_->GetFrameStep() * 1.5f;
    AddDefeatExp();
    atn::EffectManager::instance_->GroupClear(this, 101, 0);
    atn::eff::nbEffGroup(this, 102);
    atn::EffectManager::instance_->PlayEfp(mSk043eEfp, &mModel, 1.0f);
    mLaserTrace.mActive = 0;
}

void Em316LastLaser::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        StartFall();
    }
}

inline void Em316LastLaser::Appear(const atn::Vector3& position, const atn::Vector3& offset) {
    ClearCounter();
    mActionMode = ACTION_MODE_APPEAR;
    SetControlMode(CONTROL_MODE_ACTION);
    mAppearStartPosition = position;
    mAppearPosition = position + offset;
    mPosition = position;
    atn::EffectManager::instance_->PlayEfp(mUc066Efp, &mModel, 1.0f);
}

void Em316LastLaser::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    Appear(position, offset);
}

void Em316LastLaser::ControlDead() {
    if (mActionTimer >= 120) {
        mStatus.ResetHpMp();
        Appear(mHomePosition, atn::constant::VEC3_ZERO);
    } else {
        mFallMove.y += mFallAcceleration;
    }
    mPosition += mFallMove;
}

inline void Em316LastLaser::EndLaser() {
    atn::EffectManager::instance_->GroupClear(this, 101, 0);
    ClearCounter();
    mActionMode = ACTION_MODE_LASER_END;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::eff::nbEffGroup(this, 102);
    atn::EffectManager::instance_->PlayEfp(mSk043eEfp, &mModel, 1.0f);
    mLaserTrace.mActive = 0;
    mAttackWaitTimer = rand() % 90 + 15;
}

void Em316LastLaser::UpdateLaser() {
    if (mActionTimer > 90) {
        EndLaser();
    } else {
        mLaserTargetPosition += mLaserMoveDirection * 1.0f;
        mLaserDirection = mLaserTargetPosition - mPosition;
        mLaserDirection.Normalize();
        mRotation = atn::GetRotationFromDirection(mLaserDirection);
        atn::Vector3 direction(0.0f, 0.0f, 10000.0f);
        direction.Transform(atn::EulerMatrix(mRotation));
        atn::Vector3 end = mPosition + direction;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, mPosition, end, atn::ColliList::QUERY_ONLY_CHARA,
                                                      &mColliCapsule, 0)) {
            if (entry.mOwner != 0 &&
                (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA) {
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_DEFENSE_LASER);
                CharaTask* chara = (CharaTask*)entry.mOwner->GetOwner();
                if (!chara->IsIgnoreHit(mHitId, skill)) {
                    atn::Vector3 rotation = atn::GetRotationFromDirection(-direction);
                    BattleTask::instance_->ApplyBulletHit(this, chara, 0, skill, mHitId, entry.mPosition,
                                                          mLaserDirection, 0.1f, 15);
                    BattleTask::instance_->PlayHitEfp(entry.mPosition, rotation, skill->mHitEffectType, 0);
                    atn::SE::Play("SE_BTCOM_006", entry.mPosition, 1.0f, 0, -1);
                }
            }
        }
    }
}

void Em316LastLaser::ClearCounter() {
    mUnk14BC = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

void Em316LastLaser::StartDefaultMode() {
    ClearCounter();
    mActionMode = ACTION_MODE_NORMAL;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::EffectManager::instance_->GroupClear(this, 1000, 0);
    atn::EffectManager::instance_->GroupClear(this, 101, 0);
    atn::EffectManager::instance_->GroupClear(this, 102, 0);
}

void Em316LastLaser::StartLaser() {
    ClearCounter();
    StoreActionMode(ACTION_MODE_LASER);
    SetControlMode(CONTROL_MODE_ACTION);
    atn::EffectManager::GetInstance()->SetGroup(this, 101);
    atn::EffectManager::GetInstance()->PlayEfp(mSk043dEfp, &mModel, 1);
    atn::Vector3 direction = mTarget->GetPosition() - mPosition;
    direction.Normalize();
    mLaserMoveDirection = direction;
    mLaserMoveDirection.y = 0.0f;
    mLaserMoveDirection.Normalize();
    mLaserTargetPosition = mTarget->GetPosition() - mLaserMoveDirection * 40.0f;
    direction = (mLaserTargetPosition - mPosition).GetNormalize();
    atn::Vector3 end = mPosition + direction * 1000.0f;
    atn::ColliResult entry;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, mPosition, end,
                                                      atn::ColliAttribute::FLAG_PASS_SHOT |
                                                      atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0)) {
        mLaserTrace.Start(entry.mPosition, entry.mNormal);
        mRotation = atn::GetRotationFromDirection((entry.mPosition - mPosition).GetNormalize());
    } else {
        StartDefaultMode();
    }
}

LaserTrace::LaserTrace()
    : mActive(0), mLineEffect(0), mPosition(0.0f, 0.0f, 0.0f), mNormal(0.0f, 1.0f, 0.0f), mLastLine(0) {
    mLines.clear();
}

LaserTrace::~LaserTrace() {
    Clear();
}

inline void LaserTrace::Clear() {
    mActive = 0;
    mLastLine = 0;
    for (std::vector<Line*>::iterator it = mLines.begin(); it != mLines.end();) {
        atn::EffectManager::instance_->GroupClear(*it, 0, 0);
        delete *it;
        it = mLines.erase(it);
    }
    if (atn::EffectManager::instance_->GroupCheck(this, 0)) {
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
    }
    mSound.Stop(0, 0);
}

void LaserTrace::Start(const atn::Vector3& position, const atn::Vector3& normal) {
    Clear();
    mActive = 1;
    mPosition = position;
    mNormal = normal;
    AddLine(position);
    mLastLine = mLines.back();
    mSound = atn::SE::Play("SE_DG040_009", position, 1.0f, 0, -1);
}

void LaserTrace::AddLine(const atn::Vector3& position) {
    Line* line = new (MEMORY_TAG_1, "", "", 0) Line;
    line->mStart = mPosition;
    line->mDirection = position - mPosition;
    line->mLength = line->mDirection.GetLength();
    if (!(atn::Abs(line->mLength) < FLT_EPSILON)) {
        line->mDirection.Normalize();
    }
    line->mLife = 30;
    line->mMatrix = atn::TransMatrix(position);
    line->mMatrix.Rotate(atn::GetRotationFromDirection(line->mDirection));
    line->mMatrix.Scale(1.0f, 1.0f, line->mLength / 10.0f);
    mLines.push_back(line);
    if (mLineEffect != 0) {
        atn::eff::nbEffGroup(line, 0);
        atn::EffectManager::instance_->PlayEx(mLineEffect, -1, 5, &line->mMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
    }
}

void LaserTrace::MoveEnd(const atn::Vector3& position, const atn::Vector3& normal) {
    if (!mActive) {
        if (atn::EffectManager::GetInstance()->GroupCheck(this, 0)) {
            atn::EffectManager::GetInstance()->GroupClear(this, 0, 0);
        }
        return;
    }
    if (!atn::EffectManager::GetInstance()->GroupCheck(this, 0)) {
        atn::EffectManager::GetInstance()->SetGroup(this, 0);
        atn::EffectManager::GetInstance()->PlayEx(mEndEffect, -1, 6, &mPosition, 0, 0, 1.0f, 0, 0, -1, 1);
    }
    atn::Vector3 move = position - mLastLine->mStart;
    float length = move.GetLength();
    if (length < 0.0001f) {
        return;
    }
    bool isNew = false;
    if (move.GetNormalize().Dot(normal) > 0.0001f) {
        isNew = true;
    }
    if (mLastLine->mLength > 0.0f && move.GetNormalize().Dot(mLastLine->mDirection) < 0.99f) {
        isNew = true;
    }
    if (mLastLine->mLength >= 12.0f) {
        isNew = true;
    }
    if (!isNew) {
        if (mLastLine->mLength <= 0.0f) {
            mLastLine->mDirection = move.GetNormalize();
        }
        mLastLine->mLength = length;
        mLastLine->mMatrix = atn::TransMatrix(mLastLine->mStart);
        mLastLine->mMatrix.Rotate(atn::GetRotationFromDirection(mLastLine->mDirection));
        mLastLine->mMatrix.Scale(1.0f, 1.0f, mLastLine->mLength / 10.0f);
        mLastLine->mLife = 30;
    } else {
        AddLine(position);
        mLastLine = mLines.back();
    }
    mSound.SetPosition(position);
    mPosition = position;
    mNormal = normal;
}

inline void LaserTrace::Update() {
    if (!mActive) {
        if (atn::EffectManager::instance_->GroupCheck(this, 0)) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        mSound.Stop(10, 0);
    }
    for (std::vector<Line*>::iterator it = mLines.begin(); it != mLines.end();) {
        (*it)->mLife--;
        if ((*it)->mLife <= 0) {
            atn::EffectManager::instance_->GroupClear(*it, 0, 0);
            delete *it;
            it = mLines.erase(it);
        } else {
            ++it;
        }
    }
}
