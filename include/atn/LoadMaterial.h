#ifndef ATN_LOADMATERIAL_H
#define ATN_LOADMATERIAL_H

#include "atn/LoadCore.h"
#include "std/vector.h"

namespace atn {

class Material;

class LoadMaterial : public LoadCore {
public:
    explicit LoadMaterial(const char* name) : LoadCore(name) {}
    virtual ~LoadMaterial();
    virtual void Setup();

    std::vector<Material*> mMaterials;  // +0x5C, owned
};

} // namespace atn

#endif // ATN_LOADMATERIAL_H
