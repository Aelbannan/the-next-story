#include "CosEditProtector.h"

#include <stdio.h>

#include "CampCommon.h"
#include "CharaTask.h"
#include "CostumeEditChara.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "db/CharaParam.h"
#include "db/ColorPalette.h"
#include "db/EquipParam.h"
#include "db/Item.h"

enum { BOARD_NUM = 11, BOARD_MOTION_NUM = 13 };

static const NewCampPartsBase::PartName sBoardNames[BOARD_NUM] = {
    {"protector_in_board12_0001", "equip_logo.d2a", false},
    {"protector_in_board10_0002", "", false},
    {"protector_in_board13_0001", "", false},
    {"protector_in_board10_0003", "", false},
    {"protector_in_board16_0001", "", false},
    {"protector_in_board18_0001", "", false},
    {"protector_in_board05_0001", "", false},
    {"protector_in_board14_0001", "equip_logo2.d2a", false},
    {"protector_in_board15_0001", "", false},
    {"protector_in_board17_0001", "", false},
    {"protector_in_board18_0002", "", false},
};

static const char* const sLocatorSetName = "protector_in_board";

// The last two belong to the boards that disappear and appear.
// The empty names are "\0": the game has a second empty string of its own for them in .sdata2.
static const NewCampPartsBase::MotionName sMotionNames[BOARD_MOTION_NUM] = {
    {"protector_in_board12", "\0"},
    {"protector_in_board10", "\0"},
    {"protector_in_board13", "\0"},
    {"protector_in_board10", "\0"},
    {"protector_in_board16", "\0"},
    {"protector_in_board18", "\0"},
    {"protector_in_board05", "protector_in_board05_0001.motion"},
    {"protector_in_board14", "\0"},
    {"protector_in_board15", "\0"},
    {"protector_in_board17", "\0"},
    {"protector_in_board18", "\0"},
    {"protector_in_board10", "protector_in_board10_0011.motion"},
    {"protector_in_board13", "protector_in_board13_0001.motion"},
};

static const char* const sSelectTextNames[5] = {
    "lw_list_text_message_0001", "lw_list_text_message_0002", "lw_list_text_message_0003",
    "lw_list_text_message_0004", "lw_list_text_message_0005",
};

static const char* const sColorTextNames[13] = {
    "lw_list_text_body",     "lw_list_text_bodysub",   "lw_list_text_armor",          "lw_list_text_accessories",
    "lw_list_text_pants",    "lw_list_text_boots",     "lw_list_text_legarmor",       "lw_list_text_legaccessories",
    "lw_list_text_effect",   "lw_list_text_toumei",    "lw_list_text_patuhazusi",     "lw_list_text_load",
    "lw_list_text_save",
};

// How a board is played, sizeof 0x14. The type name is descriptive.
struct BoardParam {
    float mStartFrame;    // +0x00, first frame of its layout
    float mUnk04;         // +0x04, never used
    float mUnk08;         // +0x08, never used
    int mIsAnimated;      // +0x0C, its motion runs while the page is open
    int mMovesWithParts;  // +0x10, it moves with mPartsOffset
};

static const BoardParam sBoardParams[BOARD_MOTION_NUM] = {
    {0.0f, 0.0f, 0.0f, 1, 1}, {4.0f, 4.0f, 4.0f, 1, 1}, {1.0f, 0.0f, 0.0f, 0, 1}, {0.0f, 0.0f, 0.0f, 1, 1},
    {0.0f, 0.0f, 0.0f, 1, 1}, {0.0f, 0.0f, 0.0f, 1, 1}, {0.0f, 0.0f, 0.0f, 1, 0}, {0.0f, 0.0f, 0.0f, 1, 1},
    {4.0f, 4.0f, 4.0f, 1, 1}, {1.0f, 0.0f, 0.0f, 0, 1}, {0.0f, 0.0f, 0.0f, 1, 1}, {0.0f, 0.0f, 0.0f, 0, 0},
    {0.0f, 0.0f, 0.0f, 0, 0},
};

// Where the boards are while colors are chosen.
static const atn::Vector3 sColorPosition(0.0f, -600.0f, 0.0f);

CosEditProtector* CosEditProtector::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) CosEditProtector(parent);
    }
    return 0;
}

CosEditProtector::CosEditProtector(NewCampTask* parent)
    : CosEditBase(parent),
      mArmorSort(SORT_VALUE),
      mWeaponSort(SORT_VALUE),
      mEquipFace(0),
      mPartsOffset(0.0f, 0.0f, 0.0f),
      mLoadSetAsked(0),
      mLoadSetDone(0),
      mSelectCursor(SELECT_WEAPON),
      mUnk1B9C(0),
      mColorSelectCursor(0),
      mSetCursor(0),
      mDefaultSetCursor(0),
      mSaveSetCursor(0),
      mIsDefaultSets(0),
      mPartsCursor(0),
      mPaletteCursor(0),
      mBestCursor(BEST_ALL),
      mNakedCursor(HIDE_UPPER),
      mBestPlayerType(-1),
      mHasEnoughArmor(0) {
    mCameraOfs43 = atn::Vector3(-10.0f, 0.0f, 20.0f);
    mFolderName = "equip_board";
    mPartNum = BOARD_NUM;
    if (mPartNum > 0) {
        mParts.reset(new (MEMORY_TAG_1, "", "", 0) LayoutPart[BOARD_NUM]);
        mMotions.reset(new (MEMORY_TAG_1, "", "", 0) PartMotion[BOARD_MOTION_NUM]);
        CreateParts(BOARD_NUM, mParts.get(), sBoardNames, 1, 0);
        LoadPartsMotions(BOARD_MOTION_NUM, mMotions.get(), sMotionNames);
    }

    mEquipSelect = atn::D3Anime::SetTask(this, "data/d2anime/equip_select.d2a", 1);
    mEquipSelect->SetTaskPause(1);
    mProtectorListParts = atn::D3Anime::SetTask(this, "data/d2anime/protector_list_parts.d2a", 1);
    mProtectorListParts->SetTaskPause(1);
    mProtectorListBase = atn::D3Anime::SetTask(this, "data/d2anime/protector_list_base.d2a", 1);
    mProtectorListBase->SetTaskPause(1);
    mEquipColorSelect = atn::D3Anime::SetTask(this, "data/d2anime/equip_color_select.d2a", 1);
    mEquipColorSelect->SetTaskPause(1);
    mEquipColorPalette = atn::D3Anime::SetTask(this, "data/d2anime/equip_color_palette.d2a", 1);
    mEquipColorPalette->SetTaskPause(1);
    mEquipEffectPalette = atn::D3Anime::SetTask(this, "data/d2anime/equip_effect_palette.d2a", 1);
    mEquipEffectPalette->SetTaskPause(1);
    mEquipStatus = atn::D3Anime::SetTask(this, "data/d2anime/equip_status.d2a", 1);
    mEquipStatus->SetTaskPause(1);
    mCampStatus = atn::D3Anime::SetTask(this, "data/d2anime/camp_status.d2a", 1);
    mCampStatus->SetTaskPause(1);
    mCampSort = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_sort.d2a", 0);
    mCampSort->SetTaskPause(1);
    mCampSortAnime = atn::D3Anime::SetTask(this, "/data/d2anime/camp_sort.d2a", 1);
    mCampSortAnime->SetTaskPause(1);
    mCampCharaSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_chara_select.d2a", 0);
    mCampCharaSelect->SetTaskPause(1);
    mCampCharaSelect2 = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_chara_select2.d2a", 0);
    mCampCharaSelect2->SetTaskPause(1);
    mColorIconCursor = atn::D3Anime::SetTask(this, "data/d2anime/equip_color_icon_cursor.d2a", 1);
    mColorIconCursor->SetTaskPause(1);
    for (int i = 0; i < 9; i++) {
        mColorIcons[i] = atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon.d2a", 1);
        mColorIcons[i]->SetTaskPause(1);
    }
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 8; j++) {
            mSetColorIcons[i][j] = atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon.d2a", 1);
            mSetColorIcons[i][j]->SetTaskPause(1);
        }
    }
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            int no = i + j * 8;
            if (no < 64) {
                mColorTable[i][j].mIcon = atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon.d2a", 1);
                mColorTable[i][j].mIcon->SetTaskPause(1);
                mColorTable[i][j].mIconNone =
                    atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon_none.d2a", 1);
                mColorTable[i][j].mIconNone->SetTaskPause(1);
                mColorTable[i][j].mNumber = GetColorNoByPosition(no);
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 4; j++) {
            int no = i + j * 8;
            if (no == 31) {
                mEffectTable[i][j].mIcon =
                    atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon_def.d2a", 1);
                mEffectTable[i][j].mIcon->SetTaskPause(1);
                mEffectTable[i][j].mIconNone =
                    atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon_none.d2a", 1);
                mEffectTable[i][j].mIconNone->SetTaskPause(1);
                mEffectTable[i][j].mNumber = 31;
                mEffectIcons[no] = atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon_def.d2a", 1);
                mEffectIcons[no]->SetTaskPause(1);
            } else if (no < 32) {
                char name[0x100];
                sprintf(name, "data/d2anime/equip_color_%s.d2a", GetEffectColorName(no));
                mEffectTable[i][j].mIcon = atn::D3AnimeInstance::SetTask(this, name, 1);
                mEffectTable[i][j].mIcon->SetTaskPause(1);
                mEffectTable[i][j].mIconNone =
                    atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon_none.d2a", 1);
                mEffectTable[i][j].mIconNone->SetTaskPause(1);
                mEffectTable[i][j].mNumber = GetEffectNoByPosition(no);
                mEffectIcons[no] = atn::D3AnimeInstance::SetTask(this, name, 1);
                mEffectIcons[no]->SetTaskPause(1);
            }
            // BUG: made again in each turn, only the last one is used.
            mColorIconNone = atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_icon_none.d2a", 1);
            mColorIconNone->SetTaskPause(1);
        }
    }
    for (int i = 0; i < 5; i++) {
        mWeaponStatusUp[i] = atn::D3Anime::SetTask(this, "data/d2anime/weapon_status_up_loop.d2a", 1);
        mWeaponStatusUp[i]->SetTaskPause(1);
        mWeaponStatusDown[i] = atn::D3Anime::SetTask(this, "data/d2anime/weapon_status_down_loop.d2a", 1);
        mWeaponStatusDown[i]->SetTaskPause(1);
    }
    mEquipBestAnime = atn::D3Anime::SetTask(this, "/data/d2anime/equip_best.d2a", 1);
    mEquipBestAnime->SetTaskPause(1);
    mUnkB28 = 0.0f;
    mEquipBest = atn::D2A_Task::SetTask(this, "/data/d2anime/equip_best.d2a", 0);
    mEquipBest->SetTaskPause(1);
    mEquipNaked = atn::D2A_Task::SetTask(this, "/data/d2anime/equip_naked.d2a", 0);
    mEquipNaked->SetTaskPause(1);
    mState = STATE_SELECT;
    mUnk46C = atn::Vector3(10.0f, 15.0f, -30.0f);
    mXsca.LoadRequest("camera/ui/weapon_board_camera.xsca");
}

