#pragma once
#ifndef EVENT_ACTION_H
#define EVENT_ACTION_H

#include "Event/Node.h"
#include "atn/Crc.h"
#include "atn/Matrix3x4.h"
#include "atn/Vector3.h"
#include "boost/shared_ptr.h"
#include "std/vector.h"

namespace atn {
class SoundCore;
}

namespace Event {

class Action;
class Section;
class Cut;
class Sequence;

// Owner of actions, inside a Section.
class Channel : public Node {
public:
    explicit Channel(Section* section);  // 0x8053A4E0

    // 0x8053A514, name descriptive: adds an action; variant is the one of its type, "sub_type"
    Action* AddAction(int variant);

    // Inlined everywhere, like the ones of Section and Cut; the names are descriptive.
    int GetActionCount() const { return mActions.size(); }
    Action* GetAction(int index) const { return HasAction(index) ? mActions[index].get() : 0; }
    bool HasAction(int index) const { return index >= 0 && index < (int)mActions.size(); }

    Section* mSection;                                 // +0x08
    int mType;                                         // +0x0C, "type": type of the actions
    int mEnabled;                                      // +0x10: 0 if the actions are not run
    std::vector<boost::shared_ptr<Action> > mActions;  // +0x14
};

// Part of a Cut. The class name is in the RTTI; mId names the actor or the camera its actions work on.
class Section : public Node {
public:
    Section(Cut* cut, int type);  // 0x8053C754

    Channel* AddChannel();  // 0x8053C78C, name descriptive

    int GetChannelCount() const { return mChannels.size(); }
    Channel* GetChannel(int index) const { return HasChannel(index) ? mChannels[index].get() : 0; }
    bool HasChannel(int index) const { return index >= 0 && index < (int)mChannels.size(); }

    Cut* mCut;                                           // +0x08
    int mType;                                           // +0x0C, "type"
    int mId;                                             // +0x10, "id"
    int mEnabled;                                        // +0x14: 0 if the channels are not run
    std::vector<boost::shared_ptr<Channel> > mChannels;  // +0x18

    int GetType() const { return mType; }       // weak at 0x802249E4, name descriptive
    int GetId() const { return mId; }           // weak at 0x80224618, name descriptive
};

// Parameter of an action. The names Param and Value are in LastWorld_tools.rso, whose debug symbols have them directly
// behind Action and Action::ForcePoint.
struct Param {
    // Values of mType. Names descriptive, from the parameters of s_ActionTypes that have the type ("offset_x", "actor",
    // "trans_curve" and so on) and the values that go with it.
    enum {
        TYPE_INT = 0,
        TYPE_FLOAT = 1,
        TYPE_FLAG = 2,
        TYPE_ANGLE = 3,  // in degrees
        TYPE_OFFSET_X = 4,
        TYPE_OFFSET_Y = 5,
        TYPE_OFFSET_Z = 6,
        TYPE_ACTOR = 7,
        TYPE_LABEL = 8,
        TYPE_MOTION = 9,
        TYPE_POSE = 10,
        TYPE_MOVIE = 11,
        TYPE_PATH = 12,
        TYPE_SOUND = 13,
        TYPE_MUSIC = 14,
        TYPE_REVERB = 15,
        TYPE_EFFECT = 16,
        TYPE_MESSAGE = 17,
        TYPE_KEY = 18,
        TYPE_NODE = 19,
        TYPE_COLOR = 20,
        TYPE_ANIMATION = 21,
        TYPE_CAMERA = 22,
        TYPE_EQUIPMENT = 23,
        TYPE_AREA = 24,
        TYPE_LOCATOR = 25,
        TYPE_CURVE = 27,
        TYPE_NAME = 28,
        TYPE_MATERIAL = 30,
        TYPE_SELECTION = 31,  // one of ActionType::Param::mSelection
        TYPE_NONE = 40
    };
    // The names are descriptive. ActionSoundPlay reads the value like an enum, not like an int.
    enum Flag { FLAG_OFF, FLAG_ON };

    union Value {
        int mInt;      // +0x00
        Flag mFlag;    // +0x00
        float mFloat;  // +0x00
    };

