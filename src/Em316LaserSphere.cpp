#include "Em316LaserSphere.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "Event/CommonData.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include <boost/tokenizer.hpp>
#include "chr/ControlMagic.h"
#include "chr/ControlStickByQuark.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"
#include "std/vector.h"

float Em316LaserSphere::mTurnAngle = atn::math::DegreeToRadian(70.0f);
int Em316LaserSphere::mIsCountUpdated;

static const char* const sSoundName[4] = {
    "SE_EM601_006",
    "SE_EM601_002",
    "SE_EM601_006",
    "SE_EM601_004",
};

Em316LaserSphere::Em316LaserSphere(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTargetChara(0), mUnk14BC(0), mActionTimer(0), mUnk14C4(0), mOwnerSphereNo(0),
      mOwnerSphereNum(1), mTarget(-1), mTargetPlayer(0), mUnk14D8(0.0f, 0.0f, 0.0f), mAppearPosition(0.0f, 0.0f, 0.0f),
      mAppearMoveRate(0.25f), mUnk14F4(0.0f, 0.0f, 0.0f), mMoveLengthBase(25.0f), mMoveTimer(0), mTurnTarget(0),
      mUnk153C(0), mFallMove(0.0f, 0.0f, 0.0f), mLaserDirection(0.0f, 0.0f, 0.0f),
      mLaserStartPosition(0.0f, 0.0f, 0.0f), mAttackWaitTimer(60), mUnk1578(0), mLaserTarget(0), mLaserWait(60),
      mMoveWait(15), mDebugDisp(0), mDebugLog(0), mUnk1C98(4), mUnk1C9C(8) {
    Event::String path("database/chara/special/");
    Event::String name("db_em601_00_00.csv");
    typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;
    Event::String userData(point->mUserData);
    Tokenizer tokens(userData, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        } else if (strncmp(it->c_str(), "target=", 7) == 0) {
            mTarget = atn::atoi(it->c_str() + 7);
        }
    }
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mUc066Efp.LoadRequest("ef_uc066.efp");
    mSk043c01Eff.LoadRequest("ef_sk043c_01.eff");
    mSk043aEfp.LoadRequest("ef_sk043a.efp");
    mSk043g01Eff.LoadRequest("ef_sk043g_01.eff");
    mSk043g02Eff.LoadRequest("ef_sk043g_02.eff");
    for (int i = 0; i < 3; i++) {
        mAfterimageModels[i].LoadRequest("em316_00_bs00.model", 0);
    }
    mNoMagicCircle = 1;
}

bool Em316LaserSphere::Query() {
    for (int i = 0; i < 3; i++) {
        if (mAfterimageModels[i].IsLoading()) {
            return false;
        }
    }
    if (!IsLoading() && !mParamFile.IsLoading() && !mUc066Efp.IsLoading() && !mSk043c01Eff.IsLoading() &&
        !mSk043aEfp.IsLoading() && !mSk043g01Eff.IsLoading() && !mSk043g02Eff.IsLoading()) {
        atn::MindowsFolder* folder = mMindows.CreateFolder("Bit");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        folder->AddInt("LaserWait", &mLaserWait, 1, 10000, 1, 0, 0);
        folder->AddInt("MoveWait", &mMoveWait, 1, 10000, 1, 0, 0);
        folder->AddBool("DebugLog", &mDebugLog, 0, 0);
        folder->AddFloat("AppearMoveRate", &mAppearMoveRate, 0.01f, 0.99f, 0.1f, 0, 0);
        folder->AddInt("ActionMode", &mActionMode, 1, 100, 1, 0, 0);
        folder->AddVector3("Pos", &mPosition, 1.0f, 100.0f, 1.0f, 0, 0);
        if (mParamFile.GetBuffer() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "LaserID") == 0) {
                    mLaser = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "TackleID") == 0) {
                    mTackle = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "MoveWait") == 0) {
                    mMoveWait = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "LaserWait") == 0) {
                    mLaserWait = atoi(csv.GetNextCell());
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SILENCE | CharaStatus::COND_SLOW |
                                    CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY |
                                    CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GUARD_BREAK | CharaStatus::COND_GATHERING_SLOW |
                                    CharaStatus::COND_SLIP;
        if (mTarget <= 0) {
            mTargetPlayer = PlayerManager::instance_->GetCharaTop();
        } else {
            mTargetPlayer = PlayerManager::instance_->FindByScriptId(mTarget);
        }
        mCharaFlags |= CHARA_FLAG_PASS_WALLS;
        for (int i = 0; i < 3; i++) {
            mAfterimageModels[i].SetMaterialState(atn::Material::MODE_SEMI, 0, 0, 0, 0);
            atn::ModelBase& model = mAfterimageModels[i];
            model.SetColor(atn::Color(1.0f, 1.0f, 1.0f, atn::Lerp(1.0f, 0.0f, (i + 1) / 4.0f)));
            mAfterimageModels[i].SetAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
        }
        return true;
    }
    return false;
}

