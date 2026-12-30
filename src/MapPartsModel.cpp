#include "MapPartsModel.h"
#include "Config.h"
#include "MemoryTag.h"
#include "atn/AABBTree.h"
#include "atn/Crc.h"
#include "atn/File.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include <string.h>

MapPartsModel* MapPartsModel::SetTask(atn::Task* parent, int type, atn::CsvTab& csv) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapPartsModel(parent, type, csv);
    }
    return 0;
}

MapPartsModel::MapPartsModel(atn::Task* parent, int type, atn::CsvTab& csv)
    : MapPartsBase(parent, type), mModel(9, 0x20), mHideBirdView(0), mCenterCamera(0), mHasBox(0), mVisible(1) {
    mModel.LoadRequest(csv.GetNextCell(), 0);
    ParseOption(csv);
}

void MapPartsModel::ParseOption(atn::CsvTab& csv) {
    atn::Vector3 position(0.0f, 0.0f, 0.0f);
    atn::Vector3 rotation(0.0f, 0.0f, 0.0f);
    atn::Vector3 scale(1.0f, 1.0f, 1.0f);

    const char* option = csv.GetNextCell();
    do {
        if (strcmp(option, "") == 0) {
        } else if (strcmp(option, "INVERT") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_INVERTED);
        } else if (strcmp(option, "OCCLUSION") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_OCCLUDER);
        } else if (strcmp(option, "NO_SHADOW") == 0) {
            mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
        } else if (strcmp(option, "SHADOW_RECEIVER") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
        } else if (strcmp(option, "NO_CLOUD_MAP") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_NO_CLOUD_MAP);
        } else if (strcmp(option, "CLOUD_MAP") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_CLOUD_MAP);
        } else if (strcmp(option, "HIDE_BIRDVIEW") == 0) {
            mHideBirdView = 1;
            mHideY = 1e16f;
        } else if (strcmp(option, "HIDE_BIRDVIEW_Y") == 0) {
            mHideBirdView = 1;
            mHideY = atn::atof(csv.GetNextCell());
        } else if (strcmp(option, "CENTER_CAMERA") == 0) {
            mCenterCamera = 1;
            mModel.mPriority = -1000.0f;
        } else if (strcmp(option, "REFLECT") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
        } else if (strcmp(option, "REFRACT") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_REFRACT);
        } else if (strcmp(option, "FORCE_REFLECT") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT | atn::ModelBase::ATTRIBUTE_FORCE_REFLECT);
        } else if (strcmp(option, "FORCE_REFRACT") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_REFRACT | atn::ModelBase::ATTRIBUTE_FORCE_REFLECT);
        } else if (strcmp(option, "PROJECTED_SHADOW") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_PROJ);
        } else if (strcmp(option, "OFF_RENDER_3D_OBJECT") == 0) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_OFF_RENDER_3D_OBJECT);
        } else if (strcmp(option, "POSITION") == 0) {
            position.x = atn::atof(csv.GetNextCell());
            position.y = atn::atof(csv.GetNextCell());
            position.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(option, "ROTATION") == 0) {
            rotation.x = atn::atof(csv.GetNextCell());
            rotation.y = atn::atof(csv.GetNextCell());
            rotation.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(option, "SCALE") == 0) {
            scale.x = atn::atof(csv.GetNextCell());
            scale.y = atn::atof(csv.GetNextCell());
            scale.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(option, "PRIORITY") == 0) {
            mModel.mPriority = atn::atof(csv.GetNextCell());
        } else if (strcmp(option, "BOX") == 0) {
            atn::AABB box;
            box.mMin.x = atn::atof(csv.GetNextCell());
            box.mMin.y = atn::atof(csv.GetNextCell());
            box.mMin.z = atn::atof(csv.GetNextCell());
            box.mMax.x = atn::atof(csv.GetNextCell());
            box.mMax.y = atn::atof(csv.GetNextCell());
            box.mMax.z = atn::atof(csv.GetNextCell());
            mHasBox = 1;
            mBox = box;
        } else {
            break;
        }
    } while ((option = csv.GetNextCell()) != 0 && strcmp("", option) != 0);

    if (mHideBirdView == 0) {
        if (strstr(mModel.GetName(), "_hide.") != 0) {
            mHideBirdView = 1;
            mHideY = 1e16f;
        }
    }

    atn::Matrix3x4 mtx = atn::TransMatrix(position);
    mtx.Rotate(rotation);
    mtx.Scale(scale);
    mModel.SetMatrix(mtx);
    mModel.CalcMatrixStack(0);
}

MapPartsModel::~MapPartsModel() {}

bool MapPartsModel::Query() {
    if (mModel.IsLoading() == 0) {
        mModel.CalcMatrixStack(0);
        return true;
    }
    return false;
}

void MapPartsModel::Execute() {}

void MapPartsModel::Draw() {
    const atn::RenderManager* render = atn::RenderManager::instance_;
    if (mHasBox != 0 && !mBox.IsCenterInside(atn::Sphere(render->GetCamera().GetTarget(), 1.0f)) &&
        !(render->IsSplit() && mBox.IsCenterInside(atn::Sphere(render->GetOtherCamera().GetTarget(), 1.0f)))) {
        return;
    }

    if (mCenterCamera != 0) {
        atn::Matrix3x4 mtx = mModel.GetMatrix();
        const atn::Vector3& pos = atn::RenderManager::instance_->GetCamera().GetTarget();
        mtx.m[0][3] = pos.x;
        mtx.m[1][3] = pos.y;
        mtx.m[2][3] = pos.z;
        mModel.SetMatrix(mtx);
        mModel.CalcMatrixStack(0);
    }

    if (Config::instance_->mDrawMap != 0 && mVisible != 0) {
        mModel.DrawRegister();
    }
}

atn::AABB MapPartsModel::MakeBox(atn::AABBTree* tree) {
    atn::AABB box;
    atn::ModelChunk* chunk = mModel.GetChunk();
    if (chunk != 0) {
        box.mMin = chunk->GetMin();
        box.mMax = chunk->GetMax();
        if (tree != 0) {
            atn::AABBTree::Handle handle = tree->AddBox(box);
            mModel.SetTreeHandle(handle);
        }
    } else {
        return MapPartsBase::MakeBox(tree);
    }
    return box;
}

void MapPartsModel::SetVisibleByName(unsigned int nameCrc, int visible) {
    std::string leaf = atn::FileGetLeaf(mModel.GetName());
    if (nameCrc == atn::crc32(leaf.c_str()) || nameCrc == atn::crc32("<all>")) {
        mVisible = visible;
    }
}

bool MapPartsModel::IsHideBirdView(const atn::Vector3& pos) {
    return mHideBirdView != 0 && mHideY > 10.0f + pos.y;
}
