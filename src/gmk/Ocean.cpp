#include "gmk/Ocean.h"

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/MindowsFolder.h"
#include "atn/StringUtil.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace gmk {

static float sGridSize = 45.455f;  // 0x8087DF88, name descriptive: size of a grid cell

Ocean* Ocean::sInstance;

Ocean* Ocean::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Ocean(parent, id, no);
    }
    return 0;
}

Ocean::~Ocean() {
    sInstance = 0;
}

Ocean* Ocean::GetInstance() {
    return sInstance;
}

bool Ocean::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        sInstance = this;
        return true;
    }
    return false;
}

void Ocean::Execute() {
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    UpdateWave();
}

void Ocean::Draw() {
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
}

bool Ocean::IsLoadingResource() {
    bool isLoading = false;
    if (mModel.IsLoading()) {
        isLoading = true;
    }
    return isLoading;
}

void Ocean::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
                ReadModelAttributes(&mModel, &csv);
            } else if (strcmp(token, "WAVE") == 0) {
                int state = atn::atoi(csv.GetNextCell());
                int wave = atn::atoi(csv.GetNextCell());
                if (wave >= 0 && wave < 2) {
                    mWaves[state][wave].mAmplitude = atn::atof(csv.GetNextCell());
                    mWaves[state][wave].mPeriod = atn::atof(csv.GetNextCell());
                    mWaves[state][wave].mPhase = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
                }
            }
        }
    } while (csv.NextLine());
}

void Ocean::Start() {
    ScriptParam param(1);
    ScriptTrigger(&param);
}

void Ocean::UpdateWave() {
    int joint[2];
    joint[0] = mModel.GetNodeNoByName("joint1", 0);
    joint[1] = mModel.GetNodeNoByName("joint2", 0);

    float offset[2];
    for (int i = 0; i < 2; i++) {
        offset[i] = mWaves[mState][i].Calc(mWaveTime);
    }

    for (int i = 0; i < 2; i++) {
        if (joint[i] > -1) {
            atn::Matrix3x4* mtx = &mModel.GetPose().mNodeMtx[joint[i]];
            *mtx = atn::TransMatrix(0.0f, offset[i], 0.0f);
            mtx->PreMultiply(mModel.GetMatrix());
        }
    }

    mWaveTime += 1.0f / 30.0f;
}

atn::Vector3 Ocean::GetWavePoint(atn::Vector3 position) const {
    atn::Vector3 base(-1000.0f, 0.0f, -1000.0f);
    atn::Matrix3x4 invMtx = atn::GetInverse(mModel.GetMatrix());
    atn::Vector3 localPos = invMtx * position;

    double intX;
    double intZ;
    double fracX = modf((localPos.x - base.x) / sGridSize, &intX);
    // BUG: takes the x of the origin (0x5C(r1) is read twice), without effect, since both are -1000.
    double fracZ = modf((localPos.z - base.x) / sGridSize, &intZ);

    const float table[4] = {1.0f, 0.5f, 0.0f, 0.5f};
    int x = (int)intX;
    int z = (int)intZ;
    int zOff = 4 - (z % 4);
    int xOff = x % 4;

    // The four corners of the cell. One row in z is three places further, which is one place back modulo 4.
    int corner0 = xOff + zOff;
    int corner1 = xOff + zOff + 1;
    int corner2 = xOff + zOff + 3;
    int corner3 = xOff + zOff + 4;

    float w[4] = {
        table[corner0 % 4],
        table[corner1 % 4],
        table[corner2 % 4],
        table[corner3 % 4],
    };

    float rate = w[0] * ((1.0f - (float)fracX) * (1.0f - (float)fracZ)) +
                 w[1] * ((float)fracX * (1.0f - (float)fracZ)) +
                 w[2] * ((1.0f - (float)fracX) * (float)fracZ) +
                 w[3] * ((float)fracX * (float)fracZ);
    rate = 1.0f <= rate ? 1.0f : rate;
    rate = 0.0f >= rate ? 0.0f : rate;

    int joint[2];
    joint[0] = mModel.GetNodeNoByName("joint1", 0);
    joint[1] = mModel.GetNodeNoByName("joint2", 0);

    float y[2];
    for (int i = 0; i < 2; i++) {
        if (joint[i] > -1) {
            y[i] = mModel.GetPose().mNodeMtx[joint[i]].GetTranslation().y;
        }
    }

    float height = y[0] * rate + y[1] * (1.0f - rate);
    atn::Vector3 result = position;
    result.y = height;
    return result;
}

int Ocean::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    return mState;
}

void Ocean::SetGimmickState(int state) {
    ScriptParam param;
    if (state >= 0 && state < 2) {
        param.mState = 1;
        ScriptTrigger(&param);
    }
}

void Ocean::SetMindows(atn::MindowsFolder* parent) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* folder = mFolder.CreateFolder(parent, name);
    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    folder->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    folder->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddBool("isShow", &mVisible, 0, 0);
    folder->AddInt("locData", &mLocData, 0, 99, 1, 0, 0);
    mMotionCommand.SetMindows(folder);
    for (int i = 0; i < 2; i++) {
        char stateName[256];
        sprintf(stateName, "State %d\n", i);
        atn::MindowsFolder* stateFolder = folder->AddFolder(stateName);
        for (int j = 0; j < 2; j++) {
            char waveName[256];
            sprintf(waveName, "Wave %d\n", j);
            atn::MindowsFolder* waveFolder = stateFolder->AddFolder(waveName);
            waveFolder->AddFloat("Amplitude", &mWaves[i][j].mAmplitude, -10000.0f, 10000.0f, 0.01f, 0, 0);
            waveFolder->AddFloat("Period", &mWaves[i][j].mPeriod, -10000.0f, 10000.0f, 0.01f, 0, 0);
            waveFolder->AddRadian("Phase", &mWaves[i][j].mPhase, -10000.0f, 10000.0f, 0.01f, 0, 0);
        }
    }
}

atn::Model* Ocean::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
