#pragma once
#ifndef ATN_MODELMATERIALSET_H
#define ATN_MODELMATERIALSET_H

#include "atn/Material.h"
#include "atn/SimpleArray.h"

namespace atn {

// Materials of a model, sizeof 0x30 (inline destructor in ModelBase::ReleaseFiles). The class name is in
// LastWorld_tools.rso, whose debug symbols have it at the place of ModelBase::mMaterialSet.
class ModelMaterialSet {
public:
    ModelMaterialSet() {}
    ~ModelMaterialSet();  // 0x800899DC

    void ReleaseTextures();   // 0x80089AD4, name descriptive: frees the textures
    int HasValidTexture() const;  // 0x80089B5C, name descriptive: is a texture still loading

    // Both inlined in ModelBase::IsLoading, the functions themselves were removed by the linker.
    // They stand in Model.cpp:
    // 0x804ABF84 would otherwise not be the first to mention SimpleArray<Material*>::operator[].
    // The names are descriptive.
    int IsTextureLoading() const;
    void InitMaterials();

    SimpleArray<Material*> mMaterials;      // +0x00
    SimpleArray<int> mLodMaterialNo[4];     // +0x08: per LOD, material number -> index in mMaterials (0x8008C62C)
    SimpleArray<int> mProjectedTextureNos;  // +0x28: one GetTextureNo(material, 0xB) result per material
};

}  // namespace atn

#endif  // ATN_MODELMATERIALSET_H
