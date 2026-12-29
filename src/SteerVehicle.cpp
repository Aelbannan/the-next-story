#include "SteerVehicle.h"

SteerVehicle::SteerVehicle(CharaTask* owner)
    : mOwner(owner), mUnk3C(1.0f), mUnk40(0), mUnk44(0) {
    for (int i = 0; i < 5; i++) {
        mUnk54[i] = atn::constant::VEC3_ZERO;
    }
}

SteerVehicle::~SteerVehicle() {}

void SteerVehicle::SetPath(const Path& path, const atn::Vector3& direction) {
    mPath = path;
    mDirection = direction;
}

void SteerVehicle::fn_8013537C() {}

void SteerVehicle::fn_80135380() {}