CosEditProtector::~CosEditProtector() {}

int CosEditProtector::IsLoading() {
    for (int i = 0; i < BOARD_MOTION_NUM; i++) {
        if (mMotions[i].mMotion.IsLoading()) {
            return 1;
        }
    }
    return 0;
}

int CosEditProtector::IsWaiting() {
    if (mLoadings.size() != 0 || mLoadWaitFrame > 0 || IsLoadingEquip()) {
        return 1;
    }
    return mState == STATE_BEST_ALL;
}

void CosEditProtector::SetMap(MapTask* map) {
    PlaceParts(map, mParts.get(), sBoardNames, mPartNum, sLocatorSetName);
    for (int i = 0; i < mPartNum; i++) {
        LayoutPart* part = &mParts[i];
        if (part->mAnime != 0) {
            part->mAnime->SetTaskPause(0);
            StartLayoutAnime(part->mAnime, 1, sBoardParams[i].mStartFrame, 0, 0.0f);
        }
    }

    mEquipSelect->SetTaskPause(0);
    mProtectorListParts->SetTaskPause(0);
    mProtectorListBase->SetTaskPause(0);
    mEquipColorSelect->SetTaskPause(0);
    mEquipColorPalette->SetTaskPause(0);
    mEquipEffectPalette->SetTaskPause(0);
    mEquipStatus->SetTaskPause(0);
    mCampStatus->SetTaskPause(0);
    mCampSort->SetTaskPause(0);
    mCampSortAnime->SetTaskPause(0);
    mCampCharaSelect->SetTaskPause(0);
    mCampCharaSelect2->SetTaskPause(0);
    for (int i = 0; i < 3; i++) {
        if (mBoards[i].mBase != 0) {
            mBoards[i].mBase->SetTaskPause(0);
        }
        if (mBoards[i].mScrollBar != 0) {
            mBoards[i].mScrollBar->SetTaskPause(0);
        }
        for (int j = 0; j < 13; j++) {
            mBoards[i].mLines[j]->SetTaskPause(0);
        }
    }
    mColorIconCursor->SetTaskPause(0);
    for (int i = 0; i < 9; i++) {
        mColorIcons[i]->SetTaskPause(0);
    }
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 8; j++) {
            mSetColorIcons[i][j]->SetTaskPause(0);
        }
    }
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            if (mColorTable[i][j].mIcon != 0) {
                mColorTable[i][j].mIcon->SetTaskPause(0);
            }
            if (mColorTable[i][j].mIconNone != 0) {
                mColorTable[i][j].mIconNone->SetTaskPause(0);
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 4; j++) {
            if (mEffectTable[i][j].mIcon != 0) {
                mEffectTable[i][j].mIcon->SetTaskPause(0);
            }
            if (mEffectTable[i][j].mIconNone != 0) {
                mEffectTable[i][j].mIconNone->SetTaskPause(0);
            }
        }
    }
    for (int i = 0; i < 32; i++) {
        if (mEffectIcons[i] != 0) {
            mEffectIcons[i]->SetTaskPause(0);
        }
    }
    if (mColorIconNone != 0) {
        mColorIconNone->SetTaskPause(0);
    }
    for (int i = 0; i < 5; i++) {
        mWeaponStatusUp[i]->SetTaskPause(0);
        mWeaponStatusUp[i]->SetVisible(0);
        mWeaponStatusDown[i]->SetTaskPause(0);
        mWeaponStatusDown[i]->SetVisible(0);
    }

    StartLayoutAnime(mEquipSelect, 1, 4.0f, 0, 0.0f);
    StartLayoutAnime(mProtectorListParts, 1, 4.0f, 0, 0.0f);
    StartLayoutAnime(mProtectorListBase, 1, 0.0f, 0, 0.0f);
    StartLayoutAnime(mEquipColorSelect, 1, 0.0f, 0, 0.0f);
    StartLayoutAnime(mEquipColorPalette, 1, 0.0f, 0, 0.0f);
    StartLayoutAnime(mEquipEffectPalette, 1, 0.0f, 0, 0.0f);
    StartLayoutAnime(mEquipStatus, 1, 0.0f, 0, 0.0f);
    StartLayoutAnime(mCampStatus, 1, 0.0f, 0, 0.0f);
    StartLayoutAnime(mCampSort, 1, 0.0f, 0, 1.0f);
    StartLayoutAnime(mCampSortAnime, 1, 0.0f, 0, 1.0f);
    StartLayoutAnime(mCampCharaSelect, 1, 0.0f, 0, 1.0f);
    StartLayoutAnime(mCampCharaSelect2, 1, 0.0f, 0, 1.0f);
    for (int i = 0; i < 3; i++) {
        if (mBoards[i].mBase != 0) {
            StartLayoutAnime(mBoards[i].mBase, 1, 0.0f, 0, 0.0f);
        }
        if (mBoards[i].mScrollBar != 0) {
            StartLayoutAnime(mBoards[i].mScrollBar, 1, 100.0f, 0, 0.0f);
        }
        for (int j = 0; j < 13; j++) {
            StartLayoutAnime(mBoards[i].mLines[j], 1, 0.0f, 0, 0.0f);
        }
    }
    StartLayoutAnime(mColorIconCursor, 1, 0.0f, 1, 1.0f);
    for (int i = 0; i < 9; i++) {
        StartLayoutAnime(mColorIcons[i], 1, 0.0f, 0, 0.0f);
    }
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 8; j++) {
            StartLayoutAnime(mSetColorIcons[i][j], 1, 0.0f, 0, 0.0f);
        }
    }
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            StartLayoutAnime(mColorTable[i][j].mIcon, 1, 0.0f, 0, 0.0f);
            StartLayoutAnime(mColorTable[i][j].mIconNone, 1, 0.0f, 0, 0.0f);
        }
    }
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 4; j++) {
            StartLayoutAnime(mEffectTable[i][j].mIcon, 1, 0.0f, 0, 0.0f);
            StartLayoutAnime(mEffectTable[i][j].mIconNone, 1, 0.0f, 0, 0.0f);
        }
    }
    for (int i = 0; i < 32; i++) {
        StartLayoutAnime(mEffectIcons[i], 1, 0.0f, 0, 0.0f);
    }
    StartLayoutAnime(mColorIconNone, 1, 0.0f, 0, 0.0f);
    StartLayoutAnime(mEquipBestAnime, 1, 0.0f, 0, -1.0f);
    StartLayoutAnime(mEquipBest, 1, 0.0f, 0, -1.0f);
    StartLayoutAnime(mEquipNaked, 1, 0.0f, 0, -1.0f);

    mCloseMotion = &mMotions[11];
    mOpenMotion = &mMotions[12];
    ChangeState(STATE_SELECT);
    SetBoard(0, 0);
}

