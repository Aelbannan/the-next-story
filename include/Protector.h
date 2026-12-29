#pragma once
#ifndef PROTECTOR_H
#define PROTECTOR_H

#include "CharaTask.h"
#include "CostumeEditParam.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/Model.h"
#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"
#include "atn/Vector3.h"
#include "db/CostumeEditInfo.h"
#include "db/EquipParam.h"
#include <boost/scoped_ptr.hpp>

// One piece of armor with its model, sizeof 0x43C (0x80150100). The class name, the constructor, LoadRequest,
// IsLoading, ResetEditParam and CreateMatrixMap are in LastWorld_tools.rso; member names are descriptive.
class Protector {
public:
    // Values of GetKind. Names from equip_param.csv: the numbers 80 to 89 are the dragon armor, 460 to 469 the dress of
    // Kanan.
    enum { KIND_DRAGON = 8, KIND_KANAN_DRESS = 46 };
    enum State {
        STATE_FILE = 0,      // the .chr file loads
        STATE_DATABASE = 1,  // the file with the parts and colours loads
        STATE_MODEL = 2,     // the model loads
        STATE_READY = 3
    };

    // hidden: the piece is put on but not shown. color: use the colours of the player. option: hide parts.
    Protector(int kind, int number, int slot, CharaTask* owner, CostumeEditParam* editParam, CharaTask* chara,
              int hidden, int color, int option);  // 0x805634D4
    ~Protector();                                  // 0x805638C0

    void LoadRequest(const char* name);  // 0x80563A20: reads the .chr file
    // 0x80563A64, name descriptive
    void GetFileCrcs(atn::SimpleVector<unsigned int>& files,
                     atn::SimpleVector<atn::CompositeIntensityTintMulti::Result*>& textures) const;
    int IsLoading();            // 0x80564060
    void ResetEditParam(int slot, CostumeEditParam* editParam);  // 0x805657D0
    void RestoreParts();        // 0x805659B8, name descriptive: shows the right parts again
    void UpdateModel();         // 0x80565B9C, name descriptive: moves the model with the owner
    void DrawModel();           // 0x80565F38, name descriptive
    void CreateMatrixMap();     // 0x80566014
    void StopEffect(int stop);  // 0x8056639C, name descriptive: ends the effect
    void DisableShadow();       // 0x805663FC, name descriptive: no shadow
    void EnableShadow();        // 0x8056640C, name descriptive

    // Inlined in GameCamera::StartShoot, the names are descriptive.
    void SetParam(const EquipParam* param) { mParam = param; }  // 0x804D63FC
    const EquipParam* GetEquipParam() const { return mParam; }  // inlined, name in LastWorld_tools.rso
    int GetNumber() const { return mNumber; }
    atn::Model* GetModel() { return &mModel; }  // inlined in Event::DialogHead::Prerender and Render
    int GetKind() const { return GetNumber() % 1000 / 10; }

private:
    void LoadEditDatabase();  // 0x80564194, name descriptive: loads the file for the parts and colours
    void LoadModel();    // 0x80564344, name descriptive
    void ReadModelOptions();  // 0x80565068, name descriptive: the lines of the file that change the loaded model
    void HideArmorMaterials();  // 0x8056542C, name descriptive: hides materials of the armor
    void HideOwnerParts();  // 0x8056556C, name descriptive: hides materials and parts of the owner
    void StartEffect();  // 0x805660E0, name descriptive: starts the effect of the armor
    void ResetOptions();  // sets mOptions
    void UpdateParts();   // shows the parts of mOptions

public:
    int mKind;                         // +0x000, EquipParam::mCategory, index in CharaTask::mProtectorParts
    int mNumber;                       // +0x004, EquipParam::mNumber, or -1
    int mSlot;                         // +0x008, for Inventory::GetProtectorEditParam
    int mHidden;                       // +0x00C
    int mCovered;                      // +0x010, db::IsArmorDress: a dress replaces this kind too
    int mDress;                        // +0x014, db::IsArmorDress for CATEGORY_UPPER
    int mColor;                        // +0x018
    int mEffect;                       // +0x01C, the effect plays
    int mOption;                       // +0x020
    atn::Model mModel;                 // +0x024
    const atn::Matrix3x4* mParentMtx;  // +0x3F4, node of the owner for CATEGORY_SHIELD
    atn::SimpleArray<int> mNodeNo;     // +0x3F8, node of the owner for every node of mModel
    atn::Vector3 mScale;               // +0x400
    CharaTask* mOwner;                 // +0x40C
    CharaTask* mChara;                 // +0x410
    const EquipParam* mParam;          // +0x414
    atn::LH_Binary mFile;              // +0x418
    int mState;                        // +0x420
    CostumeEditParam* mEditParam;      // +0x424
    atn::LH_Binary mDatabaseFile;      // +0x428
    boost::scoped_ptr<db::CostumeEditInfo> mEditInfo;  // +0x430
    int mEffectTime;                   // +0x434, frames until the effect starts again
    unsigned int mOptions;             // +0x438, one bit for every part that is visible
};

#endif  // PROTECTOR_H
