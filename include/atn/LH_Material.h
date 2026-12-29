#ifndef ATN_LH_MATERIAL_H
#define ATN_LH_MATERIAL_H

#include "atn/LoadHandle.h"
#include "std/vector.h"

namespace atn {

class Material;

class LH_Material : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    // Members of LoadMaterial. The names are descriptive.
    const std::vector<Material*>& GetMaterials() const;  // 0x80474860, name descriptive
    // 0x8047486C, name descriptive: their number, 0 if there is no file
    int GetMaterialNum() const;
};

} // namespace atn

#endif // ATN_LH_MATERIAL_H