    Param() : mType(TYPE_NONE) { mValue.mInt = 0; }

    // Weak functions with the same code, one for each kind of value.
    int GetInt() const { return mValue.mInt; }                // 0x80551D2C, name descriptive: a selection
    int GetActorId() const { return mValue.mInt; }            // 0x80551D70, name descriptive: number of an actor
    unsigned int GetNodeId() const { return mValue.mInt; }    // 0x80551D8C, name descriptive: CRC of the name of a node
    int GetDataId() const { return mValue.mInt; }      // 0x80552028, name descriptive: number of a path or a pose
    Flag GetFlag() const { return mValue.mFlag; }             // 0x80224610, name descriptive
    float GetFloat() const { return mValue.mFloat; }          // 0x80224600, name descriptive
    int GetFrame() const { return mValue.mInt; }              // 0x80224608, name descriptive
    int GetMotionNo() const { return mValue.mInt; }           // 0x802245B8, name descriptive: number of a motion
    // The two halves of TYPE_EQUIPMENT, an array of two shorts on the Wii: shifts do not depend on the byte order.
    int GetEquipmentNo() const { return (short)((unsigned int)mValue.mInt >> 16); }
    int GetEquipmentCategory() const { return (short)(mValue.mInt & 0xFFFF); }

    int mType;  // +0x00
    Value mValue;  // +0x04
};

// One command of an event sequence, sizeof 0x40 (allocated in Event::Channel::AddAction, constructor 0x8053770C).
// The chain of owners is Channel, Section, Cut, Sequence.
class Action : public Node {
public:
    // The order of the two allocation texts at 0x80793AF0 shows that the class names this vector before mForcePoints.
    // The typedef is descriptive.
    typedef std::vector<Param> ParamVector;

    // Nested type name from the RSO. One key of the curve that Event::Action::GetForce evaluates.
    struct ForcePoint {
        ForcePoint() {}
        ForcePoint(float rate, float force) : mRate(rate), mForce(force) {}

        float mRate;   // +0x00: position in the action, 0 to 1
        float mForce;  // +0x04
    };

    // State that ActionCheck keeps in mWork.
    struct CheckState {
        unsigned int mCount : 16;
        unsigned int mFrame : 14;
        unsigned int mDone : 1;
        unsigned int mSide : 1;
    };

    // Free for the ActionProcessor of this action.
    union Work {
        int mInt;
        atn::SoundCore* mSound;
        CheckState mCheck;
    };

    Action(Channel* channel, int variant);
    virtual ~Action();
    virtual void SetParamInt(int index, int value);  // slot 1, 0x8053A3D0, name descriptive

    // The pairs of functions with the same code are the versions for a const action and for one that is not:
    // DebugDisplay, which only reads, calls one of each pair, the code that runs or changes the actions the other one.
    Section* GetSection();              // 0x805381A4, name descriptive
    const Section* GetSection() const;  // 0x805381B0
    Cut* GetCut();  // 0x805381BC, name descriptive
    Sequence* GetSequence();              // 0x805381CC, name descriptive
    const Sequence* GetSequence() const;  // 0x805381E0
    atn::Vector3 GetParamVector(int index);  // 0x805381F4, name descriptive
    atn::Vector3 GetActorPosition(int index) const;  // 0x805382C0, name descriptive
    atn::Vector3 GetNodePosition(int index);  // 0x805384D0, name descriptive
    const atn::Matrix3x4* GetNodeMatrix(int index) const;  // 0x805389BC, name descriptive
    atn::Vector3 GetWorldDirection(int index);  // 0x80538B1C, name descriptive
    atn::Vector3 GetParamRotation(int index);  // 0x80538C18, name descriptive: GetParamVector for angles
    void SetParamRotation(int index, const atn::Vector3& value);  // 0x80538CE4, name descriptive
    void ParamToWorld(int index);  // 0x80538DC8, name descriptive
    void ParamToWorldDirection(int index);  // 0x80538FD8, name descriptive
    int GetParamIndex(unsigned int id) const;  // 0x805391E8, name descriptive
    const Param* FindParam(unsigned int id) const;  // 0x805392C0, name descriptive
    // weak at 0x802245C0, name descriptive
    const Param* FindParam(const char* name) const { return FindParam(CalcCrc32(name, 0)); }
    Param* FindParam(unsigned int id);  // 0x80539334
    float GetRate(int frame) const;  // 0x805393A8, name descriptive
    int AddForcePoint(const ForcePoint& point);  // 0x805393FC, name descriptive
    // 0x8053985C, name descriptive
    static bool CompareForcePoint(const ForcePoint& a, const ForcePoint& b) { return a.mRate < b.mRate; }
    float GetForce(float rate) const;  // 0x8053A2EC, name descriptive