void CosEditProtector::Open() {
    mState = STATE_SELECT;
    SetBoard(0, 0);
    mLoadSetAsked = 0;
    mLoadSetDone = 0;
    mSelectCursor = SELECT_WEAPON;
    mUnk1B9C = 0;
    mColorSelectCursor = 0;
    mSetCursor = 0;
    mDefaultSetCursor = 0;
    mSaveSetCursor = 0;
    mPartsCursor = 0;
    mPaletteCursor = 0;
    mBestCursor = BEST_ALL;
    mNakedCursor = HIDE_UPPER;
    mUnkB28 = 0.0f;
    mColorColumn = 0;
    mColorRow = 0;
    mEffectColumn = 0;
    mEffectRow = 0;
    mArmorSort = SORT_VALUE;
    mWeaponSort = SORT_VALUE;
    mDefaultSets.clear();
    for (int i = 0; i < 7; i++) {
        switch (i) {
            case db::PLAYER_TYPE_KANAN:
                if (GameTask::instance_->GetChapterNo() <= 109000 &&
                    GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_KANAN_JOINED) < 1) {
                    continue;
                }
                break;
            case db::PLAYER_TYPE_MANAMIA:
            case db::PLAYER_TYPE_JACKAL:
                if (GameTask::instance_->GetChapterNo() < 103000) {
                    continue;
                }
                break;
        }
        PlayerColor color;
        color.mIndex = i;
        color.mPlayerType = i;
        mDefaultSets.push_back(color);
    }
    if (mEquipBest != 0) {
        mEquipBest->SetTimer(0.0f);
        mEquipBest->SetTimerStep(-3.0f);
    }
    if (mEquipFace != 0) {
        mEquipFace->DeleteTask();
        mEquipFace = 0;
    }
    mEquipFace = atn::D2A_TaskInstance::SetTask(this, "data/d2anime/equip_face.d2a");
    mEquipFace->SetTaskPause(1);
    mEquipFace->SetVisible(false);
    mDoneMembers.clear();
}

void CosEditProtector::Close() {
    mPartsOffset = atn::constant::VEC3_ZERO;
    mUnkB28 = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        mMotions[i].mFrame = 0.0f;
    }
    DeleteCharas();
    if (mEquipFace != 0) {
        mEquipFace->DeleteTask();
        mEquipFace = 0;
    }
}

void CosEditProtector::EnterPage() {
    mMemberIndex = 0;
    if (mIsColorPage == 0) {
        mMember = &mCampTask->GetMember(0);
    } else {
        mMember = &mCampTask->mActiveMembers[0];
    }
    DeleteCharas();
    mRotationGoal = 0.0f;
    mRotation = 0.0f;
    CreateCharas(mMember);
    if (mIsColorPage == 0) {
        ChangeState(STATE_SELECT);
    } else {
        ChangeState(STATE_COLOR_MENU);
    }
    mArrow = 0.0f;
}