void Em316LaserSphere::Execute() {
    for (int i = 2; i >= 0; i--) {
        mAfterimageModels[i].SetMatrix(i == 0 ? mModel.GetMatrix() : mAfterimageModels[i - 1].GetMatrix());
        mAfterimageModels[i].CalcMatrixStack(0, 0);
    }
    SelectTarget();
    mActionTimer++;
    mAttackWaitTimer--;
    mMoveTimer++;
    if (mAIData.mBattleMode == 0 || mTargetChara == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
    } else {
        if (mTargetChara != 0) {
            switch (mActionMode) {
                case ACTION_MODE_MOVE:
                case ACTION_MODE_STAGGER:
                    UpdateMoveBetween();
                    break;
                case ACTION_MODE_DEAD:
                    ControlDead();
                    break;
                case ACTION_MODE_APPEAR:
                    UpdateFirstMove();
                    break;
                case ACTION_MODE_TURN_AROUND:
                    UpdateTurnAround();
                    break;
                case ACTION_MODE_CHARGE:
                    UpdateCharge();
                    break;
                case ACTION_MODE_LASER:
                    UpdateLaser();
                    break;
                case ACTION_MODE_STAGGER_END:
                    UpdateStaggerEnd();
                    break;
                default:
                    fn_80318F98();
                    SelectAction();
                    break;
            }
        }
        if (mActionMode != ACTION_MODE_DEAD && mActionMode != ACTION_MODE_STAGGER_END &&
            mActionMode != ACTION_MODE_STAGGER) {
            FindAttackingPlayer();
        }
        if (!mIsCountUpdated) {
            CountPlayerSpheres();
            mIsCountUpdated = 1;
        }
        if (mStatus.IsSlow() ||
            (mStatus.mCondition & CharaStatus::COND_GATHERING_SLOW) == CharaStatus::COND_GATHERING_SLOW ||
            (mStatus.mCondition & CharaStatus::COND_STOP) == CharaStatus::COND_STOP) {
            atn::Material* material = mModel.FindMaterial("em316_light");
            atn::Color color(material->GetMatColor());
            color.r = MAX(0.2f, color.r - 0.1f);
            color.g = MAX(0.2f, color.g - 0.1f);
            color.b = MAX(0.2f, color.b - 0.1f);
            material->SetMatColor(atn::ToGXColor(color));
        } else {
            atn::Material* material = mModel.FindMaterial("em316_light");
            atn::Color color(material->GetMatColor());
            color.r = MIN(0.6f, color.r + 0.1f);
            color.g = MIN(0.6f, color.g + 0.1f);
            color.b = MIN(0.6f, color.b + 0.1f);
            material->SetMatColor(atn::ToGXColor(color));
        }
        for (int i = 2; i >= 0; i--) {
            atn::Material* material = mAfterimageModels[i].FindMaterial("em316_light");
            material->SetMatColor(mModel.FindMaterial("em316_light")->GetMatColor());
        }
    }
    TurnToTarget();
    UpdateStatus();
    Update();
    UpdateColliCapsule();
}

void Em316LaserSphere::Draw() {
    mIsCountUpdated = 0;
    DrawRegister();
    for (int i = 0; i < 3; i++) {
        if ((mModel.GetMatrix().GetTranslation() - mAfterimageModels[i].GetMatrix().GetTranslation())
                .GetSquareLength() > 25.0f) {
            mAfterimageModels[i].DrawRegister();
        }
    }
}

