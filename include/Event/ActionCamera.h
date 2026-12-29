// Actions about the cameras of an event. The name of the file is descriptive.
#pragma once
#ifndef EVENT_ACTIONCAMERA_H
#define EVENT_ACTIONCAMERA_H

#include "Event/ActionProcessor.h"
#include "MapPartsArea.h"

namespace Event {

class ActionCameraMode : public ActionProcessor, public atn::SingletonNoStatic<ActionCameraMode> {
public:
    // Values of the first parameter, the mode. Names from the texts of s_CameraModeModes in Event/ActionType.cpp, in
    // this order.
    enum { TYPE_TARGET = 0, TYPE_FIRST_PERSON = 1, TYPE_ZOOM = 2, TYPE_GAMEPLAY = 3, TYPE_PATH = 4, TYPE_MOVABLE = 5 };
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionCameraMode* instance_;
};

class ActionCameraEffect : public ActionProcessor, public atn::SingletonNoStatic<ActionCameraEffect> {
public:
    // Values of the first parameter, the type. Names from the texts of s_CameraEffectTypes in Event/ActionType.cpp, in
    // this order.
    enum {
        TYPE_BLUR = 0, TYPE_BLOOM = 1, TYPE_FOG = 2, TYPE_CAPTURE_FADE = 3, TYPE_DAMAGE = 4, TYPE_RAIN = 5,
        TYPE_HAZE = 6, TYPE_COLOR_FADE = 7
    };
    // Set the fog and the haze of an area of the map. The names are descriptive.
    void SetAreaFog(MapArea* area, const void* data);
    void SetAreaHaze(MapArea* area, void* param);
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionCameraEffect* instance_;
};

class ActionCameraShake : public ActionProcessor, public atn::SingletonNoStatic<ActionCameraShake> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionCameraShake* instance_;
};

class ActionCameraSetting : public ActionProcessor, public atn::SingletonNoStatic<ActionCameraSetting> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionCameraSetting* instance_;
};

class ActionCameraFocus : public ActionProcessor, public atn::SingletonNoStatic<ActionCameraFocus> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionCameraFocus* instance_;
};

class ActionCameraMotion : public ActionProcessor, public atn::SingletonNoStatic<ActionCameraMotion> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionCameraMotion* instance_;
};

class ActionCameraInertia : public ActionProcessor, public atn::SingletonNoStatic<ActionCameraInertia> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionCameraInertia* instance_;
};

}  // namespace Event

#endif  // EVENT_ACTIONCAMERA_H
