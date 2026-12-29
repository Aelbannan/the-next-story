#pragma once
#ifndef GMK_ROTARYROOM_H
#define GMK_ROTARYROOM_H

#include "GimmickCommon.h"
#include "MapTask.h"
#include "atn/ColliTree.h"
#include "atn/Matrix3x4.h"
#include "atn/Model.h"
#include "atn/SimpleArray.h"

namespace gmk {

// Map that turns around its centre, sizeof 0x2B0 (allocation in RotaryRoom::SetTask). Vtable 0x8078E3D8. The states 1
// to 24 are the 24 ways to put down a cube.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class RotaryRoom : public GimmickCommon {
public:
    // Values of mState. 1 to STATE_NUM are the positions of the room, these orders to ScriptTrigger turn it. Names
    // descriptive.
    enum { COMMAND_TURN_X_90 = 1000, COMMAND_TURN_Z_90 = 1001, COMMAND_TURN_X_180 = 1002, COMMAND_TURN_Z_180 = 1003 };
    enum { STATE_NUM = 24 };

    // Object of the map that turns with it, sizeof 0x50, constructor 0x804248E0. The name is descriptive.
    struct Unit {
        Unit() : mType(MapPartsBase::TYPE_MODEL), mPosition(0.0f, 0.0f, 0.0f), mRotation(0.0f, 0.0f, 0.0f) {
            mMatrix.SetIdentity();
        }

        int mType;  // +0x00, type of the part of the map, MapPartsBase::TYPE_
        union {
            atn::Model* mModel;                      // TYPE_MODEL
            MapLocatorInstance* mBuilding;  // TYPE_LOCATOR_SET
            GimmickCommon* mGimmick;                  // TYPE_GIMMICK_LOC
        };                                            // +0x04
        atn::Vector3 mPosition;                       // +0x08, only TYPE_GIMMICK_LOC
        atn::Vector3 mRotation;                       // +0x14, only TYPE_GIMMICK_LOC
        atn::Matrix3x4 mMatrix;                       // +0x20, at the start of the turn
    };

    // What belongs to one state, sizeof 0x10. The name is descriptive.
    struct Room {
        Room() : mTree(0), mNameCrc(0), mArea(0), mIsMoved(false) {}

        atn::ColliTree* mTree;  // +0x00, owned
        unsigned int mNameCrc;  // +0x04, crc32 of the name of the area
        MapPartsArea* mArea;    // +0x08
        bool mIsMoved;          // +0x0C, are the boxes of mArea moved out of the way
    };

    RotaryRoom(atn::Task* parent, int id, int no);  // inlined in SetTask
    virtual ~RotaryRoom();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetMindows(atn::MindowsFolder* folder);
    virtual void SetGimmickState(int state);

    static RotaryRoom* SetTask(atn::Task* parent, int id, int no);  // 0x80423F64

    void ListUnits();              // 0x80424AD4, name descriptive: collects mUnits
    void TurnUnits(float rate);    // 0x80424FB4, name descriptive: turns mUnits
    void SelectRoomArea();         // 0x80425498, name descriptive: selects the area of the state
    void SetMapEffects(int start);  // 0x80425878, name descriptive: starts or stops the effects of the map

private:
    void UpdateColli();  // inlined in Query and Execute, the name is descriptive

    MapTask* mMap;                 // +0xF4
    atn::Vector3 mStateRotation;   // +0xF8
    atn::Vector3 mTurnRotation;    // +0x104
    int mRotOffsetFrame;           // +0x110, debug label "rotOffsetFrame_", 180
    int mFrame;                    // +0x114
    atn::SimpleArray<Unit> mUnits;  // +0x118
    Room mRooms[STATE_NUM + 1];    // +0x120, index: mState
};

}  // namespace gmk

#endif  // GMK_ROTARYROOM_H
