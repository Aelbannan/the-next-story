// Actions that are neither about actors nor about cameras. The name of the file is descriptive.
#pragma once
#ifndef EVENT_ACTIONMISC_H
#define EVENT_ACTIONMISC_H

#include "Event/ActionProcessor.h"
#include "MapPartsArea.h"
#include "atn/Vector2.h"


namespace Event {

class ActionEffectPlay : public ActionProcessor, public atn::SingletonNoStatic<ActionEffectPlay> {
public:
    // Values of the parameter continue_type. Names from the texts of s_EffectPlayContinueTypes in Event/ActionType.cpp,
    // in this order.
    enum { CONTINUE_PLAY = 0, CONTINUE_STOP = 1 };
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionEffectPlay* instance_;
};

class ActionAnimationPlay : public ActionProcessor, public atn::SingletonNoStatic<ActionAnimationPlay> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionAnimationPlay* instance_;
};

class ActionCheck : public ActionProcessor, public atn::SingletonNoStatic<ActionCheck> {
public:
    // Value of the operator of TYPE_PAD_MOTION. Names from the texts of s_CheckOperators in Event/ActionType.cpp, in
    // this order.
    enum { OPERATOR_SIGN_CHANGE = 0 };
    // Values of the action of TYPE_KEY_PRESS. Names from the texts of s_CheckActions in Event/ActionType.cpp, in this
    // order.
    enum {
        ACTION_PRESS_COUNT = 0, ACTION_PRESS_TIMER = 1, ACTION_RELEASE_COUNT = 2, ACTION_RELEASE_TIMER = 3,
        ACTION_HOLD_COUNT = 4
    };
    // Values of the first parameter, the type. Names from the texts of s_CheckTypes in Event/ActionType.cpp, in this
    // order.
    enum { TYPE_JUMP = 0, TYPE_TARGET = 1, TYPE_KEY_PRESS = 2, TYPE_PAD_MOTION = 3 };
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionCheck* instance_;
};

class ActionNotify : public ActionProcessor, public atn::SingletonNoStatic<ActionNotify> {
public:
    // Values of the first parameter, the operator. Names from the texts of s_NotifyOperators in Event/ActionType.cpp,
    // in this order.
    enum { OPERATOR_SET = 0, OPERATOR_ADD = 1, OPERATOR_SUBTRACT = 2, OPERATOR_MULTIPLY = 3, OPERATOR_DIVIDE = 4 };
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionNotify* instance_;
};

class ActionMessageChoice : public ActionProcessor, public atn::SingletonNoStatic<ActionMessageChoice> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionMessageChoice* instance_;
};

class ActionMessageWindow : public ActionProcessor, public atn::SingletonNoStatic<ActionMessageWindow> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionMessageWindow* instance_;
};

class ActionMessagePrint : public ActionProcessor, public atn::SingletonNoStatic<ActionMessagePrint> {
public:
    // Values of the parameter align. Names from the texts of s_MessagePrintAligns in Event/ActionType.cpp, in this
    // order.
    enum { ALIGN_CENTER = 0, ALIGN_LEFT = 1, ALIGN_RIGHT = 2 };
    // Values of the parameter for the place. Names from the texts of s_MessagePrintLayouts in Event/ActionType.cpp, in
    // this order.
    enum { LAYOUT_BOTTOM_CENTER = 0, LAYOUT_MIDDLE_CENTER = 1, LAYOUT_BOTTOM_RIGHT = 2 };
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionMessagePrint* instance_;
};

class ActionSoundPlay : public ActionProcessor, public atn::SingletonNoStatic<ActionSoundPlay> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionSoundPlay* instance_;
};

class ActionEnvSound : public ActionProcessor, public atn::SingletonNoStatic<ActionEnvSound> {
public:
    // Values of the first parameter, the type. Names from the texts of s_AudioEnvTypes in Event/ActionType.cpp, in this
    // order.
    enum { TYPE_EVENT_PLAY = 0, TYPE_EVENT_STOP = 1, TYPE_MAP_AMBIENT = 2, TYPE_MAP_3D = 3, TYPE_FOOT_STEP = 4 };
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionEnvSound* instance_;
};

class ActionMusicPlay : public ActionProcessor, public atn::SingletonNoStatic<ActionMusicPlay> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionMusicPlay* instance_;
};

class ActionAudioEffect : public ActionProcessor, public atn::SingletonNoStatic<ActionAudioEffect> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionAudioEffect* instance_;
};

class ActionVoicePlay : public ActionProcessor, public atn::SingletonNoStatic<ActionVoicePlay> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionVoicePlay* instance_;
};

class ActionMultiAudio : public ActionProcessor, public atn::SingletonNoStatic<ActionMultiAudio> {
public:
    // Values of the first parameter, the type. Names from the texts of s_AudioMultiTypes in Event/ActionType.cpp, in
    // this order.
    enum { TYPE_PLAY = 0, TYPE_STOP = 1 };
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionMultiAudio* instance_;
};

