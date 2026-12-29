#pragma once
#ifndef DB_REVERBPRESETPARAM_H
#define DB_REVERBPRESETPARAM_H

namespace db {

// Record of /boot/reverb_preset_param.csv, sizeof 0x24. The name comes from db::GetReverbPresetParamByIndex in
// LastWorld_tools.rso; the members are used by atn::AudioDevice::AddReverbPreset.
struct ReverbPresetParam {
    int mId;              // +0x00, column 1
    int mFusedMode;       // +0x04, index of one of six words ("normal", "metal", ...), or -1
    float mFusedTime;     // +0x08
    float mInitialDelay;  // +0x0C, column 「Initial Delay」, 5 to 40; a fifth of it is the filter type
    float mDamping;       // +0x10, column 「LPF Cutoff」 of reverb_preset_param.csv
    float mPreDelayTime;  // +0x14, column 「Reverb Delay」, up to 0.05
    float mColoration;    // +0x18, column 「Density」 of reverb_preset_param.csv
    float mEarlyGain;     // +0x1C
    float mFusedGain;     // +0x20
};

}  // namespace db

void LoadReverbPresetParam();  // 0x802196D0, name descriptive: reads /boot/reverb_preset_param.csv

#endif  // DB_REVERBPRESETPARAM_H
