#include "CosEditProtector.h"

#include <macros.h>
#include <stdio.h>

#include "CampCommon.h"
#include "CharaTask.h"
#include "CostumeEditChara.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MenuCommonTask.h"
#include "Protector.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/Pad.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/ColorPalette.h"
#include "db/CostumeEdit.h"
#include "db/EquipParam.h"

// The second source file of CosEditProtector: the pages for colors, effects and parts. The name of the file is
// descriptive.

static const atn::Vector3 sColorPosition(0.0f, -600.0f, 0.0f);  // its initializer is 0x801D8080; not used in this file

inline CosEditProtector::ColorIcon* CosEditProtector::GetCursorIcon() {
    if (mState == STATE_COLOR) {
        return GetCursorColor();
    }
    if (mState == STATE_EFFECT) {
        return GetCursorEffect();
    }
    return 0;
}

inline void CosEditProtector::SetColor(int playerType, CharaTask* chara, int index, int color, int set, int isDefault) {
    for (int i = 0; i < 4; i++) {
        mColorIndex = index;
        mColor = color;
        mColorSet = set;
        mIsDefaultSet = isDefault;
        mUnk20C = -1;
        DressProtector(playerType, chara, i, 1, Inventory::instance_->GetPlayerStatusInfo(playerType).IsHiddenArmor(i),
                       16);
    }
}

inline void CosEditProtector::ApplyColor(int color, CharaTask* chara, int playerType) {
    int index = GetPaletteColorIndex(mPaletteCursor);
    const CostumeEditParamEx& colors = Inventory::instance_->GetColors(playerType);
    if (index < 0 || color != colors.mColorNos[index]) {
        SetColor(playerType, chara, index, color, -1, 0);
    }
}

inline void CosEditProtector::SetEffect(int playerType, CharaTask* chara, unsigned char effect) {
    if (chara != 0) {
        chara->GetStatus()->mArmorEffect = effect;
    }
    Inventory::instance_->GetPlayerStatusInfo(playerType).mArmorEffect = effect;
}

// 0x801D54C0
void CosEditProtector::ExecColorMenu() {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        CostumeEditChara* chara = GetEditChara();
        PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(chara->mPlayerType);
        switch (mColorSelectCursor) {
            case 0:
            case 1:
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                if (db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                       equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
                    MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_CHANGE_OPTION));
                    PlaySystemSe(11);
                    return;
                }
                mPaletteCursor = mColorSelectCursor;
                ChangeState(STATE_COLOR);
                break;
            case 8:
                ChangeState(STATE_EFFECT);
                break;
            case 9:
                if (db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                       equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
                    MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_CHANGE_OPTION));
                    PlaySystemSe(11);
                    return;
                }
                if (!GameTask::instance_->GetGlobalFlag(TUTORIAL_INVISIBLE_DYE)) {
                    GameTask::instance_->SetGlobalFlag(TUTORIAL_INVISIBLE_DYE, 1, 0);
                }
                if (Inventory::instance_->GetInvisibleItemNum(0) > 0 ||
                    Inventory::instance_->GetInvisibleItemNum(1) > 0) {
                    ChangeState(STATE_HIDE_ARMOR);
                } else {
                    PlaySystemSe(11);
                    return;
                }
                break;
            case 10:
                if (db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                       equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
                    MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_CHANGE_OPTION));
                    PlaySystemSe(11);
                    return;
                }
                ListParts();
                if (mPartsLines[0].size() == 0) {
                    MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_NONE_CHANGE_OPTION));
                    PlaySystemSe(11);
                    return;
                }
                ChangeState(STATE_PARTS);
                break;
            case 11:
                if (db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                       equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
                    MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_CHANGE_OPTION));
                    PlaySystemSe(11);
                    return;
                }
                ChangeState(STATE_COLOR_LOAD);
                break;
            case 12:
                if (db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                                       equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
                    MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_CHANGE_OPTION));
                    PlaySystemSe(11);
                    return;
                }
                ChangeState(STATE_COLOR_SAVE);
                break;
        }
        PlaySystemSe(10);
        PlaySystemSe(1);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        if (mIsColorPage == 0) {
            PlaySystemSe(2);
            PlaySystemSe(10);
            ChangeState(STATE_SELECT);
        } else {
            PlaySystemSe(2);
            ChangeState(STATE_CLOSE);
            if (atn::SoundManager::instance_ != 0) {
                atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_BGM, 0,
                                                               atn::SoundManager::PAUSE_CAMP_MENU, 30);
                atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_ENV, 0,
                                                               atn::SoundManager::PAUSE_CAMP_MENU, 15);
            }
        }
    } else {
        int old = mCursor;
        MoveCursorGrid(1, 3);
        if (old != mCursor) {
            mColorSelectCursor = mCursor;
        }
    }
}

