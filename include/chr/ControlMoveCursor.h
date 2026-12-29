#pragma once
#ifndef CHR_CONTROL_MOVE_CURSOR_H
#define CHR_CONTROL_MOVE_CURSOR_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Base of the controls that move a target cursor, found in the RTTI base lists.
class ControlMoveCursor : public ControlBase {
public:
    explicit ControlMoveCursor(CharaTask* owner);  // 0x801C3414
    virtual bool IsCameraCursor() { return mMoveByCamera; }  // slot 20, 0x801A21A4

    // Place where the cursor is raised, in ControlCannon the queen. The name is descriptive.
    struct RaisedArea {
        atn::Vector3 mPosition;  // +0x00
        float mRadius;           // +0x0C
        float mHeight;           // +0x10
    };

    // 0x801C3458, moves mCursorPosition
    void MoveCursor(const RaisedArea* raisedArea, float minLength, float maxLength, float sectorAngle);
    // 0x801C346C, moves mCursorPosition with the stick
    void MoveCursorByStick(const RaisedArea* raisedArea, float minLength, float maxLength, float sectorAngle);
    // 0x801C3944, moves mCursorPosition with the camera
    void MoveCursorByCamera(const RaisedArea* raisedArea, float minLength, float maxLength, float sectorAngle);
    bool IsOverheadClear() const;                            // 0x801C3D1C, nothing is hit above the owner

    const atn::Vector3& GetBasePosition() const { return mBasePosition; }  // inlined, the name is descriptive

protected:
    atn::Vector3 mCursorPosition;  // +0x08, position given to ControlWallSlash (0x801CAB6C)
    atn::Vector3 mBasePosition;    // +0x14, the cursor stays around it
    float mCursorSpeed;            // +0x20, 0 at first (ControlMoveCursor::ControlMoveCursor)
    bool mMoveByCamera;            // +0x24
};

}  // namespace chr

#endif  // CHR_CONTROL_MOVE_CURSOR_H
