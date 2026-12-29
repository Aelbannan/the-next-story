#include "gmk/MapLift.h"

#include <stdlib.h>
#include <string.h>

#include "GameTask.h"
#include "GimmickManager.h"
#include "MapPartsBase.h"
#include "MapPartsGimmickLoc.h"
#include "MapPartsLocatorSet.h"
#include "MapPartsModel.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include "gs/GimmickPoint.h"

namespace gmk {

MapLift* MapLift::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapLift(parent, point);
    }
    return 0;
}

MapLift::MapLift(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo),
      mPoint(point),
      mPrevState(0),
      mInitState(-1),
      mCurrentOffset(0.0f, 0.0f, 0.0f),
      mPrevOffset(0.0f, 0.0f, 0.0f) {
    mState = 0;
    memset(mUnk158, 0, sizeof(mUnk158));
    memset(mMotionIds, 0, sizeof(mMotionIds));
    memset(mUnk190, 0, sizeof(mUnk190));
    memset(mMotionSpeeds, 0, sizeof(mMotionSpeeds));
    memset(mMotionLoops, 0, sizeof(mMotionLoops));
    memset(mUnk1E4, 0, sizeof(mUnk1E4));
    memset(mLastFrame, 0, sizeof(mLastFrame));
    memset(mMotionNode, 0, sizeof(mMotionNode));
    mLocators.clear();
}

MapLift::~MapLift() {}

inline bool MapLift::IsTargetLocator(const char* name) const {
    for (unsigned int i = 0; i < mLocators.size(); i++) {
        if (strstr(name, mLocators[i].c_str()) != 0) {
            return true;
        }
    }
    return false;
}

bool MapLift::Query() {
    MapTask* map = 0;
    if (GameTask::instance_ != 0) {
        map = GameTask::instance_->GetCurrentMap();
    }
    if (CheckCommonState() == 0 && map != 0 && map->IsQueriedTask()) {
        int unitNum = 0;
        for (MapPartsBase* part = map->mParts; part != 0; part = part->GetNext()) {
            switch (part->GetType()) {
            case MapPartsBase::TYPE_MODEL:
                if (IsTargetLocator(static_cast<MapPartsModel*>(part)->GetModel().GetName())) {
                    unitNum++;
                }
                break;
            case MapPartsBase::TYPE_LOCATOR_SET:
                if (IsTargetLocator(static_cast<MapPartsLocatorSet*>(part)->GetName())) {
                    unitNum += static_cast<MapPartsLocatorSet*>(part)->GetBuildingNum();
                }
                break;
            case MapPartsBase::TYPE_GIMMICK_LOC:
                if (IsTargetLocator(static_cast<MapPartsGimmickLoc*>(part)->GetFile().GetName())) {
                    unitNum++;
                    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                         gimmick = gimmick->GetNext()) {
                        if (gimmick->GetParent() == part) {
                            unitNum++;
                        }
                    }
                }
                break;
            }
        }
        mUnits.Create(unitNum);

        unitNum = 0;
        for (MapPartsBase* part = map->mParts; part != 0; part = part->GetNext()) {
            switch (part->GetType()) {
            case MapPartsBase::TYPE_MODEL: {
                MapPartsModel* modelPart = static_cast<MapPartsModel*>(part);
                if (IsTargetLocator(modelPart->GetModel().GetName())) {
                    atn::Model* model = &modelPart->GetModel();
                    Unit& unit = mUnits[unitNum];
                    unit.mType = Unit::TYPE_MODEL;
                    unit.mModel = model;
                    unit.mBasePos = model->GetMatrix().GetTranslation();
                    unitNum++;
                }
                break;
            }
            case MapPartsBase::TYPE_LOCATOR_SET: {
                MapPartsLocatorSet* set = static_cast<MapPartsLocatorSet*>(part);
                if (IsTargetLocator(set->GetName())) {
                    for (int i = 0; i < set->GetBuildingNum(); i++) {
                        MapLocatorInstance* building = set->GetBuilding(i);
                        Unit& unit = mUnits[unitNum];
                        unit.mType = Unit::TYPE_BUILDING;
                        unit.mBuilding = building;
                        unit.mBasePos = building->mInstance.mMtx.GetTranslation();
                        unitNum++;
                    }
                }
                break;
            }
            case MapPartsBase::TYPE_GIMMICK_LOC:
                if (IsTargetLocator(static_cast<MapPartsGimmickLoc*>(part)->GetFile().GetName())) {
                    Unit& locUnit = mUnits[unitNum];
                    locUnit.mType = Unit::TYPE_GIMMICK_LOC;
                    locUnit.mGimmickLoc = static_cast<MapPartsGimmickLoc*>(part);
                    locUnit.mBasePos = atn::constant::VEC3_ZERO;
                    unitNum++;
                    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                         gimmick = gimmick->GetNext()) {
                        if (gimmick->GetParent() == part) {
                            Unit& unit = mUnits[unitNum];
                            unit.mType = Unit::TYPE_GIMMICK;
                            unit.mGimmick = gimmick;
                            unit.mBasePos = gimmick->GetPosition();
                            unitNum++;
                        }
                    }
                }
                break;
            }
        }
        return true;
    }
    return false;
}

