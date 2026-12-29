#include "MapPartsOcean.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <boost/lambda/lambda.hpp>

#include "MemoryTag.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/StringUtil.h"

MapPartsOcean* MapPartsOcean::SetTask(atn::Task* parent, int type, atn::CsvTab& csv) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapPartsOcean(parent, type, csv);
    }
    return 0;
}

MapPartsOcean::MapPartsOcean(atn::Task* parent, int type, atn::CsvTab& csv)
    : MapPartsModel(parent, type, csv), mTime(0.0f), mUnk450(15.0f) {
    mWaves[0].mAmplitude = 12.0f;
    mWaves[0].mPeriod = 1.0f;
    mWaves[0].mPhase = atn::math::DegreeToRadian(30.0f);
    mWaves[1].mAmplitude = 8.0f;
    mWaves[1].mPeriod = 0.7f;
    mWaves[1].mPhase = atn::math::DegreeToRadian(70.0f);

    const char* option = csv.GetCurrentCell();
    do {
        if (strcmp(option, "WAVE") == 0) {
            int no = atn::atoi(csv.GetNextCell());
            if (no >= 0 && no < 2) {
                mWaves[no].mAmplitude = atn::atof(csv.GetNextCell());
                mWaves[no].mPeriod = atn::atof(csv.GetNextCell());
                mWaves[no].mPhase = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            }
        }
    } while ((option = csv.GetNextCell()) != 0 && strcmp("", option) != 0);
}

void MapPartsOcean::SetMindows(atn::MindowsFolder* folder) {
    for (int i = 0; i < 2; i++) {
        char name[0x100];
        sprintf(name, "Wave %d\n", i);
        atn::MindowsFolder* wave = folder->AddFolder(name);
        wave->AddFloat("Amplitude", &mWaves[i].mAmplitude, -10000.0f, 10000.0f, 0.01f, 0, 0);
        wave->AddFloat("Period", &mWaves[i].mPeriod, -10000.0f, 10000.0f, 0.01f, 0, 0);
        wave->AddRadian("Phase", &mWaves[i].mPhase, -10000.0f, 10000.0f, 0.01f, 0, 0);
    }
}

MapPartsOcean::~MapPartsOcean() {}

bool MapPartsOcean::Query() {
    if (mModel.IsLoading() == 0) {
        mNodeNo[0] = mModel.GetNodeNoByName("joint1", 0);
        mNodeNo[1] = mModel.GetNodeNoByName("joint2", 0);
        return true;
    }
    return false;
}

void MapPartsOcean::Execute() {
    float height[2];
    for (int i = 0; i < 2; i++) {
        height[i] = mWaves[i].mAmplitude * sinf(mTime * mWaves[i].mPeriod + mWaves[i].mPhase);
    }
    for (int i = 0; i < 2; i++) {
        atn::Matrix3x4* matrix = mModel.GetNodeMatrix(mNodeNo[i]);
        *matrix = atn::TransMatrix(0.0f, height[i], 0.0f);
        matrix->PreMultiply(mModel.GetMatrix());
    }
    mTime += 1.0f / 30.0f;
    MapPartsModel::Execute();
}
