#include "gmk/PassBoard.h"
#include "GameTask.h"
#include "MapPartsBase.h"
#include "MapPartsLocatorSet.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/Color.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelInstance.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include <math.h>
#include <string.h>

namespace gmk {

namespace {

// The locators of one board. The name is descriptive.
struct BladeNames {
    int mCount;
    char mNames[5][64];
};

static const BladeNames sBladeNames[4] = {
    {2, {"dg040_blade01_0004", "dg040_blade01_0011"}},
    {3, {"dg040_blade01_0002", "dg040_blade01_0008", "dg040_blade01_0013"}},
    {4, {"dg040_blade01_0003", "dg040_blade01_0005", "dg040_blade01_0006", "dg040_blade01_0012"}},
    {2, {"dg040_blade01_0007", "dg040_blade01_0014"}},
};

static const char* const sPassBoardSe = "SE_DG040_008";  // 0x808867C0, name descriptive: sound of the board

}  // namespace

PassBoard* PassBoard::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) PassBoard(parent, id, no);
    }
    return 0;
}

PassBoard::PassBoard(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no), mModel(8, 32), mDistanceIndex(0), mUnk920(0.0f) {
    mState = 0;
}

PassBoard::~PassBoard() {}

bool PassBoard::Query() {
    if (CheckCommonState() == 0) {
        if (GameTask::instance_ != 0) {
            const BladeNames& entry = sBladeNames[mNo - 1];
            MapTask* map = GameTask::instance_->GetCurrentMap();
            if (map != 0) {
                for (MapPartsBase* part = map->mParts; part != 0; part = part->GetNext()) {
                    if (part->GetType() == MapPartsBase::TYPE_LOCATOR_SET) {
                        MapPartsLocatorSet* locatorSet = static_cast<MapPartsLocatorSet*>(part);
                        for (int i = 0; i < entry.mCount; i++) {
                            for (int j = 0; j < locatorSet->GetBuildingNum(); j++) {
                                MapLocatorInstance* building = locatorSet->GetBuilding(j);
                                if (building->GetNameCrc() == atn::crc32(entry.mNames[i])) {
                                    mBlades[i].mUnk00 = mBlades[i].mUnk04 = &building->mInstance;
                                }
                            }
                        }
                    }
                }
            }
        }
        mColli.SetOwner(this);
        return true;
    }
    return false;
}

void PassBoard::Start() {
    ClearCommands();

    ScriptParam param(1);
    ScriptTrigger(&param);
}

inline void PassBoard::UpdateColli() {
    atn::Vector3 colliPos(-60.0f, 0.0f, 0.0f);
    colliPos.Transform(atn::EulerMatrix(mRotation));
    mColli.SetBox(colliPos, mRotation, mColliBoxHalfSize);
}

inline void PassBoard::PlaySE(const atn::Vector3& position) {
    atn::SE::Play(sPassBoardSe, position, 1.0f, 0, -1);
}

void PassBoard::Execute() {
    if (mState == 0) {
        Start();
    }

    float minY = 1e16f;
    for (int i = 0; i < 5; i++) {
        if (mBlades[i].mUnk04 != 0 && mBlades[i].mUnk00 != 0) {
            atn::Vector3 pos = atn::GetTranslation(mBlades[i].mUnk00->mMtx);
            pos.Transform(mBlades[i].mUnk04->mMtx);
            if (fabsf(pos.y) < fabsf(minY)) {
                minY = pos.y;
            }
        }
    }

    int prevIndex = mDistanceIndex;
    mDistanceIndex = 4;
    for (int i = 0; i < 4; i++) {
        if (minY < mDistance[i]) {
            mDistanceIndex = i;
            if (prevIndex != i && i == 2) {
                atn::Vector3 sePos(-60.0f, 0.0f, 0.0f);
                sePos.Transform(atn::EulerMatrix(mRotation));
                PlaySE(sePos);
            }
            break;
        }
    }

    float alpha = 0.0f;
    if (mDistanceIndex == 1) {
        float den = mDistance[1] - mDistance[0];
        float num = minY - mDistance[0];
        alpha = num / den;
    } else if (mDistanceIndex == 2) {
        alpha = 1.0f;
    } else if (mDistanceIndex == 3) {
        float num = mDistance[3] - minY;
        float den = mDistance[3] - mDistance[2];
        alpha = num / den;
    }
    alpha = MIN(MAX(alpha, 0.0f), 1.0f);

    for (int i = 0; i < 2; i++) {
        atn::Material* mat = mModel.FindMaterial(mMaterialName[i]);
        if (mat != 0) {
            atn::Color color(mat->GetMatColor());
            color.a = alpha;
            mat->SetMatColor(color);
            mat->SetPixelMode(atn::Material::MODE_SEMI);
        }
    }

    mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
    if (mDistanceIndex == 2) {
        UpdateColli();
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mColli.SetAttributeFlags(atn::ColliAttribute::FLAG_EXPLOSION_C);
    } else {
        mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }

    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
}

void PassBoard::Draw() {
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
}

bool PassBoard::IsLoadingResource() {
    return mModel.IsLoading() != 0;
}

void PassBoard::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(token, "COLLI_BOX") == 0) {
            mColliBoxOffsetX = atn::atof(csv.GetNextCell());
            mColliBoxOffsetY = atn::atof(csv.GetNextCell());
            mColliBoxOffsetZ = atn::atof(csv.GetNextCell());
            mColliBoxRotationX = atn::atof(csv.GetNextCell());
            mColliBoxRotationY = atn::atof(csv.GetNextCell());
            mColliBoxRotationZ = atn::atof(csv.GetNextCell());
            mColliBoxHalfSize.x = atn::atof(csv.GetNextCell());
            mColliBoxHalfSize.y = atn::atof(csv.GetNextCell());
            mColliBoxHalfSize.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(token, "MATERIAL_NAME") == 0) {
            for (int i = 0; i < 2; i++) {
                strcpy(mMaterialName[i], csv.GetNextCell());
            }
        } else if (strcmp(token, "DISTANCE") == 0) {
            for (int i = 0; i < 5; i++) {
                mDistance[i] = atn::atof(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

int PassBoard::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState < 0 || mState > 1) {
        mState = 0;
    }
    return mState;
}

void PassBoard::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

bool PassBoard::IsActive() {
    return mState == 1;
}

void PassBoard::SetMindows(atn::MindowsFolder* folder) {}

atn::Model* PassBoard::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
