#include "gmk/LemonBucket.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ChaseManager.h"
#include "Config.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include "gmk/Lemon.h"

namespace gmk {

static const char* const sSeNames[] = {
    "SE_EVCOM_013",
    "SE_DGCOM_010",
};

LemonBucket* LemonBucket::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) LemonBucket(parent, point);
    }
    return 0;
}

LemonBucket::LemonBucket(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo),
      mPoint(point),
      mModel(8, 32),
      mModelAfter(8, 32),
      mPositionRand(2.0f),
      mRotationRand((float)M_PI / 2.0f),
      mSpeedRand(1.2f),
      mSpeedBase(0.6f),
      mIsScattered(0),
      mScatterFrame(0.0f),
      mActiveDistance(300.0f) {
    mState = STATE_INIT;
    mHelpAction = GameUI::IconInfo::ICON_TALK;
    mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_NONE;
    mPosition = mPoint->mPosition;
    mRotation.y = mPoint->mRotationY;
    mDirection.Set(0.0f, 0.0f, 1.0f);
    mDirection.Transform(atn::RotMatrixY(mRotation.y));
}

bool LemonBucket::Query() {
    if (CheckCommonState() == 0 && IsChildTaskAllQueried()) {
        mState = STATE_FULL;
        for (unsigned int i = 0; i < mLemons.size(); i++) {
            mLemons[i]->FreezeTask();
        }
        return true;
    }
    return false;
}

void LemonBucket::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    ScriptParam param(STATE_FULL);
    ScriptTrigger(&param);
}

inline void LemonBucket::UpdateAnime() {
    for (unsigned int i = 0; i < mMatAlpha.size(); i++) {
        mMatAlpha[i].Update(&mModelAfter);
    }
    for (unsigned int i = 0; i < mNodeVis.size(); i++) {
        mNodeVis[i].Update(&mModelAfter);
    }
}

inline void LemonBucket::ResetLemons() {
    if (mIsScattered != 0) {
        mIsScattered = 0;
        for (unsigned int i = 0; i < mLemons.size(); i++) {
            mLemons[i]->FreezeTask();
        }
    }
}

void LemonBucket::Execute() {
    if (mPoint->mEnable == 0) {
        ResetLemons();
        return;
    }
    atn::Vector3 diff = atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition;
    if (diff.GetSquareLength() > mActiveDistance * mActiveDistance) {
        if (mState == STATE_EMPTY) {
            Start();
        }
        return;
    }
    if (mState == STATE_INIT) {
        Start();
    }
    if (mState == STATE_SCATTER_REQUEST) {
        ScriptParam param(STATE_SCATTER);
        ScriptTrigger(&param);
    }
    if (mState == STATE_SCATTER) {
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        UpdateAnime();
        if (mIsScattered == 0 && mModelAfter.GetMotionFrame(0) >= mScatterFrame) {
            ScatterLemons();
        } else if (mModelAfter.GetMotionFrame(0) >= mModelAfter.GetMotionEndFrame(0)) {
            ScriptParam param(STATE_EMPTY);
            ScriptTrigger(&param);
        }
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
    }
}

void LemonBucket::ScatterLemons() {
    if (mIsScattered != 0) {
        return;
    }
    mIsScattered = 1;
    const atn::Matrix3x4* mtx = mModelAfter.GetNodeMatrix("lemon");
    if (mtx == 0) {
        return;
    }
    atn::SE::Play(sSeNames[1], 1.0f, 0, -1);
    ScriptParam param(2);
    for (unsigned int i = 0; i < mLemons.size(); i++) {
        atn::Vector3 pos = atn::GetTranslation(*mtx);
        pos.x += mPositionRand * RANDOM_RATE() - mPositionRand / 2.0f;
        pos.y += mPositionRand * RANDOM_RATE() - mPositionRand / 2.0f;
        pos.z += mPositionRand * RANDOM_RATE() - mPositionRand / 2.0f;
        atn::Vector3 rot;
        rot.x = mRotationRand * RANDOM_RATE() - mRotationRand / 2.0f;
        rot.y = mRotationRand * RANDOM_RATE() - mRotationRand / 2.0f;
        rot.z = mRotationRand * RANDOM_RATE() - mRotationRand / 2.0f;
        float speed = mSpeedBase + mSpeedRand * RANDOM_RATE() - mSpeedRand / 2.0f;
        atn::Vector3 vel = mDirection * speed;
        vel.Transform(atn::EulerMatrix(rot));
        mLemons[i]->ScriptTrigger(&param);
        mLemons[i]->SetPosition(pos);
        mLemons[i]->SetVelocity(vel);
        mLemons[i]->MeltTask();
    }
}

