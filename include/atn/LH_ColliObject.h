#ifndef ATN_LH_COLLIOBJECT_H
#define ATN_LH_COLLIOBJECT_H

#include "atn/LoadHandle.h"
#include "atn/LoadCore.h"

struct HC_COLLI_OBJECT;

namespace atn {

class Sphere;

class LH_ColliObject : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    HC_COLLI_OBJECT* GetObjectData() const;  // 0x80472A34, name descriptive
    Sphere* GetBound() const;  // 0x80472C90, name descriptive: the bounding sphere
};

} // namespace atn

#endif // ATN_LH_COLLIOBJECT_H
