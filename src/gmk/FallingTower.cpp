#include "gmk/FallingTower.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MathUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

namespace gmk {

FallingTower* FallingTower::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) FallingTower(parent, id, no);
    }
    return 0;
}

FallingTower::FallingTower(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(8, 0x20),
      mFallFrame(0),
      mSplashFrame(0),
      mFallTime(0),
      mSplashTime(0),
      mMatAlphaValue(1.0f),
      mWaveTime(0.0f),
      mBlendStart(0.0f),
      mBlendTime(0.0f),
      mWaveTo(mWave[0]),
      mWaveFrom(mWave[0]) {
    mState = STATE_INIT;
}

FallingTower::~FallingTower() {}

bool FallingTower::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        return true;
    }
    return false;
}

void FallingTower::Execute() {
    if (mState == STATE_INIT) {
        Start();
    } else if (mState == STATE_FALL_REQUEST) {
        ScriptParam param(STATE_FALL);
        ScriptTrigger(&param);
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }

    switch (mState) {
    case STATE_FALL:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mFallFrame >= mFallTime) {
            ScriptParam param(STATE_SPLASH);
            ScriptTrigger(&param);
        }
        mFallFrame++;
        break;
    case STATE_SPLASH:
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mSplashFrame >= mSplashTime) {
            ScriptParam param(STATE_FALLEN);
            ScriptTrigger(&param);
        }
        mSplashFrame++;
        break;
    }

    UpdateWave();
}

void FallingTower::Draw() {
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
}

bool FallingTower::IsLoadingResource() {
    bool isLoading = false;
    if (mModel.IsLoading() || mColli.IsLoading() || mEfp.IsLoading()) {
        isLoading = true;
    }
    return isLoading;
}

void FallingTower::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(token, "MOTION") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            int motionNo = db::GetMotionIdFromMotionName(csv.GetNextCell());
            mModel.LoadMotion(motionNo, name);
        } else if (strcmp(token, "COLLI_OBJECT") == 0) {
            mColli.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP") == 0) {
            mEfp.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "SPLASH") == 0) {
            mFallTime = atoi(csv.GetNextCell());
            mSplashTime = atoi(csv.GetNextCell());
        } else if (strcmp(token, "MATALPHA") == 0) {
            mMatAlphaName = csv.GetNextCell();
            mMatAlphaValue = atn::atof(csv.GetNextCell());
        } else if (strcmp(token, "WAVE") == 0) {
            int idx0 = atn::atoi(csv.GetNextCell());
            int idx1 = atn::atoi(csv.GetNextCell());
            if (idx1 >= 0 && idx1 < 2) {
                mWave[idx0][idx1].mAmplitude = atn::atof(csv.GetNextCell());
                mWave[idx0][idx1].mPeriod = atn::atof(csv.GetNextCell());
                mWave[idx0][idx1].mPhase = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            }
        } else if (strcmp(token, "WAVEBLEND") == 0) {
            int idx = atn::atoi(csv.GetNextCell());
            mWaveBlend[idx] = atn::atof(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void FallingTower::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetMatrix(mModel.GetMatrix());
    ScriptParam param(STATE_STAND);
    ScriptTrigger(&param);
}

// Blends from one wave to the other. The name is descriptive.
void FallingTower::ChangeWave(int from, int to) {
    mBlendTime = mWaveBlend[from] / 30.0f;
    mWaveTo = mWave[to];
    mWaveFrom = mWave[from];
    mBlendStart = mWaveTime;
}

inline float FallingTower::Wave::Calc(float time) const {
    float angle = atn::NormalizeAngle(mPeriod * time + mPhase);
    return mAmplitude * sinf(angle);
}

void FallingTower::UpdateWave() {
    int nodes[2];
    nodes[0] = mModel.GetNodeNoByName("joint1", 0);
    nodes[1] = mModel.GetNodeNoByName("joint2", 0);

    float heights[2];
    for (int i = 0; i < 2; i++) {
        float toHeight = mWaveTo->Calc(mWaveTime);
        float fromHeight = mWaveFrom->Calc(mWaveTime);
        float rate = atn::Clamp((mWaveTime - mBlendStart) / mBlendTime, 0.0f, 1.0f);
        heights[i] = atn::Lerp(fromHeight, toHeight, rate);
    }

    for (int i = 0; i < 2; i++) {
        if (nodes[i] > -1) {
            atn::Matrix3x4& mtx = mModel.GetPose().mNodeMtx[nodes[i]];
            mtx = atn::TransMatrix(atn::Vector3(0.0f, heights[i], 0.0f));
            mtx.PreMultiply(mModel.GetMatrix());
        }
    }

    mWaveTime += 1.0f / 30.0f;
}

int FallingTower::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }

    switch (param->mState) {
    case STATE_STAND:
        mFallFrame = 0;
        mSplashFrame = 0;
        mWaveTime = 0.0f;
        mBlendTime = 1.0f;
        mBlendStart = 0.0f;
        mWaveTo = mWave[0];
        mWaveFrom = mWave[0];
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        mColli.SetMatrix(mModel.GetMatrix());
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    case STATE_FALL:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 0, 1, 0.1f, 1);
        atn::EffectManager::instance_->PlayEfp(mEfp, &mModel, 1.0f);
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    case STATE_SPLASH:
        ChangeWave(0, 1);
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    case STATE_FALLEN:
        ChangeWave(1, 0);
        mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        break;
    }

    mState = param->mState;
    return mState;
}

void FallingTower::SetGimmickState(int state) {
    ScriptParam param;
    switch (state) {
    case 0:
    case 1:
        param.mState = STATE_STAND;
        ScriptTrigger(&param);
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        param.mState = STATE_FALLEN;
        ScriptTrigger(&param);
        break;
    }

    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

atn::Model* FallingTower::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