void LemonBucket::Draw() {
    if (mPoint->mEnable != 0 && Config::instance_->mDrawMap != 0 && mState != STATE_REMOVED) {
        atn::Vector3 diff = atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition;
        if (diff.GetSquareLength() > 62500.0f) {
            return;
        }
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool LemonBucket::IsLoadingResource() {
    if (mModel.IsLoading() || mModelAfter.IsLoading()) {
        return true;
    }
    return false;
}

void LemonBucket::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    unsigned int alphaNum = 0;
    unsigned int visibleNum = 0;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL_BEFORE") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(token, "MODEL_AFTER") == 0) {
            mModelAfter.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModelAfter, &csv);
        } else if (strcmp(token, "MOTION") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            int motionId = db::GetMotionIdFromMotionName(csv.GetNextCell());
            mModelAfter.LoadMotion(motionId, name);
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
        } else if (strcmp(token, "MATALPHA") == 0) {
            alphaNum++;
        } else if (strcmp(token, "NODEVIS") == 0) {
            visibleNum++;
        } else if (strcmp(token, "SCATTER") == 0) {
            mScatterFrame = atn::atof(csv.GetNextCell());
            mActiveDistance = atn::atof(csv.GetNextCell());
            mLemons.Create(atoi(csv.GetNextCell()), MEMORY_TAG_0, "");
            for (unsigned int i = 0; i < mLemons.size(); i++) {
                mLemons[i] = Lemon::SetTask(this, 30000, i);
            }
        }
    } while (csv.NextLine());
    mMatAlpha.Create(alphaNum, MEMORY_TAG_0, "");
    mNodeVis.Create(visibleNum, MEMORY_TAG_0, "");
}

void LemonBucket::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    unsigned int alphaIdx = 0;
    unsigned int visibleIdx = 0;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MATALPHA") == 0) {
            mMatAlpha[alphaIdx].ReadRow(&csv, &mModelAfter);
            alphaIdx++;
        } else if (strcmp(token, "NODEVIS") == 0) {
            mNodeVis[visibleIdx].ReadRow(&csv, &mModelAfter);
            visibleIdx++;
        }
    } while (csv.NextLine());
}

int LemonBucket::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    switch (mState) {
    case STATE_FULL:
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        UpdateMotion(&mModelAfter);
        mModelAfter.SetMotionFrame(0, 0.0f);
        Update(mModel, 1);
        Update(mModelAfter, 1);
        ResetLemons();
        break;
    case STATE_SCATTER_REQUEST:
    case STATE_SCATTER:
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModelAfter.SetMotionSpeed(0, 1.0f);
        atn::SE::Play(sSeNames[0], 1.0f, 0, -1);
        ResetLemons();
        break;
    case STATE_EMPTY:
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModelAfter.SetMotionFrame(0, mModelAfter.GetMotionEndFrame(0));
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        ScatterLemons();
        break;
    }
    return mState;
}

void LemonBucket::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

bool LemonBucket::IsActive() {
    return mState == STATE_FULL;
}

bool LemonBucket::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    if (IsActive()) {
        atn::Vector3 diff = mPosition - position;
        if (fabsf(diff.y) < 30.0f) {
            diff.y = 0.0f;
        }
        float distSq = diff.GetSquareLength();
        if (distSq > 0.0f) {
            diff.Normalize();
        }
        if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
            if (distSq < 400.0f) {
                return true;
            }
        } else {
            PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
            if (distSq < 144.0f && player != 0) {
                atn::Vector3 playerDir(0.0f, 0.0f, 1.0f);
                playerDir.Transform(atn::RotMatrixY(player->GetRotation().y));
                if (playerDir.Dot(diff) >= 0.70710677f) {
                    return mDirection.Dot(-diff) < 0.9659258f;
                }
            }
        }
    }
    return false;
}

void LemonBucket::Operate(CharaTask* chara) {
    if (mState == STATE_FULL) {
        ScriptParam param(STATE_SCATTER);
        ScriptTrigger(&param);
    }
}

void LemonBucket::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* sub = mFolder.CreateFolder(folder, name);
    sub->AddInt("state", &mState, 0, 99, 1, 0, 0);
    sub->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    sub->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    sub->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    sub->AddBool("isShow", &mVisible, 0, 0);
    sub->AddFloat("positionRand", &mPositionRand, 0.0f, 100.0f, 0.5f, 0, 0);
    sub->AddRadian("rotationRand", &mRotationRand, 0.0f, 90.0f, 1.0f, 0, 0);
    sub->AddFloat("speedRand", &mSpeedRand, 0.0f, 100.0f, 0.5f, 0, 0);
    sub->AddFloat("speedBase", &mSpeedBase, 0.0f, 100.0f, 0.5f, 0, 0);
}

atn::Model* LemonBucket::GetCurrentModel() {
    if (mState == STATE_FULL) {
        return &mModel;
    }
    return &mModelAfter;
}

LemonBucket::~LemonBucket() {}

}  // namespace gmk
