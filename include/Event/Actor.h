#pragma once
#ifndef EVENT_ACTOR_H
#define EVENT_ACTOR_H

#include "Event/CommonData.h"
#include "atn/NaturalCubicCurve.h"
#include "atn/ModelNodeVariation.h"
#include "atn/Color.h"
#include "atn/SimpleVector.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "std/vector.h"

class CharaTask;
class GimmickCommon;
class Protector;

namespace atn {
class ColliBase;
class Matrix3x4;
class Model;
class ModelBase;
}

namespace Event {

class Action;
class DummyData;
template <typename T>
class Puppeteer;

// Somebody or something that acts in an event. sizeof 0x1C0, constructor 0x8000D528. In the member comments a quoted
// word is one of the parameter tables of the actions; the other member names are descriptive.
class Actor : public CommonData {
public:
    // Values of mState: what the actor stands for. Names descriptive, from what each value does. 5 is not used.
    enum {
        STATE_NONE = 0,
        STATE_CHARA = 1,
        STATE_GIMMICK = 2,
        STATE_MODEL = 3,
        STATE_DUMMY = 4,
        STATE_WORLD = 6,    // "!world" or no name
        STATE_PLAYER = 7    // "!player"
    };
    // Part of the body that a motion moves, for SetMotion and EndMotion. Names descriptive, from the sets of the model
    // that GetMotionSet takes.
    enum { MOTION_PART_ALL = 0, MOTION_PART_LOWER = 1, MOTION_PART_UPPER = 2, MOTION_PART_NODES = 3 };
    // Arguments of one 0x8014F4FC call (nested type name from the RSO).
    struct Equipment {
        Equipment(int category, int number) : mCategory(category), mNumber(number) {}
        // inlined in std::vector<Event::Actor::Equipment>::vector
        Equipment(const Equipment& other) : mCategory(other.mCategory), mNumber(other.mNumber) {}

        int mCategory;  // +0x00
        int mNumber;    // +0x04
    };

    // Vector of a node, sizeof 0x10. The name is in LastWorld_tools.rso, whose debug symbols have it between the
    // types of mEquipment and mEyesBlur.
    struct NodeVar {
        NodeVar() {}  // 0x80544294

        int mNodeNo;          // +0x00
        atn::Vector3 mValue;  // +0x04
    };

    // State of the character or gimmick before the event. The name is in LastWorld_tools.rso, whose debug symbols have
    // it directly behind Actor.
    union Flag {
        unsigned int mAll;                  // cleared as a whole
        struct {
            unsigned int mIsSaved : 1;
            unsigned int mUnk18Bit30 : 1;
            unsigned int mHasArrived : 1;   // it has arrived (BehaviorFollow, BehaviorMoveTo)
            unsigned int mUnk18Rest0 : 3;
            unsigned int mIsFromMap : 1;    // the object comes from the map
            unsigned int mIsUnused : 1;     // the event leaves the character alone
            unsigned int mSavedCtrlMode : 8;
            unsigned int mSavedFreeze : 1;
            unsigned int mSavedPause : 1;
            unsigned int mSavedVisible : 1;
            unsigned int mSavedColli : 1;
            unsigned int mSavedNoGravity : 1;   // CharaParamBase::FLAG_NO_GRAVITY
            unsigned int mSavedModelEffect : 1;  // CharaTask::mModelEfpPlaying
            unsigned int mSavedMotionEffect : 1;  // CharaMotionCommand::mEnabled
            unsigned int mUnk18Rest1 : 9;
        };
    };

    // The object, by mState. The name is in LastWorld_tools.rso, whose debug symbols have it behind Flag.
    union Data {
        Puppeteer<CharaTask>* mCharaPuppeteer;   // STATE_CHARA and STATE_PLAYER
        GimmickCommon* mGimmick;                 // STATE_GIMMICK
        Puppeteer<atn::Model>* mModelPuppeteer;  // STATE_MODEL
        DummyData* mDummy;                       // STATE_DUMMY
    };

    // The name is in LastWorld_tools.rso, whose debug symbols have it at the place of mSavedState.
    // State of the character before the event, sizeof 0x34. It has its own copy constructor (0x80543C04).
    struct Backup {
        atn::SimpleVector<atn::ModelNodeVariation> mNodeVars;  // +0x00
        int mArms;                             // +0x0C, saved weapon
        atn::Vector3 mPosition;                // +0x10, saved position
        atn::Vector3 mRotation;                // +0x1C, saved rotation
        std::vector<int> mBoneEnabled;         // +0x28, saved state of the bones that are moved by physics
    };