    bool HasParam(int index) const { return index >= 0 && index < (int)mParams.size(); }
    // 0x80551D34, name descriptive; small functions inline it.
    Param* GetParam(int index) {
        return HasParam(index) ? &mParams[index] : 0;
    }
    int GetLength() const { return mEndFrame - mStartFrame; }  // inlined in 0x8055A4A0, descriptive
    int GetParamInt(int index) { return GetParam(index)->GetInt(); }
    float GetParamFloat(int index) { return GetParam(index)->GetFloat(); }
    // The same for a const action (0x8055BB0C).
    const Param* GetParam(int index) const { return HasParam(index) ? &mParams[index] : 0; }
    int GetParamInt(int index) const { return GetParam(index)->mValue.mInt; }
    float GetParamFloat(int index) const { return GetParam(index)->mValue.mFloat; }
    void SetParam(int index, int type, float value) {
        Param* param = GetParam(index);
        param->mType = type;
        param->mValue.mFloat = value;
    }
    // Rate of the fades at a frame, 0 to 1. Inlined in Event::ActionColorMatrix::Update and
    // Event::ActionCameraEffect::Update; the name is descriptive.
    float GetFadeRate(float frame, int start, int end) const {
        if (start <= frame && frame <= start + mFadeIn) {
            frame -= start;
            return frame <= 0.0f ? 0.0f : frame / mFadeIn;
        }
        if (end - mFadeOut <= frame && frame <= end) {
            frame -= end - mFadeOut;
            return frame <= 0.0f ? 1.0f : 1.0f - frame / mFadeOut;
        }
        return 1.0f;
    }
    int GetStartFrame() const { return mStartFrame; }  // weak at 0x802239F8, name descriptive
    int GetEndFrame() const { return mEndFrame; }    // weak at 0x80223A00, name descriptive
    int GetType() const { return mType; }            // weak at 0x80223A08, name descriptive
    int GetFadeOut() const { return mFadeOut; }      // weak at 0x80223EC0, name descriptive
    int GetFadeIn() const { return mFadeIn; }  // weak at 0x80223EB8, name descriptive
    int GetWork() const { return mWork.mInt; }  // inlined in Event::ActionActorSetting::Notify; the name is descriptive

private:
    void Clear();
    void Init(int type, int variant);  // 0x805377F4, name descriptive

public:
    Channel* mChannel;                     // +0x08
    int mType;                             // +0x0C: key of the table that FindActionType searches
    int mStartFrame;                       // +0x10
    int mEndFrame;                         // +0x14
    int mFadeIn;                           // +0x18: frames
    int mFadeOut;                          // +0x1C: frames
    std::vector<ForcePoint> mForcePoints;  // +0x20
    ParamVector mParams;                   // +0x2C
    Work mWork;                            // +0x38
    int mIndex;                            // +0x3C: not set by the constructor
};

}  // namespace Event

