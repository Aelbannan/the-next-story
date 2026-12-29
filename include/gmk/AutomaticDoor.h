#pragma once
#ifndef GMK_AUTOMATICDOOR_H
#define GMK_AUTOMATICDOOR_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/EfpFile.h"
#include "atn/Texture.h"
#include "atn/static_string.h"

namespace gmk {

// sizeof 0x6F8 (allocation in AutomaticDoor::SetTask). Vtable 0x8078CC30.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class AutomaticDoor : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from the columns PARAM_CLOSE, PARAM_OPEN and PARAM_OPENHALF of the csv file.
    enum {
        STATE_INIT = 0,          // Execute calls Start
        STATE_CLOSED = 1,
        STATE_OPEN_REQUEST = 2,
        STATE_OPEN = 3,
        STATE_HALF_OPEN = 4
    };
    // Motions and effects of the movements that start from one state, the lines PARAM_CLOSE, PARAM_OPEN and
    // PARAM_OPENHALF of the file. The index is the state they lead to: closed, open, half open. sizeof 0x30.
    // Constructor 0x803F4894, destructor 0x803F48E0. The name is descriptive.
    struct Param {
        int mMotionIds[3];      // +0x00, -1
        atn::EfpFile mEfps[3];  // +0x0C
    };

    AutomaticDoor(atn::Task* parent, int id, int no);  // 0x803F47A0
    virtual ~AutomaticDoor();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual void SetScene(atn::Scene* scene);
    virtual int ScriptTrigger(ScriptParam* param);
    virtual int GetInfo(int kind);
    virtual void SetGimmickState(int state);

    static AutomaticDoor* SetTask(atn::Task* parent, int id, int no);  // 0x803F471C

private:
    void UpdateProjectEffect();
    void ChangeMotion(int from, int to, int loop, float speed, float frame);  // 0x803F6448, name descriptive

    atn::Model mModel;                     // +0xF4
    atn::ColliObject mColli;               // +0x4C4
    atn::ColliObject mCollisionAfter;      // +0x54C
    float mCollisionBeforeFrame;           // +0x5D4, csv COLLISION_BEFORE
    float mCollisionAfterFrame;            // +0x5D8, csv COLLISION_AFTER
    int mHasCollisionBefore;               // +0x5DC
    int mHasCollisionAfter;                // +0x5E0
    int mMotionActive;                     // +0x5E4
    int mIsOpen;                           // +0x5E8
    int mKnobOffset;                       // +0x5EC
    int mHasReflectPlane;                  // +0x5F0
    int mReflectPlaneNode;                 // +0x5F4, -1, csv REFLECT_PLANE
    atn::Vector3 mReflectPlaneNormal;      // +0x5F8, csv REFLECT_PLANE
    float mReflectPlaneDistance;           // +0x604, csv REFLECT_PLANE
    int mColliImediate;                    // +0x608
    int mIsColliImediate;                  // +0x60C
    Param mStateParams[3];                 // +0x610, csv PARAM_CLOSE, PARAM_OPEN, PARAM_OPENHALF
    atn::Texture mProjectEffect;  // +0x6A0, a texture
    int mHasProjectEffect;                 // +0x6D0, csv PROJECT_EFFECT
    atn::static_string<32, char> mBoundCenterNode;  // +0x6D4
    unsigned char mUnk6F4[4];              // +0x6F4, never used
};

}  // namespace gmk

#endif  // GMK_AUTOMATICDOOR_H