    // Random movement of the eyes, sizeof 0x34. It has its own copy constructor (0x805445C8). The name is in
    // LastWorld_tools.rso, assigned by elimination.
    struct EyesBlurParam {
        int mFrame;             // +0x00, frames until the eyes move again; cleared with the next ones
        atn::Vector3 mGoal;     // +0x04, random direction of the eyes
        atn::Vector3 mCurrent;  // +0x10, present value of it
        atn::Vector3 mStart;    // +0x1C, angle that the last action left, given to UpdateEyes as the start
        atn::Vector3 mResetPosition;  // +0x28, position that the eyes look at when they are reset, never read
    };

    Actor(Sequence* owner, const char* name, int id);  // 0x8000D528
    // Written out: the destructors of the members follow the constructor in the order of the class (0x8000D760).
    ~Actor() {}

    virtual void load();         // 0x8000E820
    virtual void release();      // 0x8000ECC8
    virtual int check() const;   // 0x8000EDA8

    // Each sets mData for one kind of name (0x8000E820).
    // 0x8000DB24, name descriptive: character of the map with this number
    void SetMapChara(Sequence* owner, int type, int no);
    void SetEventChara(Sequence* owner, int type, int charaId);  // 0x8000E474, name descriptive: character "ev"
    void SetGimmick(int id, int no);                             // 0x8000E5D0, name descriptive
    void SetModel(Sequence* owner, int id);                      // 0x8000E6B0, name descriptive: model of the sequence
    void SetDummy(Sequence* owner, int id);                      // 0x8000E7B8, name descriptive: dummy of the sequence

    void Update();        // 0x8000EE8C, name descriptive: update of every frame
    // 0x8000F1EC, name descriptive: saves the state of the character or gimmick and prepares it for the event
    void SaveState();
    void RestoreState();  // 0x8000FAE8, name descriptive: puts the saved state back

    void SetPosition(const atn::Vector3& position);  // 0x8001011C, name descriptive
    atn::Vector3 GetPosition() const;                // 0x80010374, name descriptive
    void SetRotation(const atn::Vector3& rotation);  // 0x80010490, name descriptive
    atn::Vector3 GetRotation() const;                // 0x80010B68, name descriptive
    // Hangs it on the matrix of a node.
    // 0x8001122C, name descriptive
    void SetParentMatrix(const atn::Matrix3x4* parent, int useTranslation, int useRotation, atn::Matrix3x4& local);
    atn::Vector3 GetDirection() const;   // 0x800112E0, name descriptive
    void SetRotationY(float angle);      // 0x80011420, name descriptive: sets the rotation about y
    float GetRotationY() const;          // 0x80011964, name descriptive: rotation about y
    static unsigned int GetProtectorPartNum();  // 0x800119B8, name descriptive: size of CharaTask::mProtectorParts

    // Plays a motion of the character, gimmick or model. part is a MOTION_PART_.
    // 0x800119C0, name descriptive
    void SetMotion(int part, int motionNo, int loop, int blend, Sequence* sequence, int set, int movesEyes, float speed,
                   float frame);
    // 0x80011E98, name descriptive: motion of the face
    void SetFacialMotion(int motionNo, Sequence* sequence, int eyes, int neck, int hair, float maxBlend);
    // Plays one of the standard motions of the character.
    // index is a CharaTask::BASE_MOTION_
    void SetStandardMotion(int index, int loop, int blend, float speed, float frame);  // 0x80012054, name descriptive
    // 0x800121F0, name descriptive: fits the speed of a motion to that of the way
    void FitMotionSpeed(float speed, int motionNo);
    void EndMotion(int part, int motionNo, int blend);  // 0x80012294, name descriptive
    void SetRefMatrix(int useMotionMove);  // 0x80012540, name descriptive: "ref_matrix" of "actor.motion"
    void SetVisible(int visible);  // 0x8001256C, name descriptive
    void SetCollision(int enable);                   // 0x800125C8, name descriptive: collision of the character
    const atn::ColliBase* GetColli() const;  // 0x8001260C, name descriptive: the collision capsule of its character
    void SetModelEffect(int play);                   // 0x80012638, name descriptive
    void SetGimmickState(int state, int force);      // 0x8001268C, name descriptive
    void SetMotionCommand(int enable);               // 0x8001271C, name descriptive: effects of the motions
    void SetMotionSound(int enable);                 // 0x80012774, name descriptive
    int HasEquipment(int category, int number) const;  // 0x800127CC, name descriptive: has the character such a weapon
    void Equip(int category, int number);            // changes the weapon
    void ChangeProtector(int kind, const char* name);  // not in the game; the name is descriptive
    CharaTask* GetChara();                          // 0x800128FC, the name is in LastWorld_tools.rso
    const CharaTask* GetChara() const;               // 0x80012934, name descriptive: the same
    atn::Model* GetModel();  // 0x8001296C, name descriptive
    const atn::Model* GetModel() const;
    // 0x80012AC4, name descriptive: 0 is the actor itself
    const atn::Matrix3x4* GetNodeMatrix(unsigned int nodeId) const;