// 0x801D59A8
void CosEditProtector::ExecPaletteSelect() {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        PlaySystemSe(1);
        ChangeState(STATE_COLOR);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        PlaySystemSe(10);
        ChangeState(STATE_COLOR_MENU);
    } else {
        int old = mCursor;
        MoveCursorHorizontal(1, 3);
        if (old != mCursor) {
            mPaletteCursor = mCursor;
        }
    }
}

// 0x801D5AB0: takes the colors from a saved or a default set
void CosEditProtector::ExecColorSetLoad() {
    if (mLoadSetAsked != 0) {
        mLoadSetAsked = 0;
        if (MenuCommonTask::instance_->mQuestionCursor == 0) {
            int playerType = GetEditChara()->mPlayerType;
            CharaTask* chara = GetEditChara()->mChara;
            int set;
            if (mIsDefaultSets == 1) {
                set = mDefaultSets[mDefaultSetCursor].mIndex;
            } else {
                set = mSetCursor;
            }
            SetColor(playerType, chara, -1, -1, set, mIsDefaultSets == 1);
            mLoadSetDone = 1;
            PlaySystemSe(15);
        } else {
            PlaySystemSe(2);
        }
        return;
    }
    if (mLoadSetDone != 0) {
        MenuCommonTask::instance_->OpenMessage(GameTextList::instance_->GetText(ID_COLOR_CHANGE));
        mLoadSetDone = 0;
        return;
    }

    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        int playerType = GetEditChara()->mPlayerType;
        PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
        if (db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                               equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
            MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_CHANGE_OPTION));
            PlaySystemSe(11);
        } else if (mIsDefaultSets == 1) {
            if (mDefaultSetCursor < (int)mDefaultSets.size()) {
                MenuCommonTask::instance_->SetCheckMessage(4, 1);
                mLoadSetAsked = 1;
                PlaySystemSe(1);
            } else {
                PlaySystemSe(11);
            }
        } else if (Inventory::instance_->mSavedColors[mSetCursor].mColorNos[0] < 0) {
            MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_EMPTY_PRESET_COLOR));
            PlaySystemSe(11);
        } else {
            MenuCommonTask::instance_->SetCheckMessage(4, 1);
            mLoadSetAsked = 1;
            PlaySystemSe(1);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        PlaySystemSe(10);
        ChangeState(STATE_COLOR_MENU);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_ONE)) {
        mIsDefaultSets = 0;
        PlaySystemSe(18);
        mCursor = mSetCursor;
        UpdateColorSetList();
        mSetCursor = mCursor;
        DrawCursor();
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_TWO)) {
        mIsDefaultSets = 1;
        PlaySystemSe(18);
        mCursor = mDefaultSetCursor;
        UpdateColorSetList();
        mDefaultSetCursor = mCursor;
        DrawCursor();
    } else {
        int old = mCursor;
        int oldTop = mTop;
        MoveCursorGrid(1, 3);
        if (old != mCursor) {
            if (mIsDefaultSets == 1) {
                mDefaultSetCursor = mCursor;
            } else {
                mSetCursor = mCursor;
            }
        }
        if (oldTop != mTop) {
            UpdateColorSetList();
        }
    }
}

