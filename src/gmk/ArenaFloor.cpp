#include "gmk/ArenaFloor.h"
#include "GimmickManager.h"
#include "MapPartsBase.h"
#include "MapPartsGimmickLoc.h"
#include "MapPartsLocatorSet.h"
#include "MapPartsModel.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Matrix3x4.h"
#include "atn/Model.h"
#include "atn/ModelInstance.h"
#include "atn/RenderConfig.h"
#include "atn/StringUtil.h"

#include <string.h>

namespace gmk {

ArenaFloor* ArenaFloor::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) ArenaFloor(parent, id, no);
    }
    return 0;
}

ArenaFloor::~ArenaFloor() {}

bool ArenaFloor::Query() {
    if (CheckCommonState() == 0) {
        mState = STATE_LEAVING;
        if (mMapTask != 0) {
            int count = 0;
            for (MapPartsBase* part = mMapTask->mParts; part != 0; part = part->GetNext()) {
                switch (part->GetType()) {
                case MapPartsBase::TYPE_MODEL:
                    count++;
                    break;
                case MapPartsBase::TYPE_LOCATOR_SET:
                    count += ((MapPartsLocatorSet*)part)->GetBuildingNum();
                    break;
                case MapPartsBase::TYPE_GIMMICK_LOC:
                    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                         gimmick = gimmick->GetNext()) {
                        if (gimmick->GetParent() == part) {
                            count++;
                        }
                    }
                    break;
                }
            }
            mPieces.Create(count);
            int index = 0;
            for (MapPartsBase* part = mMapTask->mParts; part != 0; part = part->GetNext()) {
                switch (part->GetType()) {
                case MapPartsBase::TYPE_MODEL: {
                    atn::Model* model = &((MapPartsModel*)part)->GetModel();
                    Piece& piece = mPieces[index];
                    piece.mType = part->GetType();
                    piece.mModel = model;
                    piece.mPosition = model->GetMatrix().GetTranslation() + mPosition;
                    index++;
                    break;
                }
                case MapPartsBase::TYPE_LOCATOR_SET: {
                    MapPartsLocatorSet* locPart = (MapPartsLocatorSet*)part;
                    for (int i = 0; i < locPart->GetBuildingNum(); i++) {
                        MapLocatorInstance* building = locPart->GetBuilding(i);
                        Piece& piece = mPieces[index];
                        piece.mType = part->GetType();
                        piece.mInstance = &building->mInstance;
                        piece.mPosition = building->mInstance.mMtx.GetTranslation() + mPosition;
                        index++;
                    }
                    break;
                }
                case MapPartsBase::TYPE_GIMMICK_LOC: {
                    MapPartsGimmickLoc* gmkPart = (MapPartsGimmickLoc*)part;
                    gmkPart->MoveEffects(mPosition, mRotation);
                    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                         gimmick = gimmick->GetNext()) {
                        if (gimmick->GetParent() == part) {
                            Piece& piece = mPieces[index];
                            piece.mType = part->GetType();
                            piece.mGimmick = gimmick;
                            piece.mPosition = gimmick->GetPosition() + mPosition;
                            index++;
                        }
                    }
                    break;
                }
                }
            }
        }
        return true;
    }
    return false;
}

void ArenaFloor::Start() {
    ScriptParam param(STATE_AWAY);
    if (mLocData == 1) {
        param.mState = STATE_IN_PLACE;
    }
    ScriptTrigger(&param);
}

void ArenaFloor::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    if (mState == STATE_COME_REQUEST) {
        ScriptParam param(STATE_COMING);
        ScriptTrigger(&param);
    }
    if (mState == STATE_COMING || mState == STATE_LEAVING) {
        float step = atn::RenderConfig::instance_->GetFrameStep();
        MovePieces(1.0f - mMoveFrame / mMoveTime);
        if (mState == STATE_COMING) {
            mMoveFrame += step;
            if (mMoveFrame >= mMoveTime) {
                mMoveFrame = mMoveTime;
                ScriptParam param(STATE_IN_PLACE);
                ScriptTrigger(&param);
                SetMapEffects(1);
            }
        } else {
            mMoveFrame -= step;
            if (mMoveFrame < 0.0f) {
                mMoveFrame = 0.0f;
                ScriptParam param(STATE_AWAY);
                ScriptTrigger(&param);
            }
        }
    }
}

void ArenaFloor::MovePieces(float rate) {
    for (unsigned int i = 0; i < mPieces.size(); i++) {
        Piece& piece = mPieces[i];
        switch (piece.mType) {
        case MapPartsBase::TYPE_MODEL: {
            atn::Matrix3x4 mtx = piece.GetModel()->GetMatrix();
            mtx.SetTranslation(piece.mPosition + mOffset * rate);
            piece.GetModel()->SetMatrix(mtx);
            piece.GetModel()->CalcMatrixStack(0);
            break;
        }
        case MapPartsBase::TYPE_LOCATOR_SET: {
            atn::Matrix3x4 mtx = piece.mInstance->mMtx;
            mtx.SetTranslation(piece.mPosition + mOffset * rate);
            piece.mInstance->SetMatrix(mtx);
            break;
        }
        case MapPartsBase::TYPE_GIMMICK_LOC:
            piece.mGimmick->SetPosition(piece.mPosition + mOffset * rate);
            break;
        }
    }
}

void ArenaFloor::SetMapEffects(int start) {
    if (start != 0) {
        MapPartsBase* part = mMapTask->mParts;
        while (part != 0) {
            if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
                MapPartsGimmickLoc* loc = (MapPartsGimmickLoc*)part;
                loc->Start();
            }
            part = part->GetNext();
        }
    } else {
        MapPartsBase* part = mMapTask->mParts;
        while (part != 0) {
            if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
                MapPartsGimmickLoc* loc = (MapPartsGimmickLoc*)part;
                loc->Stop();
            }
            part = part->GetNext();
        }
    }
}

void ArenaFloor::Draw() {}

bool ArenaFloor::IsLoadingResource() {
    if (mMapTask != 0) {
        if (!mMapTask->IsQueriedTask()) {
            return true;
        }
    }
    return false;
}

void ArenaFloor::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MAP") == 0 && GetParent() != 0) {
                mMapTask = MapTask::SetTask(GetParent(), csv.GetNextCell());
                if (mMapTask != 0) {
                    mMapTask->mIsRenderLocked = 1;
                }
            } else if (strcmp(token, "OFFSET") == 0) {
                mOffset.x = atn::atof(csv.GetNextCell());
                mOffset.y = atn::atof(csv.GetNextCell());
                mOffset.z = atn::atof(csv.GetNextCell());
                mMoveTime = atn::atof(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

int ArenaFloor::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    switch (mState) {
    case STATE_AWAY:
    case STATE_COME_REQUEST:
    case STATE_COMING:
        mMoveFrame = 0.0f;
        MovePieces(1.0f);
        SetMapEffects(0);
        break;
    case STATE_IN_PLACE:
        mMoveFrame = mMoveTime;
        MovePieces(0.0f);
        SetMapEffects(1);
        break;
    case STATE_LEAVING:
        mMoveFrame = mMoveTime;
        MovePieces(0.0f);
        SetMapEffects(0);
        break;
    }
    return mState;
}

void ArenaFloor::SetGimmickState(int state) {
    switch (state) {
    case 1:
    case 5:
        state = 1;
        break;
    case 2:
    case 3:
    case 4:
        state = 4;
        break;
    }

    ScriptParam param(state);
    ScriptTrigger(&param);
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

}  // namespace gmk