    // Turns the head to a node of another actor. Not in the game; the name is descriptive.
    void LookAtNode(const Actor* target, unsigned int nodeId, const atn::Vector3& offset, float speed);
    void SetHeadingRotation(const atn::Vector3& rotation, float speed);  // 0x80012CBC, name descriptive: turns the head
    // 0x80012CE4, name descriptive: the same to a position
    void SetHeadingPosition(const atn::Vector3& position, float speed);
    void EndHeading(float speed);                                        // 0x80012D0C, name descriptive
    // Turns the eyes to a node of another actor. offset turns the result once more.
    // 0x80012D34, name descriptive
    void LookAt(const Actor* target, unsigned int nodeId, const atn::Vector3& position, int isAngle,
                const atn::Vector3& offset, int hasLimit, float speed, float limit);
    void SetEyesRotation(const atn::Vector3& rotation, float speed);  // 0x800134B8, name descriptive: turns the eyes
    // 0x800134E0, name descriptive: the same to a position
    void SetEyesPosition(const atn::Vector3& position, float speed);
    // 0x80013508, name descriptive: or to a node
    void SetEyesNode(const atn::Matrix3x4* matrix, const atn::Vector3& offset, float speed);
    void EndEyes(float speed);                                        // 0x80013530, name descriptive
    void ResetMaterials();  // 0x80013558, name descriptive: puts the colours and the visibility of the materials back

    int GetState() const { return mState; }  // 0x80551E90, name descriptive
    // Inlined in Event::Actor::SetFacialMotion; the name is descriptive.
    CharaTask* GetCharaObject() const;
    // Inlined in Event::Actor::RestoreState; the names are descriptive.
    unsigned int GetSavedFreeze() const { return mFlag.mSavedFreeze; }
    // Inlined in Event::BehaviorFollow::Update, which reads the word again for each one; the names are descriptive.
    unsigned int GetHasArrived() const { return mFlag.mHasArrived; }
    void SetHasArrived(unsigned int value) { mFlag.mHasArrived = value; }
    // Inlined in Event::Actor::SaveState, which reads the word again after it; the name is descriptive.
    unsigned int GetIsUnused() const { return mFlag.mIsUnused; }
    unsigned int GetSavedMotionEffect() const { return mFlag.mSavedMotionEffect; }
    // Its object is a CharaTask. Inlined in Event::Manager::PauseSounds and ResumeSounds; the name is descriptive.
    bool IsChara() const { return mState == STATE_CHARA || mState == STATE_PLAYER; }

    // Weak functions of ActionActor.cpp.
    // 0x80551D78, name descriptive: is it no real actor, but the origin of the event
    int IsWorld() const { return mState == STATE_WORLD; }
    int GetPositionTransCurve() const { return mPositionTransCurve; }  // 0x80551DFC, name descriptive
    atn::Vector3 GetStartPosition() const { return mStartPosition; }  // 0x80551E04, name descriptive
    atn::Vector3 GetStartRotation() const { return mStartRotation; }  // 0x80551E18, name descriptive
    void SetStartRotation(const atn::Vector3& rotation) { mStartRotation = rotation; }  // 0x80551E2C, name descriptive
    void SetStartPosition(atn::Vector3& position) { mStartPosition = position; }  // 0x80551E40, name descriptive
    atn::Vector3 GetPathPosition(float rate) { return mPath.GetPosition(rate); }  // 0x80552030, name descriptive
    void SetDirection(const atn::Vector3& direction);  // 0x805521DC, name descriptive: turns it into the direction

    // Inlined in Event::Actor::Update, the name is descriptive.
    int IsLoadingProtector() const;

