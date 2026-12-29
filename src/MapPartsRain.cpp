#include "MapPartsRain.h"

#include <string.h>

#include "MemoryTag.h"
#include "atn/StringUtil.h"

MapPartsRain* MapPartsRain::SetTask(atn::Task* parent, int type, atn::CsvTab& csv) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapPartsRain(parent, type, csv);
    }
    return 0;
}

MapPartsRain::MapPartsRain(atn::Task* parent, int type, atn::CsvTab& csv) : MapPartsBase(parent, type), mEnabled(0) {
    const char* option = csv.GetCurrentCell();
    do {
        if (strcmp(option, "ON") == 0) {
            mEnabled = 1;
        } else if (strcmp(option, "COLOR") == 0) {
            atn::Color color;
            color.r = atn::atof(csv.GetNextCell());
            color.g = atn::atof(csv.GetNextCell());
            color.b = atn::atof(csv.GetNextCell());
            color.a = atn::atof(csv.GetNextCell());
            mRain.mColor = color;
        } else if (strcmp(option, "DIR") == 0) {
            atn::Vector3 direction;
            direction.x = atn::atof(csv.GetNextCell());
            direction.y = atn::atof(csv.GetNextCell());
            direction.z = atn::atof(csv.GetNextCell());
            mRain.mDirection = direction;
        } else if (strcmp(option, "COUNT") == 0) {
            mRain.SetCount(atn::atoi(csv.GetNextCell()));
        } else if (strcmp(option, "SIZE") == 0) {
            mRain.mSize = atn::atof(csv.GetNextCell());
        } else if (strcmp(option, "SPEED") == 0) {
            float speed = atn::atof(csv.GetNextCell());
            float speedV = atn::atof(csv.GetNextCell());
            mRain.mMinSpd = speed;
            mRain.mMaxSpd = speedV;
        } else if (strcmp(option, "LENGTH") == 0) {
            mRain.mLength = atn::atof(csv.GetNextCell());
        } else if (strcmp(option, "LENGTHV") == 0) {
            mRain.mLengthV = atn::atof(csv.GetNextCell());
        } else if (strcmp(option, "BOX") == 0) {
            atn::Vector3 min;
            min.x = atn::atof(csv.GetNextCell());
            min.y = atn::atof(csv.GetNextCell());
            min.z = atn::atof(csv.GetNextCell());
            atn::Vector3 max;
            max.x = atn::atof(csv.GetNextCell());
            max.y = atn::atof(csv.GetNextCell());
            max.z = atn::atof(csv.GetNextCell());
            atn::AABB box;
            box.mMin = min;
            box.mMax = max;
            mRain.mBox = box;
        }
    } while ((option = csv.GetNextCell()) != 0 && strcmp("", option) != 0);
}

void MapPartsRain::Blend(const MapPartsRain* from, const MapPartsRain* to, float rate) {
    mRain.Blend(&from->mRain, &to->mRain, rate);
}

void MapPartsRain::SetMindows(atn::MindowsFolder* folder) {
    mRain.AddMindows(folder);
}

MapPartsRain::~MapPartsRain() {}

bool MapPartsRain::Query() {
    return true;
}

void MapPartsRain::Execute() {
    if (mEnabled != 0) {
        mRain.Update();
    }
}

void MapPartsRain::Draw() {
    if (mEnabled != 0) {
        mRain.Draw();
    }
}