void Em316LaserSphere::Damaged(AttackInfo& info, int unused) {
    info.mForce *= 0.0f;
    ApplyDamage(info);
    DamagedSub(info);
}

inline void Em316LaserSphere::StartStagger() {
    ClearCounter();
    mActionMode = ACTION_MODE_STAGGER;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::Vector3 position = GetSpinePosition(mTargetChara);
    mMoveStart = mPosition;
    mMoveEnd = mPosition;
    if (mMoveEnd.y > position.y) {
        mMoveEnd.y = position.y;
    }
    mMoveRate = 0.0f;
}

void Em316LaserSphere::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        StartDeath();
    } else if (info.mSkill != 0 && info.mSkill->mCondition.Check(CharaStatus::COND_GATHERING_SLOW)) {
        StartStagger();
    } else {
        StartDefaultMode();
    }
}

inline void Em316LaserSphere::Appear(const atn::Vector3& position, const atn::Vector3& offset) {
    ClearCounter();
    mActionMode = ACTION_MODE_APPEAR;
    SetControlMode(CONTROL_MODE_ACTION);
    mUnk14D8 = position + offset;
    mPosition = mAppearPosition = position + offset;
    if (!offset.IsZero()) {
        mRotation = atn::GetRotationFromDirection(offset);
    }
    atn::EffectManager::instance_->PlayEfp(mUc066Efp, &mModel, 1.0f);
    atn::SE::Play(sSoundName[0], 1.0f, 0, -1);
}

void Em316LaserSphere::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    Appear(position, offset);
}

void Em316LaserSphere::CountPlayerSpheres() {
    std::vector<Em316LaserSphere*> spheres;
    spheres.clear();
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (enemy->IsLiving() &&
            (enemy->GetSpecialType() == SpecialEnemyBase::TYPE_EM316 ||
             enemy->GetSpecialType() == SpecialEnemyBase::TYPE_EM601_BIT)) {
            Em316LaserSphere* sphere = (Em316LaserSphere*)enemy;
            bool isInserted = false;
            for (std::vector<Em316LaserSphere*>::iterator it = spheres.begin(); it != spheres.end(); ++it) {
                int charaId = sphere->GetOwnerPlayer()->GetCharaId();
                if ((*it)->GetOwnerPlayer()->GetCharaId() >= charaId) {
                    spheres.insert(it, sphere);
                    isInserted = true;
                    break;
                }
            }
            if (!isInserted) {
                spheres.push_back(sphere);
            }
        }
    }
    int count = 0;
    int charaId = -1;
    std::vector<int> counts;
    for (unsigned int i = 0; i < spheres.size(); i++) {
        Em316LaserSphere* sphere = spheres[i];
        if (charaId != sphere->GetOwnerPlayer()->GetCharaId()) {
            sphere->mUnk14C4 = 0;
            count = 0;
            sphere->mOwnerSphereNo = 0;
            counts.push_back(1);
        } else {
            count++;
            counts[counts.size() - 1]++;
            sphere->mUnk14C4 = 1;
            sphere->mOwnerSphereNo = count;
        }
        charaId = sphere->GetOwnerPlayer()->GetCharaId();
    }
    charaId = -1;
    int index = -1;
    for (unsigned int i = 0; i < spheres.size(); i++) {
        Em316LaserSphere* sphere = spheres[i];
        if (charaId != sphere->GetOwnerPlayer()->GetCharaId()) {
            index++;
            sphere->mOwnerSphereNum = counts[index];
        } else {
            sphere->mOwnerSphereNum = counts[index];
        }
        charaId = sphere->GetOwnerPlayer()->GetCharaId();
    }
}

void Em316LaserSphere::SelectTarget() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (player->GetAttractHate()) {
        mAIData.mPrevTarget = mAIData.mTarget;
        mTargetMode = TARGET_MODE_NONE;
        mTargetChara = player;
        mAIData.mTarget = mTargetChara;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTargetChara = mAIData.mTarget;
    }
    if (mTargetChara == 0) {
        mTargetChara = mTargetPlayer;
    }
}

inline void Em316LaserSphere::StartCharge() {
    ClearCounter();
    mActionMode = ACTION_MODE_CHARGE;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::eff::nbEffGroup(this, 1000);
    atn::EffectManager::instance_->PlayEfp(mSk043aEfp, &mModel, 1.0f);
}

