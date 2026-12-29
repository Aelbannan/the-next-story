#pragma once
#ifndef GMK_MODELANIMEROW_H
#define GMK_MODELANIMEROW_H

namespace atn {
class CsvTab;
class Material;
class Model;
}  // namespace atn

// Rows of a gimmick's CSV file that change a part of its model at a frame of the motion. The names of the
// types are descriptive, after the words in the file. Used by gmk::FragileObject, gmk::LemonBucket and
// gmk::MotionObject.
namespace gmk {

// "MATALPHA" row: fades a material. sizeof 0x1C.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
struct MaterialAlphaRow {
    // 0x803F3334, weak: its 1.0f is in the constant pool of gmk::SparkCube after Query.
    MaterialAlphaRow() : mMaterial(0), mStart(0), mDuration(0), mStartAlpha(1.0f), mEndAlpha(1.0f), mPixelMode(-1),
        mIsInverse(0) {} 
    void ReadRow(atn::CsvTab* csv, atn::Model* model);  // 0x803EBC44, name descriptive
    // 0x803EBD6C, name descriptive
    void SetMaterial(atn::Model* model, const char* name, int start, int duration, float alpha);
    void Update(atn::Model* model);  // 0x803EBE74, name descriptive: changes the material for the current frame

    atn::Material* mMaterial;  // +0x00, null if the model does not have it
    int mStart;                // +0x04, frame
    int mDuration;             // +0x08, frames
    float mStartAlpha;         // +0x0C, 1; alpha of the material before the change
    float mEndAlpha;           // +0x10, 1; alpha after the change
    int mPixelMode;            // +0x14, -1
    int mIsInverse;            // +0x18
};

// "NODEVIS" row: shows a node up to a frame. sizeof 0x08.
struct NodeVisibleRow {
    NodeVisibleRow() : mNodeCrc(0), mLastFrame(-1) {}  // 0x803F3360, weak

    void ReadRow(atn::CsvTab* csv, atn::Model* model);  // 0x803EC0A4, name descriptive
    void Update(atn::Model* model);  // 0x803EC0F8, name descriptive: changes the node for the current frame

    unsigned int mNodeCrc;  // +0x00, CRC of the name, 0 for no node
    int mLastFrame;         // +0x04, the last frame that shows the node, -1
};

// "MATGLOW" row: makes a material glow when a player is near. sizeof 0x1C.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
struct MaterialGlowRow {
    // 0x803F3374, weak
    MaterialGlowRow()
        : mMaterial(0), mFarAlpha(1.0f), mNearAlpha(0.0f), mDistance(0.0f), mCharaKind(-1), mCharaNumber(-1),
          mPixelMode(-1) {}
    void Load(atn::CsvTab* csv, atn::Model* model);  // reads the row, inlined in 0x803F33A4; the name is descriptive
    // 0x803F42C8, name descriptive: changes the material for the nearest character
    void Update(atn::Model* model);

    atn::Material* mMaterial;  // +0x00
    float mFarAlpha;           // +0x04, 1, alpha of the material when the character is far away
    float mNearAlpha;          // +0x08, alpha when the character is at the model
    float mDistance;           // +0x0C, distance from which the character has an effect
    int mCharaKind;            // +0x10, -1, compared with GetIdNameType of the character
    int mCharaNumber;          // +0x14, -1, compared with GetIdNameNumber of the character
    int mPixelMode;            // +0x18, -1, pixel engine mode of the material
};

}  // namespace gmk

#endif  // GMK_MODELANIMEROW_H
