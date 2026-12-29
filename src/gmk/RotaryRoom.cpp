#include "gmk/RotaryRoom.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "GimmickManager.h"
#include "MapPartsGimmickLoc.h"
#include "MapPartsLocatorSet.h"
#include "MapPartsModel.h"
#include "MemoryTag.h"
#include "atn/MathConstant.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"

namespace gmk {

// The boxes of the areas that are not in use are moved by this.
static const atn::Vector3 sAreaOffset(5000.0f, 5000.0f, 5000.0f);

// The state after a turn. Second index: number of the turn (1000 to 1003).
static const int sNextStates[RotaryRoom::STATE_NUM][4] = {
    {21, 5, 11, 9},   {6, 18, 10, 12},  {19, 15, 9, 11},  {16, 24, 12, 10}, {24, 9, 15, 13},  {10, 19, 14, 16},
    {20, 3, 13, 15},  {4, 23, 16, 14},  {23, 13, 3, 1},   {14, 20, 2, 4},   {17, 7, 1, 3},    {8, 22, 4, 2},
    {22, 1, 7, 5},    {2, 17, 6, 8},    {18, 11, 5, 7},   {12, 21, 8, 6},   {1, 8, 21, 23},   {5, 12, 24, 22},
    {9, 16, 23, 21},  {13, 4, 22, 24},  {11, 6, 17, 19},  {7, 2, 20, 18},   {3, 14, 19, 17},  {15, 10, 18, 20},
};

#define ANGLE_90 ((float)M_PI / 2.0f)
#define ANGLE_180 ((float)M_PI)

static const atn::Vector3 sRotations[RotaryRoom::STATE_NUM] = {
    atn::Vector3(0.0f, 0.0f, 0.0f),
    atn::Vector3(0.0f, ANGLE_90, 0.0f),
    atn::Vector3(0.0f, ANGLE_180, 0.0f),
    atn::Vector3(0.0f, -ANGLE_90, 0.0f),
    atn::Vector3(0.0f, 0.0f, ANGLE_90),
    atn::Vector3(ANGLE_90, ANGLE_90, 0.0f),
    atn::Vector3(0.0f, ANGLE_180, -ANGLE_90),
    atn::Vector3(ANGLE_90, -ANGLE_90, 0.0f),
    atn::Vector3(0.0f, 0.0f, ANGLE_180),
    atn::Vector3(-ANGLE_180, ANGLE_90, 0.0f),
    atn::Vector3(-ANGLE_180, 0.0f, 0.0f),
    atn::Vector3(-ANGLE_180, -ANGLE_90, 0.0f),
    atn::Vector3(0.0f, 0.0f, -ANGLE_90),
    atn::Vector3(-ANGLE_90, ANGLE_90, 0.0f),
    atn::Vector3(0.0f, ANGLE_180, ANGLE_90),
    atn::Vector3(ANGLE_90, -ANGLE_90, 0.0f),
    atn::Vector3(-ANGLE_90, 0.0f, 0.0f),
    atn::Vector3(0.0f, ANGLE_90, ANGLE_90),
    atn::Vector3(ANGLE_90, ANGLE_180, 0.0f),
    atn::Vector3(0.0f, -ANGLE_90, -ANGLE_90),
    atn::Vector3(ANGLE_90, 0.0f, 0.0f),
    atn::Vector3(0.0f, ANGLE_90, -ANGLE_90),
    atn::Vector3(-ANGLE_90, ANGLE_180, 0.0f),
    atn::Vector3(0.0f, -ANGLE_90, ANGLE_90),
};

inline RotaryRoom::RotaryRoom(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mMap(0),
      mStateRotation(0.0f, 0.0f, 0.0f),
      mTurnRotation(0.0f, 0.0f, 0.0f),
      mRotOffsetFrame(180),
      mFrame(0) {
    mState = 0;
}

RotaryRoom* RotaryRoom::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) RotaryRoom(parent, id, no);
    }
    return 0;
}

RotaryRoom::~RotaryRoom() {
    for (unsigned int i = 0; i < STATE_NUM + 1; i++) {
        if (mRooms[i].mTree != 0) {
            delete mRooms[i].mTree;
        }
    }
}