inline void Em316LaserSphere::StartMove() {
    ClearCounter();
    mActionMode = ACTION_MODE_MOVE;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::Vector3 position = GetSpinePosition(mTargetChara);
    mMoveStart = mPosition;
    mMoveEnd = GetMovePosition(mTargetChara);
    mMoveRate = 0.0f;
    atn::SE::Play(sSoundName[2], mPosition, 1.0f, 0, -1);
}

void Em316LaserSphere::SelectAction() {
    if (mTargetChara == 0) {
        return;
    }
    atn::Vector3 position = GetSpinePosition(mTargetChara);
    float distance = (mPosition - position).GetLength();
    if (mAttackWaitTimer < 0) {
        StartCharge();
    } else {
        int wait = mMoveWait;
        wait += rand() % mMoveWait;
        if (mStatus.IsSlow() ||
            mStatus.CheckCondition(CharaStatus::COND_GATHERING_SLOW)) {
            wait *= 3;
        }
        if (mMoveTimer > wait) {
            StartMove();
        }
    }
}

void Em316LaserSphere::UpdateColliCapsule() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start;
    atn::Vector3 end;
    start = end = mPosition;
    end.y += 0.1f;
    mColliCapsule.Set(start, end, mCollisionRadius);
}

// Moves from mMoveStart to mMoveEnd. Returns true at the end.
bool Em316LaserSphere::Move() {
    float speed = 0.34f;
    if (mStatus.IsSlow() ||
        mStatus.CheckCondition(CharaStatus::COND_GATHERING_SLOW)) {
        speed *= 0.1f;
    }
    if (mStatus.CheckCondition(CharaStatus::COND_STOP)) {
        speed *= 0.01f;
    }
    mMoveRate += speed * atn::RenderConfig::instance_->GetFrameStep();
    float rate = MIN(mMoveRate, 1.0f);
    mPosition = atn::Lerp(mMoveStart, mMoveEnd, rate);
    return mMoveRate >= 1.0f;
}

atn::Vector3 Em316LaserSphere::GetSpinePosition(CharaTask* chara) {
    const atn::Matrix3x4* node = chara->GetModel()->GetNodeMatrix("spine1");
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    if (node != 0) {
        position = node->GetTranslation();
    } else {
        position = chara->GetPosition();
        position.y += 10.0f;
    }
    return position;
}

inline atn::Vector3 Em316LaserSphere::GetMovePosition(CharaTask* chara) {
    if (chara == 0) {
        return atn::constant::VEC3_ZERO;
    }
    atn::Vector3 position = GetSpinePosition(chara);
    atn::Vector3 offset(0.0f, 0.0f, mMoveLengthBase * GetRandomFloat(1.0f, 1.2f));
    offset.Transform(
        atn::EulerMatrixYXZ(GetRandomFloat(0.0f, -(float)M_PI / 4.0f), GetRandomFloat(0.0f, 2.0f * (float)M_PI), 0.0f));
    return position + offset;
}

void Em316LaserSphere::TurnToTarget() {
    if (mTargetChara != 0) {
        // Never read, but the game's code stores its three zeros.
        atn::Vector3 rotation(0.0f, 0.0f, 0.0f);
        atn::Vector3 position = GetSpinePosition(mTargetChara);
        atn::Vector3 direction = position - mPosition;
        direction.Normalize();
        mRotation = atn::GetRotationFromDirection(direction);
    }
}

PlayerTask* Em316LaserSphere::FindAttackingPlayer() {
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (IsAttackedByPlayer(player)) {
            StartMoveAside(player);
            return player;
        }
    }
    return 0;
}

