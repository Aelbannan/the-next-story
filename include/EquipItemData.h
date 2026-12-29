#pragma once
#ifndef EQUIPITEMDATA_H
#define EQUIPITEMDATA_H

#include "atn/Csv.h"
#include "atn/LH_Binary.h"
#include "atn/Model.h"
#include "atn/Vector3.h"

// Model of a weapon or a piece of armour that follows one node of a character's model. sizeof 0x3F8
// (allocated by CharaTask::ParseModelFile). The class name is in the RTTI at 0x8074B770; the
// method names are descriptive.
class EquipItemData {
public:
    enum State {
        STATE_FILE = 0,   // the "chr" file loads
        STATE_MODEL = 1,  // the model and its motions load
        STATE_READY = 2
    };

    explicit EquipItemData(atn::CsvTab* csv);  // 0x80363284, reads one line of the character file

    virtual void applyMatrix();  // slot 0, 0x803639A0
    virtual void refresh();      // slot 1, 0x80363C10

    int IsLoading();  // 0x8036354C, name descriptive: continues loading; 0 once ready
    void SetParent(const atn::Model* parent);  // 0x80363960, name descriptive: finds the node to follow
    void SetVisible(int visible) { mIsVisible = visible; }  // 0x80339F14

    // Inlined in the loops over CharaTask::mProtectors.
    atn::Model* GetModel() { return &mModel; }
    int IsVisible() const { return mIsVisible; }

private:
    void ParseModel();   // 0x803635E8, name descriptive: reads MODEL, COPY_MOTION and MOTION from the file
    void ParseNodes();   // 0x803637D4, name descriptive: reads SCALE, CONSTRAIN_NODE and NODE_EDIT from the file

public:
    // The data is public because CharaTask changes the model directly (0x80179AD0).
    atn::Model mModel;               // +0x004
    const atn::Model* mParent;       // +0x3D4
    int mNodeNo;                     // +0x3D8, CRC of the node name until SetParent; -1 if none
    signed int mIsVisible : 1;       // +0x3DC, last cell of the line
    signed int mCopyMotion : 1;      //         COPY_MOTION: the motion of the parent is copied
    atn::Vector3 mScale;             // +0x3E0
    atn::LH_Binary mFile;            // +0x3EC
    int mState;                      // +0x3F4
};

#endif  // EQUIPITEMDATA_H