inline void RotaryRoom::UpdateColli() {
    for (int i = 0; i < STATE_NUM + 1; i++) {
        Room& room = mRooms[i];
        if (room.mTree != 0) {
            if (i == mState) {
                if ((room.mTree->GetFlags() & atn::ColliBase::FLAG_ACTIVE) != atn::ColliBase::FLAG_ACTIVE) {
                    room.mTree->SetFlags(atn::ColliBase::FLAG_ACTIVE);
                }
            } else {
                if ((room.mTree->GetFlags() & atn::ColliBase::FLAG_ACTIVE) == atn::ColliBase::FLAG_ACTIVE) {
                    room.mTree->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                }
            }
        }
    }
}

bool RotaryRoom::Query() {
    if (CheckCommonState() == 0) {
        mState = 1;
        if (mMap != 0) {
            int unitNum = 0;

            for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
                switch (part->GetType()) {
                case MapPartsBase::TYPE_MODEL:
                    unitNum++;
                    break;
                case MapPartsBase::TYPE_LOCATOR_SET:
                    unitNum += static_cast<MapPartsLocatorSet*>(part)->GetBuildingNum();
                    break;
                case MapPartsBase::TYPE_GIMMICK_LOC:
                    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                         gimmick = gimmick->GetNext()) {
                        if (gimmick->GetParent() == part) {
                            unitNum++;
                        }
                    }
                    break;
                }
            }
            mUnits.Create(unitNum, MEMORY_TAG_0, "");
            ListUnits();
            for (unsigned int i = 0; i < mUnits.size(); i++) {
                Unit& unit = mUnits[i];
                atn::Vector3 position = unit.mMatrix.GetTranslation();
                unit.mMatrix.SetTranslation(position + mPosition);
                switch (unit.mType) {
                case MapPartsBase::TYPE_MODEL:
                    unit.mModel->SetMatrix(unit.mMatrix);
                    break;
                case MapPartsBase::TYPE_LOCATOR_SET:
                    unit.mBuilding->mInstance.SetMatrix(unit.mMatrix);
                    break;
                case MapPartsBase::TYPE_GIMMICK_LOC:
                    unit.mGimmick->SetPosition(unit.mGimmick->GetPosition() + mPosition);
                    unit.mGimmick->SetRotation(unit.mGimmick->GetRotation() + mRotation);
                    break;
                }
            }
            for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
                if (part->GetType() == MapPartsBase::TYPE_AREA) {
                    MapPartsArea* areas = static_cast<MapPartsArea*>(part);
                    for (unsigned int i = 0; i < areas->mAreas.size(); i++) {
                        MapArea* area = areas->mAreas[i];
                        for (unsigned int j = 0; j < area->mBoxes.size(); j++) {
                            atn::AABB& areaBox = area->mBoxes[j];
                            areaBox.mMin += mPosition;
                            areaBox.mMax += mPosition;
                        }
                    }
                }
            }
            for (unsigned int i = 0; i < STATE_NUM + 1; i++) {
                Room& room = mRooms[i];
                if (room.mNameCrc != 0) {
                    for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
                        if (part->GetType() == MapPartsBase::TYPE_AREA) {
                            MapPartsArea* areas = static_cast<MapPartsArea*>(part);
                            for (unsigned int j = 0; j < areas->mAreas.size(); j++) {
                                MapArea* area = areas->mAreas[j];
                                if (area->mNameCrc == room.mNameCrc) {
                                    room.mArea = areas;
                                    break;
                                }
                            }
                            if (room.mArea != 0) {
                                break;
                            }
                        }
                    }
                }
            }
            atn::AABB box;
            box.mMin = atn::Vector3(1e16f, 1e16f, 1e16f);
            box.mMax = atn::Vector3(-1e16f, -1e16f, -1e16f);
            for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
                box = box.GetUnion(part->MakeBox(0));
            }
            mMap->SetBox(box);
            UpdateColli();
            SelectRoomArea();
        }
        return true;
    }
    return false;
}

void RotaryRoom::Start() {
    ScriptParam param(mLocData + 1);
    ScriptTrigger(&param);
}

