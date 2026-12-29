// Actions about the actors of an event. The name of the file is descriptive.
#pragma once
#ifndef EVENT_ACTIONACTOR_H
#define EVENT_ACTIONACTOR_H

#include "Event/ActionProcessor.h"
#include "Event/Actor.h"

namespace Event {

class ActionActorPosition : public ActionProcessor, public atn::SingletonNoStatic<ActionActorPosition> {
public:
    // Values of the parameter "facing" of a path. Names from the texts of s_ActorPositionFacings in
    // Event/ActionType.cpp, in this order.
    enum { FACING_NONE = 0, FACING_HORIZONTAL = 1, FACING_3D = 2 };
    // Values of the first parameter, the type. Names from the texts of s_ActorPositionTypes in Event/ActionType.cpp, in
    // this order.
    enum { TYPE_POINT = 0, TYPE_PATH = 1, TYPE_POINT_POSITION = 2, TYPE_POINT_ORIENTATION = 3 };
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionActorPosition* instance_;
};

class ActionActorMotion : public ActionProcessor, public atn::SingletonNoStatic<ActionActorMotion> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionActorMotion* instance_;
};

class ActionActorFacial : public ActionProcessor, public atn::SingletonNoStatic<ActionActorFacial> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionActorFacial* instance_;
};

class ActionActorEyes : public ActionProcessor, public atn::SingletonNoStatic<ActionActorEyes> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionActorEyes* instance_;
};

class ActionActorPose : public ActionProcessor, public atn::SingletonNoStatic<ActionActorPose> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionActorPose* instance_;
};

class ActionActorHeading : public ActionProcessor, public atn::SingletonNoStatic<ActionActorHeading> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionActorHeading* instance_;
};

class ActionActorNode : public ActionProcessor, public atn::SingletonNoStatic<ActionActorNode> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionActorNode* instance_;
};

class ActionActorSetting : public ActionProcessor, public atn::SingletonNoStatic<ActionActorSetting> {
public:
    // Values of the first parameter, the type. Names from the texts of s_ActorSettingTypes in Event/ActionType.cpp, in
    // this order.
    enum {
        TYPE_DISPLAY = 0, TYPE_COLLISION = 1, TYPE_EQUIP = 2, TYPE_EYES_BLINK = 3, TYPE_TRIGGER = 4,
        TYPE_MODEL_EFFECT = 5, TYPE_NODE_VISIBILITY = 6, TYPE_MOTION_COMMAND = 7, TYPE_SHIELD_VISIBILITY = 8,
        TYPE_STONE_EFFECT = 9, TYPE_PBONE = 10
    };
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionActorSetting* instance_;

private:
    int IsHair(int player, const char* name);  // 0x80557E04, name descriptive
    // Inlined in 0x80557F88, the names are descriptive.
    int IsEarring(int player, const char* name);
    int IsWaistcloth(int player, const char* name);
    int IsBust(int player, const char* name);
    // 0x80557F88, name descriptive
    void SetPBonesEnabled(Actor* actor, int hair, int earring, int waistcloth, int bust);
};

class ActionActorWind : public ActionProcessor, public atn::SingletonNoStatic<ActionActorWind> {
public:
    virtual int Update(Action* action) { return 0; }
    virtual int Notify(Action* action, int mode);
    static ActionActorWind* instance_;
};

class ActionActorMaterial : public ActionProcessor, public atn::SingletonNoStatic<ActionActorMaterial> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
    static ActionActorMaterial* instance_;
};

}  // namespace Event

#endif  // EVENT_ACTIONACTOR_H
