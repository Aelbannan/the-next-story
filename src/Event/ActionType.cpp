// Table of the types of actions of the event sequences, with a description of their parameters. The editor that wrote
// the sequence files used the same table. The name of the file is descriptive.
#include "Event/Action.h"

#include "atn/Crc.h"

// Parameters that all actions have.
static const ActionType::Param s_CommonParams[] = {
    {"name", CalcCrc32("name", 0), Event::Param::TYPE_NAME, ToParamDefault(0)},
    {"frame_start", CalcCrc32("frame_start", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"frame_end", CalcCrc32("frame_end", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"frame_in", CalcCrc32("frame_in", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"frame_out", CalcCrc32("frame_out", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
};

static const ActionType::Selection s_EffectPlayContinueTypes[] = {
    {"再生", "play"},
    {"停止", "stop"},
};
static const ActionType::Selection s_EffectPlayContinueSlots[] = {
    {"0", "0"},
    {"1", "1"},
    {"2", "2"},
    {"3", "3"},
};
static const ActionType::Param s_EffectPlayParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_EFFECT, ToParamDefault(0)},
    {"actor", CalcCrc32("actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"offset_x", CalcCrc32("offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0)},
    {"offset_y", CalcCrc32("offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0)},
    {"offset_z", CalcCrc32("offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0)},
    {"scale", CalcCrc32("scale", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"fix_rot", CalcCrc32("fix_rot", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"rot_x", CalcCrc32("rot_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0)},
    {"rot_y", CalcCrc32("rot_y", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0)},
    {"rot_z", CalcCrc32("rot_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0)},
    {"stop", CalcCrc32("stop", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"continue", CalcCrc32("continue", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"continue_type", CalcCrc32("continue_type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2,
    s_EffectPlayContinueTypes},
    {"continue_slot", CalcCrc32("continue_slot", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4,
    s_EffectPlayContinueSlots},
};

static const ActionType::Param s_AnimPlayParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_ANIMATION, ToParamDefault(0)},
    {"speed", CalcCrc32("speed", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"loop", CalcCrc32("loop", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"continue", CalcCrc32("continue", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Param s_MessageChoiceParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_MESSAGE, ToParamDefault(0)},
    {"label1", CalcCrc32("label1", 0), Event::Param::TYPE_LABEL, ToParamDefault(-1)},
    {"label2", CalcCrc32("label2", 0), Event::Param::TYPE_LABEL, ToParamDefault(-1)},
    {"label3", CalcCrc32("label3", 0), Event::Param::TYPE_LABEL, ToParamDefault(-1)},
    {"timeout", CalcCrc32("timeout", 0), Event::Param::TYPE_LABEL, ToParamDefault(-1)},
};

static const ActionType::Param s_MessageWindowParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_MESSAGE, ToParamDefault(0)},
    {"continue", CalcCrc32("continue", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Selection s_MessagePrintAligns[] = {
    {"center", "center"},
    {"left", "left"},
    {"right", "right"},
};
static const ActionType::Selection s_MessagePrintLayouts[] = {
    {"bottom/center", "bottom/center"},
    {"middle/center", "middle/center"},
    {"bottom/right", "bottom/right"},
};
static const ActionType::Param s_MessagePrintParams[] = {
    {"num", CalcCrc32("num", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_MESSAGE, ToParamDefault(0)},
    {"pos_x", CalcCrc32("pos_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"offset", CalcCrc32("offset", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"layout", CalcCrc32("layout", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_MessagePrintLayouts},
    {"align", CalcCrc32("align", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_MessagePrintAligns},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
    {"continue", CalcCrc32("continue", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Param s_AudioSoundParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_SOUND, ToParamDefault(0)},
    {"3d", CalcCrc32("3d", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"actor", CalcCrc32("actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"offset_x", CalcCrc32("offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0)},
    {"offset_y", CalcCrc32("offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0)},
    {"offset_z", CalcCrc32("offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0)},
    {"volume", CalcCrc32("volume", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"reverb", CalcCrc32("reverb", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"pitch", CalcCrc32("pitch", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"forget", CalcCrc32("forget", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"speaker", CalcCrc32("speaker", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Param s_AudioMusicParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_MUSIC, ToParamDefault(0)},
    {"volume", CalcCrc32("volume", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
};

static const ActionType::Selection s_AudioEnvTypes[] = {
    {"event play", "event play"},
    {"event stop", "event stop"},
    {"map ambient", "map ambient"},
    {"map 3d", "map 3d"},
    {"foot step", "foot step"},
};
static const ActionType::Selection s_AudioEnvSlots[] = {
    {"1", "1"},
    {"2", "2"},
    {"3", "3"},
    {"4", "4"},
};
static const ActionType::Param s_AudioEnvParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_AudioEnvTypes},
    {"param1", CalcCrc32("param1", 0), 34},
    {"param2", CalcCrc32("param2", 0), 34},
    {"param3", CalcCrc32("param3", 0), 34},
    {"param4", CalcCrc32("param4", 0), 34},
    {"param5", CalcCrc32("param5", 0), 34},
};

static const ActionType::Param s_AudioEnvEventPlayParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_AudioEnvTypes},
    {"slot", CalcCrc32("slot", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_AudioEnvSlots},
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_SOUND, ToParamDefault(0)},
    {"volume", CalcCrc32("volume", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"reverb", CalcCrc32("reverb", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"pitch", CalcCrc32("pitch", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
};

static const ActionType::Param s_AudioEnvEventStopParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_AudioEnvTypes},
    {"slot", CalcCrc32("slot", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_AudioEnvSlots},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_AudioEnvMapAmbientParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_AudioEnvTypes},
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_AudioEnvMap3dParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_AudioEnvTypes},
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_AudioEnvFootStepParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_AudioEnvTypes},
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param* s_AudioEnvVariants[] = {
    s_AudioEnvEventPlayParams,
    s_AudioEnvEventStopParams,
    s_AudioEnvMapAmbientParams,
    s_AudioEnvMap3dParams,
    s_AudioEnvFootStepParams,
};

static const ActionType::Param s_AudioEffectParams[] = {
    {"reverb", CalcCrc32("reverb", 0), Event::Param::TYPE_REVERB, ToParamDefault(1)},
};

static const ActionType::Param s_AudioVoiceParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_SOUND, ToParamDefault(0)},
    {"3d", CalcCrc32("3d", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"actor", CalcCrc32("actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"offset_x", CalcCrc32("offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0)},
    {"offset_y", CalcCrc32("offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0)},
    {"offset_z", CalcCrc32("offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0)},
    {"volume", CalcCrc32("volume", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"reverb", CalcCrc32("reverb", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"pitch", CalcCrc32("pitch", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"forget", CalcCrc32("forget", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"lips", CalcCrc32("lips", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
};

static const ActionType::Selection s_AudioMultiTypes[] = {
    {"play", "play"},
    {"stop", "stop"},
};
static const ActionType::Param s_AudioMultiParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2, s_AudioMultiTypes},
    {"param1", CalcCrc32("param1", 0), 34},
    {"param2", CalcCrc32("param2", 0), 34},
    {"param3", CalcCrc32("param3", 0), 34},
    {"param4", CalcCrc32("param4", 0), 34},
    {"param5", CalcCrc32("param5", 0), 34},
    {"param6", CalcCrc32("param6", 0), 34},
};

static const ActionType::Param s_AudioMultiPlayParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2, s_AudioMultiTypes},
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_SOUND, ToParamDefault(0)},
    {"volume", CalcCrc32("volume", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"stopBgm", CalcCrc32("stopBgm", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"stop2d", CalcCrc32("stop2d", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"stop3d", CalcCrc32("stop3d", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"stopStep", CalcCrc32("stopStep", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Param s_AudioMultiStopParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2, s_AudioMultiTypes},
    {"param1", CalcCrc32("param1", 0), 40},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
};

static const ActionType::Param* s_AudioMultiVariants[] = {
    s_AudioMultiPlayParams,
    s_AudioMultiStopParams,
};

static const ActionType::Selection s_MoviePlaySizes[] = {
    {"full screen", "full screen"},
    {"center", "center"},
    {"fit width", "fit width"},
};
static const ActionType::Param s_MoviePlayParams[] = {
    {"movie", CalcCrc32("movie", 0), Event::Param::TYPE_MOVIE, ToParamDefault(0)},
    {"size", CalcCrc32("size", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_MoviePlaySizes},
    {"loop", CalcCrc32("loop", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"volume", CalcCrc32("volume", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
};

static const ActionType::Selection s_CheckTypes[] = {
    {"jump", "jump"},
    {"target", "target"},
    {"key press", "key press"},
    {"pad motion", "pad motion"},
};
static const ActionType::Param s_CheckParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_CheckTypes},
    {"param1", CalcCrc32("param1", 0), 34},
    {"param2", CalcCrc32("param2", 0), 34},
    {"param3", CalcCrc32("param3", 0), 34},
    {"param4", CalcCrc32("param4", 0), 34},
    {"param5", CalcCrc32("param5", 0), 34},
    {"param6", CalcCrc32("param6", 0), 34},
    {"param7", CalcCrc32("param7", 0), 34},
    {"param8", CalcCrc32("param8", 0), 34},
};

static const ActionType::Param s_CheckJumpParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_CheckTypes},
    {"label", CalcCrc32("label", 0), Event::Param::TYPE_LABEL, ToParamDefault(-1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
};

static const ActionType::Param s_CheckTargetParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_CheckTypes},
    {"label", CalcCrc32("label", 0), Event::Param::TYPE_LABEL, ToParamDefault(-1)},
    {"target_actor", CalcCrc32("target_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"target_node", CalcCrc32("target_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"target_offset_x", CalcCrc32("target_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"target_offset_y", CalcCrc32("target_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"target_offset_z", CalcCrc32("target_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"radius", CalcCrc32("radius", 0), Event::Param::TYPE_FLOAT, ToParamDefault(10.0f)},
    {"param8", CalcCrc32("param8", 0), 40},
};

static const ActionType::Selection s_CheckActions[] = {
    {"press count", "press count"},
    {"press timer", "press timer"},
    {"release count", "release count"},
    {"release timer", "release timer"},
    {"hold count", "hold count"},
};
static const ActionType::Param s_CheckKeyPressParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_CheckTypes},
    {"key", CalcCrc32("key", 0), Event::Param::TYPE_KEY, ToParamDefault(0)},
    {"action", CalcCrc32("action", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_CheckActions},
    {"count", CalcCrc32("count", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"timer", CalcCrc32("timer", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"label", CalcCrc32("label", 0), Event::Param::TYPE_LABEL, ToParamDefault(-1)},
    {"failure", CalcCrc32("failure", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
};

static const ActionType::Selection s_CheckSources[] = {
    {"wiimote_x", "wiimote_x"},
    {"wiimote_y", "wiimote_y"},
    {"wiimote_z", "wiimote_z"},
    {"nunchuk_x", "nunchuk_x"},
    {"nunchuk_y", "nunchuk_y"},
    {"nunchuk_z", "nunchuk_z"},
};
static const ActionType::Selection s_CheckOperators[] = {
    {"sign_change", "sign_change"},
};
static const ActionType::Param s_CheckPadMotionParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_CheckTypes},
    {"source", CalcCrc32("source", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 6, s_CheckSources},
    {"operator", CalcCrc32("operator", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 1, s_CheckOperators},
    {"count", CalcCrc32("count", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"timer", CalcCrc32("timer", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"label", CalcCrc32("label", 0), Event::Param::TYPE_LABEL, ToParamDefault(-1)},
    {"failure", CalcCrc32("failure", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
};

static const ActionType::Param* s_CheckVariants[] = {
    s_CheckJumpParams,
    s_CheckTargetParams,
    s_CheckKeyPressParams,
    s_CheckPadMotionParams,
};

static const ActionType::Selection s_NotifyOperators[] = {
    {"set", "set"},
    {"add", "add"},
    {"substract", "substract"},
    {"multiply", "multiply"},
    {"divide", "divide"},
};
static const ActionType::Param s_NotifyParams[] = {
    {"operator", CalcCrc32("operator", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_NotifyOperators},
    {"value", CalcCrc32("value", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
};

static const ActionType::Param s_GodRayParams[] = {
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
    {"blur", CalcCrc32("blur", 0), Event::Param::TYPE_FLOAT, ToParamDefault(-3.0f)},
};

static const ActionType::Param s_LightSunParams[] = {
    {"area", CalcCrc32("area", 0), Event::Param::TYPE_AREA, ToParamDefault(-1)},
    {"light", CalcCrc32("light", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"dir_x", CalcCrc32("dir_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(-0.5774f)},
    {"dir_y", CalcCrc32("dir_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(-0.5774f)},
    {"dir_z", CalcCrc32("dir_z", 0), Event::Param::TYPE_FLOAT, ToParamDefault(-0.5774f)},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
};

static const ActionType::Param s_LightAmbientParams[] = {
    {"area", CalcCrc32("area", 0), Event::Param::TYPE_AREA, ToParamDefault(-1)},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
};

static const ActionType::Param s_LightSpotParams[] = {
    {"target_actor", CalcCrc32("target_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"target_node", CalcCrc32("target_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"target_offset_x", CalcCrc32("target_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"target_offset_y", CalcCrc32("target_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"target_offset_z", CalcCrc32("target_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"size", CalcCrc32("size", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
};

static const ActionType::Selection s_LightPointNumbers[] = {
    {"0", "0"},
    {"1", "1"},
};
static const ActionType::Param s_LightPointParams[] = {
    {"number", CalcCrc32("number", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2, s_LightPointNumbers},
    {"target_actor", CalcCrc32("target_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"target_node", CalcCrc32("target_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"target_offset_x", CalcCrc32("target_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"target_offset_y", CalcCrc32("target_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"target_offset_z", CalcCrc32("target_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"radius", CalcCrc32("radius", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
};

static const ActionType::Param s_LightSpot2Params[] = {
    {"target_actor", CalcCrc32("target_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"target_node", CalcCrc32("target_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"target_offset_x", CalcCrc32("target_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"target_offset_y", CalcCrc32("target_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"target_offset_z", CalcCrc32("target_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"dir_x", CalcCrc32("dir_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"dir_y", CalcCrc32("dir_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"dir_z", CalcCrc32("dir_z", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"length", CalcCrc32("length", 0), Event::Param::TYPE_FLOAT, ToParamDefault(200.0f)},
    {"angle", CalcCrc32("angle", 0), Event::Param::TYPE_FLOAT, ToParamDefault(100.0f)},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
};

static const ActionType::Param s_LightSurroundParams[] = {
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
};

static const ActionType::Selection s_BrightnessLevels[] = {
    {"普通", "SCALE_1"},
    {"やや明るい", "SCALE_2"},
    {"明るい", "SCALE_4"},
    {"暗い", "DIVIDE_2"},
};
static const ActionType::Param s_BrightnessParams[] = {
    {"brightness", CalcCrc32("brightness", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_BrightnessLevels},
};

static const ActionType::Selection s_ColorMatrixPresets[] = {
    {"custom", "custom"},
    {"default", "default"},
    {"grayscale", "grayscale"},
    {"sepia", "sepia"},
    {"negative", "negative"},
    {"brightness -0.5", "brightness -0.5"},
    {"brightness -0.2", "brightness -0.2"},
    {"brightness +0.2", "brightness +0.2"},
    {"brightness +0.5", "brightness +0.5"},
    {"constrast -0.5", "constrast -0.5"},
    {"constrast -0.2", "constrast -0.2"},
    {"constrast +1.2", "constrast +1.2"},
    {"constrast +2.0", "constrast +2.0"},
};
static const ActionType::Param s_ColorMatrixParams[] = {
    {"preset", CalcCrc32("preset", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 13, s_ColorMatrixPresets},
    {"r_r", CalcCrc32("r_r", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"r_g", CalcCrc32("r_g", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"r_b", CalcCrc32("r_b", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"g_r", CalcCrc32("g_r", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"g_g", CalcCrc32("g_g", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"g_b", CalcCrc32("g_b", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"b_r", CalcCrc32("b_r", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"b_g", CalcCrc32("b_g", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"b_b", CalcCrc32("b_b", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"r_add", CalcCrc32("r_add", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"g_add", CalcCrc32("g_add", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"b_add", CalcCrc32("b_add", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
};

static const ActionType::Selection s_ColorGradationNumbers[] = {
    {"0", "0"},
    {"1", "1"},
};
static const ActionType::Param s_ColorGradationParams[] = {
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"number", CalcCrc32("number", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2, s_ColorGradationNumbers},
    {"pos_x", CalcCrc32("pos_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(320.0f)},
    {"pos_y", CalcCrc32("pos_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(240.0f)},
    {"width", CalcCrc32("width", 0), Event::Param::TYPE_FLOAT, ToParamDefault(640.0f)},
    {"height", CalcCrc32("height", 0), Event::Param::TYPE_FLOAT, ToParamDefault(480.0f)},
    {"rotation", CalcCrc32("rotation", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFF000000u)},
    {"ratio", CalcCrc32("ratio", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.8f)},
};

static const ActionType::Param s_LocatorHideParams[] = {
    {"loc_01", CalcCrc32("loc_01", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_02", CalcCrc32("loc_02", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_03", CalcCrc32("loc_03", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_04", CalcCrc32("loc_04", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_05", CalcCrc32("loc_05", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_06", CalcCrc32("loc_06", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_07", CalcCrc32("loc_07", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_08", CalcCrc32("loc_08", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_09", CalcCrc32("loc_09", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_10", CalcCrc32("loc_10", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_11", CalcCrc32("loc_11", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
    {"loc_12", CalcCrc32("loc_12", 0), Event::Param::TYPE_LOCATOR, ToParamDefault(-1)},
};

static const ActionType::Param s_MapReflectParams[] = {
    {"reflect", CalcCrc32("reflect", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Param s_SettingParams[] = {
    {"speed", CalcCrc32("speed", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
};

static const ActionType::Param s_AdjustParams[] = {
    {"apply_abbreviation", CalcCrc32("apply_abbreviation", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Selection s_CameraModeModes[] = {
    {"target", "target"},
    {"firstPerson", "firstPerson"},
    {"zoom", "zoom"},
    {"gameplay", "gameplay"},
    {"path", "path"},
    {"movable", "movable"},
};
static const ActionType::Selection s_CameraModeTransitions[] = {
    {"none", "none"},
    {"linear", "linear"},
    {"distance", "distance"},
    {"angular", "angular"},
};
static const ActionType::Param s_CameraModeParams[] = {
    {"mode", CalcCrc32("mode", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 6, s_CameraModeModes},
    {"transition", CalcCrc32("transition", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4,
    s_CameraModeTransitions},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"param1", CalcCrc32("param1", 0), 34},
    {"param2", CalcCrc32("param2", 0), 34},
    {"param3", CalcCrc32("param3", 0), 34},
    {"param4", CalcCrc32("param4", 0), 34},
    {"param5", CalcCrc32("param5", 0), 34},
    {"param6", CalcCrc32("param6", 0), 34},
    {"param7", CalcCrc32("param7", 0), 34},
    {"param8", CalcCrc32("param8", 0), 34},
    {"param9", CalcCrc32("param9", 0), 34},
    {"param10", CalcCrc32("param10", 0), 34},
    {"param11", CalcCrc32("param11", 0), 34},
    {"param12", CalcCrc32("param12", 0), 34},
    {"param13", CalcCrc32("param13", 0), 34},
};

static const ActionType::Param s_CameraModeTargetParams[] = {
    {"mode", CalcCrc32("mode", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 6, s_CameraModeModes},
    {"transition", CalcCrc32("transition", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4,
    s_CameraModeTransitions},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"position_actor", CalcCrc32("position_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"position_node", CalcCrc32("position_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"position_offset_x", CalcCrc32("position_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"position_offset_y", CalcCrc32("position_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"position_offset_z", CalcCrc32("position_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"target_actor", CalcCrc32("target_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"target_node", CalcCrc32("target_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"target_offset_x", CalcCrc32("target_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"target_offset_y", CalcCrc32("target_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"target_offset_z", CalcCrc32("target_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"rotation_z", CalcCrc32("rotation_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"no_reset", CalcCrc32("no_reset", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"movement", CalcCrc32("movement", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
};

static const ActionType::Param s_CameraModeFirstPersonParams[] = {
    {"mode", CalcCrc32("mode", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 6, s_CameraModeModes},
    {"transition", CalcCrc32("transition", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4,
    s_CameraModeTransitions},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"position_actor", CalcCrc32("position_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"position_node", CalcCrc32("position_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"position_offset_x", CalcCrc32("position_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"position_offset_y", CalcCrc32("position_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"position_offset_z", CalcCrc32("position_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"limit_x", CalcCrc32("limit_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(80.0f)},
    {"limit_z", CalcCrc32("limit_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(120.0f)},
    {"noflash", CalcCrc32("noflash", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"continue", CalcCrc32("continue", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"no_reset", CalcCrc32("no_reset", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"ap_head", CalcCrc32("ap_head", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
};

static const ActionType::Param s_CameraModeZoomParams[] = {
    {"mode", CalcCrc32("mode", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 6, s_CameraModeModes},
    {"transition", CalcCrc32("transition", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4,
    s_CameraModeTransitions},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"target_actor", CalcCrc32("target_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"target_node", CalcCrc32("target_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"target_offset_x", CalcCrc32("target_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"target_offset_y", CalcCrc32("target_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"target_offset_z", CalcCrc32("target_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"rotation_z", CalcCrc32("rotation_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"distance", CalcCrc32("distance", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"no_reset", CalcCrc32("no_reset", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
};

static const ActionType::Param s_CameraModeGameplayParams[] = {
    {"mode", CalcCrc32("mode", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 6, s_CameraModeModes},
    {"transition", CalcCrc32("transition", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4,
    s_CameraModeTransitions},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"no_reset", CalcCrc32("no_reset", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
};

static const ActionType::Param s_CameraModePathParams[] = {
    {"mode", CalcCrc32("mode", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 6, s_CameraModeModes},
    {"transition", CalcCrc32("transition", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4,
    s_CameraModeTransitions},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"pos_path", CalcCrc32("pos_path", 0), Event::Param::TYPE_PATH, ToParamDefault(-1)},
    {"tar_path", CalcCrc32("tar_path", 0), Event::Param::TYPE_PATH, ToParamDefault(-1)},
    {"target_actor", CalcCrc32("target_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"target_node", CalcCrc32("target_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"target_offset_x", CalcCrc32("target_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"target_offset_y", CalcCrc32("target_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"target_offset_z", CalcCrc32("target_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"rotation_z", CalcCrc32("rotation_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"movement", CalcCrc32("movement", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"no_reset", CalcCrc32("no_reset", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
};

static const ActionType::Param s_CameraModeMovableParams[] = {
    {"mode", CalcCrc32("mode", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 6, s_CameraModeModes},
    {"transition", CalcCrc32("transition", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4,
    s_CameraModeTransitions},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"pos_path", CalcCrc32("pos_path", 0), Event::Param::TYPE_PATH, ToParamDefault(-1)},
    {"tar_path", CalcCrc32("tar_path", 0), Event::Param::TYPE_PATH, ToParamDefault(-1)},
    {"target_actor", CalcCrc32("target_actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"target_node", CalcCrc32("target_node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"target_offset_x", CalcCrc32("target_offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"target_offset_y", CalcCrc32("target_offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"target_offset_z", CalcCrc32("target_offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"rotation_z", CalcCrc32("rotation_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"movement", CalcCrc32("movement", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"speed", CalcCrc32("speed", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"start", CalcCrc32("start", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.5f)},
    {"no_reset", CalcCrc32("no_reset", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param13", CalcCrc32("param13", 0), 40},
};

static const ActionType::Param* s_CameraModeVariants[] = {
    s_CameraModeTargetParams,
    s_CameraModeFirstPersonParams,
    s_CameraModeZoomParams,
    s_CameraModeGameplayParams,
    s_CameraModePathParams,
    s_CameraModeMovableParams,
};

static const ActionType::Selection s_CameraEffectTypes[] = {
    {"blur", "blur"},
    {"bloom", "bloom"},
    {"fog", "fog"},
    {"capture fade", "fade"},
    {"damage", "damage"},
    {"rain", "rain"},
    {"haze", "haze"},
    {"color fade", "color fade"},
};
static const ActionType::Param s_CameraEffectParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"param1", CalcCrc32("param1", 0), 34},
    {"param2", CalcCrc32("param2", 0), 34},
    {"param3", CalcCrc32("param3", 0), 34},
    {"param4", CalcCrc32("param4", 0), 34},
    {"param5", CalcCrc32("param5", 0), 34},
    {"param6", CalcCrc32("param6", 0), 34},
    {"param7", CalcCrc32("param7", 0), 34},
    {"param8", CalcCrc32("param8", 0), 34},
    {"param9", CalcCrc32("param9", 0), 34},
    {"param10", CalcCrc32("param10", 0), 34},
    {"param11", CalcCrc32("param11", 0), 34},
    {"param12", CalcCrc32("param12", 0), 34},
    {"param13", CalcCrc32("param13", 0), 34},
    {"param14", CalcCrc32("param14", 0), 34},
};

static const ActionType::Param s_CameraEffectBlurParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"blur", CalcCrc32("blur", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"scale", CalcCrc32("scale", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"shift", CalcCrc32("shift", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
};

static const ActionType::Selection s_CameraEffectBiases[] = {
    {"0", "ZERO"},
    {"1", "ADDHALF"},
    {"2", "SUBHALF"},
};
static const ActionType::Selection s_CameraEffectScales[] = {
    {"0", "SCALE_1"},
    {"1", "SCALE_2"},
    {"2", "SCALE_4"},
    {"3", "DIVIDE_2"},
};
static const ActionType::Param s_CameraEffectBloomParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"bloom", CalcCrc32("bloom", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
    {"bias1", CalcCrc32("bias1", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_CameraEffectBiases},
    {"bias2", CalcCrc32("bias2", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_CameraEffectBiases},
    {"bias3", CalcCrc32("bias3", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_CameraEffectBiases},
    {"scale1", CalcCrc32("scale1", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_CameraEffectScales},
    {"scale2", CalcCrc32("scale2", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_CameraEffectScales},
    {"scale3", CalcCrc32("scale3", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_CameraEffectScales},
    {"strength", CalcCrc32("strength", 0), Event::Param::TYPE_INT, ToParamDefault(1)},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
};

static const ActionType::Selection s_CameraEffectFogModes[] = {
    {"linear", "linear"},
    {"exponential", "exponential"},
    {"exponential2", "exponential2"},
    {"reverse exp", "reverse exp"},
    {"reverse exp 2", "reverse exp 2"},
};
static const ActionType::Param s_CameraEffectFogParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"fog_enable", CalcCrc32("fog_enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"fog_mode", CalcCrc32("fog_mode", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_CameraEffectFogModes},
    {"fog_start", CalcCrc32("fog_start", 0), Event::Param::TYPE_FLOAT, ToParamDefault(600.0f)},
    {"fog_end", CalcCrc32("fog_end", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1000.0f)},
    {"fog_colot", CalcCrc32("fog_colot", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
};

static const ActionType::Param s_CameraEffectFadeParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"param1", CalcCrc32("param1", 0), 40},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
};

static const ActionType::Param s_CameraEffectDamageParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
    {"angle", CalcCrc32("angle", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"scale", CalcCrc32("scale", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"zoom", CalcCrc32("zoom", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
};

static const ActionType::Param s_CameraEffectRainParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"rate", CalcCrc32("rate", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.05f)},
    {"warp", CalcCrc32("warp", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
};

static const ActionType::Param s_CameraEffectHazeParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"warp", CalcCrc32("warp", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.2f)},
    {"scale_x", CalcCrc32("scale_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(10.0f)},
    {"scale_y", CalcCrc32("scale_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(5.0f)},
    {"scroll_x", CalcCrc32("scroll_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"scroll_y", CalcCrc32("scroll_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.01f)},
    {"position_x", CalcCrc32("position_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"position_y", CalcCrc32("position_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(224.0f)},
    {"size_x", CalcCrc32("size_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(640.0f)},
    {"size_y", CalcCrc32("size_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(224.0f)},
    {"fade_x", CalcCrc32("fade_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"fade_y", CalcCrc32("fade_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"fade_z", CalcCrc32("fade_z", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"fade_w", CalcCrc32("fade_w", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
};

static const ActionType::Param s_CameraEffectColorFadeParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 8, s_CameraEffectTypes},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFF000000u)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
};

static const ActionType::Param* s_CameraEffectVariants[] = {
    s_CameraEffectBlurParams,
    s_CameraEffectBloomParams,
    s_CameraEffectFogParams,
    s_CameraEffectFadeParams,
    s_CameraEffectDamageParams,
    s_CameraEffectRainParams,
    s_CameraEffectHazeParams,
    s_CameraEffectColorFadeParams,
};

static const ActionType::Param s_CameraShakeParams[] = {
    {"amp_x", CalcCrc32("amp_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"amp_y", CalcCrc32("amp_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"amp_z", CalcCrc32("amp_z", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"amp_rnd", CalcCrc32("amp_rnd", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"frq_x", CalcCrc32("frq_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"frq_y", CalcCrc32("frq_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"frq_z", CalcCrc32("frq_z", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"frq_rnd", CalcCrc32("frq_rnd", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
};

static const ActionType::Param s_CameraSettingParams[] = {
    {"reset", CalcCrc32("reset", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"fov", CalcCrc32("fov", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"aspect", CalcCrc32("aspect", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"near_clip", CalcCrc32("near_clip", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"far_clip", CalcCrc32("far_clip", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
};

static const ActionType::Selection s_CameraFocusBlurs[] = {
    {"0.5/0.5", "0.5/0.5"},
    {"1.0/1.0", "1.0/1.0"},
    {"1.5/1.5", "1.5/1.5"},
    {"0.1/0.1", "0.1/0.1"},
    {"0.01/0.01", "0.01/0.01"},
};
static const ActionType::Param s_CameraFocusParams[] = {
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"far_start", CalcCrc32("far_start", 0), Event::Param::TYPE_FLOAT, ToParamDefault(200.0f)},
    {"far_end", CalcCrc32("far_end", 0), Event::Param::TYPE_FLOAT, ToParamDefault(600.0f)},
    {"near_start", CalcCrc32("near_start", 0), Event::Param::TYPE_FLOAT, ToParamDefault(50.0f)},
    {"near_end", CalcCrc32("near_end", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"blur_w/h", CalcCrc32("blur_w/h", 0), Event::Param::TYPE_SELECTION, ToParamDefault(2), 5, s_CameraFocusBlurs},
    {"clear_far", CalcCrc32("clear_far", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Param s_CameraMotionParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_CAMERA, ToParamDefault(0)},
    {"speed", CalcCrc32("speed", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"trans", CalcCrc32("trans", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"rotation", CalcCrc32("rotation", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"start", CalcCrc32("start", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"global", CalcCrc32("global", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
};

static const ActionType::Selection s_CameraChangeTypes[] = {
    {"pad", "pad"},
    {"nearest", "nearest"},
    {"no collide", "no collide"},
};
static const ActionType::Selection s_CameraChangeCameras[] = {
    {"none", "none"},
    {"main", "main"},
    {"sub 1", "sub 1"},
    {"sub 2", "sub 2"},
    {"sub 3", "sub 3"},
};
static const ActionType::Param s_CameraChangeParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_CameraChangeTypes},
    {"camera1", CalcCrc32("camera1", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_CameraChangeCameras},
    {"camera2", CalcCrc32("camera2", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_CameraChangeCameras},
    {"camera3", CalcCrc32("camera3", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_CameraChangeCameras},
    {"camera4", CalcCrc32("camera4", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 5, s_CameraChangeCameras},
    {"timer", CalcCrc32("timer", 0), Event::Param::TYPE_INT, ToParamDefault(30)},
};

static const ActionType::Param s_CameraInertiaParams[] = {
    {"accel", CalcCrc32("accel", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"decel", CalcCrc32("decel", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
};

static const ActionType::Selection s_DialogSpeakerMoods[] = {
    {"デフォルト", "default"},
    {"怒り", "angry"},
    {"哀しい", "sad"},
    {"笑い", "happy"},
    {"special1", "special1"},
    {"special2", "special2"},
    {"special3", "special3"},
};
static const ActionType::Selection s_DialogSpeakerMoodIds[] = {
    {"1", "0"},
    {"2", "1"},
    {"3", "2"},
    {"4", "3"},
};
static const ActionType::Selection s_DialogSpeakerScenes[] = {
    {"Normal", "normal"},
    {"Dark", "dark"},
    {"Bright", "bright"},
};
static const ActionType::Param s_DialogSpeakerParams[] = {
    {"actor", CalcCrc32("actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"mood", CalcCrc32("mood", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 7, s_DialogSpeakerMoods},
    {"replace", CalcCrc32("replace", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"mood_id", CalcCrc32("mood_id", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_DialogSpeakerMoodIds},
    {"scene", CalcCrc32("scene", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_DialogSpeakerScenes},
};

static const ActionType::Selection s_DialogTextAnims[] = {
    {"static", "static"},
    {"from left", "from left"},
    {"from right", "from right"},
    {"from top", "from top"},
};
static const ActionType::Selection s_DialogTextSizes[] = {
    {"small", "small"},
    {"normal", "normal"},
    {"big", "big"},
};
static const ActionType::Selection s_DialogTextStyles[] = {
    {"normal", "normal"},
    {"bold", "bold"},
};
static const ActionType::Selection s_DialogTextAppends[] = {
    {"line break", "line break"},
    {"next", "next"},
    {"next (with space)", "next (with space)"},
};
static const ActionType::Param s_DialogTextParams[] = {
    {"id", CalcCrc32("id", 0), Event::Param::TYPE_MESSAGE, ToParamDefault(0)},
    {"anim", CalcCrc32("anim", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_DialogTextAnims},
    {"size", CalcCrc32("size", 0), Event::Param::TYPE_SELECTION, ToParamDefault(1), 3, s_DialogTextSizes},
    {"style", CalcCrc32("style", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2, s_DialogTextStyles},
    {"color", CalcCrc32("color", 0), Event::Param::TYPE_COLOR, ToParamDefault(0xFFFFFFFFu)},
    {"append", CalcCrc32("append", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_DialogTextAppends},
    {"speed", CalcCrc32("speed", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.5f)},
};

static const ActionType::Selection s_ActorBehaviorTypes[] = {
    {"moveto", "moveto"},
    {"follow", "follow"},
    {"gesture", "gesture"},
};
static const ActionType::Param s_ActorBehaviorParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_ActorBehaviorTypes},
    {"param1", CalcCrc32("param1", 0), 34},
    {"param2", CalcCrc32("param2", 0), 34},
    {"param3", CalcCrc32("param3", 0), 34},
    {"param4", CalcCrc32("param4", 0), 34},
    {"param5", CalcCrc32("param5", 0), 34},
    {"param6", CalcCrc32("param6", 0), 34},
    {"param7", CalcCrc32("param7", 0), 34},
    {"param8", CalcCrc32("param8", 0), 34},
    {"param9", CalcCrc32("param9", 0), 34},
    {"param10", CalcCrc32("param10", 0), 34},
};

static const ActionType::Selection s_ActorBehaviorPaces[] = {
    {"walk", "walk"},
    {"run", "run"},
};
static const ActionType::Param s_ActorBehaviorMovetoParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_ActorBehaviorTypes},
    {"target", CalcCrc32("target", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"offset_x", CalcCrc32("offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0)},
    {"offset_y", CalcCrc32("offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0)},
    {"offset_z", CalcCrc32("offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0)},
    {"distance", CalcCrc32("distance", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"pace", CalcCrc32("pace", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2, s_ActorBehaviorPaces},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
};

static const ActionType::Param s_ActorBehaviorFollowParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_ActorBehaviorTypes},
    {"target", CalcCrc32("target", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"offset_x", CalcCrc32("offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0)},
    {"offset_y", CalcCrc32("offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0)},
    {"offset_z", CalcCrc32("offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0)},
    {"distance", CalcCrc32("distance", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"pace", CalcCrc32("pace", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 2, s_ActorBehaviorPaces},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
};

static const ActionType::Param s_ActorBehaviorGestureParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_ActorBehaviorTypes},
    {"key1", CalcCrc32("key1", 0), Event::Param::TYPE_KEY, ToParamDefault(0)},
    {"motion1", CalcCrc32("motion1", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"key2", CalcCrc32("key2", 0), Event::Param::TYPE_KEY, ToParamDefault(0)},
    {"motion2", CalcCrc32("motion2", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"key3", CalcCrc32("key3", 0), Event::Param::TYPE_KEY, ToParamDefault(0)},
    {"motion 3", CalcCrc32("motion 3", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"key 4", CalcCrc32("key 4", 0), Event::Param::TYPE_KEY, ToParamDefault(0)},
    {"motion 4", CalcCrc32("motion 4", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
};

static const ActionType::Param* s_ActorBehaviorVariants[] = {
    s_ActorBehaviorMovetoParams,
    s_ActorBehaviorFollowParams,
    s_ActorBehaviorGestureParams,
};

static const ActionType::Selection s_ActorPositionTypes[] = {
    {"point", "point"},
    {"path", "path"},
    {"point-position", "point-position"},
    {"point-orientation", "point-orientation"},
};
static const ActionType::Param s_ActorPositionParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_ActorPositionTypes},
    {"param1", CalcCrc32("param1", 0), 34},
    {"param2", CalcCrc32("param2", 0), 34},
    {"param3", CalcCrc32("param3", 0), 34},
    {"param4", CalcCrc32("param4", 0), 34},
    {"param5", CalcCrc32("param5", 0), 34},
    {"param6", CalcCrc32("param6", 0), 34},
    {"param7", CalcCrc32("param7", 0), 34},
    {"param8", CalcCrc32("param8", 0), 34},
    {"param9", CalcCrc32("param9", 0), 34},
    {"param10", CalcCrc32("param10", 0), 34},
    {"param11", CalcCrc32("param11", 0), 34},
    {"param12", CalcCrc32("param12", 0), 34},
    {"param13", CalcCrc32("param13", 0), 34},
    {"param14", CalcCrc32("param14", 0), 34},
    {"param15", CalcCrc32("param15", 0), 34},
    {"param16", CalcCrc32("param16", 0), 34},
    {"param17", CalcCrc32("param17", 0), 34},
};

static const ActionType::Param s_ActorPositionPointParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_ActorPositionTypes},
    {"position", CalcCrc32("position", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"offset_x", CalcCrc32("offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"offset_y", CalcCrc32("offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"offset_z", CalcCrc32("offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"local_pos", CalcCrc32("local_pos", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"ang_x", CalcCrc32("ang_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"orientation", CalcCrc32("orientation", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"ang_z", CalcCrc32("ang_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"local_ang", CalcCrc32("local_ang", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"facing", CalcCrc32("facing", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"sync_use", CalcCrc32("sync_use", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"sync_mot", CalcCrc32("sync_mot", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"temp_x", CalcCrc32("temp_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"temp_y", CalcCrc32("temp_y", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"temp_z", CalcCrc32("temp_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
};

static const ActionType::Selection s_ActorPositionFacings[] = {
    {"none", "none"},
    {"horizontal", "horizontal"},
    {"3d", "3d"},
};
static const ActionType::Param s_ActorPositionPathParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_ActorPositionTypes},
    {"path", CalcCrc32("path", 0), Event::Param::TYPE_PATH, ToParamDefault(-1)},
    {"facing", CalcCrc32("facing", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 3, s_ActorPositionFacings},
    {"sync_use", CalcCrc32("sync_use", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"sync_mot", CalcCrc32("sync_mot", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"param5", CalcCrc32("param5", 0), 40},
    {"param6", CalcCrc32("param6", 0), 40},
    {"param7", CalcCrc32("param7", 0), 40},
    {"param8", CalcCrc32("param8", 0), 40},
    {"param9", CalcCrc32("param9", 0), 40},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
    {"param15", CalcCrc32("param15", 0), 40},
    {"param16", CalcCrc32("param16", 0), 40},
    {"param17", CalcCrc32("param17", 0), 40},
};

static const ActionType::Param s_ActorPositionPointPositionParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_ActorPositionTypes},
    {"position", CalcCrc32("position", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"offset_x", CalcCrc32("offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"offset_y", CalcCrc32("offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"offset_z", CalcCrc32("offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"local_pos", CalcCrc32("local_pos", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"facing", CalcCrc32("facing", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"sync_use", CalcCrc32("sync_use", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"sync_mot", CalcCrc32("sync_mot", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
    {"param15", CalcCrc32("param15", 0), 40},
    {"param16", CalcCrc32("param16", 0), 40},
    {"param17", CalcCrc32("param17", 0), 40},
};

static const ActionType::Param s_ActorPositionPointOrientationParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 4, s_ActorPositionTypes},
    {"position", CalcCrc32("position", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"ang_x", CalcCrc32("ang_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"orientation", CalcCrc32("orientation", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"ang_z", CalcCrc32("ang_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"local_ang", CalcCrc32("local_ang", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"temp_x", CalcCrc32("temp_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"temp_y", CalcCrc32("temp_y", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"temp_z", CalcCrc32("temp_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"param10", CalcCrc32("param10", 0), 40},
    {"param11", CalcCrc32("param11", 0), 40},
    {"param12", CalcCrc32("param12", 0), 40},
    {"param13", CalcCrc32("param13", 0), 40},
    {"param14", CalcCrc32("param14", 0), 40},
    {"param15", CalcCrc32("param15", 0), 40},
    {"param16", CalcCrc32("param16", 0), 40},
    {"param17", CalcCrc32("param17", 0), 40},
};

static const ActionType::Param* s_ActorPositionVariants[] = {
    s_ActorPositionPointParams,
    s_ActorPositionPathParams,
    s_ActorPositionPointPositionParams,
    s_ActorPositionPointOrientationParams,
};

static const ActionType::Param s_ActorMotionParams[] = {
    {"transition", CalcCrc32("transition", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"motion", CalcCrc32("motion", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"speed", CalcCrc32("speed", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"start", CalcCrc32("start", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"loop", CalcCrc32("loop", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"part_mot", CalcCrc32("part_mot", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"up_mot", CalcCrc32("up_mot", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"up_speed", CalcCrc32("up_speed", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"up_start", CalcCrc32("up_start", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"up_loop", CalcCrc32("up_loop", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"ref_matrix", CalcCrc32("ref_matrix", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"eye_motion", CalcCrc32("eye_motion", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
};

static const ActionType::Param s_ActorFacialParams[] = {
    {"motion", CalcCrc32("motion", 0), Event::Param::TYPE_MOTION, ToParamDefault(0)},
    {"speed", CalcCrc32("speed", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"start", CalcCrc32("start", 0), Event::Param::TYPE_INT, ToParamDefault(0)},
    {"loop", CalcCrc32("loop", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"eyes", CalcCrc32("eyes", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"neck", CalcCrc32("neck", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"hair", CalcCrc32("hair", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"blend_max", CalcCrc32("blend_max", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
};

static const ActionType::Param s_ActorEyesParams[] = {
    {"actor", CalcCrc32("actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"offset_x", CalcCrc32("offset_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"offset_y", CalcCrc32("offset_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"offset_z", CalcCrc32("offset_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"continue", CalcCrc32("continue", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"ang_x", CalcCrc32("ang_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"orientation", CalcCrc32("orientation", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"ang_z", CalcCrc32("ang_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"ang_onry", CalcCrc32("ang_onry", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"blr_x", CalcCrc32("blr_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"blr_y", CalcCrc32("blr_y", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"blr_inter", CalcCrc32("blr_inter", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"cont_cam_eye", CalcCrc32("cont_cam_eye", 0), Event::Param::TYPE_FLAG, ToParamDefault(0.0f)},
    {"eye_speed_max", CalcCrc32("eye_speed_max", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
};

static const ActionType::Param s_ActorPoseParams[] = {
    {"pose", CalcCrc32("pose", 0), Event::Param::TYPE_POSE, ToParamDefault(0)},
};

static const ActionType::Param s_ActorHeadingParams[] = {
    {"actor", CalcCrc32("actor", 0), Event::Param::TYPE_ACTOR, ToParamDefault(0)},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"pos_x", CalcCrc32("pos_x", 0), Event::Param::TYPE_OFFSET_X, ToParamDefault(0.0f)},
    {"pos_y", CalcCrc32("pos_y", 0), Event::Param::TYPE_OFFSET_Y, ToParamDefault(0.0f)},
    {"pos_z", CalcCrc32("pos_z", 0), Event::Param::TYPE_OFFSET_Z, ToParamDefault(0.0f)},
    {"ang_x", CalcCrc32("ang_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"ang_y", CalcCrc32("ang_y", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"ang_z", CalcCrc32("ang_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"continue", CalcCrc32("continue", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
};

static const ActionType::Param s_ActorNodeParams[] = {
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"pos_x", CalcCrc32("pos_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"pos_y", CalcCrc32("pos_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"pos_z", CalcCrc32("pos_z", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"ang_x", CalcCrc32("ang_x", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"ang_y", CalcCrc32("ang_y", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"ang_z", CalcCrc32("ang_z", 0), Event::Param::TYPE_ANGLE, ToParamDefault(0.0f)},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
    {"       continue", CalcCrc32("       continue", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
};

static const ActionType::Selection s_ActorSettingTypes[] = {
    {"display", "display"},
    {"collision", "collision"},
    {"equip", "equip"},
    {"eyes blink", "eyes blink"},
    {"trigger", "trigger"},
    {"model effect", "model effect"},
    {"node visibility", "node visibility"},
    {"motion command", "motion command"},
    {"shield visibility", "shield visibility"},
    {"stone effect", "stone effect"},
    {"pbone", "pbone"},
};
static const ActionType::Param s_ActorSettingParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"param1", CalcCrc32("param1", 0), 34},
    {"param2", CalcCrc32("param2", 0), 34},
    {"param3", CalcCrc32("param3", 0), 34},
    {"param4", CalcCrc32("param4", 0), 34},
    {"param5", CalcCrc32("param5", 0), 34},
};

static const ActionType::Param s_ActorSettingDisplayParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"display", CalcCrc32("display", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingCollisionParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"collision", CalcCrc32("collision", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingEquipParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"equipment", CalcCrc32("equipment", 0), Event::Param::TYPE_EQUIPMENT, ToParamDefault(-1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingEyesBlinkParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"frequency", CalcCrc32("frequency", 0), Event::Param::TYPE_FLOAT, ToParamDefault(10.0f)},
    {"randomize", CalcCrc32("randomize", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"brend_R", CalcCrc32("brend_R", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"param5", CalcCrc32("param5", 0), 40},
    {0},
};

static const ActionType::Param s_ActorSettingTriggerParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"trigger", CalcCrc32("trigger", 0), Event::Param::TYPE_INT, ToParamDefault(1)},
    {"immediate", CalcCrc32("immediate", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingModelEffectParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"effect", CalcCrc32("effect", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingNodeVisibilityParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"node", CalcCrc32("node", 0), Event::Param::TYPE_NODE, ToParamDefault(0)},
    {"visible", CalcCrc32("visible", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingMotionCommandParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"motion", CalcCrc32("motion", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingShieldVisibilityParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"shield", CalcCrc32("shield", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingStoneEffectParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"enable", CalcCrc32("enable", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"param2", CalcCrc32("param2", 0), 40},
    {"param3", CalcCrc32("param3", 0), 40},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorSettingPboneParams[] = {
    {"type", CalcCrc32("type", 0), Event::Param::TYPE_SELECTION, ToParamDefault(0), 11, s_ActorSettingTypes},
    {"hair", CalcCrc32("hair", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"earring", CalcCrc32("earring", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"waistcloth", CalcCrc32("waistcloth", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"param4", CalcCrc32("param4", 0), 40},
    {"param5", CalcCrc32("param5", 0), 40},
};

static const ActionType::Param s_ActorMaterialParams[] = {
    {"material", CalcCrc32("material", 0), Event::Param::TYPE_MATERIAL, ToParamDefault(0)},
    {"visible", CalcCrc32("visible", 0), Event::Param::TYPE_FLAG, ToParamDefault(1)},
    {"def_a", CalcCrc32("def_a", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"def_r", CalcCrc32("def_r", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"def_g", CalcCrc32("def_g", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"def_b", CalcCrc32("def_b", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"reset_start", CalcCrc32("reset_start", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"reset_original", CalcCrc32("reset_original", 0), Event::Param::TYPE_FLAG, ToParamDefault(0)},
    {"trans_curve", CalcCrc32("trans_curve", 0), Event::Param::TYPE_CURVE, ToParamDefault(0)},
};

static const ActionType::Param* s_ActorSettingVariants[] = {
    s_ActorSettingDisplayParams,
    s_ActorSettingCollisionParams,
    s_ActorSettingEquipParams,
    s_ActorSettingEyesBlinkParams,
    s_ActorSettingTriggerParams,
    s_ActorSettingModelEffectParams,
    s_ActorSettingNodeVisibilityParams,
    s_ActorSettingMotionCommandParams,
    s_ActorSettingShieldVisibilityParams,
    s_ActorSettingStoneEffectParams,
    s_ActorSettingPboneParams,
};

static const ActionType::Param s_ActorWindParams[] = {
    {"pos_x", CalcCrc32("pos_x", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"pos_y", CalcCrc32("pos_y", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"pos_z", CalcCrc32("pos_z", 0), Event::Param::TYPE_FLOAT, ToParamDefault(1.0f)},
    {"pow_min", CalcCrc32("pow_min", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
    {"pow_max", CalcCrc32("pow_max", 0), Event::Param::TYPE_FLOAT, ToParamDefault(0.0f)},
};

static const ActionType s_ActionTypes[] = {
    {ActionType::TYPE_EFFECT_PLAY, "Effect play", "effect.play", CalcCrc32("effect.play", 789456),
        ActionType::CATEGORY_GENERAL, 15,
        s_EffectPlayParams, -1, 0, 0},
    {ActionType::TYPE_ANIM_PLAY, "Animation play", "anim.play", CalcCrc32("anim.play", 789456),
    ActionType::CATEGORY_GENERAL, 4, s_AnimPlayParams,
    -1, 0, 0},
    {ActionType::TYPE_MESSAGE_CHOICE, "Message choice", "message.choice", CalcCrc32("message.choice", 789456),
    ActionType::CATEGORY_GENERAL, 5,
    s_MessageChoiceParams, -1, 0, 0},
    {ActionType::TYPE_MESSAGE_WINDOW, "Message window", "message.window", CalcCrc32("message.window", 789456),
    ActionType::CATEGORY_GENERAL, 2,
    s_MessageWindowParams, -1, 0, 0},
    {ActionType::TYPE_MESSAGE_PRINT, "Message print", "message.print", CalcCrc32("message.print", 789456),
    ActionType::CATEGORY_GENERAL, 8,
    s_MessagePrintParams, -1, 0, 0},
    {ActionType::TYPE_AUDIO_SOUND, "Sound play", "audio.sound", CalcCrc32("audio.sound", 789456),
    ActionType::CATEGORY_GENERAL, 12,
    s_AudioSoundParams, -1, 0, 0},
    {ActionType::TYPE_AUDIO_ENV, "Environment SE", "audio.env", CalcCrc32("audio.env", 789456),
    ActionType::CATEGORY_GENERAL, 6, s_AudioEnvParams,
    0, 5, s_AudioEnvVariants},
    {ActionType::TYPE_AUDIO_MUSIC, "Music play", "audio.music", CalcCrc32("audio.music", 789456),
    ActionType::CATEGORY_GENERAL, 2,
    s_AudioMusicParams, -1, 0, 0},
    {ActionType::TYPE_AUDIO_EFFECT, "Audio effect", "audio.effect", CalcCrc32("audio.effect", 789456),
    ActionType::CATEGORY_GENERAL, 1,
    s_AudioEffectParams, -1, 0, 0},
    {ActionType::TYPE_AUDIO_VOICE, "Voice play", "audio.voice", CalcCrc32("audio.voice", 789456),
    ActionType::CATEGORY_GENERAL, 12,
    s_AudioVoiceParams, -1, 0, 0},
    {ActionType::TYPE_AUDIO_MULTI, "Multi-audio play", "audio.multi", CalcCrc32("audio.multi", 789456),
    ActionType::CATEGORY_GENERAL, 7,
    s_AudioMultiParams, 0, 2, s_AudioMultiVariants},
    {ActionType::TYPE_MOVIE_PLAY, "Movie play", "movie.play", CalcCrc32("movie.play", 789456),
    ActionType::CATEGORY_GENERAL, 4, s_MoviePlayParams,
    -1, 0, 0},
    {ActionType::TYPE_CHECK, "Check", "check", CalcCrc32("check", 789456), ActionType::CATEGORY_GENERAL, 9,
    s_CheckParams, 0, 4, s_CheckVariants},
    {ActionType::TYPE_NOTIFY, "Notify", "notify", CalcCrc32("notify", 789456), ActionType::CATEGORY_GENERAL, 2,
    s_NotifyParams, -1, 0, 0},
    {ActionType::TYPE_GOD_RAY, "GodRay", "god.ray", CalcCrc32("god.ray", 789456), ActionType::CATEGORY_GENERAL, 2,
    s_GodRayParams, -1, 0, 0},
    {ActionType::TYPE_LIGHT_SUN, "Sun light", "light.sun", CalcCrc32("light.sun", 789456), ActionType::CATEGORY_GENERAL,
    6, s_LightSunParams, -1,
    0, 0},
    {ActionType::TYPE_LIGHT_AMBIENT, "Ambient light", "light.ambient", CalcCrc32("light.ambient", 789456),
    ActionType::CATEGORY_GENERAL, 2,
    s_LightAmbientParams, -1, 0, 0},
    {ActionType::TYPE_LIGHT_SPOT, "Cloud map", "light.spot", CalcCrc32("light.spot", 789456),
    ActionType::CATEGORY_GENERAL, 6, s_LightSpotParams,
    -1, 0, 0},
    {ActionType::TYPE_LIGHT_POINT, "Point light", "light.point", CalcCrc32("light.point", 789456),
    ActionType::CATEGORY_GENERAL, 8,
    s_LightPointParams, -1, 0, 0},
    {ActionType::TYPE_LIGHT_SPOT2, "Spot light", "light.spot2", CalcCrc32("light.spot2", 789456),
    ActionType::CATEGORY_GENERAL, 11,
    s_LightSpot2Params, -1, 0, 0},
    {ActionType::TYPE_LIGHT_SURROUND, "Light surround", "light.surround", CalcCrc32("light.surround", 789456),
    ActionType::CATEGORY_GENERAL, 1,
    s_LightSurroundParams, -1, 0, 0},
    {ActionType::TYPE_BRIGHTNESS, "Brightness", "brightness", CalcCrc32("brightness", 789456),
    ActionType::CATEGORY_GENERAL, 1, s_BrightnessParams,
    -1, 0, 0},
    {ActionType::TYPE_COLOR_MATRIX, "Color matrix", "color.matrix", CalcCrc32("color.matrix", 789456),
    ActionType::CATEGORY_GENERAL, 13,
    s_ColorMatrixParams, -1, 0, 0},
    {ActionType::TYPE_COLOR_GRADATION, "Gradation", "color.gradation", CalcCrc32("color.gradation", 789456),
    ActionType::CATEGORY_GENERAL, 9,
    s_ColorGradationParams, -1, 0, 0},
    {ActionType::TYPE_CAMERA_CHANGE, "Camera change", "camera.change", CalcCrc32("camera.change", 789456),
    ActionType::CATEGORY_GENERAL, 6,
    s_CameraChangeParams, -1, 0, 0},
    {ActionType::TYPE_LOCATOR_HIDE, "Hide locator", "locator.hide", CalcCrc32("locator.hide", 789456),
    ActionType::CATEGORY_GENERAL, 12,
    s_LocatorHideParams, -1, 0, 0},
    {ActionType::TYPE_MAP_REFLECT, "Map reflect", "map.reflect", CalcCrc32("map.reflect", 789456),
    ActionType::CATEGORY_GENERAL, 1,
    s_MapReflectParams, -1, 0, 0},
    {ActionType::TYPE_SETTING, "Setting", "setting", CalcCrc32("setting", 789456), ActionType::CATEGORY_GENERAL, 1,
    s_SettingParams, -1, 0, 0},
    {ActionType::TYPE_ADJUST, "Cut Adjust", "adjust", CalcCrc32("adjust", 789456), ActionType::CATEGORY_GENERAL, 1,
    s_AdjustParams, -1, 0, 0},
    {ActionType::TYPE_CAMERA_MODE, "Camera mode", "camera.mode", CalcCrc32("camera.mode", 789456),
    ActionType::CATEGORY_CAMERA, 16,
    s_CameraModeParams, 0, 6, s_CameraModeVariants},
    {ActionType::TYPE_CAMERA_EFFECT, "Camera effect", "camera.effect", CalcCrc32("camera.effect", 789456),
    ActionType::CATEGORY_CAMERA, 15,
    s_CameraEffectParams, 0, 8, s_CameraEffectVariants},
    {ActionType::TYPE_CAMERA_SHAKE, "Camera shake", "camera.shake", CalcCrc32("camera.shake", 789456),
    ActionType::CATEGORY_CAMERA, 8,
    s_CameraShakeParams, -1, 0, 0},
    {ActionType::TYPE_CAMERA_SETTING, "Camera setting", "camera.setting", CalcCrc32("camera.setting", 789456),
    ActionType::CATEGORY_CAMERA, 5,
    s_CameraSettingParams, -1, 0, 0},
    {ActionType::TYPE_CAMERA_FOCUS, "Camera focus", "camera.focus", CalcCrc32("camera.focus", 789456),
    ActionType::CATEGORY_CAMERA, 7,
    s_CameraFocusParams, -1, 0, 0},
    {ActionType::TYPE_CAMERA_MOTION, "Camera motion", "camera.motion", CalcCrc32("camera.motion", 789456),
    ActionType::CATEGORY_CAMERA, 6,
    s_CameraMotionParams, -1, 0, 0},
    {ActionType::TYPE_CAMERA_INERTIA, "Camera inertia", "camera.inertia", CalcCrc32("camera.inertia", 789456),
    ActionType::CATEGORY_CAMERA, 2,
    s_CameraInertiaParams, -1, 0, 0},
    {ActionType::TYPE_ACTOR_BEHAVIOR, "Actor behavior", "actor.behavior", CalcCrc32("actor.behavior", 789456),
    ActionType::CATEGORY_ACTOR, 11,
    s_ActorBehaviorParams, 0, 3, s_ActorBehaviorVariants},
    {ActionType::TYPE_ACTOR_POSITION, "Actor position", "actor.position", CalcCrc32("actor.position", 789456),
    ActionType::CATEGORY_ACTOR, 18,
    s_ActorPositionParams, 0, 4, s_ActorPositionVariants},
    {ActionType::TYPE_ACTOR_MOTION, "Actor motion", "actor.motion", CalcCrc32("actor.motion", 789456),
    ActionType::CATEGORY_ACTOR, 12,
    s_ActorMotionParams, -1, 0, 0},
    {ActionType::TYPE_ACTOR_FACIAL, "Actor facial", "actor.facial", CalcCrc32("actor.facial", 789456),
    ActionType::CATEGORY_ACTOR, 8,
    s_ActorFacialParams, -1, 0, 0},
    {ActionType::TYPE_ACTOR_EYES, "Actor eyes", "actor.eyes", CalcCrc32("actor.eyes", 789456),
    ActionType::CATEGORY_ACTOR, 16, s_ActorEyesParams,
    -1, 0, 0},
    {ActionType::TYPE_ACTOR_POSE, "Actor pose", "actor.pose", CalcCrc32("actor.pose", 789456),
    ActionType::CATEGORY_ACTOR, 1, s_ActorPoseParams,
    -1, 0, 0},
    {ActionType::TYPE_ACTOR_HEADING, "Actor heading", "actor.heading", CalcCrc32("actor.heading", 789456),
    ActionType::CATEGORY_ACTOR, 10,
    s_ActorHeadingParams, -1, 0, 0},
    {ActionType::TYPE_ACTOR_NODE, "Actor node", "actor.node", CalcCrc32("actor.node", 789456),
    ActionType::CATEGORY_ACTOR, 9, s_ActorNodeParams,
    -1, 0, 0},
    {ActionType::TYPE_ACTOR_SETTING, "Actor setting", "actor.setting", CalcCrc32("actor.setting", 789456),
    ActionType::CATEGORY_ACTOR, 6,
    s_ActorSettingParams, 0, 11, s_ActorSettingVariants},
    {ActionType::TYPE_ACTOR_WIND, "Actor wind", "actor.wind", CalcCrc32("actor.wind", 789456),
    ActionType::CATEGORY_ACTOR, 5, s_ActorWindParams,
    -1, 0, 0},
    {ActionType::TYPE_ACTOR_MATERIAL, "Actor Material", "actor.material", CalcCrc32("actor.material", 789456),
    ActionType::CATEGORY_ACTOR, 9,
    s_ActorMaterialParams, -1, 0, 0},
    {ActionType::TYPE_DIALOG_SPEAKER, "Dialog speaker", "dialog.speaker", CalcCrc32("dialog.speaker", 789456),
    ActionType::CATEGORY_DIALOG, 5,
    s_DialogSpeakerParams, -1, 0, 0},
    {ActionType::TYPE_DIALOG_TEXT, "Dialog text", "dialog.text", CalcCrc32("dialog.text", 789456),
    ActionType::CATEGORY_DIALOG, 7,
    s_DialogTextParams, -1, 0, 0},
};
static int s_ActionTypeCount = sizeof(s_ActionTypes) / sizeof(s_ActionTypes[0]);

// Descriptive name. The game has it only inside 0x800081C0; the code there shows that a function of the file that uses
// the table stood before it.
const ActionType* GetActionType(int index) {
    return &s_ActionTypes[index];
}

const ActionType* FindActionType(int type) {
    for (int i = 0; i < s_ActionTypeCount; i++) {
        if (type == GetActionType(i)->mType) {
            return GetActionType(i);
        }
    }
    return 0;
}

const ActionType::Param* GetActionTypeParams(int type, int* paramCount, int variant) {
    for (int i = 0; i < s_ActionTypeCount; i++) {
        if (type == s_ActionTypes[i].mType) {
            if (paramCount != 0) {
                *paramCount = s_ActionTypes[i].mParamCount;
            }
            if (variant >= 0) {
                return s_ActionTypes[i].mVariants[variant];
            }
            return s_ActionTypes[i].mParams;
        }
    }
    return 0;
}