void RotaryRoom::Execute() {
    TurnUnits(0.5f * (1.0f - cosf((float)M_PI * ((float)mFrame / (float)mRotOffsetFrame))));
    UpdateColli();
    SelectRoomArea();
    if (mFrame < mRotOffsetFrame) {
        mFrame++;
        if (mFrame >= mRotOffsetFrame) {
            mFrame = mRotOffsetFrame;
            SetMapEffects(1);
        }
    }
}

void RotaryRoom::ListUnits() {
    int unitNo = 0;
    for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
        switch (part->GetType()) {
        case MapPartsBase::TYPE_MODEL: {
            Unit& unit = mUnits[unitNo];
            unit.mType = part->GetType();
            atn::Model* model = &static_cast<MapPartsModel*>(part)->GetModel();
            unit.mModel = model;
            unit.mMatrix = model->GetMatrix();
            unitNo++;
            break;
        }
        case MapPartsBase::TYPE_LOCATOR_SET: {
            MapPartsLocatorSet* set = static_cast<MapPartsLocatorSet*>(part);
            for (int i = 0; i < set->GetBuildingNum(); i++) {
                MapLocatorInstance* building = set->GetBuilding(i);
                Unit& unit = mUnits[unitNo];
                unit.mType = part->GetType();
                unit.mBuilding = building;
                unit.mMatrix = building->mInstance.mMtx;
                unitNo++;
            }
            break;
        }
        case MapPartsBase::TYPE_GIMMICK_LOC:
            for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                 gimmick = gimmick->GetNext()) {
                if (gimmick->GetParent() == part) {
                    Unit& unit = mUnits[unitNo];
                    unit.mType = part->GetType();
                    unit.mGimmick = gimmick;
                    unit.mPosition = gimmick->GetPosition();
                    unit.mRotation = gimmick->mRotOffset;
                    unit.mMatrix = atn::EulerMatrix(gimmick->mRotation);
                    unit.mMatrix.Rotate(unit.mRotation);
                    unit.mMatrix.SetTranslation(gimmick->GetPosition());
                    unitNo++;
                }
            }
            break;
        }
    }
}

void RotaryRoom::TurnUnits(float rate) {
    for (unsigned int i = 0; i < mUnits.size(); i++) {
        Unit& unit = mUnits[i];
        atn::Matrix3x4 matrix = unit.mMatrix;
        matrix.SetTranslation(matrix.GetTranslation() - mPosition);
        matrix.PreMultiply(atn::EulerMatrix(mTurnRotation * rate));
        matrix.SetTranslation(matrix.GetTranslation() + mPosition);
        switch (unit.mType) {
        case MapPartsBase::TYPE_MODEL:
            unit.mModel->SetMatrix(matrix);
            unit.mModel->CalcMatrixStack(0);
            break;
        case MapPartsBase::TYPE_LOCATOR_SET:
            unit.mBuilding->mInstance.SetMatrix(matrix);
            break;
        case MapPartsBase::TYPE_GIMMICK_LOC:
            unit.mGimmick->SetPosition(matrix.GetTranslation());
            unit.mGimmick->mRotOffset = unit.mRotation + mTurnRotation * rate;
            break;
        }
    }
}

void RotaryRoom::SelectRoomArea() {
    for (int i = 0; i < STATE_NUM + 1; i++) {
        Room& room = mRooms[i];
        if (room.mArea != 0) {
            if (i == mState) {
                mMap->ChangeArea(room.mArea);
                if (room.mIsMoved) {
                    std::vector<MapArea*>& areas = room.mArea->mAreas;
                    for (unsigned int j = 0; j < areas.size(); j++) {
                        MapArea* area = areas[j];
                        for (unsigned int k = 0; k < area->mBoxes.size(); k++) {
                            atn::AABB& box = area->mBoxes[k];
                            box.mMin -= sAreaOffset;
                            box.mMax -= sAreaOffset;
                        }
                    }
                    room.mIsMoved = false;
                    for (int j = 0; j < STATE_NUM + 1; j++) {
                        if (mRooms[j].mArea == room.mArea && mRooms[j].mIsMoved) {
                            mRooms[j].mIsMoved = false;
                        }
                    }
                }
            } else if (mMap->GetCurrentArea() != room.mArea && !room.mIsMoved) {
                std::vector<MapArea*>& areas = room.mArea->mAreas;
                for (unsigned int j = 0; j < areas.size(); j++) {
                    MapArea* area = areas[j];
                    for (unsigned int k = 0; k < area->mBoxes.size(); k++) {
                        atn::AABB& box = area->mBoxes[k];
                        box.mMin += sAreaOffset;
                        box.mMax += sAreaOffset;
                    }
                }
                room.mIsMoved = true;
                for (int j = 0; j < STATE_NUM + 1; j++) {
                    if (mRooms[j].mArea == room.mArea && !mRooms[j].mIsMoved) {
                        mRooms[j].mIsMoved = true;
                    }
                }
            }
        }
    }
}

