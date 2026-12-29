#include "gmk/SparkCube.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "CharaTask.h"
#include "Config.h"
#include "EventHookList.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "Random.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include "db/Skill.h"

namespace gmk {

SparkCube* SparkCube::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) SparkCube(parent, id, no);
    }
    return 0;
}

SparkCube::SparkCube(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(8, 32),
      mModelSpark(8, 32),
      mHasSparkModel(0),
      mColli(),
      mSkillId(0),
      mMatAlpha(),
      mIsHidden(0) {
    mState = STATE_INIT;
    for (int i = 0; i < 5; i++) {
        mStateChangeFrame[i] = 0.0f;
        mStateChangeFrameRand[i] = 0.0f;
    }
}

SparkCube::~SparkCube() {}

bool SparkCube::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        ApplyLightMap(&mModelSpark);
        mColli.SetOwner(this);
        mColli.SetFlags(atn::ColliBase::FLAG_GIMMICK);
        if (mId == 48000) {
            mColli.SetAttributeFlags(atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliAttribute::FLAG_PASS_SIGHT |
                                atn::ColliAttribute::FLAG_PASS_PLAYER | atn::ColliAttribute::FLAG_PASS_FRIEND |
                                atn::ColliAttribute::FLAG_PASS_ENEMY);
        } else {
            mMatAlpha.Create(mModelSpark.mLod[0].mChunk->mMaterialCount, MEMORY_TAG_0, "");
            for (int i = 0; i < mModelSpark.mLod[0].mChunk->mMaterialCount; i++) {
                mMatAlpha[i].SetMaterial(&mModelSpark, mModelSpark.mLod[0].mChunk->mMaterialNames[i].name, 30, 30,
                                         0.0f);
            }
        }
        return true;
    }
    return false;
}

void SparkCube::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    const atn::Matrix3x4* mtx = mModel.GetNodeMatrix("model01");
    mColli.SetMatrix(mtx != 0 ? *mtx : mModel.GetMatrix());
    mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    ScriptParam param(mLocData + 1);
    ScriptTrigger(&param);
}

void SparkCube::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    int nextState = -1;
    mStateFrame += atn::RenderConfig::instance_->GetFrameStep();
    switch (mState) {
    case STATE_CHARGE:
    case STATE_EXPLODED:
        if (mStateFrame > mStateTime) {
            nextState = mState + 1;
        }
        break;
    case STATE_RETURN: {
        atn::Model* model = SparkCube::GetCurrentModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            nextState = 1;
        }
        break;
    }
    }
    if (nextState >= 0) {
        SetGimmickState(nextState);
    }
    if (GetCurrentModel() != 0) {
        UpdateMotion(GetCurrentModel());
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    const atn::Matrix3x4* mtx = mModel.GetNodeMatrix("model01");
    mColli.SetMatrix(mtx != 0 ? *mtx : mModel.GetMatrix());
    if (mState >= STATE_EXPLODED) {
        for (unsigned int i = 0; i < mMatAlpha.size(); i++) {
            mMatAlpha[i].Update(&mModelSpark);
        }
        if (mState == STATE_EXPLODED) {
            mIsHidden = mModelSpark.GetMotionFrame(0) > 60.0f;
        } else {
            mIsHidden = mModelSpark.GetMotionFrame(0) < 30.0f;
        }
    } else {
        mIsHidden = 0;
    }
}

void SparkCube::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        if (mHasSparkModel != 0 && mState == STATE_EXPLODED &&
            mModelSpark.GetMotionFrame(0) >= mModelSpark.GetMotionEndFrame(0)) {
            return;
        }
        if (mIsHidden != 0) {
            return;
        }
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool SparkCube::IsLoadingResource() {
    if (mModel.IsLoading() || mModelSpark.IsLoading()) {
        return true;
    }
    if (mColli.IsLoading()) {
        return true;
    }
    for (int i = 0; i < 5; i++) {
        if (mEfp[i].IsLoading()) {
            return true;
        }
    }
    return false;
}

