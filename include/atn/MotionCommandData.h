#ifndef ATN_MOTIONCOMMANDDATA_H
#define ATN_MOTIONCOMMANDDATA_H

#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/SimpleVector.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"

namespace atn {

struct MotionCommandData;

typedef void (*MotionCommandCallback)(MotionCommandData* sub, char* buffer, unsigned int size);

// Lists read from a motion command file. The names of the class and of Command are in LastWorld_tools.rso, the names
// of the members are descriptive.
struct MotionCommandData {
    // Values of Command::mType, the index in the table 0x807370E8.
    enum Type {
        TYPE_EFF_ATR = 0,
        TYPE_EFF = 1,
        TYPE_EFP = 2,
        TYPE_EFP_LOOP = 3,
        TYPE_SE_ATR = 4,
        TYPE_SE = 5,
        TYPE_SE_LOOP = 6,
        TYPE_SHAKE = 7
    };

    // Values of Command::mPlace, the index in the table 0x80737118.
    enum Place { PLACE_ALL = 0, PLACE_TOWN = 1, PLACE_DUNGEON = 2 };

    // Bits of Command::mArgument for an effect. Names descriptive, from CharaMotionCommand; only 2 is in the files.
    enum { ARGUMENT_FADE_NEAR = 1, ARGUMENT_FADE_NEAR_FAR = 2 };

    // Row of the file, sizeof 0x34, constructor 0x801206E8.
    struct Command {
        int mByMotion;           // +0x00, what mNameCrc is: 0 the file of the motion, else the name of the motion
        unsigned int mNameCrc;   // +0x04
        int mFrame;              // +0x08
        int mType;               // +0x0C, Type
        int mPlace;              // +0x10, Place
        Vector3 mOffset;         // +0x14; SHAKE: strength x and y, number of frames
        float mScale;            // +0x20, or volume
        int mUseNode;            // +0x24, 0: at the position of the character
        unsigned int mNodeCrc;   // +0x28, CRC of the node name
        int mIndex;              // +0x2C, index in the list of the type
        unsigned int mArgument;  // +0x30, ARGUMENT_ bits of an effect, distance of a sound
    };

    int IsLoading();  // 0x800A091C, name descriptive: 1 while one of the effects is loading

    SimpleVector<Command> mCommands;                 // +0x00
    SimpleVector<EffFile> mEffs;                   // +0x0C
    SimpleVector<EfpFile> mEfps;                   // +0x18
    SimpleVector<static_string<32, char> > mSeNames;  // +0x24
};

} // namespace atn

#endif // ATN_MOTIONCOMMANDDATA_H