void CosEditProtector::ResetFrameOn() {
    float frameOn = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mIsInstance == 1) {
            if (mParts[i].mAnimeInstance != 0 && mParts[i].mAnimeInstance->GetModel() != 0) {
                mParts[i].mAnimeInstance->GetModel()->SetVariableFloat("frameOn", frameOn);
            }
        } else {
            if (mParts[i].mAnime != 0 && mParts[i].mAnime->GetModel() != 0) {
                mParts[i].mAnime->GetModel()->SetVariableFloat("frameOn", frameOn);
            }
        }
    }
    if (mEquipSelect != 0 && mEquipSelect->GetModel() != 0) {
        mEquipSelect->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
    if (mProtectorListParts != 0 && mProtectorListParts->GetModel() != 0) {
        mProtectorListParts->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
    if (mProtectorListBase != 0 && mProtectorListBase->GetModel() != 0) {
        mProtectorListBase->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
    if (mEquipColorSelect != 0 && mEquipColorSelect->GetModel() != 0) {
        mEquipColorSelect->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
    if (mEquipColorPalette != 0 && mEquipColorPalette->GetModel() != 0) {
        mEquipColorPalette->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
    if (mEquipEffectPalette != 0 && mEquipEffectPalette->GetModel() != 0) {
        mEquipEffectPalette->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
    if (mEquipStatus != 0 && mEquipStatus->GetModel() != 0) {
        mEquipStatus->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
    for (int i = 0; i < 3; i++) {
        if (mBoards[i].mBase != 0 && mBoards[i].mBase->GetModel() != 0) {
            mBoards[i].mBase->GetModel()->SetVariableFloat("frameOn", frameOn);
        }
    }
    if (mEquipBestAnime != 0 && mEquipBestAnime->GetModel() != 0) {
        mEquipBestAnime->GetModel()->SetVariableFloat("frameOn", frameOn);
    }
    if (mEquipNaked != 0) {
        mEquipNaked->SetVariableFloat("frameOn", frameOn);
    }
}

// Does the character have its own values. Those of the others are in the Inventory.
static bool HasOwnStatus(const CharaTask* chara) {
    return chara != 0 && !chara->IsNpc();
}

void CosEditProtector::DrawContents() {
    atn::Vector3 target = atn::constant::VEC3_ZERO;
    if (IsColorPage()) {
        target = sColorPosition;
    }
    mPartsOffset = atn::Lerp(mPartsOffset, target, 0.35f);
    mCharaOfs = atn::constant::VEC3_ZERO;
    if (IsColorPage()) {
        switch (mColorSelectCursor) {
            case 0:
            case 1:
            case 2:
            case 3:
                mCharaOfs = mCharaUpperOfs;
                break;
            case 4:
            case 5:
            case 6:
            case 7:
                mCharaOfs = mCharaLowerOfs;
                break;
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                mCharaOfs = mCharaZoomOfs;
                break;
        }
    }

    mEquipSelect->SetVisible(0);
    mProtectorListParts->SetVisible(0);
    mProtectorListBase->SetVisible(0);
    mEquipColorSelect->SetVisible(0);
    mEquipColorPalette->SetVisible(0);
    mEquipEffectPalette->SetVisible(0);
    for (int i = 0; i < 3; i++) {
        mBoards[i].mPart = -1;
        mBoards[i].mMotion = -1;
    }
    mPalettePart = -1;

    for (int i = 0; i < mPartNum; i++) {
        LayoutPart* part = &mParts[i];
        PartMotion* motion = &mMotions[i];
        float step = -1.0f;
        if (i == 1) {
            part->mAnime = 0;
            step = 0.5f;
            if (mIsBoardMove != 0) {
                switch (mLastBoardKind) {
                    case BOARD_LIST:
                        part->mAnime = mProtectorListParts;
                        mProtectorListParts->SetVisible(1);
                        break;
                    case BOARD_ARMOR:
                    case BOARD_WEAPON:
                        mBoards[0].mPart = 1;
                        mBoards[0].mMotion = 11;
                        break;
                    default:
                        part->mAnime = mEquipSelect;
                        mEquipSelect->SetVisible(1);
                        break;
                }
                motion = mCloseMotion;
            } else {
                switch (mBoardKind) {
                    case BOARD_LIST:
                        part->mAnime = mProtectorListParts;
                        mProtectorListParts->SetVisible(1);
                        break;
                    case BOARD_ARMOR:
                    case BOARD_WEAPON:
                        mBoards[0].mPart = 1;
                        mBoards[0].mMotion = 1;
                        break;
                    default:
                        part->mAnime = mEquipSelect;
                        mEquipSelect->SetVisible(1);
                        break;
                }
            }
        } else if (i == 2) {
            part->mAnime = 0;
            step = 0.5f;
            if (mIsBoardMove != 0) {
                switch (mBoardKind) {
                    case BOARD_LIST:
                        part->mAnime = mProtectorListParts;
                        mProtectorListParts->SetVisible(1);
                        break;
                    case BOARD_ARMOR:
                    case BOARD_WEAPON:
                        mBoards[0].mPart = 2;
                        mBoards[0].mMotion = 12;
                        break;
                    default:
                        part->mAnime = mEquipSelect;
                        mEquipSelect->SetVisible(1);
                        break;
                }
                motion = mOpenMotion;
            }
        } else if (i == 8) {
            part->mAnime = 0;
            step = 0.5f;
            if (mIsBoardMove != 0) {
                SetBoardLayout(part, mBoards, mLastBoardKind, 8, 11);
                motion = mCloseMotion;
            } else {
                SetBoardLayout(part, mBoards, mBoardKind, 8, 1);
            }
        } else if (i == 9) {
            part->mAnime = 0;
            step = 0.5f;
            if (mIsBoardMove != 0) {
                SetBoardLayout(part, mBoards, mBoardKind, 9, 12);
                motion = mOpenMotion;
            }
        } else if (sBoardParams[i].mIsAnimated != 0 && IsActivePage() && mCampTask->mCameraFrame >= 25.0f) {
            step = 1.0f;
        }
        UpdatePartMotion(part, motion,
                         atn::MotionBuffer::FLAG_TRANSLATION | atn::MotionBuffer::FLAG_ROTATION |
                         atn::MotionBuffer::FLAG_SCALE, step);
        if (part->FindLocatorInstance() != 0 && sBoardParams[i].mMovesWithParts != 0) {
            atn::Vector3 position = part->FindLocatorInstance()->mMtx.GetTranslation();
            position += mPartsOffset;
            atn::Matrix3x4 matrix(part->FindLocatorInstance()->mMtx);
            matrix.SetTranslation(position);
            part->FindLocatorInstance()->SetMatrix(matrix);
        }
        SetPartRotation(part, "reference");
        PlacePart(part, "reference");
    }

    mEquipBest->FreezeTask();
    mEquipBest->GetVars().SetVariablePos("pos0002(1)", 180.0f, 0);
    mEquipBest->GetVars().SetVariablePos("pos0002(1)", 340.0f, 1);
    if (mState == STATE_BEST_MENU) {
        mEquipBest->SetTimerStep(3.0f);
        mEquipBest->MeltTask();
    } else {
        mEquipBest->SetTimerStep(-3.0f);
        if (mEquipBest->GetTimer() > 0.0f) {
            mEquipBest->MeltTask();
        }
    }

    mEquipNaked->FreezeTask();
    mEquipNaked->GetVars().SetVariablePos("basePos", 180.0f, 0);
    mEquipNaked->GetVars().SetVariablePos("basePos", 300.0f, 1);
    int hasUpper = Inventory::instance_->GetInvisibleItemNum(0) > 0 ? 1 : 0;
    int hasLower = Inventory::instance_->GetInvisibleItemNum(1) > 0 ? 1 : 0;
    mEquipNaked->GetVars().SetVariableFloat("invUpper", hasUpper ? 1.0f : 0.0f);
    mEquipNaked->GetVars().SetVariableFloat("invLower", hasLower ? 1.0f : 0.0f);
    if (mState == STATE_HIDE_ARMOR) {
        mEquipNaked->SetTimerStep(3.0f);
        mEquipNaked->MeltTask();
    } else {
        mEquipNaked->SetTimerStep(-3.0f);
        if (mEquipNaked->GetTimer() > 0.0f) {
            mEquipNaked->MeltTask();
        }
    }

    PlaceAnime(&mParts[3], mEquipStatus, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
    PlaceAnime(&mParts[3], mCampStatus, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
    PlaceAnime(&mParts[10], mCampSortAnime, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
               "reference");
    DrawCursor();

    if (mEquipColorPalette != 0 && mEquipColorPalette->GetModel() != 0) {
        ColorIcon* icon = GetCursorColor();
        if (icon != 0) {
            const db::ColorPalette* color = db::GetColorPalette(icon->mNumber);
            int id = Inventory::instance_->GetColorItemId(icon->mNumber);
            const db::Item* item = db::GetItem(id);
            if (color != 0 && item != 0 && Inventory::instance_->GetItemNum(id) > 0) {
                mEquipColorPalette->GetModel()->SetVariableString("colorName", color->mName.c_str());
                mEquipColorPalette->GetModel()->SetVariableString("colorNameSub", color->mName.c_str());
                mEquipColorPalette->GetModel()->SetVariableString("itemName00", item->mName);
                mEquipColorPalette->GetModel()->SetVariableString("itemName01", L"");
            } else {
                mEquipColorPalette->GetModel()->SetVariableString("colorName", L"???");
                mEquipColorPalette->GetModel()->SetVariableString("colorNameSub", L"???");
                mEquipColorPalette->GetModel()->SetVariableString("itemName00", L"");
                mEquipColorPalette->GetModel()->SetVariableString("itemName01", L"");
            }
        }
    }
    if (mEquipEffectPalette != 0 && mEquipEffectPalette->GetModel() != 0) {
        ColorIcon* icon = GetCursorEffect();
        if (icon != 0) {
            const db::ColorPalette* color = GetEffectPalette(icon->mNumber);
            int id = Inventory::instance_->GetEffectColorItemId(icon->mNumber);
            const db::Item* item = db::GetItem(id);
            if (icon->mNumber == 31) {
                mEquipEffectPalette->GetModel()->SetVariableString("colorName", GetMenuText(0, 10048));
                mEquipEffectPalette->GetModel()->SetVariableString("colorNameSub", GetMenuText(0, 10048));
                mEquipEffectPalette->GetModel()->SetVariableString("itemName00", L"");
                mEquipEffectPalette->GetModel()->SetVariableString("itemName01", L"");
            } else if (color != 0 && item != 0 && Inventory::instance_->GetItemNum(id) > 0) {
                mEquipEffectPalette->GetModel()->SetVariableString("colorName", color->mName.c_str());
                mEquipEffectPalette->GetModel()->SetVariableString("colorNameSub", color->mName.c_str());
                mEquipEffectPalette->GetModel()->SetVariableString("itemName00", L"");
                mEquipEffectPalette->GetModel()->SetVariableString("itemName01", L"");
            } else {
                mEquipEffectPalette->GetModel()->SetVariableString("colorName", L"???");
                mEquipEffectPalette->GetModel()->SetVariableString("colorNameSub", L"???");
                mEquipEffectPalette->GetModel()->SetVariableString("itemName00", L"");
                mEquipEffectPalette->GetModel()->SetVariableString("itemName01", L"");
            }
        }
    }

    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            ColorIcon* icon = &mColorTable[i][j];
            if (icon->mIcon != 0) {
                if (mPalettePart >= 0 && (mState == STATE_PALETTE || mState == STATE_COLOR)) {
                    if (icon->mIsOwned != 0) {
                        icon->mIcon->SetVisible(1);
                        icon->mIconNone->SetVisible(0);
                        PlaceAnime(&mParts[mPalettePart], icon->mIcon, atn::Vector3(0.0f, 0.0f, 0.0f),
                                   atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                    } else {
                        icon->mIcon->SetVisible(0);
                        icon->mIconNone->SetVisible(1);
                        PlaceAnime(&mParts[mPalettePart], icon->mIconNone, atn::Vector3(0.0f, 0.0f, 0.0f),
                                   atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                    }
                } else {
                    icon->mIcon->SetVisible(0);
                    icon->mIconNone->SetVisible(0);
                }
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 4; j++) {
            ColorIcon* icon = &mEffectTable[i][j];
            if (icon->mIcon != 0) {
                if (mPalettePart >= 0 && (mState == STATE_PALETTE || mState == STATE_EFFECT)) {
                    if (icon->mIsOwned != 0) {
                        icon->mIcon->SetVisible(1);
                        icon->mIconNone->SetVisible(1);
                        PlaceAnime(&mParts[mPalettePart], icon->mIcon, atn::Vector3(0.0f, 0.0f, 0.0f),
                                   atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                        PlaceAnime(&mParts[mPalettePart], icon->mIconNone, atn::Vector3(0.0f, 0.0f, 0.0f),
                                   atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                    } else {
                        icon->mIcon->SetVisible(0);
                        icon->mIconNone->SetVisible(1);
                        PlaceAnime(&mParts[mPalettePart], icon->mIconNone, atn::Vector3(0.0f, 0.0f, 0.0f),
                                   atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                    }
                } else {
                    icon->mIcon->SetVisible(0);
                    icon->mIconNone->SetVisible(0);
                }
            }
        }
    }

    int playerType = GetEditChara() != 0 ? GetEditChara()->mPlayerType : -1;
    CharaTask* chara = GetEditChara() != 0 ? GetEditChara()->mChara : 0;
    if (chara == 0 && playerType < 0) {
        chara = PlayerManager::instance_->GetCharaTop();
        playerType = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
    }
    if (playerType >= 0) {
        CharaStatus* status =
            HasOwnStatus(chara) ? chara->GetStatus() : &Inventory::instance_->GetPlayerStatusInfo(playerType);
        atn::D2A_Task* statusTask = mEquipStatus != 0 ? mEquipStatus->GetModel() : 0;
        if (statusTask != 0) {
            atn::D2ARect rect;
            rect = statusTask->GetRect("null_status");
            mCampStatus->GetModel()->SetVRect("basePos", rect);
        }
        if (mLoadings.size() == 0 && mLoadWaitFrame <= 0 && !IsLoadingEquip()) {
            SetStatusValues(mCampStatus->GetModel(), status, playerType, HasOwnStatus(chara) ? 0 : 1);
            SetEquipNames(playerType, mEquipSelect->GetModel());
            const db::CharaIdTable* name = GetCharaIdTableFromPlayerType(playerType);
            if (name != 0 && mEquipStatus != 0 && mEquipStatus->GetModel() != 0) {
                mEquipStatus->GetModel()->SetVariableString("nowName", name->mShortName);
                mEquipStatus->GetModel()->SetVariableString("nowNameSub", name->mShortName);
            }
            mParts[3].mAnime = mCampStatus;
            SetStatusParams(playerType, status, 0, &mParts[3]);
            mParts[3].mAnime = 0;
        }

        atn::D3Anime* palette = 0;
        switch (mState) {
            case STATE_PALETTE:
                palette = mEquipColorPalette;
                break;
            case STATE_COLOR_MENU:
            case STATE_HIDE_ARMOR:
                palette = mEquipColorSelect;
                break;
        }
        for (int i = 0; i < 9; i++) {
            mColorIcons[i]->SetVisible(0);
        }
        for (int i = 0; i < 32; i++) {
            mEffectIcons[i]->SetVisible(0);
        }
        mColorIconNone->SetVisible(0);
        if (palette != 0) {
            for (int i = 0; i < 9; i++) {
                mColorIcons[i]->SetVisible(1);
                PlaceAnime(&mParts[mPalettePart], mColorIcons[i], atn::Vector3(0.0f, 0.0f, 0.0f),
                           atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                if (mEquipColorSelect != 0 && mEquipColorSelect->GetModel() != 0) {
                    atn::D2A_Task* task = mEquipColorSelect->GetModel();
                    char name[0x40];
                    sprintf(name, "palette%02d", i);
                    atn::D2ARect rect = task->GetRect(name);
                    mColorIcons[i]->GetModel()->SetVariableRect("base_pos", rect);
                }
            }
            SetChosenColors(playerType, status, &mParts[mPalettePart], palette);
        }
    }

    if (mEquipColorSelect != 0 && mEquipColorSelect->GetModel() != 0) {
        if (Inventory::instance_->GetInvisibleItemNum(0) > 0 || Inventory::instance_->GetInvisibleItemNum(1) > 0) {
            mEquipColorSelect->GetModel()->SetVariableColor("selectInvCol", 255.0f, 0);
        } else {
            mEquipColorSelect->GetModel()->SetVariableColor("selectInvCol", 64.0f, 0);
        }
    }

    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 8; j++) {
            mSetColorIcons[i][j]->SetVisible(0);
        }
    }
    mCampSortAnime->SetVisible(mState == STATE_COLOR_LOAD);
    if (mPalettePart >= 0 && (mState == STATE_COLOR_LOAD || mState == STATE_COLOR_SAVE)) {
        PlaceAnime(&mParts[mPalettePart], mCampSortAnime, atn::Vector3(0.0f, 0.0f, 0.0f),
                   atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
        char name[0x20];
        sprintf(name, "sort_null");
        atn::D2ARect rect = mBoards[1].mBase->GetModel()->GetRect(name);
        mCampSortAnime->GetModel()->SetVRect("basePos", rect);
        mCampSortAnime->GetModel()->SetVariableFloat("titleType", 4.0f);
        mCampSortAnime->GetModel()->SetVariableString("string0001(1)(1)",
                                                      GameTextList::instance_->GetText(ID_SETTING_COLOR));
        mCampSortAnime->GetModel()->SetVariableString("sortMainName",
                                                      GameTextList::instance_->GetText(ID_SETTING_USER));
        mCampSortAnime->GetModel()->SetVariableString("sortSubName",
                                                      GameTextList::instance_->GetText(ID_SETTING_PRISET));
        if (mIsDefaultSets == 0) {
            mCampSortAnime->GetModel()->SetVariableFloat("sortID", 1.0f);
            mCampSortAnime->GetModel()->SetVariableFloat("sortSub", 0.0f);
            for (int i = 0; i < 10; i++) {
                ShowColorSet(&Inventory::instance_->GetSavedColors(i), mSetColorIcons[i], &mParts[mPalettePart],
                             mBoards[1].mLines[i], -1);
            }
        } else {
            mCampSortAnime->GetModel()->SetVariableFloat("sortID", 0.0f);
            mCampSortAnime->GetModel()->SetVariableFloat("sortSub", 1.0f);
            for (unsigned int i = 0; i < mDefaultSets.size(); i++) {
                ShowColorSet(&Inventory::instance_->mDefaultColors[mDefaultSets[i].mIndex], mSetColorIcons[i],
                             &mParts[mPalettePart], mBoards[1].mLines[i], mDefaultSets[i].mPlayerType);
            }
        }
    }

    if (mIsBoardMove != 0 && mMotions[11].IsFinished()) {
        mIsBoardMove = 0;
    }

    mCampCharaSelect->FreezeTask();
    mCampCharaSelect2->FreezeTask();
    int charaNum;
    if (mIsColorPage == 0) {
        charaNum = mCampTask->mMembers.size();
    } else {
        charaNum = mCampTask->mActiveMembers.size();
    }
    if (mCampTask->mCurrentParts == this && mCampTask->IsCameraStopped() && charaNum > 1) {
        if (mIsColorPage == 0) {
            mCampCharaSelect->MeltTask();
        } else {
            mCampCharaSelect2->MeltTask();
        }
        if (mCurrentChara != 0 && (mState == STATE_SELECT || mState == STATE_COLOR_MENU)) {
            mCampCharaSelect->SetTimerStep(1.0f);
            mCampCharaSelect2->SetTimerStep(1.0f);
            if (mMoveDirection == 0) {
                atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(
                    mCurrentChara->mMoveTarget + mCurrentChara->mOffsetTarget);
                position.x -= 4.0f;
                if (mIsColorPage == 0) {
                    position.y = 220.0f;
                } else {
                    position.y = 250.0f;
                }
                mCampCharaSelect->GetVars().SetVariablePos("base_point", position.x, 0);
                mCampCharaSelect->GetVars().SetVariablePos("base_point", position.y, 1);
                mCampCharaSelect2->GetVars().SetVariablePos("base_point", position.x, 0);
                mCampCharaSelect2->GetVars().SetVariablePos("base_point", position.y, 1);
            }
        } else {
            mCampCharaSelect->SetTimerStep(-1.0f);
            mCampCharaSelect2->SetTimerStep(-1.0f);
        }
        mCampCharaSelect->GetVars().SetVariableFloat("arrowL", 0.0f);
        mCampCharaSelect->GetVars().SetVariableFloat("arrowR", 0.0f);
        mCampCharaSelect2->GetVars().SetVariableFloat("arrowL", 0.0f);
        mCampCharaSelect2->GetVars().SetVariableFloat("arrowR", 0.0f);
        if (mArrow > 0.0f) {
            mCampCharaSelect->GetVars().SetVariableFloat("arrowR", mArrow);
            mCampCharaSelect2->GetVars().SetVariableFloat("arrowR", mArrow);
        } else if (mArrow < 0.0f) {
            mCampCharaSelect->GetVars().SetVariableFloat("arrowL", -mArrow);
            mCampCharaSelect2->GetVars().SetVariableFloat("arrowL", -mArrow);
        }
    } else {
        mCampCharaSelect->SetTimer(0.0f);
        mCampCharaSelect->SetTimerStep(1.0f);
        mCampCharaSelect2->SetTimer(0.0f);
        mCampCharaSelect2->SetTimerStep(1.0f);
    }

    if (mCampSort != 0) {
        int type = GetEditChara() != 0 ? GetEditChara()->mPlayerType : -1;
        mCampSort->FreezeTask();
        if (mState == STATE_ARMOR || mState == STATE_WEAPON) {
            atn::D2ARect rect;
            rect.mX = 515.0f;
            rect.mY = 360.0f;
            rect.mHeight = 1.0f;
            rect.mWidth = 1.0f;
            mCampSort->SetVRect("basePos", rect);
            if (mState == STATE_WEAPON) {
                int num = mWeaponItems.size();
                if (num != 0 && mCursor < num) {
                    if (MenuCommonTask::instance_->GetInfoBarOffset() >= -5.0f) {
                        mCampSort->MeltTask();
                    }
                    switch (type) {
                        case db::PLAYER_TYPE_ELZA:
                        case db::PLAYER_TYPE_QUARK:
                        case db::PLAYER_TYPE_SEIREN:
                        case db::PLAYER_TYPE_JACKAL:
                            mCampSort->GetVars().SetVariableString("sortMainName", GetMenuText(0, 401));
                            break;
                        case db::PLAYER_TYPE_KANAN:
                        case db::PLAYER_TYPE_YURIS:
                        case db::PLAYER_TYPE_MANAMIA:
                            mCampSort->GetVars().SetVariableString("sortMainName", GetMenuText(0, 403));
                            break;
                    }
                    mCampSort->GetVars().SetVariableString("sortSubName", GetMenuText(0, 406));
                    if (mWeaponSort == SORT_NAME) {
                        mCampSort->GetVars().SetVariableFloat("sortID", 0.0f);
                        mCampSort->GetVars().SetVariableFloat("sortSub", 1.0f);
                    } else if (mWeaponSort == SORT_VALUE) {
                        mCampSort->GetVars().SetVariableFloat("sortID", 1.0f);
                        mCampSort->GetVars().SetVariableFloat("sortSub", 0.0f);
                    }
                }
            } else if (mState == STATE_ARMOR) {
                int num = mArmorItems[mSlot].size();
                if (num != 0 && mCursor < num) {
                    if (MenuCommonTask::instance_->GetInfoBarOffset() >= -5.0f) {
                        mCampSort->MeltTask();
                    }
                    switch (type) {
                        case db::PLAYER_TYPE_ELZA:
                        case db::PLAYER_TYPE_QUARK:
                        case db::PLAYER_TYPE_SEIREN:
                        case db::PLAYER_TYPE_JACKAL:
                            mCampSort->GetVars().SetVariableString("sortMainName", GetMenuText(0, 402));
                            break;
                        case db::PLAYER_TYPE_KANAN:
                        case db::PLAYER_TYPE_YURIS:
                        case db::PLAYER_TYPE_MANAMIA:
                            mCampSort->GetVars().SetVariableString("sortMainName", GetMenuText(0, 404));
                            break;
                    }
                    mCampSort->GetVars().SetVariableString("sortSubName", GetMenuText(0, 406));
                    if (mArmorSort == SORT_NAME) {
                        mCampSort->GetVars().SetVariableFloat("sortID", 0.0f);
                        mCampSort->GetVars().SetVariableFloat("sortSub", 1.0f);
                    } else if (mArmorSort == SORT_VALUE) {
                        mCampSort->GetVars().SetVariableFloat("sortID", 1.0f);
                        mCampSort->GetVars().SetVariableFloat("sortSub", 0.0f);
                    }
                }
            }
        }
    }

    if (IsWaiting()) {
        MenuCommonTask::instance_->ShowFrameInfo(GameTextList::instance_->GetText(ID_CAMP_DURING_EQUIP));
    }
    if (IsActivePage() && mCampTask->mCameraFrame >= 25.0f && GetEditChara() != 0 && GetEditChara()->mChara != 0) {
        float offset = 60.0f * MenuCommonTask::instance_->GetOpenRate();
        MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_TURN, atn::Vector3(0.0f, -offset, 0.0f),
                                                 0);
    }
}

void CosEditProtector::DrawCursor() {
    mColorIconCursor->SetVisible(0);
    if (mCampTask->mCurrentParts != this) {
        return;
    }
    atn::Matrix3x4 matrix;  // not used, but the game sets it (0x801D3E38)
    matrix.SetIdentity();
    char name[0x40];
    atn::D2ARect rect;
    int cursorType = 0;
    LayoutPart* part = 0;
    atn::D3Anime* anime = 0;
    switch (mState) {
        case STATE_SELECT:
            sprintf(name, "select_cursor%d", mSelectCursor + 1);
            rect = mEquipSelect->GetModel()->GetRect(name);
            PlaceCursor(mEquipSelect->GetModel(), sSelectTextNames[mSelectCursor], &mParts[1], &rect, 0);
            break;
        case STATE_ARMOR:
        case STATE_WEAPON:
            if (mCursor >= 0 && mItemNum > 0) {
                sprintf(name, "camp_cursor%d", mCursor - mTop + 1);
                rect = mBoards[0].mBase->GetModel()->GetRect(name);
                atn::D2A_TaskInstanceBase<32, 8>* bar = mBoards[0].mScrollBar->GetModel();
                if (bar != 0) {
                    bar->SetVariableFloat("s_hightMax", 210.0f);
                    SetScrollBar(bar, mTop, mItemNum, mRowNum);
                }
                SetPartCursor(mBoards[0].mLines[mCursor - mTop]->GetModel(), 0, &mParts[1], &rect, 0);
            } else {
                atn::D2A_TaskInstanceBase<32, 8>* bar = mBoards[0].mScrollBar->GetModel();
                if (bar != 0) {
                    bar->SetVariableFloat("s_hightMax", 210.0f);
                    SetScrollBar(bar, 0, 1, 1);
                }
            }
            break;
        case STATE_PARTS:
            if (mCursor >= 0 && mItemNum > 0) {
                sprintf(name, "camp_cursor%d", mCursor - mTop + 1);
                rect = mBoards[2].mBase->GetModel()->GetRect(name);
                atn::D2A_TaskInstanceBase<32, 8>* bar = mBoards[2].mScrollBar->GetModel();
                if (bar != 0) {
                    bar->SetVariableFloat("s_hightMax", 270.0f);
                    SetScrollBar(bar, mTop, mItemNum, mRowNum);
                }
                SetPartCursor(mBoards[2].mLines[mCursor - mTop]->GetModel(), 0, &mParts[8], &rect, 0);
            } else {
                atn::D2A_TaskInstanceBase<32, 8>* bar = mBoards[2].mScrollBar->GetModel();
                if (bar != 0) {
                    bar->SetVariableFloat("s_hightMax", 210.0f);
                    SetScrollBar(bar, 0, 1, 1);
                }
            }
            break;
        case STATE_COLOR_MENU:
            sprintf(name, "select_cursor%d", mColorSelectCursor + 1);
            rect = mEquipColorSelect->GetModel()->GetRect(name);
            PlaceCursor(mEquipColorSelect->GetModel(), sColorTextNames[mColorSelectCursor], &mParts[8], &rect, 0);
            break;
        case STATE_COLOR_LOAD: {
            int index = mIsDefaultSets == 1 ? mDefaultSetCursor : mSetCursor;
            sprintf(name, "select_cursor%d", index + 1);
            rect = mBoards[1].mBase->GetModel()->GetRect(name);
            SetPartCursor(mBoards[1].mLines[index]->GetModel(), 0, &mParts[8], &rect, 0);
            break;
        }
        case STATE_COLOR_SAVE:
            sprintf(name, "select_cursor%d", mSaveSetCursor + 1);
            rect = mBoards[1].mBase->GetModel()->GetRect(name);
            SetPartCursor(mBoards[1].mLines[mSaveSetCursor]->GetModel(), 0, &mParts[8], &rect, 0);
            break;
        case STATE_PALETTE:
            cursorType = 2;
            part = &mParts[8];
            anime = mEquipColorPalette;
            sprintf(name, "palette%02d", mPaletteCursor);
            break;
        case STATE_COLOR:
            cursorType = 2;
            part = &mParts[8];
            anime = mEquipColorPalette;
            sprintf(name, "slt_palette%d%d", mColorRow, mColorColumn);
            break;
        case STATE_EFFECT:
            cursorType = 2;
            part = &mParts[8];
            anime = mEquipEffectPalette;
            sprintf(name, "slt_palette%d%d", mEffectRow, mEffectColumn);
            break;
        case STATE_BEST_MENU:
            sprintf(name, "list_cursor%d", mBestCursor + 1);
            rect = mEquipBest->GetRect(name);
            MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
            break;
        case STATE_HIDE_ARMOR:
            sprintf(name, "list_cursor%d", mNakedCursor + 1);
            rect = mEquipNaked->GetRect(name);
            MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
            break;
    }
    if (cursorType == 2 && part != 0 && anime != 0 && mPalettePart >= 0) {
        mColorIconCursor->SetVisible(1);
        PlaceAnime(part, mColorIconCursor, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
        if (anime != 0 && anime->GetModel() != 0) {
            atn::D2ARect cursor = anime->GetModel()->GetRect(name);
            mColorIconCursor->GetModel()->SetVRect("base_pos", cursor);
        }
    }
}

void CosEditProtector::SetBoardLayout(LayoutPart* part, ListLayout* boards, int kind, int no, int motion) {
    switch (kind) {
        case BOARD_COLOR_SETS:
            boards[1].mMotion = motion;
            boards[1].mPart = no;
            mPalettePart = no;
            break;
        case BOARD_PARTS:
            boards[2].mPart = no;
            boards[2].mMotion = motion;
            break;
        case BOARD_COLOR:
            part->mAnime = mEquipColorPalette;
            mEquipColorPalette->SetVisible(1);
            mPalettePart = no;
            break;
        case BOARD_EFFECT:
            part->mAnime = mEquipEffectPalette;
            mEquipEffectPalette->SetVisible(1);
            mPalettePart = no;
            break;
        case BOARD_COLOR_MENU:
            part->mAnime = mEquipColorSelect;
            mEquipColorSelect->SetVisible(1);
            mPalettePart = no;
            break;
        default:
            part->mAnime = mEquipColorSelect;
            mEquipColorSelect->SetVisible(1);
            break;
    }
}

void CosEditProtector::ExecutePage() {
    if (mLoadings.size() == 0 && mLoadWaitFrame <= 0 && !IsLoadingEquip()) {
        atn::Pad* pad = atn::Pad::instance_;
        if (mIsBoardMove == 0 && mMoveDirection == 0 && mIsMemberLocked == 0 && mIsShowWait == 0) {
            int move = 0;
            if (mState == STATE_SELECT || mState == STATE_COLOR_MENU) {
                if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_LEFT) ||
                    pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
                    pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_CL_L)) {
                    move = -1;
                } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT) ||
                           pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
                           pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_CL_R)) {
                    move = 1;
                } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_C)) {
                    move = 1;
                }
            } else if (mState != STATE_BEST_ALL) {
                if (pad->IsClassicController(atn::Pad::PORT_0)) {
                    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_CL_L)) {
                        move = -1;
                    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_CL_R)) {
                        move = 1;
                    }
                } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_C)) {
                    move = 1;
                }
            }
            if (move != 0) {
                NewCampTask::MemberParam* member = GetNextMember(move);
                if (member != 0 && member->mPlayerType != mCurrentChara->mPlayerType) {
                    ChangeMember(member, move);
                    PlaySystemSe(10);
                }
            }
        }
        if (mMoveDirection == 0) {
            switch (mState) {
                case STATE_SELECT:
                    ExecEquipSelect();
                    break;
                case STATE_ARMOR:
                    ExecArmorSelect();
                    break;
                case STATE_WEAPON:
                    ExecWeaponSelect();
                    break;
                case STATE_COLOR_MENU:
                    ExecColorMenu();
                    break;
                case STATE_PALETTE:
                    ExecPaletteSelect();
                    break;
                case STATE_COLOR_LOAD:
                    ExecColorSetLoad();
                    break;
                case STATE_COLOR_SAVE:
                    ExecColorSetSave();
                    break;
                case STATE_PARTS:
                    ExecPartsSelect();
                    break;
                case STATE_COLOR:
                    ExecColorSelect();
                    break;
                case STATE_EFFECT:
                    ExecEffectSelect();
                    break;
                case STATE_BEST_MENU:
                    ExecBestEquipMenu();
                    break;
                case STATE_BEST:
                    ExecBestEquip();
                    break;
                case STATE_BEST_ALL:
                    ExecBestEquipAll();
                    break;
                case STATE_HIDE_ARMOR:
                    ExecArmorHide();
                    break;
            }    }
    }
}