class ActionMoviePlay : public ActionProcessor, public atn::SingletonNoStatic<ActionMoviePlay> {
public:
    // Values of the parameter size, which the code never reads. Names from the texts of s_MoviePlaySizes in
    // Event/ActionType.cpp, in this order.
    enum { SIZE_FULL_SCREEN = 0, SIZE_CENTER = 1, SIZE_FIT_WIDTH = 2 };
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionMoviePlay* instance_;
};

class ActionGodRay : public ActionProcessor, public atn::SingletonNoStatic<ActionGodRay> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionGodRay* instance_;
};

class ActionSunLight : public ActionProcessor, public atn::SingletonNoStatic<ActionSunLight> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionSunLight* instance_;
};

class ActionAmbientLight : public ActionProcessor, public atn::SingletonNoStatic<ActionAmbientLight> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionAmbientLight* instance_;
};

class ActionCloudMap : public ActionProcessor, public atn::SingletonNoStatic<ActionCloudMap> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionCloudMap* instance_;

private:
    static atn::Vector2 GetCenter(Action* action);  // 0x80560FEC, name descriptive
};

class ActionPointLight : public ActionProcessor, public atn::SingletonNoStatic<ActionPointLight> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionPointLight* instance_;
};

class ActionSpotLight : public ActionProcessor, public atn::SingletonNoStatic<ActionSpotLight> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionSpotLight* instance_;
};

class ActionLightSurround : public ActionProcessor, public atn::SingletonNoStatic<ActionLightSurround> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionLightSurround* instance_;
};

class ActionBrightness : public ActionProcessor, public atn::SingletonNoStatic<ActionBrightness> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionBrightness* instance_;
};

class ActionColorMatrix : public ActionProcessor, public atn::SingletonNoStatic<ActionColorMatrix> {
public:
    // Values of the first parameter, the preset; 1 to 4 are the first four of sColorMatrices. Names from the texts of
    // s_ColorMatrixPresets in Event/ActionType.cpp, in this order.
    enum { PRESET_CUSTOM = 0, PRESET_DEFAULT = 1, PRESET_GRAYSCALE = 2, PRESET_SEPIA = 3, PRESET_NEGATIVE = 4 };
    // 0x80561B54, name descriptive
    void SetAreaColorMatrix(MapArea* area, void* param);
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionColorMatrix* instance_;
};

class ActionColorGradation : public ActionProcessor, public atn::SingletonNoStatic<ActionColorGradation> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionColorGradation* instance_;
};

class ActionCameraChange : public ActionProcessor, public atn::SingletonNoStatic<ActionCameraChange> {
public:
    // Values of the parameters for the cameras. Names from the texts of s_CameraChangeCameras in Event/ActionType.cpp,
    // in this order.
    enum { CAMERA_NONE = 0, CAMERA_MAIN = 1, CAMERA_SUB_1 = 2, CAMERA_SUB_2 = 3, CAMERA_SUB_3 = 4 };
    // Values of the first parameter, the type. Names from the texts of s_CameraChangeTypes in Event/ActionType.cpp, in
    // this order.
    enum { TYPE_PAD = 0, TYPE_NEAREST = 1, TYPE_NO_COLLIDE = 2 };
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionCameraChange* instance_;
};

class ActionLocatorHide : public ActionProcessor, public atn::SingletonNoStatic<ActionLocatorHide> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionLocatorHide* instance_;
};

class ActionMapReflect : public ActionProcessor, public atn::SingletonNoStatic<ActionMapReflect> {
public:
    // 0x805628BC, name descriptive
    void SetAreaReflect(MapArea* area, const void* action);
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionMapReflect* instance_;
};

class ActionGameSetting : public ActionProcessor, public atn::SingletonNoStatic<ActionGameSetting> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionGameSetting* instance_;
};

class ActionDialogSpeaker : public ActionProcessor, public atn::SingletonNoStatic<ActionDialogSpeaker> {
public:
    // Values of the parameter mood. Names from the texts of s_DialogSpeakerMoods in Event/ActionType.cpp, in this
    // order.
    enum {
        MOOD_DEFAULT = 0, MOOD_ANGRY = 1, MOOD_SAD = 2, MOOD_HAPPY = 3, MOOD_SPECIAL_1 = 4, MOOD_SPECIAL_2 = 5,
        MOOD_SPECIAL_3 = 6
    };
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionDialogSpeaker* instance_;
};

class ActionDialogText : public ActionProcessor, public atn::SingletonNoStatic<ActionDialogText> {
public:
    // Values of the parameter size. Names from the texts of s_DialogTextSizes in Event/ActionType.cpp, in this order.
    enum { SIZE_SMALL = 0, SIZE_NORMAL = 1, SIZE_BIG = 2 };
    // Values of the parameter append. Names from the texts of s_DialogTextAppends in Event/ActionType.cpp, in this
    // order.
    enum { APPEND_LINE_BREAK = 0, APPEND_NEXT = 1, APPEND_NEXT_WITH_SPACE = 2 };
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionDialogText* instance_;
};

class ActionCutAdjust : public ActionProcessor, public atn::SingletonNoStatic<ActionCutAdjust> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionCutAdjust* instance_;
};

}  // namespace Event

#endif  // EVENT_ACTIONMISC_H
