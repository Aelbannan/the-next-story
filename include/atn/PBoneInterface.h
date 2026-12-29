#pragma once
#ifndef ATN_PBONEINTERFACE_H
#define ATN_PBONEINTERFACE_H

#include "atn/Csv.h"
#include "atn/MindowsFolder.h"
#include "atn/Vector3.h"

namespace atn {

class Model;

// Interface of the physically moved bones of a Model. It has RTTI but no vtable of its own in the game. The name
// SetMindows is in the RSO; the other names are descriptive.
class PBoneInterface {
public:
    virtual ~PBoneInterface() {}
    virtual void ResetLength() = 0;                    // slot 1
    virtual void Update() = 0;                         // slot 2
    virtual void ResetDirection() = 0;                 // slot 3
    virtual void DebugDraw() = 0;                      // slot 4
    virtual int Load(Model* model, CsvTab& csv) = 0;   // slot 5
    virtual void SetEnabled(int enabled) = 0;          // slot 6
    virtual int IsEnabled() = 0;                       // slot 7
    virtual void SetForce(Vector3& force) = 0;   // slot 8
    virtual void SetMindows(MindowsFolder* folder) = 0;  // slot 9
    virtual const char* GetName() = 0;                 // slot 10
    virtual void UpdateForce() = 0;                    // slot 11
};

}  // namespace atn

#endif  // ATN_PBONEINTERFACE_H