void CosEditProtector::ChangeState(int value) {
    int previous = mState;
    mState = value;
    switch (value) {
        case STATE_CLOSE:
            ChangeBoardKind(BOARD_SELECT, 0);
            mIsMemberLocked = 1;
            mCampTask->ChangePage(NewCampTask::PAGE_TOP);
            PlaySystemSe(8);
            mPageTimer = -1.0f;
            break;
        case STATE_SELECT:
            ChangeBoardKind(BOARD_SELECT, 1);
            mIsMemberLocked = 0;
            mCursor = mSelectCursor;
            mItemNum = 5;
            mTop = 0;
            mRowNum = 5;
            break;
        case STATE_ARMOR:
            ChangeBoardKind(BOARD_ARMOR, 1);
            mIsMemberLocked = 0;
            ListArmors(GetEditChara()->mPlayerType);
            SetCursorToEquipArmor(GetEditChara()->mPlayerType, mSlot, mCursor, mTop, 1);
            UpdateArmorList();
            break;
        case STATE_WEAPON:
            ChangeBoardKind(BOARD_WEAPON, 1);
            mIsMemberLocked = 0;
            ListWeapons(GetEditChara()->mPlayerType, mSlot);
            SetCursorToEquipWeapon(GetEditChara()->mPlayerType, mSlot, mCursor, mTop, 1);
            UpdateWeaponList();
            break;
        case STATE_COLOR_MENU:
            if (GameTask::instance_->GetGlobalFlag(TUTORIAL_DYE) == 0) {
                GameTask::instance_->SetGlobalFlag(TUTORIAL_DYE, 1, 0);
            }
            ChangeBoardKind(BOARD_COLOR_MENU, previous != STATE_SELECT && previous != STATE_CLOSE);
            mIsMemberLocked = 0;
            mCursor = mColorSelectCursor;
            mItemNum = 13;
            mTop = 0;
            mRowNum = 13;
            break;
        case STATE_PALETTE:
            ChangeBoardKind(BOARD_COLOR, 1);
            mIsMemberLocked = 0;
            mCursor = mPaletteCursor;
            mItemNum = 8;
            mTop = 0;
            mRowNum = 8;
            SetPaletteColors(mEquipColorPalette);
            break;
        case STATE_COLOR_LOAD:
        case STATE_COLOR_SAVE:
            ChangeBoardKind(BOARD_COLOR_SETS, 1);
            mIsMemberLocked = 0;
            mLoadSetAsked = 0;
            mLoadSetDone = 0;
            mTop = 0;
            if (mState == STATE_COLOR_LOAD) {
                mCursor = mIsDefaultSets == 1 ? mDefaultSetCursor : mSetCursor;
            } else {
                mCursor = mSaveSetCursor;
            }
            mIsDefaultSets = 0;
            UpdateColorSetList();
            break;
        case STATE_PARTS:
            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_REMOVE_PARTS);
            }
            ChangeBoardKind(BOARD_PARTS, 1);
            mIsMemberLocked = 0;
            mPartsCursor = 0;
            mTop = 0;
            ListParts();
            UpdatePartsList(mPartsCursor);
            mCursor = mPartsCursor;
            break;
        case STATE_COLOR: {
            ChangeBoardKind(BOARD_COLOR, 1);
            int playerType = GetEditChara()->mPlayerType;
            CostumeEditParamEx* colors = &Inventory::instance_->mColors[playerType];
            int index = GetColorPosition(colors->mColorNos[GetPaletteColorIndex(mPaletteCursor)]);
            mColorColumn = index % 8;
            mColorRow = index / 8;
            mIsMemberLocked = 1;
            mTop = 0;
            SetPaletteColors(mEquipColorPalette);
            break;
        }
        case STATE_EFFECT: {
            ChangeBoardKind(BOARD_EFFECT, 1);
            mIsMemberLocked = 1;
            mTop = 0;
            CharaStatus* status;
            if (GetEditChara()->mChara != 0) {
                status = GetEditChara()->mChara->GetStatus();
            } else {
                int playerType = GetEditChara()->mPlayerType;
                status = &Inventory::instance_->GetPlayerStatusInfo(playerType);
            }
            int index = GetEffectPosition(status->mArmorEffect - 1);
            mEffectColumn = index % 8;
            mEffectRow = index / 8;
            SetPaletteEffects(mEquipEffectPalette);
            break;
        }
        case STATE_BEST_MENU:
            mCursor = mBestCursor;
            mItemNum = 2;
            mTop = 0;
            mIsMemberLocked = 1;
            break;
        case STATE_BEST:
        case STATE_BEST_ALL:
            mBestPlayerType = -1;
            mHasEnoughArmor = 0;
            break;
        case STATE_HIDE_ARMOR:
            mNakedCursor = HIDE_UPPER;
            mCursor = 0;
            mItemNum = 4;
            mTop = 0;
            mIsMemberLocked = 1;
            break;
    }
}