// 0x801D5F04: saves the colors as a set
void CosEditProtector::ExecColorSetSave() {
    if (mLoadSetAsked != 0) {
        mLoadSetAsked = 0;
        if (MenuCommonTask::instance_->mQuestionCursor == 0) {
            int playerType = db::GetPlayerTypeFromCharaId(GetEditChara()->mChara->GetCharaId());
            const CostumeEditParamEx& colors = Inventory::instance_->mColors[playerType];
            CostumeEditParamEx& set = Inventory::instance_->mSavedColors[mSaveSetCursor];
            for (int i = 0; i < 8; i++) {
                set.mColorNos[i] = colors.mColorNos[i];
            }
            MenuCommonTask::instance_->OpenMessage(GameTextList::instance_->GetText(ID_SAVE_END));
            UpdateColorSetList();
            PlaySystemSe(12);
        } else {
            PlaySystemSe(2);
        }
        return;
    }

    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        int playerType = GetEditChara()->mPlayerType;
        PlayerEquipInfo& equipment = Inventory::Order()->GetEquipInfo(playerType);
        if (db::IsArmorDress(db::GetEquipParam(EquipParam::CATEGORY_UPPER,
                                               equipment.mArmor[EquipParam::CATEGORY_UPPER].mNumber))) {
            MenuCommonTask::GetInstance()->OpenMessage(GetMenuText(1, ID_CAMP_CANT_CHANGE_OPTION));
            PlaySystemSe(11);
        } else {
            MenuCommonTask::instance_->SetCheckMessage(3, 1);
            mLoadSetAsked = 1;
            PlaySystemSe(1);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        PlaySystemSe(10);
        ChangeState(STATE_COLOR_MENU);
    } else {
        int old = mCursor;
        int oldTop = mTop;
        MoveCursorGrid(1, 3);
        if (old != mCursor) {
            mSaveSetCursor = mCursor;
        }
        if (oldTop != mTop) {
            UpdateColorSetList();
        }
    }
}

// 0x801D6188: chooses a color
void CosEditProtector::ExecColorSelect() {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        ColorIcon* icon = GetCursorIcon();
        if (icon != 0) {
            if (icon->mIsOwned != 0) {
                ApplyColor(icon->mNumber, GetEditChara()->GetChara(), GetEditChara()->GetPlayerType());
                PlaySystemSe(15);
            } else {
                PlaySystemSe(11);
            }
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        ChangeState(STATE_COLOR_MENU);
        PlaySystemSe(2);
    } else {
        MoveTableCursor(&mColorColumn, &mColorRow, 8, 8, 64);
    }
}

// 0x801D6390: chooses an effect
void CosEditProtector::ExecEffectSelect() {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        ColorIcon* icon = GetCursorIcon();
        if (icon != 0) {
            if (icon->mIsOwned != 0) {
                int playerType = GetEditChara()->GetPlayerType();
                CharaTask* chara = GetEditChara()->mChara;
                if (icon->mNumber == 31) {
                    SetEffect(playerType, chara, 0);
                } else {
                    SetEffect(playerType, chara, icon->mNumber + 1);
                }
                PlaySystemSe(16);
            } else {
                PlaySystemSe(11);
            }
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        ChangeState(STATE_COLOR_MENU);
        PlaySystemSe(2);
    } else {
        MoveTableCursor(&mEffectColumn, &mEffectRow, 8, 4, 32);
    }
}

// 0x801D6560: shows or hides parts of the armor
void CosEditProtector::ExecPartsSelect() {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mPartsLines[0].size() != 0) {
            int category = mPartsLines[0][mCursor].mCategory;
            int no = mPartsLines[0][mCursor].mNumber;
            db::CostumeEditInfo* info = GetEditInfo(category);
            CostumeEditParam* param = GetEditParam(category);
            Protector* protector = GetEditChara()->mChara->GetProtector(category);
            db::OptionList* list = GetOptionList(protector->GetEquipParam()->mType, category);
            if (param != 0 && list != 0) {
                db::OptionName& option = list->mOptions[no];
                for (unsigned int i = 0; i < 3; i++) {
                    if (option.mNameCrcs[i] != 0) {
                        int index = GetOptionIndex(info, option.mNameCrcs[i]);
                        if (index >= 0) {
                            param->ToggleOption(index);
                            protector->ResetEditParam(protector->mSlot, param);
                        }
                    }
                }
            }
            PlaySystemSe(15);
            UpdatePartsList(mPartsCursor);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        PlaySystemSe(10);
        ChangeState(STATE_COLOR_MENU);
    } else {
        int old = mCursor;
        MoveListCursor(&mCursor, &mTop, mItemNum, mRowNum, 1, 3);
        if (old != mCursor) {
            mPartsCursor = mCursor;
            UpdatePartsList(mCursor);
        }
    }
}