void MapLift::Start() {
    ScriptParam param;
    if (mLocData > 0) {
        param.mState = mLocData;
    } else {
        param.mState = mInitState >= 0 ? mInitState : mLocData;
    }
    ScriptTrigger(&param);
    ClearCommands();
}

inline int MapLift::GetMotionIndex(int state) const {
    switch (state) {
    case 2:
        return 0;
    case 4:
        return 1;
    case 6:
        return 2;
    case 7:
        return 3;
    case 8:
        return 4;
    case 10:
        return 5;
    case 11:
        return 6;
    default:
        return -1;
    }
}

void MapLift::Execute() {
    if (mState != mPrevState) {
        int motionIdx = GetMotionIndex(mState);
        if (0 <= motionIdx && motionIdx < MOTION_NUM && mMotionSpeeds[motionIdx] < 0.0f) {
            mFrame = mMotions[motionIdx].GetLastFrame();
        } else {
            mFrame = 0.0f;
        }
        mPrevState = mState;
    }
    if (mState == 0) {
        ScriptParam param(1);
        ScriptTrigger(&param);
    }
    int motionIdx = GetMotionIndex(mState);
    if (0 <= motionIdx && motionIdx < MOTION_NUM) {
        mFrame += mMotionSpeeds[motionIdx];
        if (mMotions[motionIdx].GetLastFrame() <= mFrame) {
            if (mMotionLoops[motionIdx] != 0) {
                mFrame -= mMotions[motionIdx].GetLastFrame();
            } else {
                mFrame = mMotions[motionIdx].GetLastFrame();
                ScriptParam param(mState + 1);
                ScriptTrigger(&param);
            }
        } else if (mFrame < 0.0f) {
            if (mMotionLoops[motionIdx] != 0) {
                mFrame += mMotions[motionIdx].GetLastFrame();
            } else {
                mFrame = 0.0f;
                ScriptParam param(mState + 1);
                ScriptTrigger(&param);
            }
        }
        mMotions[motionIdx].CalcNodeByName(&mMotionBuffer, mMotionNode, mLastFrame, mFrame);
        mCurrentOffset = mMotionBuffer.mTranslation;
        MoveUnits(mCurrentOffset, mPrevOffset);
    }
    mPrevOffset = mCurrentOffset;
}

void MapLift::Draw() {
}

bool MapLift::IsLoadingResource() {
    int i;

    for (i = 0; i < MOTION_NUM; i++) {
        if (mMotions[i].IsLoading() != 0) {
            return true;
        }
    }
    return false;
}

