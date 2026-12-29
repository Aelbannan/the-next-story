#include "gmk/OpenBoard.h"
#include "Config.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include <math.h>
#include <string.h>

namespace gmk {

OpenBoard* OpenBoard::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) OpenBoard(parent, id, no);
    }
    return 0;
}

OpenBoard::~OpenBoard() {}

bool OpenBoard::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        mColli.SetOwner(this);
        return true;
    }
    return false;
}

void OpenBoard::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    atn::Matrix3x4 mtx = atn::RotMatrixY(mRotation.y);
    mtx.SetTranslation(mPosition);
    mColli.SetMatrix(mtx);
    mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);

    mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 0, 1, 0.1f, 1);
    mModel.SetMotionSpeed(0, 0.0f);
    mModel.SetMotionFrame(0, 0.0f);
    mOpenFrame.Reset(0.0f);

    ScriptParam param(mLocData + 1);
    ScriptTrigger(&param);
}

void OpenBoard::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    if (mState == STATE_STOPPED) {
        return;
    }

    atn::Vector3 max;
    atn::Vector3 min;
    min = mModel.GetChunk()->GetMin();
    max = mModel.GetChunk()->GetMax();
    float dx = max.x - min.x;
    if (dx < 0.0f) {
        dx = -dx;
    }
    float halfWidth = dx / 2.0f;

    atn::Matrix3x4 invMtx = atn::GetInverse(mModel.GetMatrix());
    float minDist = mOpenDistance;
    if (PlayerManager::instance_ != 0) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            atn::Vector3 localPos = invMtx * player->GetPosition();
            // BUG: only one side is tested, the x is meant without its sign like the z.
            if (localPos.x < 1.5f * halfWidth) {
                float dist = localPos.z;
                if (dist < 0.0f) {
                    dist = -dist;
                }
                if (dist < minDist) {
                    minDist = dist;
                }
            }
        }
    } else {
        atn::Vector3 localPos = invMtx * atn::RenderManager::instance_->GetCamera().GetPosition();
        float dist = fabsf(localPos.z);
        if (dist < minDist) {
            minDist = dist;
        }
    }

    float targetFrame = (1.0f - minDist / mOpenDistance) * mModel.GetMotionEndFrame(0);
    if (fabsf(targetFrame - mModel.GetMotionFrame(0)) > 0.01f) {
        if (atn::EffectManager::instance_ != 0 &&
            !atn::EffectManager::instance_->GroupCheck(this, 0) &&
            mEfp.mCore != 0) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfp, &mModel, 1.0f);
        }
    }

    mOpenFrame.Start(targetFrame, 45.0f, 2.0f);
    mOpenFrame.Update();
    mModel.SetMotionFrame(0, mOpenFrame.mValue);

    if (GetCurrentModel() != 0) {
        UpdateMotion(GetCurrentModel());
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }

    atn::Matrix3x4 mtx = atn::RotMatrixY(mRotation.y);
    mtx.SetTranslation(mPosition);
    mColli.SetMatrix(mtx);
}

void OpenBoard::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool OpenBoard::IsLoadingResource() {
    if (mModel.IsLoading()) {
        return true;
    }
    if (mColli.IsLoading()) {
        return true;
    }
    return mEfp.IsLoading() != 0;
}

void OpenBoard::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    char* token;
    char name[256];
    do {
        token = csv.GetNextCell();
        if (token[0] != ';') {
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
                mColli.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "EFP") == 0) {
                mEfp.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "OPEN_DISTANCE") == 0) {
                mOpenDistance = atn::atof(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

int OpenBoard::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState < STATE_INIT || mState > STATE_STOPPED) {
        mState = STATE_INIT;
    }
    return mState;
}

void OpenBoard::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

bool OpenBoard::IsActive() {
    return mState == STATE_ACTIVE;
}

void OpenBoard::SetMindows(atn::MindowsFolder* folder) {}

atn::Model* OpenBoard::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