void CosEditProtector::SetEquipItem(int playerType, atn::D2A_Task* task, int slot) {
    if (task == 0) {
        return;
    }
    atn::Vector4 uv;
    std::wstring text;
    if (slot == 0 || slot == 1) {
        const ArmsParam* weapon = GetEquippedWeapon(playerType, slot);
        if (weapon != 0) {
            const db::Item* item = db::GetItem(GetItemIdByWeapon(weapon));
            int cell = Inventory::instance_->GetIconCell(item);
            uv = Inventory::instance_->GetIconUv(cell);
            if (item != 0) {
                text = item->mName;
            }
        } else {
            Inventory::instance_->GetUnknownIconCell();  // the result is not used
            uv = atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f);
            text = L"\x2015\x2015\x2015\x2015";
        }
    } else if (slot == 2 || slot == 3) {
        int armorSlot = slot - 2;
        const EquipParam* armor = GetEquippedArmor(playerType, armorSlot);
        if (armorSlot == 1 && db::IsArmorDress(GetEquippedArmor(playerType, 0))) {
            armor = GetEquippedArmor(playerType, 0);
        }
        int id = db::GetItemIdByArmor(armor);
        const db::Item* item = db::GetItem(id);
        int cell = Inventory::instance_->GetIconCell(id);
        uv = Inventory::instance_->GetIconUv(cell);
        if (item != 0) {
            text = item->mName;
        }
    } else if (slot < 0) {
        uv = atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f);
        text = L"\x2015\x2015\x2015\x2015";
    } else {
        int id = db::GetItemIdByArmor(GetEquippedArmor(playerType, 2));
        const db::Item* item = db::GetItem(id);
        int cell = Inventory::instance_->GetIconCell(id);
        uv = Inventory::instance_->GetIconUv(cell);
        if (item != 0) {
            text = item->mName;
        }
    }
    task->GetVars().SetVariableString("item01", text.c_str());
    task->SetVariableUv("iconUv01", uv);
}

