#include "NewCampPartsMapSelect.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <macros.h>

#include "CampCommon.h"
#include "GameTask.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "NewCampTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SetConfig.h"
#include "TacView.h"
#include "TownTask.h"
#include "atn/Csv.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/FadeCapture.h"
#include "atn/Font.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "db/MapLink.h"
#include "db/MapTable.h"

// The chapter numbers in which a board is used.
struct BoardRange {
    int mBoard;       // +0x00
    int mChapterMin;  // +0x04
    int mChapterMax;  // +0x08, not included
};

static const NewCampPartsBase::PartName sBackNames[6] = {
    {"map_back01_0001", "", false}, {"map_back02_0001", "", false}, {"map_back03_0001", "", false},
    {"map_back04_0001", "", false}, {"map_back05_0001", "", false}, {"map_back06_0001", "", false},
};

static const char* const sLocatorSetName = "map_board";
static const char* const sBattleInstanceFile = "map_board01_select_battle_b.d2a";
static const char* const sGoInstanceFile = "map_board01_select_go_b.d2a";
static const char* const sCursorInstanceFile = "map_board01_select_cursor_b.d2a";
static const char* const sBattleFile = "map_board01_select_battle.d2a";
static const char* const sGoFile = "map_board01_select_go.d2a";

// One for each background.
static const BoardRange sBackRanges[6] = {
    {0, 401000, 999999}, {0, 0, 401000}, {0, 0, 999999}, {1, 203000, 999999}, {0, 501000, 999999}, {2, 408000, 999999},
};

// One for each way to another board, places 500 to 504.
static const BoardRange sWayRanges[NewCampPartsMapSelect::AREA_MAP_NUM] = {
    {0, 201000, 999999}, {1, 201000, 999999}, {0, 408000, 999999}, {2, 408000, 999999}, {1, 204000, 999999},
};

static const char* const sBoardNames[3] = {"MAIN", "VOLNO", "GURG"};

static const atn::Vector3 sBoardPosition(-1820.0f, 0.0f, -1432.0f);

// Changes the scale of a part around its own position.
static void SetPartScale(NewCampPartsBase::LayoutPart* part, float scale) {
    if (part != 0 && part->GetInstance() != 0) {
        atn::Matrix3x4 matrix(part->GetInstance()->mMtx);
        atn::Vector3 position = matrix.GetTranslation();
        matrix.ClearTranslation();
        atn::Matrix3x4 scaling = atn::ScaleMatrix(atn::Vector3(scale, scale, scale));
        matrix = matrix * scaling;
        matrix.SetTranslation(position);
        part->GetInstance()->SetMatrix(matrix);
    }
}

// Is it Ariel's tavern by day or by night. The name is descriptive.
static bool IsArielTavern(int mapType, int mapNo) {
    if (mapType == MapTask::MAP_TYPE_DUNGEON &&
        (mapNo == db::DUNGEON_ARIEL_TAVERN_DAY || mapNo == db::DUNGEON_ARIEL_TAVERN_NIGHT)) {
        return true;
    }
    return false;
}

NewCampPartsMapSelect* NewCampPartsMapSelect::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampPartsMapSelect(parent);
    }
    return 0;
}

NewCampPartsMapSelect::NewCampPartsMapSelect(NewCampTask* parent)
    : NewCampPartsBase(parent),
      mIsPartsCreated(false),
      mGoToMapNext(false),
      mUnkD6(false),
      mUnkD7(false),
      mPlaceStep(PLACE_STEP_NONE),
      mZoom(1),
      mPartNames(0),
      mPartNameBuffer(0),
      mMapSelectState(STATE_OPEN),
      mLastMapSelectState(STATE_OPEN),
      mStartPlaceId(-1),
      mSelectedPlaceId(-1),
      mBoard(BOARD_MAIN),
      mUnk19B4(0),
      mOpenRate(0.0f),
      mAnimeFrame(6.0f),
      mLeaveFrame(0.0f),
      mBoardPosition(sBoardPosition),
      mMoveSpeed(4.0f),
      mLockLength(20.0f),
      mLockSpeed(0.2f),
      mLockRate(0.12f),
      mBackOffset(0.0f, 2500.0f, 0.0f),
      mCursorDebug(0),
      mCursorMin(-200.0f, -150.0f),
      mCursorMax(170.0f, 180.0f) {
    mBackParts.reset();
    mBasePos = atn::Vector3(-1820.0f, 0.0f, -1432.0f);
    mLocatorScl = atn::Vector3(1.0f, 1.0f, 1.0f);
    mEffectRot[0] = atn::Vector3(0.0f, 100.0f, 0.0f);
    mEffectRot[1] = atn::Vector3(180.0f, 60.0f, 0.0f);
    mEffectRot[2] = atn::Vector3(0.0f, 80.0f, 0.0f);
    mEffectRot[3] = atn::Vector3(180.0f, 100.0f, 0.0f);
    mEffectRot[4] = atn::Vector3(0.0f, 180.0f, -40.0f);
    mType0 = atn::Color(86.0f / 255.0f, 106.0f / 255.0f, 120.0f / 255.0f, 1.0f);
    mType1 = atn::Color(63.0f / 255.0f, 45.0f / 255.0f, 40.0f / 255.0f, 1.0f);
    for (int i = 0; i < AREA_MAP_NUM; i++) {
        mEffectRot[i].x = atn::math::DegreeToRadian(mEffectRot[i].x);
        mEffectRot[i].y = atn::math::DegreeToRadian(mEffectRot[i].y);
        mEffectRot[i].z = atn::math::DegreeToRadian(mEffectRot[i].z);
    }

    mFolderName = "map_board";
    mMapParamFile.LoadRequest("database/camp/mapSelect/map_param.csv");
    mBackNum = 6;
    if (mBackNum > 0) {
        mBackParts.reset(new (MEMORY_TAG_1, "", "", 0) LayoutPart[mBackNum]);
        CreateParts(mBackNum, mBackParts.get(), sBackNames, 1, 0);
    }

    mUiCursor = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_cursor.d2a", 0);
    mUiCursor->SetTaskPause(1);
    for (int i = 0; i < PART_NUM; i++) {
        mBattleParts[i].mIsInstance = 1;
        mBattleParts[i].mAnimeInstance = atn::D3AnimeInstance::SetTask(this, sBattleInstanceFile, 1);
        mBattleParts[i].mAnimeInstance->SetTaskPause(1);
        mGoParts[i].mIsInstance = 1;
        mGoParts[i].mAnimeInstance = atn::D3AnimeInstance::SetTask(this, sGoInstanceFile, 1);
        mGoParts[i].mAnimeInstance->SetTaskPause(1);
        mCursorParts[i].mIsInstance = 1;
        mCursorParts[i].mAnimeInstance = atn::D3AnimeInstance::SetTask(this, sCursorInstanceFile, 1);
        mCursorParts[i].mAnimeInstance->SetTaskPause(1);
    }
    mBattleAnime = atn::D3Anime::SetTask(this, sBattleFile, 1);
    mBattleAnime->SetTaskPause(1);
    mGoAnime = atn::D3Anime::SetTask(this, sGoFile, 1);
    mGoAnime->SetTaskPause(1);
    mBoardBattle = atn::D2A_Task::SetTask(this, "map_board01_battle.d2a", 0);
    mBoardBattle->SetTaskPause(1);
    mMapLogo = atn::D2A_Task::SetTask(this, "map_logo.d2a", 0);
    mMapLogo->SetTaskPause(1);
    mMapNamePos = atn::Vector3(0.0f, 0.0f, 0.0f);
    mMapNameScale = 0.0f;
    mMapName = atn::D2A_Task::SetTask(this, "/data/d2anime/map_name.d2a", 0);
    mMapName->SetTaskPause(1);
    mMapNameLength = 0.0f;

    mXsca.LoadRequest("camera/ui/map_board_camera.xsca");
    mMenuMapEfp.LoadRequest("menu_map00.efp");
    mWayEfp.LoadRequest("be010_004.efp");
    mWay4Eff.LoadRequest("be010_009.eff");
    mZoomOffset = atn::Vector3(0.0f, 0.0f, -200.0f);
    mOpenFlags.clear();
    mSelectMember = 0;
    mZoomOffset2 = atn::Vector3(-10.0f, 0.0f, -280.0f);
}