// 0x801D6754: takes off the armor
void CosEditProtector::ExecArmorHide() {
    atn::Pad* pad = atn::Pad::GetInstance();
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        int playerType = GetEditChara()->GetPlayerType();
        CharaTask* chara = GetEditChara()->GetChara();
        int isPossible = 0;
        switch (mNakedCursor) {
            case HIDE_UPPER:
                if (Inventory::Order()->GetInvisibleItemNum(0) > 0) {
                    isPossible = 1;
                }
                break;
            case HIDE_LOWER:
                if (Inventory::Order()->GetInvisibleItemNum(1) > 0) {
                    isPossible = 1;
                }
                break;
            case HIDE_BOTH:
                if (Inventory::Order()->GetInvisibleItemNum(0) > 0 &&
                    Inventory::Order()->GetInvisibleItemNum(1) > 0) {
                    isPossible = 1;
                }
                break;
            case HIDE_NONE:
                isPossible = 1;
                break;
        }
        if (isPossible) {
            PlaySystemSe(15);
            HideArmor(playerType, chara, mNakedCursor);
        } else {
            PlaySystemSe(11);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        ChangeState(STATE_COLOR_MENU);
    } else {
        int old = mCursor;
        MoveCursorVertical(1, 3);
        if (old != mCursor) {
            mNakedCursor = mCursor;
        }
    }
}

// 0x801D694C
void CosEditProtector::HideArmor(int playerType, CharaTask* chara, int kind) {
    int hideUpper = 0;
    int hideLower = 0;
    if (kind == HIDE_UPPER) {
        hideUpper = 1;
        hideLower = 0;
    } else if (kind == HIDE_LOWER) {
        hideUpper = 0;
        hideLower = 1;
    } else if (kind == HIDE_BOTH) {
        hideUpper = 1;
        hideLower = 1;
    } else if (kind == HIDE_NONE) {
        hideUpper = 0;
        hideLower = 0;
    }
    CharaStatus& status = Inventory::instance_->GetPlayerStatusInfo(playerType);
    if (hideUpper != status.IsHiddenArmor(EquipParam::CATEGORY_UPPER)) {
        DressProtector(playerType, chara, EquipParam::CATEGORY_UPPER, 0, hideUpper, 16);
        DressProtector(playerType, chara, EquipParam::CATEGORY_UPPER_2, 0, hideUpper, 16);
    }
    if (hideLower != status.IsHiddenArmor(EquipParam::CATEGORY_LOWER)) {
        DressProtector(playerType, chara, EquipParam::CATEGORY_LOWER, 0, hideLower, 16);
        DressProtector(playerType, chara, EquipParam::CATEGORY_LOWER_2, 0, hideLower, 16);
    }
}

// 0x801D6A88
int CosEditProtector::IsColorPage() {
    switch (mState) {
        case STATE_COLOR_MENU:
        case STATE_PALETTE:
        case STATE_COLOR_LOAD:
        case STATE_COLOR_SAVE:
        case STATE_COLOR:
        case STATE_EFFECT:
        case STATE_PARTS:
        case STATE_HIDE_ARMOR:
            return 1;
    }
    return 0;
}

// 0x801D6AB0: lists the parts that can be shown and hidden
void CosEditProtector::ListParts() {
    int page = 0;
    mPartsLines[0].clear();
    mPartsLines[1].clear();
    int categories[4] = {0, 2, 3, 1};
    for (int i = 0; i < 4; i++) {
        int category = categories[i];
        Protector* protector = GetEditProtector(category);
        if (protector->mHidden == 0) {
            db::CostumeEditInfo* info = GetEditInfo(category);
            db::OptionList* list = GetOptionList(protector->GetEquipParam()->mType, category);
            for (int j = 0; j < list->mNum; j++) {
                db::OptionName& option = list->mOptions[j];
                if (option.mFree != 0) {
                    int isShown = 0;
                    for (unsigned int k = 0; k < 3; k++) {
                        if (option.mNameCrcs[k] != 0) {
                            int index = GetOptionIndex(info, option.mNameCrcs[k]);
                            if (info->mOptions[index].mVisible != 0) {
                                isShown = 1;
                            }
                        }
                    }
                    if (isShown) {
                        PartsLine line;
                        line.mCategory = category;
                        line.mNumber = j;
                        if (!mPartsLines[page].full()) {
                            mPartsLines[page].push_back(line);
                        }
                    }
                }
            }
        }
    }
}