void CosEditProtector::RefreshPage() {
    switch (mState) {
        case STATE_ARMOR:
            ListArmors(GetEditChara()->mPlayerType);
            SetCursorToEquipArmor(GetEditChara()->mPlayerType, mSlot, mCursor, mTop, 1);
            UpdateArmorList();
            break;
        case STATE_WEAPON:
            ListWeapons(GetEditChara()->mPlayerType, mSlot);
            SetCursorToEquipWeapon(GetEditChara()->mPlayerType, mSlot, mCursor, mTop, 1);
            UpdateWeaponList();
            break;
        case STATE_PALETTE:
            SetPaletteColors(mEquipColorPalette);
            break;
        case STATE_COLOR_LOAD:
        case STATE_COLOR_SAVE:
            UpdateColorSetList();
            break;
        case STATE_PARTS:
            ListParts();
            UpdatePartsList(mPartsCursor);
            mPartsCursor = mCursor;
            break;
        case STATE_COLOR:
            SetPaletteColors(mEquipColorPalette);
            break;
        case STATE_EFFECT:
            SetPaletteEffects(mEquipEffectPalette);
            break;
    }
}

void CosEditProtector::SetBoard(int slot, int boardKind) {
    mLastBoardKind = mBoardKind;
    mBoardKind = boardKind;
}

int CosEditProtector::CanChangeWeapon(int playerType, int slot) {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ZANGURG_DEFEATED) &&
        playerType == db::PLAYER_TYPE_ELZA && slot == 0 &&
        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ZANGURG_SWORD_TIME)) {
        return 0;
    }
    return 1;
}
