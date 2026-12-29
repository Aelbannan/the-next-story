#ifndef AREAEFFCONFIG_H
#define AREAEFFCONFIG_H

#include "atn/Color.h"
#include "atn/LH_Binary.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"
#include "atn/static_string.h"

// Colours that the effects take in an area: the word EFF_CONFIG of the map file (0x80494354). sizeof 0x98.
class AreaEffConfig : public atn::Task {
public:
    static AreaEffConfig* SetTask(atn::Task* parent, const char* name);  // 0x80041A80

    // Values of the entry with the number type; a name selects one of several.
    const atn::Color* GetColor(int type, const char* name) const;  // 0x80043014, name descriptive

    AreaEffConfig(atn::Task* parent, const char* name);
    virtual ~AreaEffConfig();
    virtual bool Query();

    struct Info {
        unsigned int mNameCrc;                                   // +0x00
        int mType;                                               // +0x04
        atn::Color mColor;                                       // +0x08
        atn::SimpleArray<atn::static_string<32, char> > mNames;  // +0x18
    };

private:
    void ParseFile();  // 0x80041D44, name descriptive

    atn::LH_Binary mFile;            // +0x48
    atn::SimpleArray<Info> mInfos;   // +0x50
    atn::Color mDefaultColors[4];    // +0x58
};

#endif  // AREAEFFCONFIG_H
