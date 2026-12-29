#pragma once
#ifndef GIMMICKMOTIONCOMMAND_H
#define GIMMICKMOTIONCOMMAND_H

#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/SimpleArray.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"

namespace atn {
class MindowsFolder;
}  // namespace atn

class GimmickCommon;

// Effects and sounds that a gimmick plays at given motion frames. sizeof 0x34.
// Constructor 0x803EF608, destructor 0x803EF64C; the element types of the arrays follow the destructor.
// The names of the members are descriptive, unless a comment says something else.
class GimmickMotionCommand {
public:
    // Values of MotcmdData::mType, the index in the table 0x80752040.
    enum Type {
        TYPE_EFF_PLAY = 0,
        TYPE_EFP_PLAY = 1,
        TYPE_EFP_LOOP = 2,
        TYPE_SE_PLAY = 3,
        TYPE_SE_LOOP = 4,
        TYPE_CAM_SHAKE = 5,
        TYPE_EXPLODE = 6
    };

    // "MOTCMD" row of the file, sizeof 0x28. The name is in LastWorld_tools.rso, those of the members are descriptive.
    struct MotcmdData {
        MotcmdData()  // 0x803EFD60
            : mMotionNo(-1), mFrame(-1), mType(-1), mIndex(-1), mOffset(0.0f, 0.0f, 0.0f), mScale(1.0f), mNodeCrc(0),
              mPlayed(0) {}

        int mMotionNo;          // +0x00, db::GetMotionIdFromMotionName
        int mFrame;             // +0x04
        int mType;              // +0x08, Type
        int mIndex;             // +0x0C, index in the array of the resources
        atn::Vector3 mOffset;   // +0x10; CAM_SHAKE: strength x and y, number of frames
        float mScale;           // +0x1C, or volume, radius of the explosion, distance where the camera shake ends
        unsigned int mNodeCrc;  // +0x20, CRC of the node name
        int mPlayed;            // +0x24, set after the first time
    };

    GimmickMotionCommand();
    ~GimmickMotionCommand();

    // 0x803EF780, name descriptive, reads the CSV file of the gimmick
    void ParseFile(const char* data, unsigned int size);
    int IsLoading();                                        // 0x803F06B0, name descriptive, are the resources loading
    // 0x803F0764, name descriptive, runs the commands of the current frame
    void Update(GimmickCommon* gimmick);
    void Stop(int atOnce);                                  // 0x803F10AC, name descriptive
    void SetMindows(atn::MindowsFolder* parent);            // 0x803F11F8, name descriptive, adds debug-menu entries

    atn::SimpleArray<MotcmdData> mCommands;         // +0x00
    atn::SimpleArray<atn::EffFile> mEffs;           // +0x08
    atn::SimpleArray<atn::EfpFile> mEfps;           // +0x10
    atn::SimpleArray<atn::SoundHandle> mSounds;     // +0x18
    atn::SimpleArray<atn::static_string<32, char> > mNames;  // +0x20, sounds, for EXPLODE the number of the skill
    int mMotionNo;                                  // +0x28, last motion, -1
    int mEnabled;                                   // +0x2C, 1; 0 stops everything
    int mSeEnabled;                                 // +0x30, 1; 0 switches the sounds off
};

#endif  // GIMMICKMOTIONCOMMAND_H