// Description of one type of action, sizeof 0x28 (table 0x80775208). The name is descriptive.
struct ActionType {
    // Values of mCategory, also of Event::Section::mType. Names from the names of the actions.
    enum { CATEGORY_GENERAL = 1, CATEGORY_CAMERA = 2, CATEGORY_ACTOR = 3, CATEGORY_DIALOG = 4 };
    // Values of mType, also of Event::Action and Event::Channel. Names from the table s_ActionTypes.
    enum {
        TYPE_AUDIO_SOUND = 1, TYPE_AUDIO_ENV = 2, TYPE_AUDIO_EFFECT = 3, TYPE_AUDIO_MUSIC = 4, TYPE_AUDIO_VOICE = 5,
        TYPE_MOVIE_PLAY = 6, TYPE_EFFECT_PLAY = 7, TYPE_CHECK = 8, TYPE_NOTIFY = 9, TYPE_MESSAGE_CHOICE = 10,
        TYPE_MESSAGE_WINDOW = 11, TYPE_MESSAGE_PRINT = 12, TYPE_ANIM_PLAY = 15, TYPE_LIGHT_SUN = 16,
        TYPE_LIGHT_SPOT = 17, TYPE_LIGHT_AMBIENT = 18, TYPE_COLOR_MATRIX = 19, TYPE_LOCATOR_HIDE = 20,
        TYPE_SETTING = 21, TYPE_CAMERA_MODE = 22, TYPE_CAMERA_FOCUS = 24, TYPE_CAMERA_SHAKE = 25,
        TYPE_CAMERA_EFFECT = 26, TYPE_CAMERA_SETTING = 27, TYPE_CAMERA_MOTION = 28, TYPE_CAMERA_CHANGE = 29,
        TYPE_CAMERA_INERTIA = 30, TYPE_ACTOR_BEHAVIOR = 31, TYPE_ACTOR_FACIAL = 32, TYPE_ACTOR_MOTION = 33,
        TYPE_ACTOR_POSE = 34, TYPE_ACTOR_HEADING = 35, TYPE_ACTOR_POSITION = 37, TYPE_ACTOR_SETTING = 38,
        TYPE_ACTOR_WIND = 39, TYPE_DIALOG_SPEAKER = 41, TYPE_DIALOG_TEXT = 42, TYPE_AUDIO_MULTI = 43,
        TYPE_ACTOR_EYES = 44, TYPE_ACTOR_NODE = 45, TYPE_MAP_REFLECT = 46, TYPE_LIGHT_POINT = 47, TYPE_GOD_RAY = 48,
        TYPE_LIGHT_SPOT2 = 49, TYPE_LIGHT_SURROUND = 50, TYPE_BRIGHTNESS = 51, TYPE_COLOR_GRADATION = 52,
        TYPE_ADJUST = 53, TYPE_ACTOR_MATERIAL = 54
    };
    // One text of a parameter that is a selection.
    struct Selection {
        const char* mTitle;  // +0x00: text for the editor
        const char* mName;   // +0x04: value in the event files
    };

    // One parameter, sizeof 0x18.
    struct Param {
        const char* mName;            // +0x00
        unsigned int mId;             // +0x04: CRC of the name
        int mType;                    // +0x08: TYPE_ of Event::Param
        int mDefault;                 // +0x0C: bits of the value
        int mSelectionCount;          // +0x10
        const Selection* mSelection;  // +0x14
    };

    int mType;           // +0x00
    const char* mTitle;  // +0x04: text for the editor
    const char* mName;   // +0x08
    unsigned int mId;    // +0x0C: CRC of the name
    int mCategory;       // +0x10: CATEGORY_
    int mParamCount;     // +0x14
    const Param* mParams;     // +0x18
    int mSelector;       // +0x1C: parameter that selects the variant, negative if there is none
    int mVariantCount;   // +0x20
    const Param** mVariants;  // +0x24: all parameters of each variant, also those before mSelector
};

// Default value of a parameter as it is kept in ActionType::Param, for the tables. The start-up code of the tables
// copies the bits of a float through the stack (0x800084D8). The name is descriptive.
template <class T>
inline int ToParamDefault(T value) {
    union {
        T mValue;
        int mBits;
    } bits;
    bits.mValue = value;
    return bits.mBits;
}

const ActionType* FindActionType(int type);  // 0x800081C0, name descriptive
// Parameters of a type of action, or of one of its variants if that is not negative.
const ActionType::Param* GetActionTypeParams(int type, int* paramCount, int variant);  // 0x80008210, name descriptive

#endif  // EVENT_ACTION_H
