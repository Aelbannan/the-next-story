#pragma once
#ifndef COSEDITBASE_H
#define COSEDITBASE_H

#include "Inventory.h"
#include "NewCampPartsBase.h"
#include "NewCampTask.h"
#include "Protector.h"
#include "atn/Camera.h"
#include "atn/MindowsScopePtr.h"
#include "atn/static_vector.h"

class CharaTask;
class CostumeEditChara;
class Protector;
struct ArmsParam;
struct CostumeEditParam;
struct EquipParam;

namespace atn {
class D3Anime;
class D3AnimeInstance;
}  // namespace atn

namespace db {
struct CostumeEditInfo;
}  // namespace db

// Own members end at 0xACC. Constructor 0x801CCE50, destructor 0x801CD184, vtable 0x80782608.
// Costume editor page of the camp menu.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class CosEditBase : public NewCampPartsBase {
public:
    // Values of mShowState. Names descriptive.
    enum {
        SHOW_ON = 0,
        SHOW_OFF = 1,
        SHOW_WAIT = 2  // shown after mShowWaitFrame
    };
    // sizeof 0x48. The type name is descriptive.
    struct ListLayout {
        ListLayout() : mBase(0), mScrollBar(0), mPart(-1), mMotion(-1), mLineNum(13) {}

        atn::D3AnimeInstance* mLines[13];  // +0x00, loop to 13 at 0x801CD090: the lines of the list
        atn::D3Anime* mBase;               // +0x34, 0x801CCED0: files equip_list_base.d2a, equip_color_list_base.d2a
                                           // and equip_parts_list_base.d2a
        atn::D3AnimeInstance* mScrollBar;  // +0x38, 0x801CCED4: file scroll_bar.d2a
        int mPart;                         // +0x3C, 0x801CCED8: index in mParts
        int mMotion;                       // +0x40, 0x801CCEDC: index in mMotions
        int mLineNum;                      // +0x44, 0x801CCEE0: number of used lines
    };

    // Armor or weapon that is loading, sizeof 0xC. The type name is descriptive.
    struct LoadingItem {
        enum { TYPE_ARMOR = 0, TYPE_WEAPON = 1 };  // values of mType, names descriptive
        int mType;          // +0x00, 0: armor, 1: weapon (0x801CD270)
        Protector* mProtector;  // +0x04, 0 for a weapon
        CharaTask* mChara;  // +0x08, the character
    };

    // One line of the list of weapons, sizeof 0x18 (0x801E07A4). The names are descriptive.
    struct WeaponItem {
        const ArmsParam* mWeapon;  // +0x00
        int mItemId;               // +0x04
        int mUnappraisedIndex;     // +0x08, for Inventory::RemoveUnappraisedItem, -1: it is appraised (0x801CF5B4)
        int mCharaId;              // +0x0C, the character that has it equipped, -1: nobody
        int mCanEquip;             // +0x10
        int mSlot;                 // +0x14, where it is equipped
    };

    static CosEditBase* SetTask(NewCampTask* parent);
    explicit CosEditBase(NewCampTask* parent);
    virtual ~CosEditBase();                            // slot 0, 0x801CD184
    virtual void Execute();                            // slot 2, 0x801CD210
    virtual void Draw();                               // slot 3, 0x801CDD2C
    virtual void SetupLayouts();                       // slot 6, 0x801CD5A4
    virtual void ExecutePage() {}                      // slot 9, 0x801CFC54
    virtual void ChangeState(int value) { mState = value; }  // slot 11, 0x801CFC4C
    virtual void SetMindows(atn::MindowsFolder* folder);  // slot 14, 0x801CFACC
    virtual void DrawContents();                       // slot 23, 0x801CDD98, name descriptive
    virtual void VFunc24();                            // slot 24, 0x801CD644
    virtual void RefreshPage();                        // slot 25, 0x801CE144, name descriptive
    virtual void VFunc26() {}                          // slot 26, 0x801CFC48
    virtual void SetBoard(int slot, int boardKind);     // slot 27, 0x801CE634, name descriptive

    void UpdateCharas();               // 0x801CD648, name descriptive: moves and turns the characters
    // 0x801CDA00, name descriptive: places a list, its items and its scroll bar
    void SetListPositions(ListLayout* list);

    void ShowCharas();                 // inlined in CosEditBase::Execute; the name is descriptive

    // 0x801CDD9C, name descriptive: another character of the list
    NewCampTask::MemberParam* GetNextMember(int move);
    void ChangeMember(NewCampTask::MemberParam* member, int move);  // 0x801CDE14, name descriptive: changes to it
    void CreateCharas(NewCampTask::MemberParam* member);      // 0x801CE148, name descriptive: creates the characters
    // 0x801CE4CC, name descriptive: does the character still load its equipment
    int IsLoadingEquip();
    void DeleteCharas();                         // 0x801CE518, name descriptive: deletes the characters
    void ChangeBoardKind(int kind, int isMove);  // 0x801CE5B0, name descriptive: changes mBoardKind
    CostumeEditChara* GetEditChara();            // 0x801CF334, name descriptive: the one that belongs to mMember

    // The armor of the character that belongs to mMember, by EquipParam::mCategory.
    Protector* GetEditProtector(int category);          // 0x801CE648, name descriptive, 0 if there is no character
    db::CostumeEditInfo* GetEditInfo(int category);     // 0x801CE7E8, name descriptive
    CostumeEditParam* GetEditParam(int category);       // 0x801CE87C, name descriptive, 0 if there is no character

    // 0x801CEA50, name descriptive: dresses the character with the armor that it already has.
    void DressProtector(int playerType, CharaTask* chara, int category, int isColorChange, int hide, int loadSound);
    // Dresses the character: slot is replaced by category + 4 * playerType.
    // 0x801CEA98, name descriptive
    void DressProtector(int playerType, CharaTask* chara, int category, int number, int slot, int isColorChange,
                        int hide, int loadSound);
    // Equips a weapon. giveBack: the old one goes back to the inventory; take: the new one comes from it.
    int EquipWeapon(int playerType, CharaTask* chara, WeaponItem* item, int slot, int giveBack,
                    int take);                                    // 0x801CF3C0, name descriptive
    // 0x801CFA5C, name descriptive, the equipped weapon or 0
    const ArmsParam* GetEquippedWeapon(int playerType, int slot);
    // 0x801CFAA8, name descriptive, the equipped armor or 0
    const EquipParam* GetEquippedArmor(int playerType, int category);

    CostumeEditChara* GetCurrentChara() const { return mCurrentChara; }  // inlined in CreateCharas, descriptive name

    CostumeEditChara* mCurrentChara;      // +0xD4, 0x801CCE9C
    CostumeEditChara* mNextChara;         // +0xD8, 0x801CCEA0: the one after it
    CostumeEditChara* mPreviousChara;     // +0xDC, 0x801CCEA4: the one before it
    float mRotationGoal;                  // +0xE0, 0x801CCEA8: mRotation approaches it
    float mRotation;                      // +0xE4, 0x801CCEAC: rotation of the characters
    PartMotion* mCloseMotion;             // +0xE8, 0x801CCEB0, motion of the board of mLastBoardKind, that disappears
    PartMotion* mOpenMotion;              // +0xEC, 0x801CCEB4, motion of the board of mBoardKind, that appears
    int mIsShowWait;                      // +0xF0, 0x801CCEB8: the characters are shown when all are loaded
    int mMoveDirection;                   // +0xF4, 0x801CCEBC: direction of the change of the character
    float mArrow;                         // +0xF8, 0x801CCEC0: variables "arrowR" and "arrowL"
    int mIsMemberLocked;                       // +0xFC, 1: the member cannot be changed now
    int mMemberIndex;                     // +0x100, 0x801CCEC8: index in the party
    NewCampTask::MemberParam* mMember;       // +0x104, 0x801CCECC
    ListLayout mBoards[3];                // +0x108, elements of 0x48 bytes: the boards with a list
    int mIsColorPage;                     // +0x1E0, 0x801CCF20: the page of the colors is open
    int mSlot;                            // +0x1E4, 0x801CCF2C: part of the equipment
    int mBoardKind;                       // +0x1E8, 0x801CCF34
    int mLastBoardKind;                   // +0x1EC, 0x801CCF38: the kind before it
    int mIsBoardMove;                     // +0x1F0, 0x801CCF3C: 1 while the boards change
    int mUnk1F4;                          // +0x1F4, 0x801CCF40, only set by the constructor
    int mColorColumn;                     // +0x1F8, 0x801CD050: digit of the name "slt_palette%d%d"
    int mColorRow;                        // +0x1FC, 0x801CD054: digit of the name "slt_palette%d%d"
    int mEffectColumn;                    // +0x200, 0x801CD058: digit of the name "slt_palette%d%d"
    int mEffectRow;                       // +0x204, 0x801CD05C: digit of the name "slt_palette%d%d"
    unsigned char mUnk208[0x4];           // +0x208, never used
    int mUnk20C;                          // +0x20C, always -1, never read
    // The color that DressProtector sets: one number or a whole set of the Inventory.
    int mColorIndex;                      // +0x210, index in CostumeEditParamEx, -1: a whole set
    int mColorSet;                        // +0x214, number of the set, -1: one color
    // +0x218, 1: the set is from Inventory::mDefaultColors, 0: from mSavedColors
    int mIsDefaultSet;
    short mColor;                         // +0x21C, number of the color
    atn::Camera mUnk220;                  // +0x220, constructed at 0x801CCF44, never used
    float mAspect;                        // +0x414, 0x801CCFA8, width / height of the picture;
                                          // only set by the constructor
    float mUnk418;                        // +0x418, 0x801CCFB0, only set by the constructor
    int mUnk41C;                          // +0x41C, 0x801CCFB4, only set by the constructor
    unsigned char mUnk420[0x4];           // +0x420, never used
    float mUnk424;                        // +0x424, 0x801CCFB8, only set by the constructor
    unsigned char mUnk428[0x8];           // +0x428, never used
    atn::Vector3 mUnk430;                 // +0x430, 0x801CCFBC, only set by the constructor
    atn::Vector3 mUnk43C;                 // +0x43C, 0x801CCFC8, only set by the constructor
    atn::Vector3 mUnk448;                 // +0x448, 0x801CCFD4, only set by the constructor
    atn::Vector3 mUnk454;                 // +0x454, 0x801CCFE0, only set by the constructor
    unsigned char mUnk460[0xC];           // +0x460, never used
    atn::Vector3 mUnk46C;                 // +0x46C, 0x801CCFEC, copied at 0x801D07F0; never read
    atn::Vector3 mCharaOfs;               // +0x478, 0x801CD944: offset of the characters
    // +0x484, count and elements of 0xC bytes: equipment that is loading
    atn::static_vector<LoadingItem, 128> mLoadings;
    int mLoadWaitFrame;                   // +0xA88, 0x801CD044: frames until the loaded equipment is shown
    int mLoadSound;                       // +0xA8C, 0x801CCFFC: sound after the load
    int mUnkA90;                          // +0xA90, 0x801CD048, only cleared
    int mUnkA94;                          // +0xA94, 0x801CD04C, only cleared
    int mShowState;                       // +0xA98, 0x801CD000: SHOW_
    float mShowWaitFrame;                 // +0xA9C, 0x801CD004: frames until the character is shown
    atn::MindowsScopePtr mMindowsFolder;  // +0xAA0, destroyed at 0x801CD1C8: folder of the debug menu
    float mUnkAA4;                        // +0xAA4, 0x801CD00C, only set by the constructor
    atn::Vector3 mCharaUpperOfs;          // +0xAA8, debug label "CharaUpperOfs"
    atn::Vector3 mCharaLowerOfs;          // +0xAB4, debug label "CharaLowerOfs"
    atn::Vector3 mCharaZoomOfs;           // +0xAC0, debug label "CharaZoomOfs"
};

#endif  // COSEDITBASE_H