bool Em316LaserSphere::IsAttackedByPlayer(PlayerTask* player) {
    if (player->IsRunning()) {
        if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_MAGIC) {
            chr::ControlMagic* control = (chr::ControlMagic*)player->GetControl();
            if (player->GetAIData()->mTarget == this && control->IsMagicStarted()) {
                atn::Segment segment;
                segment.mStart = player->GetPosition();
                segment.mStart.y += 20.0f;
                segment.mEnd = segment.mStart + control->GetDirection() * 200.0f;
                if (atn::IsOverlap(segment, mColliCapsule.GetShape())) {
                    return true;
                }
            }
        } else if (player->IsAttackingFrame() || player->IsHitFrame()) {
            if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_MAGIC) {
                if (player->GetAIData()->mTarget == this) {
                    return true;
                }
            } else {
                if (BattleTask::instance_->FindAttackHitSphere(player, this, player->GetSkill(), -1, 0.0f) >= 0) {
                    return true;
                }
                float angle = atn::NormalizeAngle(
                    atn::GetRotationFromDirection(player->GetControlDirection()).y - player->GetRotation().y);
                if (BattleTask::instance_->FindAttackHitSphere(player, this, player->GetSkill(), -1, angle) >= 0) {
                    return true;
                }
            }
        } else if (player->GetCrouch() ||
                   (player->GetHide() && player->GetHideSide() != CharaPointMove::HIDE_SIDE_NONE)) {
            atn::Vector3 position;
            atn::Vector3 direction;
            player->CalcShotPosition(position, direction, 1);
            atn::Segment segment;
            segment.mStart = position;
            segment.mEnd = position + direction * 200.0f;
            if (atn::IsOverlap(segment, mColliCapsule.GetShape())) {
                return true;
            }
        }
    }
    return false;
}

void Em316LaserSphere::fn_80318F98() {}

inline void Em316LaserSphere::SetLaserWait() {
    int wait = mLaserWait;
    mAttackWaitTimer = wait + rand() % wait;
    if (mStatus.IsSlow() ||
        (mStatus.mCondition & CharaStatus::COND_GATHERING_SLOW) == CharaStatus::COND_GATHERING_SLOW) {
        mAttackWaitTimer *= 2;
    }
}

void Em316LaserSphere::UpdateStaggerEnd() {
    if (mActionTimer > 90) {
        StartDefaultMode();
        SetLaserWait();
    }
}

void Em316LaserSphere::ControlDead() {
    if (mActionTimer >= 30) {
        atn::EffectManager::instance_->GroupClear(this, 1001, 0);
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mDeadDone = 1;
        Deactivate();
    } else {
        atn::ColliResult entry;
        atn::Sphere sphere = GetColliSphere(mPosition);
        unsigned int mask = atn::ColliList::QUERY_NO_CHARA;
        mask |= atn::ColliAttribute::FLAG_PASS_ENEMY;
        int isHit = atn::ColliList::instance_->FindSphereHit(&entry, sphere.mCenter, mFallMove, sphere.mRadius, mask,
                                                &mColliCapsule, 0);
        mFallMove.y += mFallAcceleration;
        if (isHit) {
            mFallMove *= -0.3f;
            if (mPosition.y < entry.mPosition.y) {
                mPosition.y = entry.mPosition.y;
                if (atn::Abs(mFallMove.y) < 0.5f) {
                    mFallMove = atn::constant::VEC3_ZERO;
                }
            }
        }
    }
    mPosition += mFallMove;
}

void Em316LaserSphere::UpdateFirstMove() {
    if (mActionTimer >= 20) {
        mPosition = mAppearPosition;
        mUnk1578 = 0;
        SetLaserWait();
        StartDefaultMode();
    } else {
        mPosition = atn::Lerp(mPosition, mAppearPosition, mAppearMoveRate);
    }
}

void Em316LaserSphere::UpdateMoveBetween() {
    if (Move()) {
        if (mActionMode == ACTION_MODE_STAGGER) {
            ClearCounter();
            mActionMode = ACTION_MODE_STAGGER_END;
            SetControlMode(CONTROL_MODE_ACTION);
            atn::EffectManager::instance_->GroupClear(this, 1000, 1);
        } else {
            StartDefaultMode();
        }
        mMoveTimer = 0;
    }
}

void Em316LaserSphere::UpdateCharge() {
    if (mActionTimer > 5) {
        StartLaser();
    }
}

