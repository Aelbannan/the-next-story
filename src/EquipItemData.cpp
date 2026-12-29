#include "EquipItemData.h"

#include <string.h>

#include "atn/Crc.h"
#include "atn/File.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

EquipItemData::EquipItemData(atn::CsvTab* csv)
    : mModel(0x505, 32), mParent(0), mNodeNo(-1), mIsVisible(1), mCopyMotion(0), mScale(1.0f, 1.0f, 1.0f) {
    const char* name = csv->GetNextCell();
    if (atn::FileGetExtension(name) == "chr") {
        mFile.LoadRequest(name);
        mState = STATE_FILE;
    } else {
        mModel.LoadRequest(name, 0);
        mNodeNo = atn::crc32(csv->GetNextCell());
        if (strcmp(csv->GetNextCell(), "") != 0) {
            mScale.x = atn::atof(csv->GetCurrentCell());
            mScale.y = atn::atof(csv->GetNextCell());
            mScale.z = atn::atof(csv->GetNextCell());
        }
        if (strcmp(csv->GetNextCell(), "") != 0) {
            mIsVisible = atn::atoi(csv->GetCurrentCell()) != 0;
        }
        mState = STATE_MODEL;
    }
}

int EquipItemData::IsLoading() {
    switch (mState) {
    case STATE_FILE:
        if (mFile.IsLoading()) {
            break;
        }
        ParseModel();
        mState = STATE_MODEL;
        // fall through
    case STATE_MODEL:
        if (mModel.IsLoading()) {
            break;
        }
        ParseNodes();
        mFile.Release();
        mState = STATE_READY;
        break;
    }
    return mState != STATE_READY;
}

void EquipItemData::ParseModel() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "MODEL") == 0) {
            char name[256];
            char material[256];
            strcpy(name, csv.GetNextCell());
            strcpy(material, csv.GetNextCell());
            if (strcmp(material, "") == 0) {
                mModel.LoadRequest(name, 0);
            } else {
                mModel.LoadRequest(name, material);
            }
        } else if (strcmp(cell, "COPY_MOTION") == 0) {
            mCopyMotion = 1;
            mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_NO_MOTION);
        } else if (strcmp(cell, "MOTION") == 0) {
            if (!mModel.TestAttribute(atn::ModelBase::ATTRIBUTE_NO_MOTION)) {
                char name[256];
                strcpy(name, csv.GetNextCell());
                mModel.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
            }
        }
    } while (csv.NextLine());
}

void EquipItemData::ParseNodes() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "SCALE") == 0) {
            mScale.x = atn::atof(csv.GetNextCell());
            mScale.y = atn::atof(csv.GetNextCell());
            mScale.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "CONSTRAIN_NODE") == 0) {
            mNodeNo = atn::crc32(csv.GetNextCell());
        } else if (strcmp(cell, "NODE_EDIT") == 0) {
            atn::ModelNodeVariation variation;
            variation.Parse(csv);
            mModel.AddNodeVariation(variation);
        }
    } while (csv.NextLine());
}

void EquipItemData::SetParent(const atn::Model* parent) {
    mParent = parent;
    mNodeNo = parent->GetNodeNoByCrc(mNodeNo, 0);
}

void EquipItemData::applyMatrix() {
    if (mNodeNo < 0) {
        return;
    }
    atn::Matrix3x4 matrix = *mParent->GetNodeMatrix(mNodeNo);
    atn::Matrix3x4 scaleMatrix = atn::ScaleMatrix(mScale);
    matrix = matrix * scaleMatrix;
    mModel.SetMatrix(matrix);
    if (mCopyMotion) {
        mModel.CopyMotionBuffers(mParent);
        atn::MotionBuffer* buffers = &mModel.mMotionBuffers[0];
        buffers[mModel.GetNodeNoByName("head", 0)].mFlags = 0;
    }
    mModel.CalcMatrixStack(0);
}

void EquipItemData::refresh() {
    if (mNodeNo >= 0) {
        mModel.DrawRegister();
    }
}