void SparkCube::ParseFile() {
    char name[256];
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(token, "MODEL_SPARK") == 0) {
            mModelSpark.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModelSpark, &csv);
            mHasSparkModel = 1;
        } else if (strcmp(token, "MODEL_LOD") == 0) {
            strcpy(name, csv.GetNextCell());
            float distance = atn::atof(csv.GetNextCell());
            mModel.AddLod(name, 0, distance);
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(name, csv.GetNextCell());
            int motionId = db::GetMotionIdFromMotionName(csv.GetNextCell());
            if (mHasSparkModel != 0) {
                mModelSpark.LoadMotion(motionId, name);
            } else {
                mModel.LoadMotion(motionId, name);
            }
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
            mColli.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP") == 0) {
            strcpy(name, csv.GetNextCell());
            int index = atoi(csv.GetNextCell());
            mEfp[index].LoadRequest(name);
        } else if (strcmp(token, "STATE_CHANGE_FRAME") == 0) {
            int index = atoi(csv.GetNextCell());
            mStateChangeFrame[index] = atn::atof(csv.GetNextCell());
            mStateChangeFrameRand[index] = atn::atof(csv.GetNextCell());
        } else if (strcmp(token, "SKILL") == 0) {
            mSkillId = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

int SparkCube::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mStateFrame = 0.0f;
    mState = param->mState;
    if (mState < STATE_INIT || mState > STATE_RETURN) {
        mState = STATE_INIT;
    }
    atn::EffectManager::instance_->GroupClear(this, 0, 0);
    mVisible = 0;
    mModel.SetMotion(0, -1, 0.0f, 1, 0, 0.1f, 1);
    mModelSpark.SetMotion(0, -1, 0.0f, 1, 0, 0.1f, 1);

    switch (mState) {
    case STATE_NORMAL:
        if (mEfp[mState].mCore != 0) {
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfp[mState], &mModel, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        mVisible = 1;
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    case STATE_CHARGE:
        if (mEfp[mState].mCore != 0) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfp[mState], &mModel, 1.0f);
        }
        mStateTime = mStateChangeFrame[mState] + mStateChangeFrameRand[mState] * RANDOM_RATE();
        mVisible = 1;
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    case STATE_EXPLODED: {
        if (mEfp[mState].mCore != 0) {
            atn::eff::nbEffGroup(0, 0);
            atn::EffectManager::instance_->PlayEfp(mEfp[mState], &mModel, 1.0f);
        }
        atn::Model* model = GetCurrentModel();
        if (model != 0 && model->GetMotion(GIMMICK_MOTION_ID::GM_ACT02) != 0) {
            model->SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 1.0f, 0, 1, 0.1f, 1);
            mVisible = 1;
            for (unsigned int i = 0; i < mMatAlpha.size(); i++) {
                mMatAlpha[i].mIsInverse = 0;
            }
        }
        BattleTask* battle = BattleTask::instance_;
        if (battle != 0) {
            battle->Explode(0, db::GetSkill(mSkillId), battle->GetHitId(),
                            atn::GetTranslation(mModel.GetMatrix()), atn::Vector3(0.0f, 0.0f, 0.0f),
                            0.0f, 0, 30, -1, -1, 1.0f);
        }
        mStateTime = mStateChangeFrame[mState] + mStateChangeFrameRand[mState] * RANDOM_RATE();
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    }
    case STATE_RETURN: {
        if (mEfp[mState].mCore != 0) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfp[mState], &mModel, 1.0f);
        }
        atn::Model* model = GetCurrentModel();
        if (model != 0 && model->GetMotion(GIMMICK_MOTION_ID::GM_ACT01) != 0) {
            model->SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
            model->SetMotionFrame(0, 1.0f);
            for (unsigned int i = 0; i < mMatAlpha.size(); i++) {
                mMatAlpha[i].mIsInverse = 1;
            }
        }
        mVisible = 1;
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    }
    }
    EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, this, param);
    return mState;
}

int SparkCube::Damaged(GimmickDamageParam* param) {
    if (param == 0) {
        return 0;
    }
    if (!IsDamageable()) {
        return 0;
    }
    if (mId != 48000) {
        if (param->mAttacker == 0 ||
            (!param->mAttacker->IsEnemy() && MP::Manager2::instance_ == 0)) {
            return 0;
        }
        if (param->mSkill != 0) {
            if ((param->mSkill->mId >= db::SKILL_ID_QUARK_DEATH_RAIN &&
                 param->mSkill->mId <= db::SKILL_ID_QUARK_DEATH_RAIN_2) ||
                param->mSkill->mId == db::SKILL_ID_QUARK_SONIC_WAVE) {
                return 0;
            }
            if ((param->mSkill->mFlags & db::Skill::FLAG_DIFFUSION) == db::Skill::FLAG_DIFFUSION) {
                return 0;
            }
            if (param->mSkill->mEffect.mKnockBackPower < 2) {
                return 0;
            }
        }
    }
    if (mState == STATE_NORMAL) {
        SetGimmickState(STATE_CHARGE);
    }
    return mState;
}

void SparkCube::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

atn::Model* SparkCube::GetCurrentModel() {
    if (mHasSparkModel != 0) {
        if (mState < STATE_EXPLODED) {
            return &mModel;
        }
        return &mModelSpark;
    }
    return &mModel;
}

bool SparkCube::IsActive() {
    return mState != STATE_EXPLODED;
}

const atn::ColliBase* SparkCube::GetDamageColli() const {
    return &mColli;
}

atn::Vector3 SparkCube::GetCenterPosition() const {
    return atn::GetTranslation(mModel.GetMatrix());
}

float SparkCube::GetRadius() const {
    return mModel.GetBoundSphere().mRadius;
}

int SparkCube::IsDamageable() const {
    return mState == STATE_NORMAL;
}

void SparkCube::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* child = mFolder.CreateFolder(folder, name);
    child->AddInt("state", &mState, 0, 99, 1, 0, 0);
    child->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    child->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddBool("isShow", &mVisible, 0, 0);
    child->AddInt("locData", &mLocData, 0, 99, 1, 0, 0);
    mMotionCommand.SetMindows(child);
}

} // namespace gmk