// 0x801D6C1C: fills the list of the parts
void CosEditProtector::UpdatePartsList(int index) {
    int page = 0;
    mItemNum = mPartsLines[page].size();
    mRowNum = 13;
    if (mCursor >= mItemNum) {
        index = mItemNum - 1 < 0 ? 0 : mItemNum - 1;
        mCursor = index;
    }
    if (mItemNum <= mRowNum) {
        mTop = 0;
    }
    if (mItemNum >= mRowNum && mItemNum - 1 <= mRowNum + mTop - 1) {
        mTop = mItemNum - mRowNum;
    }
    if (mBoards[2].mBase != 0) {
        atn::D2A_Task* task = mBoards[2].mBase->GetModel();
        if (index >= 0 && index < mItemNum) {
            const PartsLine& line = mPartsLines[page][index];
            if (line.mCategory == EquipParam::CATEGORY_UPPER || line.mCategory == EquipParam::CATEGORY_UPPER_2) {
                int playerType = GetEditChara()->mPlayerType;
                SetEquipItem(playerType, task, 2);
            } else {
                int playerType = GetEditChara()->mPlayerType;
                SetEquipItem(playerType, task, 3);
            }
        } else {
            int playerType = GetEditChara()->mPlayerType;
            SetEquipItem(playerType, task, -1);
        }
    }

    int playerType = GetEditChara()->mPlayerType;
    atn::Vector4 uv;
    for (int i = 0; i < mRowNum; i++) {
        atn::D2A_TaskInstanceBase<32, 8>* task = mBoards[2].mLines[i]->GetModel();
        int no = mTop + i;
        if (no >= 0 && no < (int)mPartsLines[page].size()) {
            int category = mPartsLines[page][no].mCategory;
            Protector* protector = GetEditProtector(category);
            CostumeEditParam* param = GetEditParam(category);
            db::CostumeEditInfo* info = GetEditInfo(category);
            db::OptionList* options = GetOptionList(protector->GetEquipParam()->mType, category);
            int optionNo = mPartsLines[page][no].mNumber;
            const db::OptionName* opt = &options->mOptions[optionNo];
            task->SetVariableString("item01", opt->mName.c_str());
            int isShown = 1;
            if (param != 0) {
                const db::OptionName& optionName = options->mOptions[optionNo];
                for (unsigned int j = 0; j < 3; j++) {
                    if (optionName.mNameCrcs[j] != 0) {
                        unsigned int mask = 1 << GetOptionIndex(info, optionName.mNameCrcs[j]);
                        if ((param->mOptions & mask) != mask) {
                            isShown = 0;
                        }
                    }
                }
            }
            if (isShown) {
                task->SetTimer(1.0f);
                task->SetVariableFloat("check", 1.0f);
            } else {
                task->SetTimer(3.0f);
                task->SetVariableFloat("check", 0.0f);
            }
            int slot = category;
            if (category == EquipParam::CATEGORY_UPPER_2) {
                slot = EquipParam::CATEGORY_UPPER;
            } else if (category == EquipParam::CATEGORY_LOWER_2) {
                slot = EquipParam::CATEGORY_LOWER;
            }
            int id = db::GetItemIdByArmor(GetEquippedArmor(playerType, slot));
            int cell = Inventory::instance_->GetIconCell(id);
            uv = Inventory::instance_->GetIconUv(cell);
            task->SetVariableUv("iconUv01", uv);
        } else {
            task->SetTimer(0.0f);
        }
    }
}

// 0x801D6F84: numbers the lines of the list of color sets
void CosEditProtector::UpdateColorSetList() {
    if (mIsDefaultSets == 0) {
        mItemNum = 10;
        mRowNum = 10;
        int last = mItemNum - 1;
        mCursor = MAX(0, MIN(mCursor, last));
    } else {
        mItemNum = mDefaultSets.size();
        mRowNum = mDefaultSets.size();
        int last = mItemNum - 1;
        mCursor = MAX(0, MIN(mCursor, last));
    }
    GetEditChara();  // the result is not used
    for (int i = 0; i < 10; i++) {
        atn::D2A_TaskInstanceBase<32, 8>* task = mBoards[1].mLines[i]->GetModel();
        if (i < mItemNum) {
            wchar_t text[64];
            atn::swprintf(text, L"%02d", i + 1);
            task->SetVariableString("setName", text);
            task->SetTimer(1.0f);
        } else {
            task->SetTimer(0.0f);
        }
    }
}

