#include "gmk/WaitObject.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "GameTask.h"
#include "GameUI.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include "db/Skill.h"

namespace gmk {

WaitObject* WaitObject::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) WaitObject(parent, id, no);
    }
    return 0;
}

WaitObject* WaitObject::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        WaitObject* gimmick = new (MEMORY_TAG_12, "", "", 0) WaitObject(parent, point->mGimmickId, point->mNo);
        if (gimmick != 0) {
            gimmick->SetPosition(point->mPosition);
            gimmick->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
            gimmick->SetScale(atn::Vector3(1.0f, 1.0f, 1.0f));
            gimmick->mPoint = point;
        }
        return gimmick;
    }
    return 0;
}

WaitObject::WaitObject(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(8, 0x20),
      mStateFrame(0),
      mStartPosition(0.0f, 0.0f, 0.0f),
      mStartRotation(0.0f, 0.0f, 0.0f),
      mPoint(0) {
    mState = 0;
    mHelpAction = GameUI::IconInfo::ICON_TALK;
    mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_NONE;
}

WaitObject::~WaitObject() {
    for (unsigned int i = 0; i < 7; i++) {
        if (mStateParam[i].mColli != 0) {
            delete mStateParam[i].mColli;
        }
    }
}

bool WaitObject::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        for (int i = 0; i < 7; i++) {
            if (mStateParam[i].mColli != 0) {
                mStateParam[i].mColli->SetFlags(atn::ColliBase::FLAG_GIMMICK);
                mStateParam[i].mColli->SetOwner(this);
                mStateParam[i].mColli->SetAttributeFlags(atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                    atn::ColliAttribute::FLAG_PASS_SIGHT |
                                                    atn::ColliAttribute::FLAG_PASS_PLAYER |
                                                    atn::ColliAttribute::FLAG_PASS_FRIEND |
                                                    atn::ColliAttribute::FLAG_PASS_ENEMY |
                                                    atn::ColliAttribute::FLAG_PASS_NPC |
                                                    atn::ColliAttribute::FLAG_PASS_CIRCLE);
            }
        }
        mStartPosition = mPosition;
        mStartRotation = mRotation;
        return true;
    }
    return false;
}

inline void WaitObject::UpdateCollision() {
    if (mColli) {
        mColli->SetMatrix(mModel.GetMatrix());
    }
}

void WaitObject::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    UpdateCollision();
    if (mColli) {
        mColli->SetFlags(1);
    }
    ScriptParam param(mLocData + 1);
    ScriptTrigger(&param);
}