NewCampPartsMapSelect::~NewCampPartsMapSelect() {
    DeleteNames();
    DeleteSelectMember();
    mPlaces.clear();
    mOpenFlags.clear();
}

void NewCampPartsMapSelect::SetMindows(atn::MindowsFolder* parent) {
    atn::MindowsFolder* folder = parent->AddFolder(mFolderName.c_str());
    folder->AddVector3("ZoomOffset", &mZoomOffset, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("ZoomOffset2", &mZoomOffset2, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddBool("CursorDebug", &mCursorDebug, 0, 0);
    folder->AddVector2("CursorMin", &mCursorMin, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector2("CursorMax", &mCursorMax, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("BackOffset", &mBackOffset, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    atn::MindowsFolder* color = folder->AddFolder("MaterialColor");
    color->AddColorRGBA("Type0", &mType0, 0.0f, 1.0f, 1.0f, 0, 0);
    color->AddColorRGBA("Type1", &mType1, 0.0f, 1.0f, 1.0f, 0, 0);
    atn::MindowsFolder* rotation = folder->AddFolder("EffectRot");
    rotation->AddVector3Radian("Ruri to Volno", &mEffectRot[0], -360.0f, 360.0f, 1.0f, 0, 0);
    rotation->AddVector3Radian("Volno to Ruri", &mEffectRot[1], -360.0f, 360.0f, 1.0f, 0, 0);
    rotation->AddVector3Radian("Volno to Grug", &mEffectRot[2], -360.0f, 360.0f, 1.0f, 0, 0);
    rotation->AddVector3Radian("Grug to Volno", &mEffectRot[3], -360.0f, 360.0f, 1.0f, 0, 0);
    rotation->AddVector3Radian("Volno to Volno", &mEffectRot[4], -360.0f, 360.0f, 1.0f, 0, 0);
    atn::MindowsFolder* cursor = folder->AddFolder("Cursor");
    cursor->AddFloat("MoveSpeed", &mMoveSpeed, 0.0f, 10000.0f, 1.0f, 0, 0);
    cursor->AddFloat("LockLength", &mLockLength, 0.0f, 10000.0f, 1.0f, 0, 0);
    cursor->AddFloat("LockSpeed", &mLockSpeed, 0.0f, 10000.0f, 1.0f, 0, 0);
    cursor->AddFloat("LockRate", &mLockRate, 0.0f, 10000.0f, 1.0f, 0, 0);
    folder->AddVector3("OffsetPos", &mOffsetPos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("OffsetScl", &mOffsetScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("LocatorScl", &mLocatorScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("BasePos", &mBasePos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
}

int NewCampPartsMapSelect::IsLoading() {
    if (mMapParamFile.IsLoading()) {
        return 1;
    }
    if (!mIsPartsCreated) {
        ReadMapParams();
        mIsPartsCreated = true;
        int num = mMapParams.size();
        mPartNum = num;
        if (num > 0) {
            mParts.reset(new (MEMORY_TAG_1, "", "", 0) LayoutPart[num]);
            mPartNames = new (MEMORY_TAG_1, "", "", 0) PartName[mPartNum];
            mPartNameBuffer = new (MEMORY_TAG_1, "", "", 0) char[mPartNum * (NAME_SIZE * 2)];
            memset(mPartNames, 0, mPartNum * sizeof(PartName));
            memset(mPartNameBuffer, 0, mPartNum * (NAME_SIZE * 2));
        }
        for (int i = 0; i < mPartNum; i++) {
            MapParam& param = mMapParams[i];
            mPartNames[i].mName = &mPartNameBuffer[(i * 2) * NAME_SIZE];
            mPartNames[i].mFilename = &mPartNameBuffer[(i * 2 + 1) * NAME_SIZE];
            if (param.mBoard >= 0) {
                if (param.mId < AREA_MAP_ID) {
                    sprintf(&mPartNameBuffer[(i * 2) * NAME_SIZE], "map_board01_%04d\0", param.mPartNo);
                    sprintf(&mPartNameBuffer[(i * 2 + 1) * NAME_SIZE], "map_board01.d2a\0");
                } else {
                    sprintf(&mPartNameBuffer[(i * 2) * NAME_SIZE], "map_be010_001_%04d\0", param.mPartNo);
                    sprintf(&mPartNameBuffer[(i * 2 + 1) * NAME_SIZE], "\0");
                }
                mPartNames[i].mShowWithPage = false;
                if (mPartNames[i].mFilename[0] != '\0') {
                    mParts[i].mAnime = atn::D3Anime::SetTask(this, mPartNames[i].mFilename, 1);
                    mParts[i].mAnime->SetTaskPause(1);
                } else {
                    mParts[i].mAnime = 0;
                }
                param.mPart = &mParts[i];
                if (param.mOpenFlag > 0) {
                    mOpenFlags.push_back(param.mOpenFlag);
                }
            }
        }
        StartLayoutAnime(mUiCursor, 1, 0.0f, 0, -1.0f);
        return 1;
    }
    if (!IsChildTaskAllQueried()) {
        return 1;
    }
    if (mMenuMapEfp.IsLoading()) {
        return 1;
    }
    if (mWayEfp.IsLoading()) {
        return 1;
    }
    return mWay4Eff.IsLoading() != 0;
}

void NewCampPartsMapSelect::SetMap(MapTask* map) {
    PlaceParts(map, mBackParts.get(), sBackNames, mBackNum, sLocatorSetName);
    PlaceParts(map, mParts.get(), mPartNames, mPartNum, sLocatorSetName);
    mCursor = 0;
    ResetBattleParts();
    ResetGoParts();
    ResetCursorParts();
    for (int i = 0; i < PART_NUM; i++) {
        StartLayoutAnime(mBattleParts[i].mAnimeInstance, 0, 0.0f, 0, 0.0f);
        StartLayoutAnime(mGoParts[i].mAnimeInstance, 0, 0.0f, 0, 0.0f);
        StartLayoutAnime(mCursorParts[i].mAnimeInstance, 0, 0.0f, 0, 0.0f);
    }
    StartLayoutAnime(mMapLogo, 0, 0.0f, 0, 0.0f);
    StartLayoutAnime(mBoardBattle, 0, 0.0f, 1, 1.0f);
    StartLayoutAnime(mBattleAnime, 0, 0.0f, 1, 1.0f);
    StartLayoutAnime(mGoAnime, 0, 0.0f, 1, 1.0f);
    StartLayoutAnime(mMapName, 1, 0.0f, 0, 1.0f);
    DeleteNames();
    SetLayoutVisible(0);
}


// Level of place 203, from the chapter number.
static int GetChapterLevel() {
    int chapterNo = GameTask::instance_->GetChapterNo();
    if (chapterNo < 400000) {
        return 1;
    }
    if (chapterNo < 600000) {
        return GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ARENA_CLEAR_NUM) == 0 ? 1 : 2;
    }
    return 4;
}

void NewCampPartsMapSelect::Execute() {
    mAnimeFrame += 1.0f;
    if (mAnimeFrame > 35.0f) {
        mAnimeFrame = 6.0f;
    }
    if (IsWaiting()) {
        return;
    }
    SetupLayouts();

    int isOpen = 0;
    if (mCampTask->mCameraFrame >= 30.0f && mCampTask->mCurrentParts == this) {
        isOpen = 1;
    }
    for (int i = 0; i < mPartNum; i++) {
        MapParam& place = mMapParams[i];
        if (FindPlace(place.mId) == 0 || mMapSelectState == STATE_OPEN || mMapSelectState == STATE_CLOSE ||
            mBoard != place.mBoard || !isOpen) {
            mMapParams[i].mScale -= 0.075f;
        } else {
            mMapParams[i].mScale += 0.075f;
        }
        mMapParams[i].mScale = MIN(1.0f, MAX(0.0f, mMapParams[i].mScale));
    }
    if (isOpen) {
        if (mMapSelectState == STATE_CLOSE) {
            mOpenRate -= 0.1f;
        } else {
            mOpenRate += 0.1f;
        }
    } else {
        mOpenRate -= 0.1f;
    }
    mOpenRate = MIN(1.0f, MAX(0.0f, mOpenRate));

    MapParam* param = FindParam(mSelectedPlaceId);
    if (param != 0 && mMapSelectState == STATE_NORMAL) {
        // Level for the display of the name, 0 for places without battles or those that are new.
        int level = 0;
        atn::D2A_Task* task = mMapName;
        Place* place = FindPlace(param->mId);
        int openState = GameTask::instance_->GetGlobalFlag(param->mOpenFlag);
        if (place != 0) {
            int visited = 0;
            if (openState >= 100) {
                visited = 1;
            }
            if (place->mId == db::PLACE_ARENA) {
                visited = 1;
            }
            if (visited && param->mIsBattle != 0) {
                if (place->mId == db::PLACE_ARENA) {
                    int chapterLevel = GetChapterLevel();
                    level = MIN(5, chapterLevel);
                } else {
                    const db::MapIDTable* table = db::GetMapIdTableFromId(place->mMapType, place->mMapNo, 1);
                    if (table != 0) {
                        level = table->mRevisitShownLevel;
                    }
                }
            }
        }
        task->GetVars().SetVariableFloat("battle", 0.0f);
        if (param->mIsBattle > 0) {
            task->GetVars().SetVariableFloat("battle", 1.0f);
        }
        if (task != 0) {
            int chapterNo = GameTask::instance_->GetChapterNo();
            const wchar_t* name = GetMapLinkName(param->mId);
            if (name != 0) {
                if (param->mId == db::PLACE_GURG_SHIP) {
                    if (chapterNo == 205000) {
                        name = GetMapLinkName(db::PLACE_TRISTA_SHIP);
                    }
                } else if (param->mId == AREA_MAP_ID) {
                    if (201000 <= chapterNo && chapterNo <= 202000) {
                        name = GetMapLinkName(db::PLACE_TO_GURG_SHIP);
                    }
                }
                task->GetVars().SetVariableString("mapName01", name);
                mMapNameLength = atn::Font::instance_->GetFontSizeUnicode(16.0f, name, true, 1, 0.0f);
            } else {
                task->GetVars().SetVariableString("mapName01", L"???");
                mMapNameLength = 48.0f;
            }
            task->GetVars().SetVariableFloat("msgLength", mMapNameLength);
            if (param->mIsBattle != 0) {
                mMapNameLength += 18.0f;
            }
            if (level >= 1) {
                task->GetVars().SetVariableFloat("revisitLevel", 1.0f);
            } else {
                task->GetVars().SetVariableFloat("revisitLevel", 0.0f);
            }
            task->GetVars().SetVariableFloat("lv1", 1.0f);
            task->GetVars().SetVariableFloat("lv2", 0.0f);
            task->GetVars().SetVariableFloat("lv3", 0.0f);
            task->GetVars().SetVariableFloat("lv4", 0.0f);
            task->GetVars().SetVariableFloat("lv5", 0.0f);
            if (level >= 5) {
                task->GetVars().SetVariableFloat("lv5", 1.0f);
            }
            if (level >= 4) {
                task->GetVars().SetVariableFloat("lv4", 1.0f);
            }
            if (level >= 3) {
                task->GetVars().SetVariableFloat("lv3", 1.0f);
            }
            if (level >= 2) {
                task->GetVars().SetVariableFloat("lv2", 1.0f);
            }
        }
        mMapNameScale += 0.2f;
        mMapNamePos = param->mPart->FindLocatorInstance()->mMtx.GetTranslation();
        mMapNamePos += atn::Vector3(-10.0f * mMapNameScale, 0.0f, 0.0f);
    } else {
        mMapNameScale -= 0.2f;
    }
    mMapNameScale = MIN(1.0f, MAX(0.0f, mMapNameScale));

    if (mMapSelectState == STATE_NORMAL) {
        if (mZoom == 1) {
            MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_WIDE, atn::constant::VEC3_ZERO, 0);
        } else {
            MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_ZOOM, atn::constant::VEC3_ZERO, 0);
        }
        mUiCursor->SetTimerStep(1.0f);
        if (mUiCursor->GetTimer() >= 5.0f) {
            mUiCursor->SetTimer(5.0f);
        }
    } else {
        mUiCursor->SetTimerStep(-1.0f);
    }
    atn::Vector3 cursor = mCursorPos + mBoardPosition;
    atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(cursor);
    mUiCursor->GetVars().SetVariablePos("base_pos", position.x, 0);
    mUiCursor->GetVars().SetVariablePos("base_pos", position.y, 1);
}

void NewCampPartsMapSelect::Draw() {
    if (mPartNum <= 0) {
        return;
    }
    for (int i = 0; i < PART_NUM; i++) {
        if (mBattleParts[i].mAnimeInstance != 0) {
            mBattleParts[i].mAnimeInstance->SetVisible(0);
        }
        if (mGoParts[i].mAnimeInstance != 0) {
            mGoParts[i].mAnimeInstance->SetVisible(0);
        }
        if (mCursorParts[i].mAnimeInstance != 0) {
            mCursorParts[i].mAnimeInstance->SetVisible(0);
        }
    }
    int isOpen = 0;
    mBoardBattle->FreezeTask();
    mMapLogo->FreezeTask();
    mBattleAnime->SetVisible(0);
    mGoAnime->SetVisible(0);
    if (mCampTask->mCameraFrame >= 30.0f) {
        isOpen = 1;
    }
    if (IsActivePage() && mCampTask->IsCameraMove() != 1) {
        mMapLogo->MeltTask();
    }

    if (IsWaiting()) {
        for (int i = 0; i < mPartNum; i++) {
            LayoutPart* part = &mParts[i];
            if (part->mAnime != 0) {
                part->mAnime->SetVisible(1);
            }
            if (part->mLocator != 0) {
                part->mLocator->mFlag.mIsHidden = 0;
                SetPartScale(part, 0.0f);
                PlacePart(part, "reference");
                UpdatePartScale(part);
            }
        }
        for (int i = 0; i < mBackNum; i++) {
            LayoutPart* part = &mBackParts[i];
            if (part->mAnime != 0) {
                part->mAnime->SetVisible(1);
            }
            if (part->mLocator != 0) {
                part->mLocator->mFlag.mIsHidden = 0;
                SetPartScale(part, 0.0f);
                PlacePart(part, "reference");
                UpdatePartScale(part);
            }
        }
        return;
    }

    for (int i = 0; i < mPartNum; i++) {
        LayoutPart* part = &mParts[i];
        MapParam& param = mMapParams[i];
        Place* place = FindPlace(param.mId);
        if (place == 0 || mBoard != param.mBoard) {
            if (part->mLocator != 0) {
                part->mLocator->mFlag.mIsHidden = 1;
            }
            if (part->mAnime != 0) {
                part->mAnime->SetVisible(0);
            }
            continue;
        }
        if (part->mLocator != 0) {
            part->mLocator->mFlag.mIsHidden = 0;
        }
        if (part->mAnime != 0) {
            part->mAnime->SetVisible(1);
        }
        UpdatePartMotion(part, 0, 7, 0.0f);

        atn::Matrix3x4 matrix(part->GetInstance()->mMtx);
        atn::Vector3 position = matrix.GetTranslation();
        position += atn::Lerp(mBackMoves[0].mOffset, atn::constant::VEC3_ZERO, mOpenRate);
        matrix.SetTranslation(position);
        part->GetInstance()->SetMatrix(matrix);
        SetPartScale(&mParts[i], mMapParams[i].mScale);
        PlacePart(part, "reference");
        UpdatePartScale(part);
        if (part->mAnime != 0 && part->mAnime->GetModel() != 0) {
            part->mAnime->GetModel()->SetVariableInt("blend0002", 0);
            part->mAnime->GetModel()->SetVariableFloat("icon", 0.0f);
            if (place != 0 && place->mState == Place::STATE_SHOWN) {
                part->mAnime->GetModel()->SetVariableInt("blend0002", -1);
            }
        }
        if (param.mBattlePart != 0) {
            param.mBattlePart->mAnimeInstance->SetVisible(1);
            param.mBattlePart->mAnimeInstance->GetModel()->SetVariableFloat("wRate", 1.18f);
            param.mBattlePart->mAnimeInstance->GetModel()->SetVariableFloat("hRate", 1.28f);
            PlacePart(param.mBattlePart, "reference");
            UpdatePartScale(param.mBattlePart);
            if (mSelectedPlaceId == param.mId && mMapSelectState == STATE_NORMAL) {
                if (mBattleAnime != 0 && mBattleAnime->GetModel() != 0) {
                    mBattleAnime->SetVisible(1);
                    mBattleAnime->GetModel()->SetVariableFloat("wRate", 1.18f);
                    mBattleAnime->GetModel()->SetVariableFloat("hRate", 1.28f);
                    PlaceAnime(param.mPart, mBattleAnime, atn::Vector3(0.0f, 0.0f, 0.0f),
                               atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                }
                if (param.mPart->mAnime != 0 && param.mPart->mAnime->GetModel() != 0) {
                    mBoardBattle->MeltTask();
                    atn::D2ARect rect = param.mPart->mAnime->GetModel()->GetRect("new_point");
                    atn::Vector3 position(rect.mX, rect.mY, 0.0f);
                    position.Transform(param.mPart->mAnime->GetMatrix());
                    position = atn::RenderManager::instance_->GetScreenPosition(position);
                    mBoardBattle->GetVars().SetVariablePos("base_point", position.x, 0);
                    mBoardBattle->GetVars().SetVariablePos("base_point", position.y, 1);
                }
            }
        }
        if (param.mGoPart != 0) {
            param.mGoPart->mAnimeInstance->SetVisible(1);
            param.mGoPart->mAnimeInstance->GetModel()->SetVariableFloat("wRate", 1.18f);
            param.mGoPart->mAnimeInstance->GetModel()->SetVariableFloat("hRate", 1.28f);
            PlacePart(param.mGoPart, "reference");
            UpdatePartScale(param.mGoPart);
            if (mSelectedPlaceId == param.mId && mMapSelectState == STATE_NORMAL) {
                if (mGoAnime != 0 && mGoAnime->GetModel() != 0) {
                    mGoAnime->SetVisible(1);
                    mGoAnime->GetModel()->SetVariableFloat("wRate", 1.18f);
                    mGoAnime->GetModel()->SetVariableFloat("hRate", 1.28f);
                    PlaceAnime(param.mPart, mGoAnime, atn::Vector3(0.0f, 0.0f, 0.0f),
                               atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                }
            }
        }
        if (param.mCursorPart != 0) {
            param.mCursorPart->mAnimeInstance->SetVisible(1);
            param.mCursorPart->mAnimeInstance->GetModel()->SetStep(0.0f);
            param.mCursorPart->mAnimeInstance->GetModel()->SetTimer(0.0f);
            param.mCursorPart->mAnimeInstance->GetModel()->SetVariableFloat("wRate", 1.18f);
            param.mCursorPart->mAnimeInstance->GetModel()->SetVariableFloat("hRate", 1.28f);
            PlacePart(param.mCursorPart, "reference");
            UpdatePartScale(param.mCursorPart);
        }
    }

    int chapterNo = GameTask::instance_->GetChapterNo();
    for (int i = 0; i < mBackNum; i++) {
        LayoutPart* part = &mBackParts[i];
        if (part->mLocator != 0) {
            if (sBackRanges[i].mChapterMin > chapterNo || sBackRanges[i].mChapterMax <= chapterNo ||
                mBoard != sBackRanges[i].mBoard) {
                part->mLocator->mFlag.mIsHidden = 1;
            } else {
                part->mLocator->mFlag.mIsHidden = 0;
            }
            UpdatePartMotion(part, 0, 7, 0.0f);
            atn::Matrix3x4 matrix(part->GetInstance()->mMtx);
            atn::Vector3 position = matrix.GetTranslation();
            position += atn::Lerp(mBackMoves[i].mOffset, atn::constant::VEC3_ZERO, mOpenRate);
            matrix.SetTranslation(position);
            part->GetInstance()->SetMatrix(matrix);
            PlacePart(part, "reference");
            UpdatePartScale(part);
        }
    }

    if (mMapNameScale <= 0.0f) {
        mMapName->FreezeTask();
    } else {
        atn::Vector3 scale(mMapNameScale, mMapNameScale, mMapNameScale);
        atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(mMapNamePos);
        mMapName->MeltTask();
        mMapName->GetVars().SetVariablePos("basePos", position.x, 0);
        mMapName->GetVars().SetVariablePos("basePos", position.y, 1);
        mMapName->GetVars().SetVariablePos("basePos", scale.x, 2);
        mMapName->GetVars().SetVariablePos("basePos", scale.y, 3);
    }

    if (IsActivePage()) {
        if (isOpen) {
            atn::Vector3 offset(0.0f, 0.0f, 0.0f);
            if (mZoom == 0 && mBoard == BOARD_MAIN) {
                if (GameTask::instance_->GetChapterNo() >= 401000) {
                    offset += atn::Vector3(0.0f, 60.0f, 0.0f);
                    if (mCampTask->mIsAspect43 == 0) {
                        offset += atn::Vector3(0.0f, 0.0f, 60.0f);
                    }
                }
            } else if (mZoom == 1) {
                offset = mCursorPos;
                offset += mZoomOffset;
            } else if (mZoom == 2) {
                offset = mCursorPos;
                offset += mZoomOffset;
                offset += atn::Vector3(5.0f, 0.0f, 8.0f * -mLeaveFrame);
            }
            mCampTask->SetNextCameraPosOfs(offset);
            mCampTask->SetNextCameraTargetOfs(offset);
        } else {
            atn::Vector3 offset(0.0f, 0.0f, 0.0f);
            mCampTask->SetNextCameraPosOfs(offset);
            mCampTask->SetNextCameraTargetOfs(offset);
        }
    } else {
        atn::Vector3 offset(0.0f, 0.0f, 0.0f);
        mCampTask->SetNextCameraPosOfs(offset);
        mCampTask->SetNextCameraTargetOfs(offset);
    }

    if (mCursorDebug != 0) {
        atn::Vector3 size(0.5f * (mCursorMax.x - mCursorMin.x), 0.5f * (mCursorMax.y - mCursorMin.y), 10.0f);
        atn::Vector3 center(0.5f * (mCursorMax.x + mCursorMin.x), 0.5f * (mCursorMax.y + mCursorMin.y), 0.0f);
        center += mBoardPosition;
        atn::DrawHelper::instance_->DrawBox(center, size, 0.0f, 0xFFFF0000, 0);
    }
}

void NewCampPartsMapSelect::SetupLayouts() {
    if (!mNeedsSetup) {
        return;
    }
    for (int i = 0; i < mPartNum; i++) {
        StartLayoutAnime(mParts[i].mAnime, 1, 0.0f, 1, 1.0f);
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->GetModel() != 0) {
            MapParam& param = mMapParams[i];
            const char* name = "thumbnail";
            if (strncmp(param.mThumbnail, "\0", 1) != 0) {
                char path[0x80];
                sprintf(path, "data/texture/%s.texture", param.mThumbnail);
                mParts[i].mAnime->GetModel()->SetTexture(name, path);
            }
        }
    }
    if (mCampTask->mCurrentParts != this) {
        SetLayoutVisible(0);
    }
    ResetFrameOn();
    mNeedsSetup = false;
    mMapSelectState = STATE_OPEN;
    mLastMapSelectState = STATE_OPEN;
    GetCurrentPlace(&mSelectedPlaceId);
    mBoard = BOARD_MAIN;
    mNextBoard = BOARD_MAIN;
    // The game looks the place up here and does not use the result (0x8051EDAC).
    if (FindPlaceIndex(mCampTask->GetOption().mPlaceId) > 0) {
        Place* place = FindPlace(mCampTask->GetOption().mPlaceId);
        if (place != 0) {
            MapParam* param = place->mParam;
        }
    }
    mStartPlaceId = mSelectedPlaceId;
    SetCursor(mSelectedPlaceId);
    mUnk19B4 = 0;
    ResetBack(1);
}

void NewCampPartsMapSelect::Open() {
    mPlaceStep = PLACE_STEP_MAKE;
    mUnk19B4 = 0;
    ResetBack(1);
    atn::EffectManager::instance_->GroupClear(this, 1, 0);
    DeleteSelectMember();
    SetLayoutVisible(0);
    mNeedsSetup = true;
    mUnkD6 = false;
    mUnkD7 = false;
    mZoom = 0;
    mBoard = BOARD_MAIN;
    mNextBoard = BOARD_MAIN;
    mLeaveFrame = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        mMapParams[i].mScale = 0.0f;
        SetPartScale(&mParts[i], 0.0f);
    }
}

void NewCampPartsMapSelect::Close() {
    mMapSelectState = STATE_OPEN;
    mLastMapSelectState = STATE_OPEN;
    DeleteSelectMember();
    mPlaceStep = PLACE_STEP_NONE;
    mPlaces.clear();
    mPlaceIds.Clear();
    mZoom = 0;
    mBoard = BOARD_MAIN;
    mNextBoard = BOARD_MAIN;
    mLeaveFrame = 0.0f;
    mCampTask->SetCameraOfs(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO);
    mUnk19B4 = 0;
    ResetBack(1);
    atn::EffectManager::instance_->GroupClear(this, 1, 0);
    ResetBattleParts();
    ResetGoParts();
    ResetCursorParts();
    mMapNameScale = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        StartLayoutAnime(mParts[i].mAnime, 1, 0.0f, 1, 1.0f);
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->GetModel() != 0) {
            const char* name = "thumbnail";
            if (strncmp(mMapParams[i].mThumbnail, "\0", 1) != 0) {
                char path[0x80];
                sprintf(path, "data/texture/sys_white.texture");
                mParts[i].mAnime->GetModel()->SetTexture(name, path);
            }
        }
    }
    mNeedsSetup = false;
    for (int i = 0; i < mPartNum; i++) {
        mMapParams[i].mScale = 0.0f;
        SetPartScale(&mParts[i], mMapParams[i].mScale);
    }
}

inline void NewCampPartsMapSelect::UpdateClose() {
    if (mOpenRate <= 0.0f) {
        switch (mBoard) {
            case BOARD_MAIN:
                if (mNextBoard == BOARD_VOLNO) {
                    mSelectedPlaceId = AREA_MAP_ID + WAY_VOLNO_TO_RURI;
                } else {
                    mSelectedPlaceId = AREA_MAP_ID + WAY_GURG_TO_VOLNO;
                }
                break;
            case BOARD_VOLNO:
                mSelectedPlaceId = AREA_MAP_ID + WAY_RURI_TO_VOLNO;
                break;
            case BOARD_GURG:
                mSelectedPlaceId = AREA_MAP_ID + WAY_VOLNO_TO_GURG;
                break;
        }
        mBoard = mNextBoard;
        SetCursor(mSelectedPlaceId);
        SetState(STATE_OPEN);
    }
}

inline void NewCampPartsMapSelect::UpdateConfirm() {
    if (MenuCommonTask::instance_->mQuestionCursor == 0) {
        PlaySystemSe(1);
        SetState(STATE_LEAVE);
    } else {
        PlaySystemSe(2);
        SetState(mLastMapSelectState);
    }
}

void NewCampPartsMapSelect::ExecutePage() {
    if (IsWaiting()) {
        return;
    }
    if (mGoToMapNext) {
        GoToMap();
        return;
    }
    switch (mMapSelectState) {
        case STATE_OPEN:
            if (mOpenRate >= 1.0f) {
                SetState(STATE_NORMAL);
            }
            break;
        case STATE_CLOSE:
            UpdateClose();
            break;
        case STATE_NORMAL:
            UpdateNormal();
            break;
        case STATE_SELECT_MEMBER:
            if (mSelectMember == 0) {
                SetState(STATE_NORMAL);
            } else if (mSelectMember->mState == SelectMember::STATE_CLOSE) {
                if (mSelectMember->mIsDecided != 0) {
                    SetState(STATE_CONFIRM);
                } else {
                    SetState(STATE_NORMAL);
                }
                DeleteSelectMember();
            }
            break;
        case STATE_CONFIRM:
            UpdateConfirm();
            break;
        case STATE_LEAVE:
            mLeaveFrame += 1.0f;
            if (15.0f <= mLeaveFrame && mLeaveFrame < 16.0f) {
                mCampTask->StartFadeOut(15);
            } else if (30.0f <= mLeaveFrame) {
                if (GameTask::instance_ != 0) {
                    GameTask::instance_->mFadeCapture->SetLayer(atn::RenderManager::LAYER_2D_OBJECT);
                    GameTask::instance_->mFadeCapture->CaptureScreen();
                    mGoToMapNext = true;
                }
            }
            break;
    }
    mUnkD7 = true;
    if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_C)) {
        PlaySystemSe(33);
        mZoom++;
        if (mZoom > 1) {
            mZoom = 0;
        }
    }
}

void NewCampPartsMapSelect::SetState(int state) {
    mLastMapSelectState = mMapSelectState;
    mMapSelectState = state;
    switch (state) {
        case STATE_OPEN:
            ResetBack(1);
            break;
        case STATE_CLOSE:
            ResetBack(0);
            atn::EffectManager::instance_->GroupClear(this, 1, 0);
            break;
        case STATE_NORMAL:
            StartWayEffects(mBoard);
            break;
        case STATE_SELECT_MEMBER: {
            DeleteSelectMember();
            Place* place = FindPlace(mSelectedPlaceId);
            if (place != 0) {
                mSelectMember = SelectMember::SetTask(this, place->mId, false);
            } else {
                SetState(STATE_NORMAL);
            }
            break;
        }
        case STATE_CONFIRM:
            MenuCommonTask::instance_->SetCheckMessage(0, 1);
            break;
        case STATE_LEAVE: {
            mZoom = 2;
            mLeaveFrame = 0.0f;
            if (atn::SoundManager::instance_ != 0) {
                atn::SoundManager::instance_->mRefuseSilent = 0;
            }
            atn::SoundHandle sound = PlaySystemSe(7);
            sound.SetVolume(0.0f, 55);
            if (atn::SoundManager::instance_ != 0) {
                atn::SoundManager::instance_->mRefuseSilent = 1;
            }
            break;
        }
    }
}

void NewCampPartsMapSelect::UpdateNormal() {
    atn::Pad* pad = atn::Pad::instance_;
    UpdateCursor();
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        if (mCampTask->mOption.mPage == NewCampTask::PAGE_MAP_SELECT) {
            mCampTask->ResetPage();
            mCampTask->StartClose();
        } else {
            mCampTask->ChangePage(NewCampTask::PAGE_TOP);
            mCampTask->SetCameraOfs(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO);
            PlaySystemSe(8);
            mZoom = 0;
            SetState(STATE_CLOSE);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        Place* place = FindPlace(mSelectedPlaceId);
        if (place != 0 && place->mState == Place::STATE_OPEN) {
            if (place->mId < AREA_MAP_ID) {
                if (GameTask::instance_->CanRevisitDungeon(place->mMapType, place->mMapNo, place->mMapSubNo)) {
                    SetState(STATE_SELECT_MEMBER);
                } else {
                    SetState(STATE_CONFIRM);
                }
            } else {
                switch (place->mId - AREA_MAP_ID) {
                    case WAY_RURI_TO_VOLNO:
                        mNextBoard = BOARD_VOLNO;
                        break;
                    case WAY_VOLNO_TO_RURI:
                        mNextBoard = BOARD_MAIN;
                        break;
                    case WAY_VOLNO_TO_GURG:
                        mNextBoard = BOARD_GURG;
                        break;
                    case WAY_GURG_TO_VOLNO:
                        mNextBoard = BOARD_MAIN;
                        break;
                }
                SetState(STATE_CLOSE);
                PlaySystemSe(9);
            }
            PlaySystemSe(1);
        } else {
            PlaySystemSe(11);
        }
    }
}

void NewCampPartsMapSelect::EnterPage() {
    SetCursor(mStartPlaceId);
    mGoToMapNext = false;
    mMapSelectState = STATE_OPEN;
    SetState(STATE_OPEN);
    mCursor = 0;
    mLeaveFrame = 0.0f;
    mZoom = 1;
}

void NewCampPartsMapSelect::GoToMap() {
    if (GameTask::instance_ == 0) {
        return;
    }
    mCampTask->StartFadeIn(0);
    mCampTask->ChangePage(NewCampTask::PAGE_TOP);
    Place* place = FindPlace(mSelectedPlaceId);
    mCampTask->ResetPage();
    mCampTask->Close();
    GameTask::instance_->mFadeCaptureLayer = atn::RenderManager::LAYER_2D_OBJECT;
    if (GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_TOWN &&
        place->mMapType == MapTask::MAP_TYPE_TOWN) {
        GameTask::instance_->StartWarp(place->mPointNo);
    } else {
        if (TacView::instance_ != 0 && TacView::instance_->IsOpen() != 0) {
            TacView::instance_->Close();
            GameTask::instance_->CloseBattleView();
        }
        GameTask::instance_->ChangeMap(place->mMapType, place->mMapNo, place->mMapSubNo, place->mPointNo, 1, 0, 18, 1);
        if (GameTask::instance_->GetCurrentScene() != 0) {
            GameTask::instance_->GetCurrentScene()->FreezeTask();
        }
    }
}

int NewCampPartsMapSelect::GetCurrentPlace(int* id) {
    MapTask* map = GameTask::instance_->GetCurrentMap();
    int mapType = map->GetMapType();
    int mapNo = map->GetMapId();
    int subNo = map->GetMapSubId();
    *id = db::PLACE_CENTRAL_SQUARE;
    FindPlace(db::PLACE_CENTRAL_SQUARE);  // the result is not used
    if (IsArielTavern(mapType, mapNo)) {
        if (FindPlace(db::PLACE_ARIEL_TAVERN) != 0) {
            *id = db::PLACE_ARIEL_TAVERN;
        }
    } else if (mapType == MapTask::MAP_TYPE_DUNGEON && mapNo == db::DUNGEON_ARENA) {
        if (FindPlace(db::PLACE_ARENA) != 0) {
            *id = db::PLACE_ARENA;
        }
    } else if (mapType == MapTask::MAP_TYPE_DUNGEON && mapNo == db::DUNGEON_CANNON_BASE) {
        if (FindPlace(db::PLACE_CANNON_CONTROL_ROOM) != 0) {
            *id = db::PLACE_CANNON_CONTROL_ROOM;
        }
    } else if (mapType == MapTask::MAP_TYPE_DUNGEON && mapNo == db::DUNGEON_TRIALS_TASHA) {
        if (FindPlace(db::PLACE_TOWER_OF_TRIALS) != 0) {
            *id = db::PLACE_TOWER_OF_TRIALS;
        }
    } else if (mapType == MapTask::MAP_TYPE_DUNGEON && mapNo == db::DUNGEON_TRISTA_SHIP) {
        if (FindPlace(db::PLACE_GURG_SHIP) != 0) {
            *id = db::PLACE_GURG_SHIP;
        }
    } else if (mapType == MapTask::MAP_TYPE_DUNGEON && mapNo == db::DUNGEON_SARMANDLE_TAVERN) {
        if (FindPlace(db::PLACE_SARMANDLE_TAVERN) != 0) {
            *id = db::PLACE_SARMANDLE_TAVERN;
        }
    } else if (mapType == MapTask::MAP_TYPE_TOWN && TownTask::instance_ != 0) {
        atn::Vector3 position = PlayerManager::instance_->GetCharaTop()->GetPosition();
        int x = 0;
        int y = 0;
        TownTask::instance_->GetBlockIndex(position, &x, &y);
        Place* place = FindPlace(x, y);
        if (place != 0) {
            *id = place->mId;
        }
    } else {
        for (unsigned int i = 0; i < mPlaces.size(); i++) {
            if (mapType == mPlaces[i].mMapType && mapNo == mPlaces[i].mMapNo) {
                *id = mPlaces[i].mId;
                FindPlace(*id);  // the result is not used
                if (subNo == mPlaces[i].mMapSubNo) {
                    break;
                }
            }
        }
    }
    return 1;
}

static int GetBoardNo(const char* name) {
    for (int i = 0; i < 3; i++) {
        if (strcmp(sBoardNames[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

void NewCampPartsMapSelect::ReadMapParams() {
    atn::Csv csv;
    MapParam param;
    csv.SetData(mMapParamFile.GetBuffer(), mMapParamFile.GetSize());
    do {
        param.Clear();
        if (strncmp(csv.GetNextCell(), ";", 1) == 0) {
            continue;
        }
        param.mId = atn::atoi(csv.GetNextCell());
        csv.GetNextCell();
        csv.GetNextCell();
        param.mIsBattle = atn::atoi(csv.GetNextCell());
        param.mPlaceType = atn::atoi(csv.GetNextCell());
        csv.GetNextCell();
        param.mOpenFlag = atn::atoi(csv.GetNextCell());
        param.mBoard = GetBoardNo(csv.GetNextCell());
        param.mPartNo = atn::atoi(csv.GetNextCell());
        sprintf(param.mThumbnail, "%s", csv.GetNextCell());
        std::string cell;
        for (int i = 0; i < 5; i++) {
            cell.clear();
            cell = csv.GetNextCell();
            if (cell.size() >= 3) {
                param.mCells[i].mX = atn::atoi(cell.c_str());
                param.mCells[i].mY = atn::atoi(cell.c_str() + 2);
            }
        }
        mMapParams.push_back(param);
    } while (csv.NextLine());
    mMapParamFile.Release();
}

inline bool NewCampPartsMapSelect::IsPlaceVisible(MapParam* param) {
    bool visible = true;
    if (mCampTask->mUnlockMapAll == 0 && GameTask::instance_ != 0 && param != 0 && param->mOpenFlag > 0 &&
        !GameTask::instance_->GetGlobalFlag(param->mOpenFlag)) {
        visible = false;
    }
    if (param == 0 || param->mPart == 0) {
        visible = false;
    }
    return visible;
}

void NewCampPartsMapSelect::MakePlaceList() {
    mPlaces.clear();

    int chapterNo = 0;
    int mapLinkState = 0;
    if (GameTask::instance_ != 0) {
        chapterNo = GameTask::instance_->GetChapterNo();
        mapLinkState = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_MAP_LINK_STATE);
    }

    for (int i = 0; i < GetMapLinkNum(); i++) {
        int id = GetMapLinkId(i);
        const db::MapLinkJump* jump = GetMapLinkJump(id, chapterNo, mapLinkState);
        const db::MapLinkDisp* disp = GetMapLinkDisp(id, chapterNo, mapLinkState);
        if (id <= 0 || jump == 0 || disp == 0) {
            continue;
        }

        Place place;
        place.mState = disp->mState;
        if (place.mState == 0 || id >= AREA_MAP_ID) {
            continue;
        }
        place.mParam = FindParam(id);
        place.mId = id;
        if (place.mState == Place::STATE_OPEN && GameTask::instance_ != 0) {
            if (GameTask::instance_->IsBattle() || GameTask::instance_->GetState() == GameTask::STATE_SHOP ||
                GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SHOP_OPEN) ||
                GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_MAP_LINK_OFF)) {
                place.mState = Place::STATE_SHOWN;
            }
        }
        place.mMapType = jump->mMapType;
        place.mMapNo = jump->mMapNo;
        place.mMapSubNo = jump->mSubNo;
        place.mPointNo = jump->mPoint;

        if (IsPlaceVisible(place.mParam)) {
            mPlaces.push_back(place);
        }
    }

    MapTask* map = GameTask::instance_->GetCurrentMap();
    bool isArielTavern = IsArielTavern(map->GetMapType(), map->GetMapId());

    int currentId = db::PLACE_ARIEL_TAVERN;
    GetCurrentPlace(&currentId);
    MapParam* current = FindParam(currentId);
    for (unsigned int i = 0; i < mPlaces.size(); i++) {
        Place& place = mPlaces[i];
        MapParam* param = place.mParam;
        if ((place.mState == Place::STATE_SHOWN || place.mState == Place::STATE_OPEN) && GameTask::instance_ != 0) {
            if (isArielTavern) {
                place.mState = Place::STATE_SHOWN;
                if (param == 0 || param->mPlaceType == MapParam::PLACE_TYPE_CASTLE) {
                    place.mState = Place::STATE_HIDDEN;
                }
            }
            if (current != 0) {
                switch (current->mPlaceType) {
                    case MapParam::PLACE_TYPE_DUNGEON:
                    case MapParam::PLACE_TYPE_REVISIT_NO_BATTLE:
                        place.mState = Place::STATE_SHOWN;
                        if (param == 0 || param->mPlaceType == MapParam::PLACE_TYPE_CASTLE) {
                            place.mState = Place::STATE_HIDDEN;
                        }
                        break;
                    case MapParam::PLACE_TYPE_TOWN:
                    case MapParam::PLACE_TYPE_GURG_SHIP:
                        if (param == 0 || param->mPlaceType == MapParam::PLACE_TYPE_CASTLE) {
                            place.mState = Place::STATE_HIDDEN;
                        }
                        break;
                    case MapParam::PLACE_TYPE_CASTLE:
                        if (param == 0 || param->mPlaceType != MapParam::PLACE_TYPE_CASTLE) {
                            place.mState = Place::STATE_HIDDEN;
                        }
                        break;
                }
            }
        }
    }

    // The ways to the other boards. mMapType to mPointNo are not set here: the game stores the register of chapterNo in
    // all four, and the free registers of the loop above show that they have no value.
    for (int i = 0; i < AREA_MAP_NUM; i++) {
        Place place;
        place.mId = AREA_MAP_ID + i;
        place.mParam = FindParam(place.mId);
        place.mState = Place::STATE_OPEN;
        if (sWayRanges[i].mChapterMin <= chapterNo && sWayRanges[i].mChapterMax > chapterNo) {
            mPlaces.push_back(place);
        }
    }

    for (Place* place = mPlaces.begin(); place != mPlaces.end();) {
        if (place->mState == Place::STATE_HIDDEN) {
            place = mPlaces.erase(place);
        } else {
            place++;
        }
    }
}

int NewCampPartsMapSelect::IsWaiting() {
    int isWaiting = 1;
    if (mPlaceStep == PLACE_STEP_MAKE) {
        MakePlaceList();
        mPlaceIds.Clear();
        for (unsigned int i = 0; i < mPlaces.size(); i++) {
            Place& place = mPlaces[i];
            mPlaceIds.Add(place.mId);
        }
        for (int i = 0; i < mPlaces.size(); i++) {
            Place& place = mPlaces[i];
            MapParam* param = FindParam(mPlaces[i].mId);
            if (param != 0) {
                if (place.mState == Place::STATE_OPEN) {
                    if (param->mIsBattle > 0) {
                        for (int j = 0; j < PART_NUM; j++) {
                            LayoutPart& part = mBattleParts[j];
                            if (!part.mShowWithPage) {
                                param->mBattlePart = &part;
                                part.mLocator = param->mPart->mLocator;
                                part.mBaseMatrix = param->mPart->mBaseMatrix;
                                part.mShowWithPage = true;
                                break;
                            }
                        }
                    } else if (place.mId < AREA_MAP_ID) {
                        for (int j = 0; j < PART_NUM; j++) {
                            LayoutPart& part = mGoParts[j];
                            if (!part.mShowWithPage) {
                                param->mGoPart = &part;
                                part.mLocator = param->mPart->mLocator;
                                part.mBaseMatrix = param->mPart->mBaseMatrix;
                                part.mShowWithPage = true;
                                break;
                            }
                        }
                    }
                } else {
                    for (int j = 0; j < PART_NUM; j++) {
                        LayoutPart& part = mCursorParts[j];
                        if (!part.mShowWithPage) {
                            param->mCursorPart = &part;
                            part.mLocator = param->mPart->mLocator;
                            part.mBaseMatrix = param->mPart->mBaseMatrix;
                            part.mShowWithPage = true;
                            break;
                        }
                    }
                }
            }
        }
        mItemNum = mPlaceIds.GetSize();
        isWaiting = 0;
        mSelectedPlaceId = -1;
        mPlaceStep = PLACE_STEP_DONE;
    } else if (mPlaceStep == PLACE_STEP_DONE) {
        isWaiting = 0;
    }
    return isWaiting;
}

// Square of the length on the map, without z.
static float GetLengthSq2D(const atn::Vector3& vector) {
    return vector.x * vector.x + vector.y * vector.y;
}

void NewCampPartsMapSelect::UpdateCursor() {
    atn::Vector3 move;
    move.x = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    move.y = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    move.z = 0.0f;
    if (fabsf(move.x) < 0.3f) {
        move.x = 0.0f;
    }
    if (fabsf(move.y) < 0.3f) {
        move.y = 0.0f;
    }

    MapParam* previous = FindParam(mSelectedPlaceId);
    mSelectedPlaceId = -1;
    MapParam* param = 0;
    float nearest = 1.0e16f;
    for (int i = 0; i < mPartNum; i++) {
        MapParam& place = mMapParams[i];
        if (FindPlace(place.mId) != 0 && mBoard == place.mBoard) {
            atn::Vector3 position = place.mPart->GetInstance()->mMtx.GetTranslation();
            position -= mBoardPosition;
            float length = GetLengthSq2D(mCursorPos - position);
            if (length >= mLockLength * mLockLength) {
                continue;
            }
            if (length < nearest) {
                nearest = length;
                mSelectedPlaceId = place.mId;
                param = &place;
            }
        }
    }
    if (param != 0 && param != previous) {
        PlaySystemSe(3);
    }
    if (param != 0) {
        atn::Vector3 direction;
        atn::Vector3 position = param->mPart->FindLocatorInstance()->mMtx.GetTranslation();
        position -= mBoardPosition;
        direction = position - mCursorPos;
        // BUG: this is the square of the length, but it is used as the length.
        float length = GetLengthSq2D(direction);
        if (length > 0.1f) {
            if (length > 3.0f * mMoveSpeed) {
                length = 3.0f * mMoveSpeed;
            }
            direction.Normalize();
            direction *= length;
            if (previous == param) {
                direction *= mLockSpeed * mLockRate;
            } else {
                direction *= mLockSpeed;
            }
            move += direction;
        }
    }
    mCursorPos += move * mMoveSpeed;

    if (mBoard == BOARD_GURG) {
        mCursorPos.x = MAX(-150.0f, MIN(0.0f, mCursorPos.x));
        mCursorPos.y = MAX(-60.0f, MIN(50.0f, mCursorPos.y));
    } else {
        atn::Vector3 min(0.0f, 0.0f, 0.0f);
        atn::Vector3 max(0.0f, 0.0f, 0.0f);
        if (mBoard == BOARD_MAIN) {
            if (GameTask::instance_->GetChapterNo() >= 401000) {
                min += atn::Vector3(0.0f, 60.0f, 0.0f);
                min += atn::Vector3(-20.0f, -30.0f, 0.0f);
                max += atn::Vector3(0.0f, 60.0f, 0.0f);
                max += atn::Vector3(50.0f, 5.0f, 0.0f);
            }
        } else {
            min += atn::Vector3(0.0f, -15.0f, 0.0f);
            max += atn::Vector3(0.0f, 0.0f, 0.0f);
        }
        mCursorPos.x = MAX(mCursorMin.x + min.x, MIN(mCursorMax.x + max.x, mCursorPos.x));
        mCursorPos.y = MAX(mCursorMin.y + min.y, MIN(mCursorMax.y + max.y, mCursorPos.y));
    }
}

void NewCampPartsMapSelect::ResetBack(int reset) {
    if (reset) {
        mOpenRate = 0.0f;
    }
    int direction = 0;
    for (int i = 0; i < mBackNum; i++) {
        switch (mBoard) {
            case BOARD_MAIN:
                direction = 1;
                break;
            case BOARD_VOLNO:
                direction = -1;
                break;
            case BOARD_GURG:
                direction = -1;
                break;
        }
        if (direction < 0) {
            mBackMoves[i].mOffset = -mBackOffset;
        } else {
            mBackMoves[i].mOffset = mBackOffset;
        }
        if (reset) {
            mBackMoves[i].mUnk0C = 0.0f;
            mBackMoves[i].mUnk10 = 0;
        }
    }
}

void NewCampPartsMapSelect::StartWayEffects(int board) {
    atn::EffectManager::instance_->GroupClear(this, 1, 0);
    int chapterNo = GameTask::instance_->GetChapterNo();
    for (int i = 0; i < AREA_MAP_NUM; i++) {
        if (sWayRanges[i].mChapterMin <= chapterNo && sWayRanges[i].mChapterMax > chapterNo &&
            mBoard == sWayRanges[i].mBoard) {
            MapParam* param = FindParam(AREA_MAP_ID + i);
            if (param != 0 && param->mPart != 0) {
                atn::EffectManager::instance_->mDirector.mDrawGroup = 1;
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CAMP);
                atn::eff::nbEffGroup(this, 1);
                atn::Vector3 rotation = mEffectRot[i];
                atn::Vector3 position = param->mPart->GetInstance()->mMtx.GetTranslation();
                if (i == 4) {
                    atn::EffectManager::instance_->PlayEx(&mWay4Eff, &position, &rotation, 2.5f);
                } else {
                    atn::EffectManager::instance_->PlayEfp(mMenuMapEfp, position, rotation, 1.0f);
                    rotation = atn::Vector3(0.0f, (float)M_PI, 0.0f);
                    atn::EffectManager::instance_->PlayEfp(mWayEfp, position, rotation, 1.0f);
                }
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
                atn::EffectManager::instance_->mDirector.mDrawGroup = 0;
            }
        }
    }
}

void NewCampPartsMapSelect::ResetMaterialSet() {
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].GetModel() != 0) {
            mCampTask->ResetModelMaterialSet(SetConfig::instance_->GetCampVariation(), mParts[i].GetModel());
        }
    }
}

void NewCampPartsMapSelect::ResetFrameOn() {
    float frameOn = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->GetModel() != 0) {
            mParts[i].mAnime->GetModel()->SetVariableFloat("frameOn", frameOn);
        }
    }
}