// 0x801D70EC
void CosEditProtector::SetPaletteColors(atn::D3Anime* anime) {
    if (anime == 0 || anime->GetModel() == 0) {
        return;
    }
    atn::D2A_Task* task = anime->GetModel();
    atn::D2ARect rect;
    task->UpdateParts();
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            ColorIcon& icon = mColorTable[i][j];
            icon.mIsOwned = 0;
            const db::ColorPalette* color = db::GetColorPalette(icon.mNumber);
            if (icon.mIcon != 0 && icon.mIconNone != 0) {
                char name[0x40];
                sprintf(name, "slt_palette%d%d", j, i);
                rect = task->GetRect(name);
                icon.mIcon->GetModel()->SetVariableRect("base_pos", rect);
                icon.mIconNone->GetModel()->SetVariableRect("base_pos", rect);
                if (color != 0) {
                    icon.mIcon->GetModel()->SetVariableColor("paletteColor", 255.0f * (0.25f * color->mColor.r),
                                                              255.0f * (0.25f * color->mColor.g),
                                                              255.0f * (0.25f * color->mColor.b));
                    int id = Inventory::instance_->GetColorItemId(icon.mNumber);
                    if (Inventory::instance_->GetItemNum(id) > 0 || id == 0) {
                        icon.mIsOwned = 1;
                    }
                } else {
                    icon.mIsOwned = 1;
                }
                icon.mIcon->GetModel()->SetVariableFloat("unlock", icon.mIsOwned);
                icon.mIconNone->GetModel()->SetVariableFloat("unlock", icon.mIsOwned);
            }
        }
    }
}

// 0x801D7354
void CosEditProtector::SetPaletteEffects(atn::D3Anime* anime) {
    if (anime == 0 || anime->GetModel() == 0) {
        return;
    }
    atn::D2A_Task* task = anime->GetModel();
    atn::D2ARect rect;
    task->UpdateParts();
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 4; j++) {
            ColorIcon& icon = mEffectTable[i][j];
            icon.mIsOwned = 0;
            const db::ColorPalette* color = GetEffectPalette(icon.mNumber);
            if (icon.mIcon != 0 && icon.mIconNone != 0) {
                char name[0x40];
                sprintf(name, "slt_palette%d%d", j, i);
                rect = task->GetRect(name);
                icon.mIcon->GetModel()->SetVariableRect("base_pos", rect);
                icon.mIconNone->GetModel()->SetVariableRect("base_pos", rect);
                if (color != 0) {
                    int id = Inventory::instance_->GetEffectColorItemId(icon.mNumber);
                    if (Inventory::instance_->GetItemNum(id) > 0 || icon.mNumber == 31) {
                        icon.mIsOwned = 1;
                    }
                } else {
                    icon.mIsOwned = 1;
                }
                icon.mIcon->GetModel()->SetVariableFloat("unlock", icon.mIsOwned);
                icon.mIconNone->GetModel()->SetVariableFloat("unlock", icon.mIsOwned);
            }
        }
    }
}

