#include "atn/LipSyncControl.h"

#include <macros.h>
#include <string.h>

#include "atn/Csv.h"
#include "atn/Model.h"
#include "atn/StringUtil.h"

namespace atn {

// Number of a vowel; 5 is a closed mouth. The name is descriptive.
static inline int GetVowelNo(const char* text) {
    if (strcmp(text, "A") == 0) {
        return 0;
    }
    if (strcmp(text, "I") == 0) {
        return 1;
    }
    if (strcmp(text, "U") == 0) {
        return 2;
    }
    if (strcmp(text, "E") == 0) {
        return 3;
    }
    return strcmp(text, "O") != 0 ? 5 : 4;
}

void LipSyncData::Analyze(const char* data, unsigned int size) {
    CsvTab csv(data, size);
    mParams.Create(atoi(csv.GetNextCell()), MEMORY_TAG_4);
    mUnk08 = atoi(csv.GetNextCell());
    int i = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") == 0) {
            break;
        }
        Param& param = mParams[i];
        param.mVowel = GetVowelNo(csv.GetNextCell());
        param.mWeight = atof(csv.GetNextCell());
        i++;
    }
}

LipSyncControl::LipSyncControl()
    : mData(0), mPosition(0.0f), mStep(1.0f), mWeightScale(8.0f), mLookAhead(6.0f), mMaxChange(0.15f), mGetMotionId(0) {
    mBlendSpeeds[0] = 0.3f;
    mBlendSpeeds[1] = 0.2f;
    mBlendSpeeds[2] = 0.25f;
    mBlendSpeeds[3] = 0.2f;
    mBlendSpeeds[4] = 0.25f;
    mBlendSpeeds[5] = 0.05f;
}

void LipSyncControl::Update(Model* model) {
    if (mData == 0 || IsEnd()) {
        model->ClearMotion(5, 0.0f);
        return;
    }
    int index = MIN((int)mData->mParams.size() - 1, (int)(mPosition + mLookAhead));
    if (index >= 0 && index < (int)mData->mParams.size()) {
        const LipSyncData::Param& param = mData->mParams[index];
        model->SetMotion(5, mGetMotionId(param.mVowel), 0.0f, 1, 0, 0.1f, 1);
        float now = model->GetMotionBlendMax(5);
        float diff = param.mWeight * mWeightScale - now;
        float blend = now + MAX(-mMaxChange, MIN(mMaxChange, diff));
        model->mMotionSets[5].mBlendMax = MIN(1.0f, MAX(0.0f, blend));
        model->mMotionSets[5].mBlendSpeed = mBlendSpeeds[param.mVowel];
    }
    mPosition += mStep;
}

}  // namespace atn
