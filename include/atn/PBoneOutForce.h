#pragma once
#ifndef ATN_PBONEOUTFORCE_H
#define ATN_PBONEOUTFORCE_H

#include "atn/PBoneBasic.h"

namespace atn {

// Bone that is moved by a force from outside. sizeof 0x78 (allocation in Model::AddPBone, type 1),
// constructor 0x800A8BE4, primary vtable 0x80778BB8.
class PBoneOutForce : public PBoneBasic {
public:
    PBoneOutForce();
    virtual ~PBoneOutForce();                     // slot 0, 0x800A8C48
    virtual void SetForce(Vector3& force);  // slot 8, 0x800A8FA4
    virtual void UpdateForce();                   // slot 11, 0x800A8CB8
};

}  // namespace atn

#endif  // ATN_PBONEOUTFORCE_H
