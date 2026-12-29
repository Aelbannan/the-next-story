#ifndef ATN_LOADCOLLIOBJECT_H
#define ATN_LOADCOLLIOBJECT_H

#include "atn/LoadCore.h"
#include "atn/Sphere.h"

struct HC_COLLI_OBJECT;

namespace atn {

struct ColliNode;
class Matrix3x4;

class LoadColliObject : public LoadCore {
public:
    explicit LoadColliObject(const char* name);  // only inlined, in Loader::Request
    virtual ~LoadColliObject();
    virtual void Setup();

private:
    // 0x80472424, name descriptive: extends the bounding sphere by the nodes and their children
    void ExtendBound(const ColliNode* node, const Matrix3x4& matrix, const Vector3& scale);

public:

    HC_COLLI_OBJECT* mObjectData;  // +0x5C
    Sphere mBound;                 // +0x60: calculated by LoadColliObject::ExtendBound
};

} // namespace atn

#endif // ATN_LOADCOLLIOBJECT_H