void MapLift::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int motionCount = 0;

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MOTION") == 0) {
                if (motionCount >= MOTION_NUM) {
                    continue;
                }
                mMotions[motionCount].LoadRequest(csv.GetNextCell());
                mMotionIds[motionCount] = db::GetMotionIdFromMotionName(csv.GetNextCell());
                mUnk190[motionCount] = atn::atof(csv.GetNextCell());
                mMotionSpeeds[motionCount] = atn::atof(csv.GetNextCell());
                mMotionLoops[motionCount] = atoi(csv.GetNextCell()) == 1;
                mUnk1E4[motionCount] = atoi(csv.GetNextCell()) == 1;
                motionCount++;
            } else if (strcmp(token, "MOTION_NODE") == 0) {
                strcpy(mMotionNode, csv.GetNextCell());
            } else if (strcmp(token, "LOCATOR") == 0) {
                mLocators.push_back(std::string(csv.GetNextCell()));
            } else if (strcmp(token, "INIT_STATE") == 0) {
                mInitState = atoi(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

void MapLift::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MOTION") == 0) {
            // Empty in the game too: the name is compared and the result dropped.
        }
    } while (csv.NextLine());
}

int MapLift::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState < 0 || mState > 12) {
        mState = 0;
    }
    SetMotionPosition(mState);
    return mState;
}

void MapLift::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
    SetMotionPosition(state);
}

void MapLift::MoveUnits(atn::Vector3& pos, atn::Vector3& prevPos) {
    for (unsigned int i = 0; i < mUnits.size(); i++) {
        if (mUnits[i].mType == Unit::TYPE_MODEL) {
            atn::Matrix3x4 mtx = mUnits[i].mModel->GetMatrix();
            mtx.SetTranslation(mUnits[i].mBasePos + pos);
            mUnits[i].mModel->SetMatrix(mtx);
        } else if (mUnits[i].mType == Unit::TYPE_BUILDING) {
            atn::Matrix3x4 mtx = mUnits[i].mBuilding->mInstance.mMtx;
            mtx.SetTranslation(mUnits[i].mBasePos + pos);
            mUnits[i].mBuilding->mInstance.SetMatrix(mtx);
        } else if (mUnits[i].mType == Unit::TYPE_GIMMICK) {
            mUnits[i].mGimmick->SetPosition(mUnits[i].mBasePos + pos);
        } else if (mUnits[i].mType == Unit::TYPE_GIMMICK_LOC) {
            atn::Vector3 diff = pos - prevPos;
            mUnits[i].mGimmickLoc->MoveEffects(diff, atn::constant::VEC3_ZERO);
        }
    }
}

void MapLift::SetMotionPosition(int state) {
    switch (state) {
    case 0:
    case 1:
        mMotions[0].CalcNodeByName(&mMotionBuffer, mMotionNode, mLastFrame, 0.0f);
        mCurrentOffset = mMotionBuffer.mTranslation;
        MoveUnits(mCurrentOffset, mPrevOffset);
        mPrevOffset = mCurrentOffset;
        break;
    case 3:
        mMotions[0].CalcNodeByName(&mMotionBuffer, mMotionNode, mLastFrame, mMotions[0].GetLastFrame());
        mCurrentOffset = mMotionBuffer.mTranslation;
        MoveUnits(mCurrentOffset, mPrevOffset);
        mPrevOffset = mCurrentOffset;
        break;
    case 5:
        mMotions[1].CalcNodeByName(&mMotionBuffer, mMotionNode, mLastFrame, mMotions[1].GetLastFrame());
        mCurrentOffset = mMotionBuffer.mTranslation;
        MoveUnits(mCurrentOffset, mPrevOffset);
        mPrevOffset = mCurrentOffset;
        break;
    case 9:
        mMotions[4].CalcNodeByName(&mMotionBuffer, mMotionNode, mLastFrame, mMotions[4].GetLastFrame());
        mCurrentOffset = mMotionBuffer.mTranslation;
        MoveUnits(mCurrentOffset, mPrevOffset);
        mPrevOffset = mCurrentOffset;
        break;
    }
}

}  // namespace gmk
