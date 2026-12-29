#pragma once
#ifndef GMK_ARENAFLOOR_H
#define GMK_ARENAFLOOR_H

#include "GimmickCommon.h"
#include "MapPartsBase.h"
#include "atn/SimpleArray.h"
#include "atn/Vector3.h"

class MapTask;

namespace atn {
class Model;
class ModelInstance;
}  // namespace atn

namespace gmk {

// sizeof 0x118 (allocation in ArenaFloor::SetTask). Vtable 0x8078DEF0.
// Floor of the arena; its pieces are models, buildings, and gimmicks that move together.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class ArenaFloor : public GimmickCommon {
public:
    // Values of mState. Names descriptive: the pieces move from their places by mOffset and back.
    enum {
        STATE_INIT = 0,          // Execute calls Start
        STATE_AWAY = 1,
        STATE_COME_REQUEST = 2,
        STATE_COMING = 3,
        STATE_IN_PLACE = 4,
        STATE_LEAVING = 5
    };
    // sizeof 0x14. Constructor 0x8041E23C.
    struct Piece {
        Piece() : mType(MapPartsBase::TYPE_MODEL), mPosition(0.0f, 0.0f, 0.0f) {}
        atn::Model* GetModel() const { return mModel; }  // inlined in ArenaFloor::MovePieces, name is descriptive

        int mType;  // +0x00, MapPartsBase::mType (0, 4, or 5)
        union {
            atn::Model* mModel;
            atn::ModelInstance* mInstance;
            GimmickCommon* mGimmick;
        };                       // +0x04
        atn::Vector3 mPosition;  // +0x08
    };

    ArenaFloor(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no),
          mMapTask(0),
          mOffset(0.0f, 0.0f, 0.0f),
          mMoveTime(0.0f),
          mMoveFrame(0.0f) {
        mState = STATE_INIT;
    }
    virtual ~ArenaFloor();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetGimmickState(int state);

    static ArenaFloor* SetTask(atn::Task* parent, int id, int no);  // 0x8041DDE4

    void MovePieces(float rate);   // 0x8041E480, name descriptive
    void SetMapEffects(int start);  // 0x8041E7E4, name descriptive: starts or stops the effects of the map

private:
    MapTask* mMapTask;                // +0xF4, returned by MapTask::SetTask
    atn::Vector3 mOffset;             // +0xF8
    float mMoveTime;                  // +0x104, csv OFFSET
    float mMoveFrame;                 // +0x108
    atn::SimpleArray<Piece> mPieces;  // +0x10C
    unsigned char mUnk114[4];         // +0x114, never used
};

}  // namespace gmk

#endif  // GMK_ARENAFLOOR_H
