#include "atn/LH_Material.h"

#include "atn/LoadMaterial.h"
#include "atn/Loader.h"
#include "atn/Material.h"

namespace atn {

LoadMaterial::~LoadMaterial() {
    for (std::vector<Material*>::iterator material = mMaterials.begin(); material != mMaterials.end(); ++material) {
        delete *material;
    }
}

void LoadMaterial::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        const char* buffer = GetBuffer();
        const char* text = buffer;
        int size = GetSize();
        while (text != 0 && text - buffer < (int)GetSize()) {
            Material* material = new (MEMORY_TAG_6, "", "", 0) Material(0);
            text = material->ReadText(GetName(), text, size);
            mMaterials.push_back(material);
            size = GetSize() - (text - buffer);
        }
        Clear();
        SetState(LoadHandle::STATE_READY);
    }
}

void LH_Material::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadMaterial>(name, 1);
}

const std::vector<Material*>& LH_Material::GetMaterials() const {
    return ((LoadMaterial*)mCore)->mMaterials;
}

int LH_Material::GetMaterialNum() const {
    return mCore != 0 ? ((LoadMaterial*)mCore)->mMaterials.size() : 0;
}

} // namespace atn
