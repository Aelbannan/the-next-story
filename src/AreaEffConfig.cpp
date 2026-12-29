#include "AreaEffConfig.h"

#include <string.h>

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "std/basic_string.h"
#include "std/vector.h"

AreaEffConfig* AreaEffConfig::SetTask(atn::Task* parent, const char* name) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) AreaEffConfig(parent, name);
    }
    return 0;
}

AreaEffConfig::AreaEffConfig(atn::Task* parent, const char* name) : atn::Task(parent) {
    mFile.LoadRequest(name);
    for (int i = 0; i < 4; i++) {
        mDefaultColors[i].Set(1.0f, 1.0f, 1.0f, 1.0f);
    }
}

AreaEffConfig::~AreaEffConfig() {}

bool AreaEffConfig::Query() {
    if (!mFile.IsLoading()) {
        ParseFile();
        mFile.Release();
        mFlags |= TASK_FLAG_FREEZE;
        return true;
    }
    return false;
}

void AreaEffConfig::ParseFile() {
    atn::Csv csv(mFile.GetBuffer(), mFile.GetSize());
    std::vector<Info> infos;

    do {
        std::string name(csv.GetNextCell());
        if (name.empty() || name[0] == ';') {
            continue;
        }

        const char* typeStr = csv.GetNextCell();
        int type = 0;
        if (strcmp(typeStr, "ATTR") == 0) {
            type = 1;
        } else if (strcmp(typeStr, "MAGIC") == 0) {
            type = 2;
        } else if (strcmp(typeStr, "MAGIC_CIRCLE") == 0) {
            type = 3;
        }

        atn::Color color;
        color.r = atn::atof(csv.GetNextCell());
        color.g = atn::atof(csv.GetNextCell());
        color.b = atn::atof(csv.GetNextCell());
        color.a = atn::atof(csv.GetNextCell());

        if (name == "DEFAULT") {
            mDefaultColors[type] = color;
        } else {
            std::vector<atn::static_string<32, char> > names;
            while (csv.GetNextCell()[0] != '\0') {
                names.push_back(atn::static_string<32, char>(csv.GetCurrentCell()));
            }

            Info info;
            info.mNameCrc = atn::crc32(name.c_str());
            info.mType = type;
            info.mColor = color;
            info.mNames.Create(names.size());
            for (unsigned int i = 0; i < names.size(); i++) {
                info.mNames[i] = names[i];
            }
            infos.push_back(info);
        }
    } while (csv.NextLine());

    mInfos.Create(infos.size());
    for (unsigned int i = 0; i < infos.size(); i++) {
        mInfos[i] = infos[i];
    }
}

const atn::Color* AreaEffConfig::GetColor(int type, const char* name) const {
    if (name != 0) {
        for (unsigned int i = 0; i < mInfos.size(); i++) {
            const Info& info = mInfos[i];
            if (info.mType == type) {
                for (unsigned int j = 0; j < info.mNames.size(); j++) {
                    if (info.mNames[j] == name) {
                        return &info.mColor;
                    }
                }
            }
        }
    }
    return &mDefaultColors[type];
}