void RotaryRoom::SetMapEffects(int start) {
    if (start) {
        for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
            if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
                static_cast<MapPartsGimmickLoc*>(part)->MoveEffects(atn::constant::VEC3_ZERO, mTurnRotation);
                static_cast<MapPartsGimmickLoc*>(part)->Start();
            }
        }
    } else {
        for (MapPartsBase* part = mMap->mParts; part != 0; part = part->GetNext()) {
            if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
                static_cast<MapPartsGimmickLoc*>(part)->Stop();
            }
        }
    }
}

void RotaryRoom::Draw() {}

bool RotaryRoom::IsLoadingResource() {
    if (mMap != 0 && !mMap->IsQueriedTask()) {
        return true;
    }
    for (unsigned int i = 0; i < STATE_NUM + 1; i++) {
        const Room& room = mRooms[i];
        if (room.mTree != 0 && room.mTree->IsLoading()) {
            return true;
        }
    }
    return false;
}

void RotaryRoom::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MAP") == 0 && GetParent() != 0) {
            mMap = MapTask::SetTask(GetParent(), csv.GetNextCell());
            if (mMap != 0) {
                mMap->mIsRenderLocked = 1;
            }
        } else if (strcmp(token, "STATE") == 0 && GetParent() != 0) {
            Room& room = mRooms[atoi(csv.GetNextCell())];
            room.mTree = new (MEMORY_TAG_12, "", "", 0) atn::ColliTree;
            room.mTree->LoadRequest(csv.GetNextCell());
            room.mNameCrc = atn::crc32(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

int RotaryRoom::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    if (mFrame < mRotOffsetFrame) {
        TurnUnits(1.0f);
    }
    if (1 <= param->mState && param->mState <= STATE_NUM) {
        ListUnits();
        SetMapEffects(0);
        mState = param->mState;
        mTurnRotation = sRotations[mState - 1] - mStateRotation;
        mStateRotation = sRotations[mState - 1];
        mFrame = mRotOffsetFrame;
        SetMapEffects(1);
    } else if (1000 <= param->mState && param->mState <= 1003) {
        ListUnits();
        mState = sNextStates[mState - 1][param->mState - 1000];
        switch (param->mState) {
        case COMMAND_TURN_X_90:
            mTurnRotation = atn::Vector3(ANGLE_90, 0.0f, 0.0f);
            break;
        case COMMAND_TURN_Z_90:
            mTurnRotation = atn::Vector3(0.0f, 0.0f, ANGLE_90);
            break;
        case COMMAND_TURN_X_180:
            mTurnRotation = atn::Vector3(ANGLE_180, 0.0f, 0.0f);
            break;
        case COMMAND_TURN_Z_180:
            mTurnRotation = atn::Vector3(0.0f, 0.0f, ANGLE_180);
            break;
        }
        mStateRotation = sRotations[mState - 1];
        mFrame = 0;
        SetMapEffects(0);
    }
    return mState;
}

void RotaryRoom::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

void RotaryRoom::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* child = mFolder.CreateFolder(folder, name);
    child->AddInt("state", &mState, 0, 99, 1, 0, 0);
    child->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddVector3Radian("rot", &mRotation, -M_PI, M_PI, M_PI / 60.0f, 0, 0);
    child->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddBool("isShow", &mVisible, 0, 0);
    child->AddInt("locData", &mLocData, 0, 99, 1, 0, 0);
    child->AddInt("rotOffsetFrame_", &mRotOffsetFrame, 0, 9999, 1, 0, 0);
    mMotionCommand.SetMindows(child);
}

}  // namespace gmk