// 0x801D7560
void CosEditProtector::SetChosenColors(int playerType, CharaStatus* status, LayoutPart* part, atn::D3Anime* anime) {
    if (part == 0 || anime == 0 || anime->GetModel() == 0) {
        return;
    }
    ShowColorSet(&Inventory::instance_->mColors[playerType], mColorIcons, part, anime, -1);
    mColorIcons[8]->SetVisible(0);

    char name[0x40];
    sprintf(name, "palette%02d", 8);
    atn::D2A_Task* task = anime->GetModel();
    int effect = status->mArmorEffect - 1;
    atn::D3AnimeInstance* icon = effect >= 0 ? mEffectIcons[effect] : 0;
    if (icon != 0 && icon->GetModel() != 0) {
        icon->SetVisible(1);
        PlaceAnime(part, icon, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
        atn::D2ARect rect = task->GetRect(name);
        icon->GetModel()->SetVariableRect("base_pos", rect);
    }
    if (mColorIconNone->GetModel() != 0) {
        mColorIconNone->SetVisible(1);
        PlaceAnime(part, mColorIconNone, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
        atn::D2ARect rect = task->GetRect(name);
        mColorIconNone->GetModel()->SetVariableRect("base_pos", rect);
        if (effect > 0) {
            mColorIconNone->GetModel()->SetVariableFloat("unlock", 1.0f);
        } else {
            mColorIconNone->GetModel()->SetVariableFloat("unlock", 0.0f);
        }
    }
}

template <class T>
void CosEditProtector::SetColorIcons(CostumeEditParamEx* colors, atn::D3AnimeInstance** icons, LayoutPart* part,
                                     T* anime, int playerType) {
    if (icons == 0) {
        return;
    }
    atn::Vector4 uv(1.0f, 1.0f, 1.0f, 1.0f);
    if (playerType >= 0) {
        const db::CharaIdTable* chara = GetCharaIdTableFromPlayerType(playerType);
        int face = chara != 0 ? chara->mFaceNo : 0;
        if (face > 0) {
            int x = (face - 1) % 4;
            int y = (face - 1) / 4;
            uv = atn::Vector4(0.25f * x, 0.5f * y, 0.25f * (x + 1), 0.5f * (y + 1));
        }
    }
    anime->GetModel()->SetVariableUv("uv0001", uv);
    anime->GetModel()->SetVariableUv("mask_uv0001", uv);
    for (int i = 0; i < 8; i++) {
        atn::D3AnimeInstance* icon = icons[i];
        icon->SetVisible(1);
        PlaceAnime(part, icon, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
        char name[0x40];
        sprintf(name, "palette%02d", i);
        atn::D2ARect rect = anime->GetModel()->GetRect(name);
        icon->GetModel()->SetVariableRect("base_pos", rect);
        const db::ColorPalette* color = db::GetColorPalette(colors->mColorNos[GetPaletteColorIndex(i)]);
        if (color != 0) {
            icon->GetModel()->SetVariableFloat("unlock", 1.0f);
            icon->GetModel()->SetVariableColor("paletteColor", 255.0f * (0.25f * color->mColor.r),
                                               255.0f * (0.25f * color->mColor.g), 255.0f * (0.25f * color->mColor.b));
        } else {
            icon->GetModel()->SetVariableFloat("unlock", 0.0f);
        }
    }
    icons[8]->SetVisible(0);
}

// 0x801D77A0
void CosEditProtector::ShowColorSet(CostumeEditParamEx* colors, atn::D3AnimeInstance** icons, LayoutPart* part,
                                    atn::D3AnimeInstance* anime, int playerType) {
    SetColorIcons(colors, icons, part, anime, playerType);
}

// The same for the other kind of layout. Inlined in 0x801D7560 and removed by the linker; the place of the two template
// functions after 0x801D77A0 shows that it is here.
void CosEditProtector::ShowColorSet(CostumeEditParamEx* colors, atn::D3AnimeInstance** icons, LayoutPart* part,
                                    atn::D3Anime* anime, int playerType) {
    SetColorIcons(colors, icons, part, anime, playerType);
}

// 0x801D7DE8
void CosEditProtector::MoveTableCursor(int* column, int* row, int columnNum, int rowNum, int num) {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
        --*row;
        if (*row < 0) {
            *row = rowNum - 1;
        }
        if (num <= *column + *row * columnNum) {
            --*row;
        }
        PlaySystemSe(3);
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
        ++*row;
        if (num <= *column + *row * columnNum) {
            ++*row;
        }
        if (*row >= rowNum) {
            *row = 0;
        }
        PlaySystemSe(3);
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
        ++*column;
        if (*column >= columnNum) {
            *column = 0;
        }
        if (num <= *column + *row * columnNum) {
            *column = 0;
        }
        PlaySystemSe(3);
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
        --*column;
        if (*column < 0) {
            *column = columnNum - 1;
            if (num <= *column + *row * columnNum) {
                *column = num % columnNum - 1;
            }
        }
        PlaySystemSe(3);
    }
}

// 0x801D8040
CosEditProtector::ColorIcon* CosEditProtector::GetCursorColor() {
    return &mColorTable[mColorColumn][mColorRow];
}

// 0x801D8060
CosEditProtector::ColorIcon* CosEditProtector::GetCursorEffect() {
    return &mEffectTable[mEffectColumn][mEffectRow];
}
