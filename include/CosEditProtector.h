#pragma once
#ifndef COSEDITPROTECTOR_H
#define COSEDITPROTECTOR_H

#include "CosEditBase.h"
#include "Inventory.h"
#include "NewCampTask.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "std/vector.h"

struct BattleParam;

namespace atn {
class D2A_Task;
template <int VAR_MAX, int TEXT_MAX>
class D2A_TaskInstanceBase;
class D3Anime;
class D3AnimeInstance;
}  // namespace atn

struct PlayerPriority;

// sizeof 0x1CA8. Creator 0x801CFD68, constructor 0x801CFDCC, destructor 0x801D09C0, vtable 0x807827A8.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class CosEditProtector : public CosEditBase {
public:
    // Values of mArmorSort and mWeaponSort. Names descriptive.
    enum { SORT_VALUE = 0, SORT_NAME = 1 };
    // Values of mNakedCursor. Names descriptive: the armor that is hidden.
    enum { HIDE_UPPER = 0, HIDE_LOWER = 1, HIDE_BOTH = 2, HIDE_NONE = 3 };
    // Values of mBestCursor. Names descriptive.
    enum { BEST_ALL = 0, BEST_ONE = 1 };
    // Values of mSelectCursor. Names descriptive.
    enum { SELECT_WEAPON = 0, SELECT_WEAPON_2 = 1, SELECT_UPPER = 2, SELECT_LOWER = 3, SELECT_BEST = 4 };
    // Values of mBoardKind and mLastBoardKind. Names descriptive.
    enum {
        BOARD_SELECT = 0, BOARD_LIST = 1, BOARD_ARMOR = 2, BOARD_WEAPON = 3, BOARD_COLOR_MENU = 4, BOARD_COLOR_SETS = 5,
        BOARD_PARTS = 6, BOARD_COLOR = 7, BOARD_EFFECT = 8
    };
    // Values of mState. Names descriptive, after the function that Execute calls.
    enum {
        STATE_SELECT = 0,
        STATE_CLOSE = 1,
        STATE_ARMOR = 2,
        STATE_WEAPON = 3,
        STATE_COLOR_MENU = 4,
        STATE_PALETTE = 5,
        STATE_COLOR_LOAD = 6,  // takes a saved set of colors
        STATE_COLOR_SAVE = 7,
        STATE_COLOR = 8,
        STATE_EFFECT = 9,
        STATE_PARTS = 10,
        STATE_BEST_MENU = 11,
        STATE_BEST = 12,       // best equipment for one
        STATE_BEST_ALL = 13,   // for everybody
        STATE_HIDE_ARMOR = 14
    };
    // One line of the list of armor, sizeof 0x18, constructor 0x801D8C90. The names are descriptive.
    struct ArmorItem {
        ArmorItem() : mArmor(0), mNumber(-1), mCharaId(-1), mCanEquip(0) {}

        const EquipParam* mArmor;  // +0x00
        int mCategory;             // +0x04, EquipParam::mCategory
        int mNumber;               // +0x08, EquipParam::mNumber
        int mCharaId;              // +0x0C, the character that has it equipped, -1: nobody
        int mCanEquip;             // +0x10
        int mItemId;               // +0x14
    };

    // sizeof 0x08. The type name is descriptive.
    struct PartsLine {
        int mCategory;  // +0x00
        int mNumber;  // +0x04
    };

    // sizeof 0x10. The type name is descriptive.
    struct ColorIcon {
        ColorIcon() : mIcon(0), mIconNone(0), mNumber(0), mIsOwned(0) {}

        atn::D3AnimeInstance* mIcon;   // +0x00, 0x801CFEA8
        atn::D3AnimeInstance* mIconNone;  // +0x04, 0x801CFE4C, data/d2anime/equip_color_icon_none.d2a
        int mNumber;                   // +0x08, number for db::GetColorPalette or GetEffectPalette
        int mIsOwned;                  // +0x0C, 1 if the player has it (CosEditProtector::SetPaletteColors)
    };

    // sizeof 0x8. The type name is descriptive.
    struct PlayerColor {
        int mIndex;  // +0x00, index in Inventory::mDefaultColors
        int mPlayerType;  // +0x04
    };

    static CosEditProtector* SetTask(NewCampTask* parent);  // 0x801CFD68

    explicit CosEditProtector(NewCampTask* parent);
    virtual ~CosEditProtector();              // slot 0, 0x801D09C0
    virtual void SetMap(MapTask* map);        // slot 5, 0x801D0C10
    virtual void Open();                      // slot 7, 0x801D1324
    virtual void Close();                     // slot 8, 0x801D14D4
    virtual void ExecutePage();               // slot 9, 0x801D4700
    virtual void EnterPage();                 // slot 10, 0x801D156C
    virtual void ChangeState(int value);      // slot 11, 0x801D4A0C
    virtual void ResetFrameOn();              // slot 16, 0x801D162C
    virtual int IsLoading();                  // slot 17, 0x801D0B3C
    virtual void DrawContents();              // slot 23, 0x801D19F0
    virtual void RefreshPage();               // slot 25, 0x801D52F8
    virtual void SetBoard(int slot, int boardKind);  // slot 27, 0x801D5410

    int IsWaiting();  // 0x801D0BAC, name descriptive: is it waiting for data
    void DrawCursor();  // 0x801D3DF4, name descriptive
    // 0x801D463C, name descriptive: layout of a board
    void SetBoardLayout(LayoutPart* part, ListLayout* boards, int kind, int no, int motion);
    // 0x801D4E74, name descriptive: name and icon of an equipped item.
    // slot: 0 and 1 weapons, 2 and 3 armor, less than 0 nothing.
    void SetEquipItem(int playerType, atn::D2A_Task* task, int slot);
    int CanChangeWeapon(int playerType, int slot);  // 0x801D5420, name descriptive: can the weapon be changed

    // One step of the page, by mState.
    void ExecColorMenu();  // 0x801D54C0, name descriptive
    void ExecPaletteSelect();  // 0x801D59A8, name descriptive
    void ExecColorSetLoad();  // 0x801D5AB0, name descriptive
    void ExecColorSetSave();  // 0x801D5F04, name descriptive
    void ExecColorSelect();  // 0x801D6188, name descriptive
    void ExecEffectSelect();  // 0x801D6390, name descriptive
    void ExecPartsSelect();  // 0x801D6560, name descriptive
    void ExecArmorHide();  // 0x801D6754, name descriptive
    // 0x801D694C, name descriptive: hides or shows the armor, kind: mNakedCursor
    void HideArmor(int playerType, CharaTask* chara, int kind);
    void ExecEquipSelect();  // 0x801D80BC, name descriptive
    void ExecArmorSelect();  // 0x801D8560, name descriptive
    void ExecWeaponSelect();  // 0x801D8CC4, name descriptive
    void ExecBestEquipMenu();  // 0x801D924C, name descriptive
    void ExecBestEquip();  // 0x801D9388, name descriptive
    void ExecBestEquipAll();  // 0x801D94D0, name descriptive

    int IsColorPage();   // 0x801D6A88, name descriptive: is it one of the pages for colors
    void ListParts();    // 0x801D6AB0, name descriptive
    void UpdatePartsList(int index);  // 0x801D6C1C, name descriptive
    void UpdateColorSetList();    // 0x801D6F84, name descriptive
    void SetPaletteColors(atn::D3Anime* anime);  // 0x801D70EC, name descriptive: which colors does the player have
    void SetPaletteEffects(atn::D3Anime* anime);  // 0x801D7354, name descriptive: which effects does the player have
    // Inlined in CosEditProtector2.cpp, the names are descriptive.
    ColorIcon* GetCursorIcon();  // color or effect under the cursor
    // Dyes the whole armor, the arguments as in CosEditBase::mColorIndex to mColor.
    void SetColor(int playerType, CharaTask* chara, int index, int color, int set, int isDefault);
    void ApplyColor(int color, CharaTask* chara, int playerType);  // the chosen color, if it is a new one
    void SetEffect(int playerType, CharaTask* chara, unsigned char effect);
    // Icons of the chosen colors.
    // 0x801D7560, name descriptive
    void SetChosenColors(int playerType, CharaStatus* status, LayoutPart* part, atn::D3Anime* anime);
    // 0x801D77A0, name descriptive: the icons show the colors of the set
    void ShowColorSet(CostumeEditParamEx* colors, atn::D3AnimeInstance** icons, LayoutPart* part,
                     atn::D3AnimeInstance* anime, int playerType);
    void ShowColorSet(CostumeEditParamEx* colors, atn::D3AnimeInstance** icons, LayoutPart* part, atn::D3Anime* anime,
                     int playerType);
    // The same for both kinds of layout, 0x801D77A4 and 0x801D7AC0. The name is descriptive.
    template <class T>
    void SetColorIcons(CostumeEditParamEx* colors, atn::D3AnimeInstance** icons, LayoutPart* part, T* anime,
                       int playerType);
    // 0x801D7DE8, name descriptive: moves a cursor in a table of columns and rows with num places.
    void MoveTableCursor(int* column, int* row, int columnNum, int rowNum, int num);
    ColorIcon* GetCursorColor();  // 0x801D8040, name descriptive: color under the cursor
    ColorIcon* GetCursorEffect();  // 0x801D8060, name descriptive: effect under the cursor

    void ListArmors(int playerType);             // 0x801DD26C, name descriptive: fills mArmorItems
    // 0x801E07A4, name descriptive: fills mWeaponItems and mEquippedWeaponItems
    void ListWeapons(int playerType, int slot);
    void UpdateArmorList();                      // 0x801E6714, name descriptive
    void UpdateWeaponList();                     // 0x801E6B10, name descriptive
    // 0x801E714C, name descriptive: names and icons of the equipment
    void SetEquipNames(int playerType, atn::D2A_Task* task);
    // 0x801E75F8, name descriptive: shows the values
    void SetStatusParams(int playerType, CharaStatus* status, int unused, LayoutPart* part);


    // CosEditProtector3.cpp
    // 0x801DC42C, name descriptive: equips an armor; returns 0 if nothing changed. The last two as for EquipWeapon.
    int EquipArmor(int playerType, CharaTask* chara, const ArmorItem* item, int giveBack, int take);
    // 0x801DC8C8, name descriptive: shows all parts again if the new armor is of another type
    void ResetArmorOptions(int playerType, int category, int number);
    // Return the better one of two.
    // 0x801DC9A4, name descriptive
    const EquipParam* GetBetterArmor(const PlayerPriority* priority, const EquipParam* a, const EquipParam* b);
    // 0x801DCBA8, name descriptive
    const ArmsParam* GetBetterWeapon(const PlayerPriority* priority, const ArmsParam* a, const ArmsParam* b);
    // Return the best line that nobody has equipped, 0 if there is none (or nothing better than the current one).
    WeaponItem* FindBestWeapon(int playerType, int slot, int useCurrent);  // 0x801DCDAC, name descriptive
    ArmorItem* FindBestArmor(int playerType, int category, int useCurrent);  // 0x801DCE88, name descriptive
    // 0x801DCF60, name descriptive: best weapon
    void EquipBestWeapon(int playerType, CharaTask* chara, int slot, int useCurrent);
    // 0x801DD12C, name descriptive: swaps with another member
    WeaponItem* SwapWeapon(const NewCampTask::MemberParam* member, int slot);
    // Move the cursor to the line of an equipped item, the second to a given line.
    // 0x801E6EF0, name descriptive
    void SetCursorToEquipArmor(int playerType, int category, int& cursor, int& top, int reset);
    // The armor version of SetCursorToWeapon, always inlined; the name is descriptive.
    void SelectArmor(const ArmorItem& item, int category, int& cursor, int& top);
    // 0x801E6FC8, name descriptive
    void SetCursorToEquipWeapon(int playerType, int slot, int& cursor, int& top, int reset);
    void SetCursorToWeapon(const WeaponItem& item, int slot, int& cursor, int& top);  // 0x801E7098, name descriptive
    // Show the skills of a weapon or an armor.
    // 0x801E7D78, name descriptive
    static void SetWeaponSkills(atn::D3Anime* anime, const ArmsParam* weapon, int known);
    // 0x801E7EA8, name descriptive
    static void SetArmorSkills(atn::D3Anime* anime, const EquipParam* armor, int known);

    atn::D3Anime* mEquipSelect;                    // +0xACC, data/d2anime/equip_select.d2a
    atn::D3Anime* mProtectorListParts;             // +0xAD0, data/d2anime/protector_list_parts.d2a
    atn::D3Anime* mProtectorListBase;              // +0xAD4, data/d2anime/protector_list_base.d2a
    atn::D3Anime* mEquipColorSelect;               // +0xAD8, data/d2anime/equip_color_select.d2a
    atn::D3Anime* mEquipColorPalette;              // +0xADC, data/d2anime/equip_color_palette.d2a
    atn::D3Anime* mEquipEffectPalette;             // +0xAE0, data/d2anime/equip_effect_palette.d2a
    atn::D3Anime* mWeaponStatusUp[5];              // +0xAE4, data/d2anime/weapon_status_up_loop.d2a
    atn::D3Anime* mWeaponStatusDown[5];            // +0xAF8, data/d2anime/weapon_status_down_loop.d2a
    atn::D3Anime* mEquipStatus;                    // +0xB0C, data/d2anime/equip_status.d2a
    atn::D3Anime* mCampStatus;                     // +0xB10, data/d2anime/camp_status.d2a
    unsigned char mUnkB14[0x4];                    // +0xB14, never used
    atn::D3Anime* mCampSortAnime;                  // +0xB18, /data/d2anime/camp_sort.d2a
    atn::D2A_Task* mCampCharaSelect;               // +0xB1C, /data/d2anime/camp_chara_select.d2a
    atn::D2A_Task* mCampCharaSelect2;              // +0xB20, /data/d2anime/camp_chara_select2.d2a
    atn::D3Anime* mEquipBestAnime;                 // +0xB24, /data/d2anime/equip_best.d2a
    float mUnkB28;                                 // +0xB28, 0x801D0790, only cleared
    atn::D2A_Task* mEquipBest;                     // +0xB2C, /data/d2anime/equip_best.d2a
    atn::D2A_Task* mEquipNaked;                    // +0xB30, /data/d2anime/equip_naked.d2a
    std::vector<ArmorItem> mArmorItems[2];         // +0xB34, array built at 0x801CFE10, armor by category
    std::vector<WeaponItem> mWeaponItems;          // +0xB4C, destroyed at 0x801D0AE8, weapons
    std::vector<WeaponItem> mEquippedWeaponItems;  // +0xB58, destroyed at 0x801D0ABC, equipped weapons
    WeaponItem mSwapWeaponItem;                    // +0xB64, 0x801DD1C8: the weapon that is exchanged
    int mArmorSort;                                // +0xB7C, order of the armor, SORT_ value
    int mWeaponSort;                               // +0xB80, order of the weapons
    atn::D2A_Task* mCampSort;                      // +0xB84, /data/d2anime/camp_sort.d2a
    atn::D2A_TaskInstanceBase<32, 8>* mEquipFace;  // +0xB88, data/d2anime/equip_face.d2a
    int mPalettePart;                              // +0xB8C, 0x801D1C30: index of the part with the palette
    atn::D3Anime* mColorIconCursor;                // +0xB90, data/d2anime/equip_color_icon_cursor.d2a
    atn::D3AnimeInstance* mColorIcons[9];          // +0xB94, data/d2anime/equip_color_icon.d2a
    atn::D3AnimeInstance* mSetColorIcons[10][8];   // +0xBB8, data/d2anime/equip_color_icon.d2a
    ColorIcon mColorTable[8][8];                   // +0xCF8, colors, by column and row
    ColorIcon mEffectTable[8][4];                  // +0x10F8, effects, by column and row
    atn::D3AnimeInstance* mEffectIcons[32];        // +0x12F8, icons of the effects by number
    atn::D3AnimeInstance* mColorIconNone;          // +0x1378, data/d2anime/equip_color_icon_none.d2a
    atn::static_vector<PartsLine, 128> mPartsLines[2];  // +0x137C, counts +0x137C and +0x1780, cleared by 0x801D00A8
    atn::Vector3 mPartsOffset;                      // +0x1B84, 0x801D150C: offset of all parts
    int mLoadSetAsked;                              // +0x1B90, 0x801D0128: the question of the color set is open
    int mLoadSetDone;                               // +0x1B94, 0x801D012C: the message comes in the next frame
    int mSelectCursor;                              // +0x1B98, 0x801D0130: cursor of mEquipSelect
    int mUnk1B9C;                                   // +0x1B9C, 0x801D0134, only cleared
    int mColorSelectCursor;                         // +0x1BA0, 0x801D0138: cursor of mEquipColorSelect
    int mSetCursor;                                 // +0x1BA4, 0x801D013C: cursor of the own sets
    int mDefaultSetCursor;                            // +0x1BA8, 0x801D0140
    int mSaveSetCursor;                             // +0x1BAC, 0x801D0144: cursor of the set to save
    int mIsDefaultSets;                               // +0x1BB0, 0x801D0148: the default sets are shown
    int mPartsCursor;                               // +0x1BB4, 0x801D014C
    int mPaletteCursor;                             // +0x1BB8, 0x801D0150: cursor of the palettes
    int mBestCursor;                                // +0x1BBC, 0x801D0154: cursor of mEquipBest
    int mNakedCursor;                               // +0x1BC0, 0x801D0158: cursor of mEquipNaked
    unsigned char mUnk1BC4[0x4];                    // +0x1BC4, never used
    int mBestPlayerType;                            // +0x1BC8, 0x801D015C: player that gets the best equipment
    int mHasEnoughArmor;                            // +0x1BCC, 0x801D0160: there is armor for everybody,
                                                    // no dress is given away
    atn::static_vector<PlayerColor, 7> mDefaultSets;  // +0x1BD0, the default sets that can be chosen
    // +0x1C0C, count and items, 0x801D0168; capacity up to the next known member
    atn::static_vector<const NewCampTask::MemberParam*, 8> mRestMembers;
    // +0x1C30, members that got a dress, they get their weapon at the end;
    // the capacity is inferred from the space up to +0x1C54
    atn::static_vector<const NewCampTask::MemberParam*, 8> mDressMembers;
    // +0x1C54, count and items, 0x801D0170; capacity up to the next known member
    atn::static_vector<const NewCampTask::MemberParam*, 8> mDoneMembers;
    std::vector<ArmorItem> mUpperArmors;            // +0x1C78, armor "qu" (ExecBestEquipAll), destroyed at 0x801D0A90
    std::vector<ArmorItem> mLowerArmors;            // +0x1C84, armor "ql" (ExecBestEquipAll), destroyed at 0x801D0A64
    std::vector<ArmorItem> mWomenDresses;           // +0x1C90, armor (CosEditProtector::ExecBestEquipAll)
    std::vector<ArmorItem> mMenDresses;             // +0x1C9C, armor (CosEditProtector::ExecBestEquipAll)
};

#endif  // COSEDITPROTECTOR_H
