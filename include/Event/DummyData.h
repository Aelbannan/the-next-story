#pragma once
#ifndef EVENT_DUMMYDATA_H
#define EVENT_DUMMYDATA_H

#include "Event/CommonData.h"
#include "atn/Matrix3x4.h"
#include "atn/MatrixUtil.h"

namespace Event {
class DummyData : public CommonData {
public:
    DummyData(Sequence* owner, const char* name, int id) : CommonData(owner, name, id) { mMatrix.SetIdentity(); }

    virtual int check() const;
    virtual void release();
    virtual void load();

    // Inlined in the methods of Actor, the names are descriptive.
    const atn::Matrix3x4& GetMatrix() const { return mMatrix; }
    atn::Vector3 GetPosition() const { return mMatrix.GetTranslation(); }
    atn::Vector3 GetDirection() const { return mMatrix.GetRow2(); }
    atn::Vector3 GetRotation() const { return atn::GetRotationFromDirection(GetDirection()); }
    void SetPosition(const atn::Vector3& position) { mMatrix.SetTranslation(position); }
    void SetRotation(const atn::Vector3& rotation) {
        atn::Vector3 position = GetPosition();
        mMatrix = atn::EulerMatrix(rotation);
        mMatrix.SetTranslation(position);
    }

private:
    atn::Matrix3x4 mMatrix;  // +0x18: starts as the identity (ReadDummyId)
};
}  // namespace Event

#endif  // EVENT_DUMMYDATA_H