void Em316LaserSphere::UpdateLaser() {
    if (mActionTimer > 90) {
        StartDefaultMode();
        if (mLaserTarget->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            mLaserTarget->GetCtrlModeSub() == CTRL_SUB_REFLECT_LASER) {
            ((chr::ControlReflectLaser*)mLaserTarget->GetControl())->RequestEnd();
            mLaserTarget = 0;
        }
        atn::EffectManager::GetInstance()->GroupClear(this, 1000, 1);
        atn::EffectManager::GetInstance()->GroupClear(this, 1001, 1);
        return;
    }
    atn::Vector3 end;
    if (mLaserTarget->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
        mLaserTarget->GetCtrlModeSub() == CTRL_SUB_REFLECT_LASER) {
        end = mLaserTarget->GetPosition();
        end.y += 13.0f;
        end += mLaserTarget->GetDirection() * 4.0f;
        mLaserDirection = end - (mPosition + mLaserDirection * mCollisionRadius);
        float length = mLaserDirection.GetLength() / 50.0f;
        mLaserDirection.Normalize();
        atn::Vector3 rotation = atn::GetRotationFromDirection(mLaserDirection);
        mLaserMatrix = atn::TransMatrix(mPosition + mLaserDirection * mCollisionRadius);
        mLaserMatrix.Rotate(rotation);
        mLaserBaseMatrix = mLaserMatrix;
        mLaserMatrix.Scale(1.0f, 1.0f, length);
    } else {
        mActionTimer = mActionTimer < 60 ? 60 : mActionTimer;
        if (mActionTimer % 10 == 0) {
            BattleTask::Order()->Throw(this, mLaser, mPosition, mLaserDirection, 0, 0, 0, 0.0f, 1.0f);
        }
        atn::ColliResult entry;
        atn::Vector3 start(mPosition);
        atn::Vector3 target = start + mLaserDirection * 1000.0f;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, target,
                                                          atn::ColliAttribute::FLAG_PASS_SHOT |
                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            end = entry.mContact;
        } else {
            end = target;
        }
    }
    mLaserDirection = end - (mPosition + mLaserDirection * mCollisionRadius);
    float length = mLaserDirection.GetLength() / 50.0f;
    mLaserDirection.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(mLaserDirection);
    mLaserMatrix = atn::TransMatrix(mPosition + mLaserDirection * mCollisionRadius);
    mLaserMatrix.Rotate(rotation);
    mLaserBaseMatrix = mLaserMatrix;
    mLaserMatrix.Scale(1.0f, 1.0f, length);
    mLaserHitMatrix = atn::TransMatrix(end);
    if (!atn::EffectManager::GetInstance()->GroupCheck(this, 1001)) {
        atn::EffectManager::GetInstance()->SetGroup(this, 1001);
        atn::EffectManager::GetInstance()->PlayEx(&mSk043c01Eff, -1, 5, &mLaserHitMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
    }
}

void Em316LaserSphere::UpdateTurnAround() {
    if (atn::Abs(mCurrentTurnAngle - mGoalTurnAngle) <= 0.01f) {
        StartDefaultMode();
    } else {
        float rate = 0.35f;
        if (mStatus.IsSlow() ||
            mStatus.CheckCondition(CharaStatus::COND_GATHERING_SLOW)) {
            rate *= 0.1f;
        }
        if (mStatus.CheckCondition(CharaStatus::COND_STOP)) {
            rate *= 0.01f;
        }
        mCurrentTurnAngle = atn::Lerp(mCurrentTurnAngle, mGoalTurnAngle, rate);
        atn::Vector3 direction = mTurnStartDirection;
        direction.Transform(atn::RotMatrixY(mCurrentTurnAngle));
        mPosition = GetSpinePosition(mTargetChara) + direction * 25.0f;
    }
}

inline void Em316LaserSphere::ClearCounter() {
    mUnk14BC = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
}

void Em316LaserSphere::StartDefaultMode() {
    ClearCounter();
    mActionMode = ACTION_MODE_NORMAL;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::EffectManager::instance_->GroupClear(this, 1000, 1);
    atn::EffectManager::instance_->GroupClear(this, 1001, 1);
}