void WaitObject::Execute() {
    if (mPoint != 0 && mPoint->mEnable == 0) {
        return;
    }
    float squareDistance = (atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength();
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 &&
        GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_TOWN &&
        squareDistance > 600.0f * 600.0f) {
        return;
    }
    if (mState == 0) {
        return;
    }
    if ((mStateParam[mState].mFlags & State::FLAG_TRANS) == State::FLAG_TRANS) {
        float rate = MIN(MAX(mStateFrame / mStateParam[mState].mMoveTime, 0.0f), 1.0f);
        mPosition = mStartPosition + mStateParam[mState].mMove * rate;
    } else if ((mStateParam[mState].mFlags & State::FLAG_TRANSINV) == State::FLAG_TRANSINV) {
        float rate = MIN(MAX(1.0f - mStateFrame / mStateParam[mState].mMoveTime, 0.0f), 1.0f);
        mPosition = mStartPosition + mStateParam[mState].mMove * rate;
    } else {
        mPosition = mStartPosition;
    }
    if ((mStateParam[mState].mFlags & State::FLAG_TRANSINV) == State::FLAG_TRANSINV) {
        mRotation = mStartRotation + atn::Vector3(0.0f, M_PI, 0.0f);
    } else {
        mRotation = mStartRotation;
    }
    if (GetCurrentModel() != 0) {
        UpdateMotion(GetCurrentModel());
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    UpdateCollision();
    mStateFrame++;
    int row = FindActiveRow();
    if (row >= 0) {
        ScriptParam param(mTrigger[row].mNextState);
        ScriptTrigger(&param);
    }
}

void WaitObject::Draw() {
    if ((mPoint != 0 && mPoint->mEnable == 0) || mState == 0) {
        return;
    }
    if (Config::instance_->mDrawMap != 0 && (mStateParam[mState].mFlags & State::FLAG_DRAWOFF) != State::FLAG_DRAWOFF) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool WaitObject::IsLoadingResource() {
    if (mModel.IsLoading()) {
        return true;
    }
    if (mColli && mColli->IsLoading()) {
        return true;
    }
    for (int i = 0; i < 7; i++) {
        if (mEfp[i].IsLoading()) {
            return true;
        }
    }
    return false;
}

void WaitObject::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        char name[256];
        if (strcmp(token, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(token, "MODEL_LOD") == 0) {
            strcpy(name, csv.GetNextCell());
            mModel.AddLod(name, 0, atn::atof(csv.GetNextCell()));
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(name, csv.GetNextCell());
            mModel.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
            mColli.reset(new (MEMORY_TAG_12, "", "", 0) atn::ColliObject);
            mColli->LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP") == 0) {
            strcpy(name, csv.GetNextCell());
            int state = atoi(csv.GetNextCell());
            mEfp[state].LoadRequest(name);
        } else if (strcmp(token, "STATE") == 0) {
            State row;
            int state = atoi(csv.GetNextCell());
            row.mMotionNo = db::GetMotionIdFromMotionName(csv.GetNextCell());
            row.mBlend = atn::atof(csv.GetNextCell());
            row.mLoop = atoi(csv.GetNextCell()) == 1;
            row.mForce = atoi(csv.GetNextCell()) == 1;
            row.mStartFrame = atn::atof(csv.GetNextCell());
            while (true) {
                const char* option = csv.GetNextCell();
                if (option[0] == 0) {
                    break;
                }
                if (strcmp(option, "COLLI") == 0) {
                    atn::Vector3 center;
                    center.x = atn::atof(csv.GetNextCell());
                    center.y = atn::atof(csv.GetNextCell());
                    center.z = atn::atof(csv.GetNextCell());
                    center.Transform(atn::RotMatrixY(mRotation.y));
                    center += mPosition;
                    atn::Sphere sphere;
                    sphere.mCenter = center;
                    sphere.mRadius = atn::atof(csv.GetNextCell());
                    if (sphere.mRadius > 0.0f) {
                        row.mColli = new (MEMORY_TAG_12, "", "", 0) atn::ColliSphere;
                        row.mColli->SetShape(sphere);
                        row.mFlags |= State::FLAG_COLLI;
                    }
                } else if (strcmp(option, "DRAWOFF") == 0) {
                    row.mFlags |= State::FLAG_DRAWOFF;
                } else if (strcmp(option, "NOMOTION") == 0) {
                    row.mFlags |= State::FLAG_NOMOTION;
                } else if (strcmp(option, "TRANS") == 0) {
                    row.mMove.x = atn::atof(csv.GetNextCell());
                    row.mMove.y = atn::atof(csv.GetNextCell());
                    row.mMove.z = atn::atof(csv.GetNextCell());
                    row.mMoveTime = atn::atof(csv.GetNextCell());
                    row.mMove.Transform(atn::RotMatrixY(mRotation.y));
                    row.mFlags |= State::FLAG_TRANS;
                } else if (strcmp(option, "TRANSINV") == 0) {
                    row.mMove.x = atn::atof(csv.GetNextCell());
                    row.mMove.y = atn::atof(csv.GetNextCell());
                    row.mMove.z = atn::atof(csv.GetNextCell());
                    row.mMoveTime = atn::atof(csv.GetNextCell());
                    row.mMove.Transform(atn::RotMatrixY(mRotation.y));
                    row.mFlags |= State::FLAG_TRANSINV;
                } else if (strcmp(option, "PLAYERONLY") == 0) {
                    row.mFlags |= State::FLAG_PLAYERONLY;
                } else if (strcmp(option, "ATTENTION") == 0) {
                    row.mFlags |= State::FLAG_ATTENTION;
                }
            }
            mStateParam[state] = row;
        } else if (strcmp(token, "TRIGGER") == 0) {
            Trigger row;
            row.mState = atoi(csv.GetNextCell());
            row.mNextState = atoi(csv.GetNextCell());
            row.mType = atoi(csv.GetNextCell());
            for (int i = 0; i < 5; i++) {
                row.mValues[i] = atn::atof(csv.GetNextCell());
            }
            mTrigger.push_back(row);
        } else if (strcmp(token, "ROTATION") == 0) {
            atn::Vector3 rotation;
            rotation.x = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            rotation.y = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            rotation.z = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            mRotation += rotation;
        } else if (strcmp(token, "SCALE") == 0) {
            atn::Vector3 scale;
            scale.x = atn::atof(csv.GetNextCell());
            scale.y = atn::atof(csv.GetNextCell());
            scale.z = atn::atof(csv.GetNextCell());
            mScale *= scale;
        }
    } while (csv.NextLine());
}

int WaitObject::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    if (param->mState >= 1) {
        atn::EffectManager::instance_->GroupClear(this, mState, 1);
        mState = param->mState;
        if (mState < 0 || mState > 6) {
            mState = 0;
        }
        atn::eff::nbEffGroup(this, mState);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        atn::EffectManager::instance_->PlayEfp(mEfp[mState], &mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        mStateFrame = 0;
        if (mColli) {
            mColli->SetFlags(1);
        }
        const State& state = mStateParam[mState];
        mModel.SetMotion(0, state.mMotionNo, state.mBlend, state.mLoop, state.mForce, 0.1f, 1);
        mModel.SetMotionFrame(0, state.mStartFrame);
        if ((state.mFlags & State::FLAG_NOMOTION) == State::FLAG_NOMOTION) {
            mModel.SetMotionSpeed(0, 0.0f);
        } else {
            mModel.SetMotionSpeed(0, 1.0f);
        }
        for (int i = 0; i < 7; i++) {
            if (mStateParam[i].mColli != 0) {
                mStateParam[i].mColli->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            }
        }
        if (IsDamageable() && state.mColli != 0) {
            state.mColli->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        for (unsigned int i = 0; i < mTrigger.size(); i++) {
            Trigger& row = mTrigger[i];
            if (row.mState == mState && row.mType == Trigger::TYPE_TIME) {
                row.mValues[2] = row.mValues[0];
                if (row.mValues[1] > 0.0f) {
                    row.mValues[2] += rand() % static_cast<int>(row.mValues[1]);
                }
            }
        }
    } else {
        ClearCommands();
        atn::EffectManager::instance_->GroupClear(this, mState, 1);
        mState = param->mState;
        if (mColli) {
            mColli->ClearFlags(1);
        }
    }
    return mState;
}

int WaitObject::Damaged(GimmickDamageParam* param) {
    if (param == 0) {
        return 0;
    }
    if (!IsDamageable()) {
        return 0;
    }
    for (unsigned int i = 0; i < mTrigger.size(); i++) {
        const Trigger& row = mTrigger[i];
        if (row.mState != mState || row.mType != Trigger::TYPE_DAMAGE) {
            continue;
        }
        const State& state = mStateParam[mState];
        if (state.mColli == 0 || param->mSkill == 0 || param->mSkill->mEffect.mKnockBackPower < row.mValues[0]) {
            continue;
        }
        BattleTask* battle = BattleTask::instance_;
        int skillId = row.mValues[1];
        if (battle != 0 && skillId > 0 && param->mSkill->mId != skillId) {
            atn::Vector3 position = mStateParam[mState].mColli->GetCenter();
            battle->Explode(0, db::GetSkill(skillId), battle->GetHitId(), position, atn::Vector3(0.0f, 0.0f, 0.0f),
                            0.0f, 0, 30, -1, -1, 1.0f);
        }
        ScriptParam next(row.mNextState);
        ScriptTrigger(&next);
        break;
    }
    return mState;
}

int WaitObject::FindActiveRow() {
    int result = -1;
    for (unsigned int i = 0; i < mTrigger.size(); i++) {
        const Trigger& row = mTrigger[i];
        if (row.mState != mState) {
            continue;
        }
        switch (row.mType) {
        case Trigger::TYPE_TIME:
            if (mStateFrame > row.mValues[2]) {
                result = i;
            }
            break;
        case Trigger::TYPE_NEAR:
        case Trigger::TYPE_NEAR_2:
        case Trigger::TYPE_FAR: {
            bool isNear = false;
            if (PlayerManager::instance_ != 0) {
                isNear = IsCharaNear(PlayerManager::instance_, row);
            }
            if (!isNear && EnemyManager::instance_ != 0 &&
                (mStateParam[mState].mFlags & State::FLAG_PLAYERONLY) != State::FLAG_PLAYERONLY) {
                isNear = IsCharaNear(EnemyManager::instance_, row);
            }
            if (!isNear && NpcManager::instance_ != 0 &&
                (mStateParam[mState].mFlags & State::FLAG_PLAYERONLY) != State::FLAG_PLAYERONLY) {
                isNear = IsCharaNear(NpcManager::instance_, row);
            }
            if ((isNear && row.mType != Trigger::TYPE_FAR) || (!isNear && row.mType == Trigger::TYPE_FAR)) {
                result = i;
            }
            break;
        }
        }
    }
    return result;
}

template <typename T>
bool WaitObject::IsCharaNear(CharaManager<T>* manager, const Trigger& row) const {
    if (manager == 0) {
        return false;
    }
    atn::Vector3 front = atn::Vector3(0.0f, 0.0f, 1.0f).GetTransformed(atn::RotMatrixY(mRotation.y));
    float distance = row.mValues[0];
    float speed = row.mValues[1];
    float angle = atn::math::DegreeToRadian(row.mValues[2]);
    if (angle <= 0.0f) {
        angle = M_PI;
    }
    for (T* chara = manager->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        if (chara->IsLiving()) {
            atn::Vector3 direction = mPosition - chara->GetPosition();
            float squareDistance = direction.GetSquareLength();
            if (squareDistance > 0.0f) {
                direction.Normalize();
            }
            if (squareDistance < distance * distance) {
                float limit = cos(angle);
                if (front.Dot(direction) >= limit &&
                    (row.mType != Trigger::TYPE_NEAR_2 || chara->mInertia > speed)) {
                    return true;
                }
            }
        }
    }
    return false;
}

void WaitObject::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

bool WaitObject::IsActive() {
    if (GetState() == 0) {
        return false;
    }
    for (unsigned int i = 0; i < mTrigger.size(); i++) {
        const Trigger& row = mTrigger[i];
        if (row.mState == mState && row.mType == Trigger::TYPE_TOUCH) {
            return true;
        }
    }
    return false;
}

bool WaitObject::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    if (IsActive() && isDisabled == 0) {
        atn::Vector3 difference = mPosition - position;
        float squareDistance = difference.GetSquareLength();
        if (squareDistance > 0.0f) {
            difference.Normalize();
        }
        for (unsigned int i = 0; i < mTrigger.size(); i++) {
            const Trigger& row = mTrigger[i];
            if (row.mState == mState && row.mType == Trigger::TYPE_TOUCH &&
                squareDistance < row.mValues[0] * row.mValues[0]) {
                return difference.Dot(direction) > 0.5f;
            }
        }
    }
    return false;
}

void WaitObject::Operate(CharaTask* chara) {
    for (unsigned int i = 0; i < mTrigger.size(); i++) {
        const Trigger& row = mTrigger[i];
        if (row.mState == mState && row.mType == Trigger::TYPE_TOUCH) {
            ScriptParam param(row.mNextState);
            ScriptTrigger(&param);
        }
    }
}

const atn::ColliBase* WaitObject::GetDamageColli() const {
    for (unsigned int i = 0; i < mTrigger.size(); i++) {
        const Trigger& row = mTrigger[i];
        if (row.mState == mState && row.mType == Trigger::TYPE_DAMAGE) {
            const State& state = mStateParam[mState];
            if (state.mColli != 0) {
                return state.mColli;
            }
        }
    }
    return 0;
}

atn::Vector3 WaitObject::GetCenterPosition() const {
    const atn::ColliSphere* colli = static_cast<const atn::ColliSphere*>(GetDamageColli());
    if (colli != 0) {
        return colli->GetCenter();
    }
    return atn::constant::VEC3_ZERO;
}

float WaitObject::GetRadius() const {
    const atn::ColliSphere* colli = static_cast<const atn::ColliSphere*>(GetDamageColli());
    if (colli != 0) {
        return colli->GetRadius();
    }
    return 0.0f;
}

int WaitObject::IsDamageable() const {
    return GetRadius() > 0.0f;
}

void WaitObject::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* child = mFolder.CreateFolder(folder, name);
    child->AddInt("state", &mState, 0, 99, 1, 0, 0);
    child->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddVector3Radian("rot", &mRotation, -M_PI, M_PI, M_PI / 60.0f, 0, 0);
    child->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddBool("isShow", &mVisible, 0, 0);
    child->AddInt("locData", &mLocData, 0, 99, 1, 0, 0);
    mMotionCommand.SetMindows(child);
    for (int i = 0; i < 7; i++) {
        if (mStateParam[i].mColli != 0) {
            char key[64];
            sprintf(key, "targetCollision%d", i);
            atn::MindowsFolder* target = child->AddFolder(key);
            target->AddVector3("pos", &mStateParam[i].mColli->GetShape().mCenter, -9999.0f, 9999.0f, 0.25f, 0, 0);
            target->AddFloat("radius", &mStateParam[i].mColli->GetShape().mRadius, -9999.0f, 9999.0f, 0.25f, 0, 0);
        }
    }
}

atn::Model* WaitObject::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