    // Inlined in ActionActor.cpp; the names are descriptive.
    int AddMotion(Action* action) {
        for (int i = 0; i < 3; i++) {
            if (mMotionActions[i] == 0) {
                mMotionActions[i] = action;
                return i;
            }
        }
        return -1;
    }
    void RemoveMotion(Action* action) {
        for (int i = 0; i < 3; i++) {
            if (mMotionActions[i] == action) {
                mMotionActions[i] = 0;
            }
        }
    }
    void ClearMotions() {
        for (int i = 0; i < 3; i++) {
            mMotionActions[i] = 0;
        }
    }
    atn::Color GetOriginalColor(int materialNo) const { return mOriginalColors[materialNo]; }
    atn::Color GetStartColor(int materialNo) const { return mStartColors[materialNo]; }
    // The next four are inlined in ActionActorNode::Update, the names are descriptive.
    atn::Vector3 GetNodeTranslation(int nodeNo) const {
        for (unsigned int i = 0; i < mNodeTranslations.size(); i++) {
            if (nodeNo == mNodeTranslations[i].mNodeNo) {
                return mNodeTranslations[i].mValue;
            }
        }
        return atn::constant::VEC3_ZERO;
    }
    atn::Vector3 GetNodeRotation(int nodeNo) const {
        for (unsigned int i = 0; i < mNodeRotations.size(); i++) {
            if (nodeNo == mNodeRotations[i].mNodeNo) {
                return mNodeRotations[i].mValue;
            }
        }
        return atn::constant::VEC3_ZERO;
    }
    void SetNodeTranslation(int nodeNo, const atn::Vector3& value) {
        for (unsigned int i = 0; i < mNodeTranslations.size(); i++) {
            if (nodeNo == mNodeTranslations[i].mNodeNo) {
                mNodeTranslations[i].mValue = value;
                return;
            }
        }
        NodeVar vector;
        vector.mNodeNo = nodeNo;
        vector.mValue = value;
        mNodeTranslations.push_back(vector);
    }
    void SetNodeRotation(int nodeNo, const atn::Vector3& value) {
        for (unsigned int i = 0; i < mNodeRotations.size(); i++) {
            if (nodeNo == mNodeRotations[i].mNodeNo) {
                mNodeRotations[i].mValue = value;
                return;
            }
        }
        NodeVar vector;
        vector.mNodeNo = nodeNo;
        vector.mValue = value;
        mNodeRotations.push_back(vector);
    }

    Flag mFlag;                             // +0x018, saved by Event::Actor::SaveState
    Data mData;                             // +0x01C
    int mState;                             // +0x020
    Backup mSavedState;                     // +0x024
    int mReturnMotionNo;                    // +0x058, motion to go back to, -1 for the standard one
    atn::NaturalCubicCurve mPath;           // +0x05C, way of ActionActorPosition
    std::vector<Equipment> mEquipment;      // +0x0AC
    Action* mMotionActions[3];              // +0x0B8, the actions that play a motion
    atn::Vector3 mStartRotation;            // +0x0C4, rotation of ActionActorPosition
    atn::Vector3 mStartPosition;            // +0x0D0, position of ActionActorPosition
    atn::Vector3 mHeadingRotation;          // +0x0DC, "actor.heading", rotation of ActionActorHeading
    atn::Vector3 mHeadingPosition;          // +0x0E8, "actor.heading", position that ActionActorHeading looks at
    atn::Vector3 mEyesRotation;             // +0x0F4, "actor.eyes", rotation of ActionActorEyes
    atn::Vector3 mEyesPosition;             // +0x100, "actor.eyes", position that ActionActorEyes looks at
    atn::Vector3 mUnk10C;                   // +0x10C
    atn::SimpleVector<NodeVar> mNodeTranslations;  // +0x118, translations of ActionActorNode
    atn::SimpleVector<NodeVar> mNodeRotations;     // +0x124, rotations of ActionActorNode
    int mPositionTransCurve;                // +0x130, "trans_curve", number of the curve of ActionActorPosition
    int mHeadingTransCurve;                 // +0x134, "trans_curve", the same for ActionActorHeading
    int mEyesTransCurve;                    // +0x138, "trans_curve", the same for ActionActorEyes
    int mNodeTransCurve;                    // +0x13C, "trans_curve", the same for ActionActorNode
    int mMaterialTransCurve;                // +0x140, "trans_curve", the same for ActionActorMaterial
    unsigned char mResetHeading;            // +0x144, ActionActorHeading starts from the present direction
    unsigned char mResetEyes;               // +0x145, the same for ActionActorEyes
    unsigned char mResetNodes;              // +0x146, ActionActorNode drops its vectors
    std::vector<Protector*> mLoadingProtectors;  // +0x148, armor that the character puts on once it is loaded
    int mUnk154;                            // +0x154
    std::vector<atn::Color> mOriginalColors;  // +0x158, "reset_original", one colour per material
    std::vector<int> mOriginalVisibles;     // +0x164, one value per material
    std::vector<atn::Color> mStartColors;   // +0x170, "reset_start", same contents as mOriginalColors at first
    std::vector<int> mStartVisibles;        // +0x17C, same contents as mOriginalVisibles at first
    unsigned char mResetMaterials;          // +0x188
    EyesBlurParam mEyesBlur;                // +0x18C
};

}  // namespace Event

#endif  // EVENT_ACTOR_H