void Em316LaserSphere::StartLaser() {
    SetLaserWait();
    atn::EffectManager::instance_->GroupClear(this, 1000, 1);
    ClearCounter();
    mActionMode = ACTION_MODE_LASER;
    SetControlMode(CONTROL_MODE_ACTION);
    mLaserStartPosition = mPosition;
    atn::Vector3 position = GetSpinePosition(mTargetChara);
    mLaserDirection = position - mPosition;
    mLaserDirection.Normalize();
    mUnk1578 = 0;
    mLaserTarget = mTargetChara;
    mLaserDirection = position - (mPosition + mLaserDirection * mCollisionRadius);
    float length = mLaserDirection.GetLength() / 50.0f;
    mLaserDirection.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(mLaserDirection);
    mLaserMatrix = atn::TransMatrix(mPosition + mLaserDirection * mCollisionRadius);
    mLaserMatrix.Rotate(rotation);
    mLaserBaseMatrix = mLaserMatrix;
    mLaserMatrix.Scale(1.0f, 1.0f, length);
    atn::eff::nbEffGroup(this, 1000);
    atn::EffectManager::instance_->PlayEx(&mSk043g01Eff, -1, 5, &mLaserMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
    atn::EffectManager::instance_->PlayEx(&mSk043g02Eff, -1, 5, &mLaserBaseMatrix, 0, 0, 1.0f, 0, 0, -1, 1);
}

void Em316LaserSphere::StartDeath() {
    ClearCounter();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::EffectManager::instance_->GroupClear(this, 1000, 1);
    atn::EffectManager::instance_->GroupClear(this, 1001, 1);
    atn::SE::Play(sSoundName[3], mPosition, 1.0f, 0, -1);
    if (!mPushVelocity.IsZero()) {
        mFallMove = mPushVelocity.GetNormalize() * 2.0f;
        mFallMove.y *= 0.5f;
        if (mFallMove.y > 0.0f) {
            mFallMove.y = 0.0f;
        }
    }
    mFallAcceleration = Config::instance_->GetGravity() * atn::RenderConfig::instance_->GetFrameStep() * 1.5f;
    if (mLaserTarget != 0 && mLaserTarget->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
        mLaserTarget->GetCtrlModeSub() == CTRL_SUB_REFLECT_LASER) {
        ((chr::ControlReflectLaser*)mLaserTarget->mControl.get())->RequestEnd();
        mLaserTarget = 0;
    }
    AddDefeatExp();
}

// On which side of the line from the target to the sphere is this character, -1 or 1.
inline int Em316LaserSphere::GetTurnSide(CharaTask* chara) {
    atn::Vector3 position = GetSpinePosition(mTargetChara);
    atn::Vector3 direction = (mPosition - position).GetNormalize();
    if (chara == mTargetChara) {
        atn::Vector3 look = chara->GetControlDirection();
        float lookAngle = atn::NormalizeAngle(atn::GetRotationFromDirection(look).y);
        float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction).y);
        return atn::NormalizeAngle(lookAngle - angle) > 0.0f ? -1 : 1;
    }
    atn::Vector3 toChara = (GetSpinePosition(mTurnTarget) - mPosition).GetNormalize();
    float charaAngle = atn::NormalizeAngle(atn::GetRotationFromDirection(toChara).y);
    atn::Vector3 toTarget = (position - mPosition).GetNormalize();
    float targetAngle = atn::NormalizeAngle(atn::GetRotationFromDirection(toTarget).y);
    return atn::NormalizeAngle(charaAngle - targetAngle) > 0.0f ? 1 : -1;
}

void Em316LaserSphere::StartMoveAside(PlayerTask* player) {
    ClearCounter();
    mActionMode = ACTION_MODE_TURN_AROUND;
    SetControlMode(CONTROL_MODE_ACTION);
    atn::EffectManager::instance_->GroupClear(this, 1000, 1);
    atn::EffectManager::instance_->GroupClear(this, 1001, 1);
    mTurnTarget = player;
    mCurrentTurnAngle = 0.0f;
    mTurnStartDirection = (mPosition - GetSpinePosition(mTargetChara)).GetNormalize();
    mGoalTurnAngle = mTurnAngle * GetTurnSide(mTurnTarget);
    atn::Vector3 direction = mTurnStartDirection;
    direction.Transform(atn::RotMatrixY(mGoalTurnAngle));
    mMoveStart = mPosition;
    mMoveEnd = GetSpinePosition(mTargetChara) + direction * 25.0f;
    mMoveRate = 0.0f;
    mActionMode = ACTION_MODE_MOVE;
}

bool Em316LaserSphere::IsAboutToAttack() {
    return mActionMode == ACTION_MODE_CHARGE;
}
