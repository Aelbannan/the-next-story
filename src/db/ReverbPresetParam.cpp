#include "db/ReverbPresetParam.h"

#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/AudioDevice.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads the reverb presets. The file name is descriptive.

static const char* const sFileName = "/boot/reverb_preset_param.csv";
static const char* const sFusedModes[] = {"normal", "metal", "smallroom", "largeroom", "hall", "cave", 0};

static db::ReverbPresetParam* sPresets;
static int sPresetNum;

// The name is descriptive.
static inline int GetFusedMode(const char* name) {
    for (int i = 0; sFusedModes[i] != 0; i++) {
        if (strncmp(name, sFusedModes[i], strlen(sFusedModes[i])) == 0) {
            return i;
        }
    }
    return -1;
}

void LoadReverbPresetParam() {
    atn::Csv csv;
    if (sPresets != 0) {
        return;
    }
    if (atn::AudioDevice::Order() == 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && (int)strlen(cell) != 0) {
            sPresetNum++;
        }
    }
    sPresets = new (MEMORY_TAG_12, "", "", 0) db::ReverbPresetParam[sPresetNum];
    atn::AudioDevice::Order()->ClearReverbPresets();

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && (int)strlen(cell) != 0) {
            db::ReverbPresetParam* param = &sPresets[index];
            param->mId = atoi(csv.GetCurrentCell());
            param->mFusedMode = GetFusedMode(csv.GetNextCell());
            param->mFusedTime = atn::atof(csv.GetNextCell());
            param->mInitialDelay = atn::atof(csv.GetNextCell());
            param->mDamping = atn::atof(csv.GetNextCell());
            param->mPreDelayTime = atn::atof(csv.GetNextCell());
            param->mColoration = atn::atof(csv.GetNextCell());
            param->mEarlyGain = atn::atof(csv.GetNextCell());
            param->mFusedGain = atn::atof(csv.GetNextCell());
            atn::AudioDevice::Order()->AddReverbPreset(param);
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}
