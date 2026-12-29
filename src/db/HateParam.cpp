#include "db/CharaParam.h"

#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads /boot/hate_param.csv (0x8020FDEC). The file name is descriptive.
static const char* const sFileName = "/boot/hate_param.csv";

static HateParam* sHateParams;
static int sHateParamNum;

void LoadHateParam() {
    atn::Csv csv;
    if (sHateParams != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        if ((int)strlen(csv.GetNextCell()) != 0) {
            sHateParamNum++;
        }
    }
    sHateParams = new (MEMORY_TAG_3, "", "", 0) HateParam[sHateParamNum];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        if ((int)strlen(csv.GetNextCell()) == 0) {
            continue;
        }
        memset(&sHateParams[index], 0, sizeof(HateParam));
        csv.GetNextCell();
        sHateParams[index].mNearCharaOffset = atoi(csv.GetNextCell());
        sHateParams[index].mTargetChangeDiff = atoi(csv.GetNextCell());
        sHateParams[index].mHideDecrease = atoi(csv.GetNextCell());
        sHateParams[index].mOutOfSightDecrease = atoi(csv.GetNextCell());
        sHateParams[index].mHiddenRateMin = atn::atof(csv.GetNextCell());
        sHateParams[index].mHiddenRateSpeed = atn::atof(csv.GetNextCell());
        sHateParams[index].mMode = atoi(csv.GetNextCell());
        sHateParams[index].mBaseHateNear = atoi(csv.GetNextCell());
        sHateParams[index].mBaseHateFar = atoi(csv.GetNextCell());
        sHateParams[index].mBaseHateDecrease = atn::atof(csv.GetNextCell());
        sHateParams[index].mHateNear = atoi(csv.GetNextCell());
        sHateParams[index].mHateFar = atoi(csv.GetNextCell());
        sHateParams[index].mMinDistance = atn::atof(csv.GetNextCell());
        sHateParams[index].mMaxDistance = atn::atof(csv.GetNextCell());
        sHateParams[index].mDefRateFactor = atn::atof(csv.GetNextCell());
        sHateParams[index].mMDefRateFactor = atn::atof(csv.GetNextCell());
        sHateParams[index].mChargeFrameMin = atoi(csv.GetNextCell());
        sHateParams[index].mChargeFrameMax = atoi(csv.GetNextCell());
        sHateParams[index].mKeepFrame = atoi(csv.GetNextCell());
        sHateParams[index].mDecayFrame = atoi(csv.GetNextCell());
        sHateParams[index].mRecoveryFrame = atoi(csv.GetNextCell());
        sHateParams[index].mAttackRecoveryRate = atn::atof(csv.GetNextCell());
        sHateParams[index].mOuterDistanceRate = atn::atof(csv.GetNextCell());
        sHateParams[index].mOuterAftereffectFrame = atoi(csv.GetNextCell());
        sHateParams[index].mOffsetX = atn::atof(csv.GetNextCell());
        sHateParams[index].mOffsetY = atn::atof(csv.GetNextCell());
        sHateParams[index].mOffsetZ = atn::atof(csv.GetNextCell());
        index++;
    }
    atn::Loader::sInstance->FreeFile(data);
}

HateParam::HateParam() {}

const HateParam* GetHateParam(int number) {
    if (number < sHateParamNum) {
        return &sHateParams[number];
    }
    return sHateParams;
}
