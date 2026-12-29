#include "NewCampPartsOption.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include <macros.h>

#include "GameTask.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "NewCampTask.h"
#include "SetConfig.h"
#include "atn/MathConstant.h"
#include "CampCommon.h"
#include "atn/Csv.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/Font.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"

static const NewCampPartsBase::PartName sPartNames[NewCampPartsOption::PART_NUM] = {
    {"option_board01_0001", "option_logo.d2a", false},
    {"option_board03_0002", "", false},
    {"option_board02_0002", "", true},
    {"option_board02_0003", "", false},
    {"option_board02_0004", "", true},
    {"option_board02_0001", "", true},
    {"option_board02_0005", "", true},
};

static const char* const sLocatorSetName = "option_board";

// Does the part move with the pages.
static const int sIsPagePart[NewCampPartsOption::PART_NUM] = {0, 0, 1, 1, 1, 1, 1};

// Texts of one item, sizeof 0x18.
struct ItemText {
    MenuTextId mName;          // +0x00
    MenuTextId mHelp;          // +0x08
    int mNum;                  // +0x10, number of values
    const MenuTextId* mNames;  // +0x14, names of the values, 0 for a bar
};

static const MenuTextId sOnOffNames[2] = {{0, 10013}, {0, 10012}};
static const MenuTextId sCommandNames[2] = {{0, 10016}, {0, 10018}};
static const MenuTextId sControllerNames[2] = {{0, 10019}, {0, 10020}};
static const MenuTextId sSoundModeNames[3] = {{0, 10021}, {0, 10022}, {0, 10023}};
static const MenuTextId sScreenNames0[4] = {{0, 10051}, {0, 10052}, {0, 10053}, {0, 10054}};
static const MenuTextId sScreenNames6[3] = {{0, 10051}, {0, 10053}, {0, 10056}};
static const MenuTextId sReverseNames[2] = {{0, 10057}, {0, 10058}};
static const MenuTextId sGuardNames[2] = {{0, 10061}, {0, 10062}};
static const MenuTextId sBrightnessNames[1] = {{0, 9000153}};

static const ItemText sCommandTexts[1] = {
    {{0, 10000}, {0, -1}, 1, sCommandNames},
};
static const ItemText sControllerTexts[2] = {
    {{0, 10026}, {0, 1000002}, 2, sGuardNames},
    {{0, 10001}, {0, 1000001}, 2, sControllerNames},
};
static const ItemText sController2Texts[6] = {
    {{0, 10028}, {0, 1000003}, 11, 0},
    {{0, 9000145}, {0, 9000148}, 11, 0},
    {{0, 9000144}, {0, 9000147}, 11, 0},
    {{0, 10063}, {0, 1000004}, 2, sOnOffNames},
    {{0, 10059}, {0, 1000005}, 2, sReverseNames},
    {{0, 10060}, {0, 1000006}, 2, sReverseNames},
};
static const ItemText sScreenTexts[8] = {
    {{0, 10025}, {0, 1000014}, 4, sScreenNames0},
    {{0, 10006}, {0, 1000015}, 2, sOnOffNames},
    {{0, 10014}, {0, 1000017}, 2, sOnOffNames},
    {{0, 10015}, {0, 1000016}, 2, sOnOffNames},
    {{0, 10010}, {0, 1000018}, 2, sOnOffNames},
    {{0, 10011}, {0, 1000019}, 2, sOnOffNames},
    {{0, 10009}, {0, 1000020}, 3, sScreenNames6},
    {{0, 10027}, {0, 1000021}, 2, sOnOffNames},
};
static const ItemText sSoundTexts[5] = {
    {{0, 10003}, {0, 1000010}, 11, 0},
    {{0, 10004}, {0, 1000011}, 11, 0},
    {{0, 10005}, {0, 1000012}, 11, 0},
    {{0, 10002}, {0, 1000013}, 3, sSoundModeNames},
    {{0, 10065}, {0, 1000022}, 1, sBrightnessNames},
};
static const ItemText sCameraTexts[3] = {
    {{0, 10029}, {0, 1000007}, 11, 0},
    {{0, 10059}, {0, 1000008}, 2, sReverseNames},
    {{0, 10060}, {0, 1000009}, 2, sReverseNames},
};

static const ItemText* const sItemTexts[NewCampPartsOption::PAGE_NUM] = {
    sCommandTexts, sControllerTexts, sController2Texts, sCameraTexts, sScreenTexts, sSoundTexts,
};

// Help of the two settings of the command page.
static const MenuTextId sCommandHelp[NewCampPartsOption::COMMAND_NUM] = {{0, 1000000}, {0, 1000023}};

inline int NewCampPartsOption::Item::IsMoving() const {
    if (mAnime != 0 && mAnime->GetModel() != 0 && !IsBar() &&
        !(fabsf(mAnime->GetModel()->GetStep()) < FLT_EPSILON)) {
        return 1;
    }
    return 0;
}

inline void NewCampPartsOption::Page::StartLoad(int noWait) {
    mAnime->Start(noWait);
    for (int i = 0; i < mNum; i++) {
        mItems[i].mAnime->Start(noWait);
    }
}

inline void NewCampPartsOption::Page::SetTaskPause(int pause) {
    mAnime->SetTaskPause(pause);
    for (int i = 0; i < mNum; i++) {
        mItems[i].mAnime->SetTaskPause(pause);
    }
}

inline void NewCampPartsOption::Page::SetVisible(int visible) {
    if (mAnime != 0) {
        mAnime->SetVisible(visible);
    }
    for (int i = 0; i < mNum; i++) {
        if (mItems[i].GetAnime() != 0) {
            mItems[i].GetAnime()->SetVisible(visible);
        }
    }
}

inline int NewCampPartsOption::Page::IsLoading() const {
    if (mAnime != 0 && mAnime->IsLoading()) {
        return 1;
    }
    for (int i = 0; i < mNum; i++) {
        if (mItems[i].mAnime->IsLoading()) {
            return 1;
        }
    }
    return 0;
}

NewCampPartsOption* NewCampPartsOption::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampPartsOption(parent);
    }
    return 0;
}

NewCampPartsOption::NewCampPartsOption(NewCampTask* parent)
    : NewCampPartsBase(parent),
      mMoveRate(0.0f),
      mOptionState(STATE_PAGE),
      mLastOptionState(STATE_PAGE),
      mPageCursor(0),
      mPage(0),
      mArrow(0.0f),
      mMoveOffset(292.0f, 0.0f, 0.0f) {
    mFolderName = "option_board";
    mPartNum = PART_NUM;
    if (mPartNum > 0) {
        mParts.reset(new (MEMORY_TAG_1, "", "", 0) LayoutPart[mPartNum]);
        CreateParts(mPartNum, mParts.get(), sPartNames, 0, 0);
        StartParts(mPartNum, mParts.get(), 1);
    }
    mXsca.LoadRequest("camera/ui/option_camera.xsca");
    mPages[PAGE_COMMAND].mAnime = atn::D3Anime::SetTask(this, "/data/d2anime/option_controller.d2a", 1);
    mPages[PAGE_COMMAND].mAnime->SetTaskPause(1);
    mPages[PAGE_COMMAND].mNum = 1;
    mPages[PAGE_COMMAND].mItems.reset(new (MEMORY_TAG_1, "", "", 0) Item[mPages[PAGE_COMMAND].mNum]);
    mPages[PAGE_COMMAND].SetItem(0, ITEM_SELECT4, this);
    mPages[PAGE_CONTROLLER].mAnime = atn::D3Anime::SetTask(this, "/data/d2anime/option_controller_b.d2a", 1);
    mPages[PAGE_CONTROLLER].mAnime->SetTaskPause(1);
    mPages[PAGE_CONTROLLER].mNum = 2;
    mPages[PAGE_CONTROLLER].mItems.reset(new (MEMORY_TAG_1, "", "", 0) Item[mPages[PAGE_CONTROLLER].mNum]);
    mPages[PAGE_CONTROLLER].SetItem(0, ITEM_SELECT7, this);
    mPages[PAGE_CONTROLLER].SetItem(1, ITEM_SELECT9, this);
    mPages[PAGE_CONTROLLER2].mAnime = atn::D3Anime::SetTask(this, "/data/d2anime/option_controller_c.d2a", 1);
    mPages[PAGE_CONTROLLER2].mAnime->SetTaskPause(1);
    mPages[PAGE_CONTROLLER2].mNum = 6;
    mPages[PAGE_CONTROLLER2].mItems.reset(new (MEMORY_TAG_1, "", "", 0) Item[mPages[PAGE_CONTROLLER2].mNum]);
    mPages[PAGE_CONTROLLER2].SetItem(0, ITEM_BAR2, this);
    mPages[PAGE_CONTROLLER2].SetItem(1, ITEM_BAR2, this);
    mPages[PAGE_CONTROLLER2].SetItem(2, ITEM_BAR2, this);
    mPages[PAGE_CONTROLLER2].SetItem(3, ITEM_SELECT3, this);
    mPages[PAGE_CONTROLLER2].SetItem(4, ITEM_SELECT5, this);
    mPages[PAGE_CONTROLLER2].SetItem(5, ITEM_SELECT5, this);
    mPages[PAGE_CAMERA].mAnime = atn::D3Anime::SetTask(this, "/data/d2anime/option_camera.d2a", 1);
    mPages[PAGE_CAMERA].mAnime->SetTaskPause(1);
    mPages[PAGE_CAMERA].mNum = 3;
    mPages[PAGE_CAMERA].mItems.reset(new (MEMORY_TAG_1, "", "", 0) Item[mPages[PAGE_CAMERA].mNum]);
    mPages[PAGE_CAMERA].SetItem(0, ITEM_BAR2, this);
    mPages[PAGE_CAMERA].SetItem(1, ITEM_SELECT5, this);
    mPages[PAGE_CAMERA].SetItem(2, ITEM_SELECT5, this);
    mPages[PAGE_SCREEN].mAnime = atn::D3Anime::SetTask(this, "/data/d2anime/option_screen.d2a", 1);
    mPages[PAGE_SCREEN].mAnime->SetTaskPause(1);
    mPages[PAGE_SCREEN].mNum = 8;
    mPages[PAGE_SCREEN].mItems.reset(new (MEMORY_TAG_1, "", "", 0) Item[mPages[PAGE_SCREEN].mNum]);
    mPages[PAGE_SCREEN].SetItem(0, ITEM_SELECT6, this);
    mPages[PAGE_SCREEN].SetItem(1, ITEM_SELECT3, this);
    mPages[PAGE_SCREEN].SetItem(2, ITEM_SELECT3, this);
    mPages[PAGE_SCREEN].SetItem(3, ITEM_SELECT3, this);
    mPages[PAGE_SCREEN].SetItem(4, ITEM_SELECT3, this);
    mPages[PAGE_SCREEN].SetItem(5, ITEM_SELECT3, this);
    mPages[PAGE_SCREEN].SetItem(6, ITEM_SELECT6, this);
    mPages[PAGE_SCREEN].SetItem(7, ITEM_SELECT3, this);
    mPages[PAGE_SOUND].mAnime = atn::D3Anime::SetTask(this, "/data/d2anime/option_sound.d2a", 1);
    mPages[PAGE_SOUND].mAnime->SetTaskPause(1);
    mPages[PAGE_SOUND].mNum = 5;
    mPages[PAGE_SOUND].mItems.reset(new (MEMORY_TAG_1, "", "", 0) Item[mPages[PAGE_SOUND].mNum]);
    mPages[PAGE_SOUND].SetItem(0, ITEM_BAR2, this);
    mPages[PAGE_SOUND].SetItem(1, ITEM_BAR2, this);
    mPages[PAGE_SOUND].SetItem(2, ITEM_BAR2, this);
    mPages[PAGE_SOUND].SetItem(3, ITEM_SELECT1, this);
    mPages[PAGE_SOUND].SetItem(4, ITEM_SELECT8, this);
    mControllerCursor = atn::D3Anime::SetTask(this, "/data/d2anime/option_controller_cursor.d2a", 1);
    mControllerCursor->SetTaskPause(1);
    mControllers[0] = atn::D3Anime::SetTask(this, "/data/d2anime/option_controller0.d2a", 1);
    mControllers[0]->SetTaskPause(1);
    mControllers[1] = atn::D3Anime::SetTask(this, "/data/d2anime/option_controller2.d2a", 1);
    mControllers[1]->SetTaskPause(1);
    mControllerDives[0] = atn::D3Anime::SetTask(this, "/data/d2anime/option_controller0_dive.d2a", 1);
    mControllerDives[0]->SetTaskPause(1);
    mControllerDives[1] = atn::D3Anime::SetTask(this, "/data/d2anime/option_controller2_dive.d2a", 1);
    mControllerDives[1]->SetTaskPause(1);
    for (int i = 0; i < LAYOUT_NUM; i++) {
        mDiveAlpha[i] = 0.0f;
    }
    mBrightness = 0;
    mBrightnessBase = atn::D2A_Task::SetTask(this, "/data/d2anime/brightness_base.d2a", 0);
    mBrightnessBase->SetTaskPause(1);
    mBrightnessBar = atn::D2A_Task::SetTask(this, "/data/d2anime/brightness_bar.d2a", 0);
    mBrightnessBar->SetTaskPause(1);
    mStatusSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/status_select.d2a", 0);
    mStatusSelect->SetTaskPause(1);
    mCommandNames.clear();
    mControllerInfoFile.LoadRequest("database/camp/controller_info_xx.u16");
    for (int i = 0; i < PAGE_NUM; i++) {
        mPages[i].StartLoad(1);
    }
    mIsCommandChange = 0;
    ResetCommands();
}

NewCampPartsOption::~NewCampPartsOption() {}

// Starts the layouts of a page and sets its texts.
void NewCampPartsOption::Page::Start(const ItemText* texts) {
    StartLayoutAnime(mAnime, 1, 0.0f, 0, 0.0f);
    for (int i = 0; i < mNum; i++) {
        Item* item = &mItems[i];
        StartLayoutAnime(item->mAnime, 1, 0.0f, 0, 0.0f);
        if (texts != 0) {
            item->mNames = texts[i].mNames;
            item->mNum = texts[i].mNum;
            item->mAnime->GetModel()->SetVariableString("name", GetMenuText(&texts[i].mName));
        }
    }
}

int NewCampPartsOption::IsLoading() {
    return 0;
}

void NewCampPartsOption::SetMap(MapTask* map) {
    PlaceParts(map, mParts.get(), sPartNames, mPartNum, sLocatorSetName);
    mPageTimer = -1.0f;
    for (int i = 0; i < PAGE_NUM; i++) {
        mPages[i].SetTaskPause(0);
    }
    mCursor = 0;
    mItemNum = 0;
    mTop = 0;
    mRowNum = 0;
}

void NewCampPartsOption::ReadCommandNames() {
    mCommandNames.clear();
    atn::CsvU csv;
    CommandName command;
    csv.SetData((const wchar_t*)mControllerInfoFile.GetBuffer(), mControllerInfoFile.GetSize() / sizeof(wchar_t));
    do {
        if (wcsncmp(csv.GetNextCell(), L"\0", 1) != 0) {
            std::string name;
            atn::Font::Order()->ConvertSjis(name, csv.GetNextCell());
            command.mName = name.c_str();
            command.mTexts[0][0] = csv.GetNextCell();
            command.mTexts[0][1] = csv.GetNextCell();
            command.mTexts[1][0] = csv.GetNextCell();
            command.mTexts[1][1] = csv.GetNextCell();
            mCommandNames.push_back(command);
        }
    } while (csv.NextLine());
    ExchangeCommandNames();
}

void NewCampPartsOption::ExchangeCommandNames() {
    for (int i = 0; i < LAYOUT_NUM; i++) {
        if (mControllers[i]->GetModel() != 0) {
            mControllers[i]->GetModel()->SetVariableFloat("changeCZ", 0.0f);
        }
    }
    atn::static_string<32, wchar_t> text;
    if (mCommands[0] == 1) {
        CommandName& command6 = mCommandNames[6];
        CommandName& command7 = mCommandNames[7];
        text = command6.mTexts[0][0];
        command6.mTexts[0][0] = command7.mTexts[0][0];
        command7.mTexts[0][0] = text;
        text = command6.mTexts[0][1];
        command6.mTexts[0][1] = command7.mTexts[0][1];
        command7.mTexts[0][1] = text;
        CommandName& command12 = mCommandNames[12];
        CommandName& command13 = mCommandNames[13];
        text = command12.mTexts[1][0];
        command12.mTexts[1][0] = command13.mTexts[1][0];
        command13.mTexts[1][0] = text;
        text = command12.mTexts[1][1];
        command12.mTexts[1][1] = command13.mTexts[1][1];
        command13.mTexts[1][1] = text;
        for (int i = 0; i < LAYOUT_NUM; i++) {
            if (mControllers[i]->GetModel() != 0) {
                mControllers[i]->GetModel()->SetVariableFloat("changeCZ", 1.0f);
            }
        }
    }
    if (mCommands[1] == 1) {
        CommandName& command8 = mCommandNames[8];
        CommandName& command9 = mCommandNames[9];
        text = command8.mTexts[0][0];
        command8.mTexts[0][0] = command9.mTexts[0][0];
        command9.mTexts[0][0] = text;
        text = command8.mTexts[0][1];
        command8.mTexts[0][1] = command9.mTexts[0][1];
        command9.mTexts[0][1] = text;
    }
}

// Sets the names of the commands in the pictures of the controllers.
void NewCampPartsOption::SetCommandNames(int setting) {
    for (int i = 0; i < LAYOUT_NUM; i++) {
        if (mControllers[i]->GetModel() != 0) {
            for (unsigned int j = 0; j < mCommandNames.size(); j++) {
                mControllers[i]->GetModel()->SetVariableString(mCommandNames[j].mName.c_str(),
                                                          mCommandNames[j].mTexts[i][setting].c_str());
            }
            mControllers[i]->GetModel()->SetVariableFloat("commandOn", 1.0f);
        }
    }
}

void NewCampPartsOption::Execute() {
    SetupLayouts();
    for (int i = 0; i < PAGE_NUM; i++) {
        for (int j = 0; j < mPages[i].mNum; j++) {
            Item* item = mPages[i].mItems.get() + j;
            atn::D3AnimeInstance* anime = item->mAnime;
            if (item->IsMoving() && anime->GetModel() != 0) {
                atn::D2A_TaskInstanceBase<32, 8>* model = anime->GetModel();
                if (model->GetStep() < 0.0f) {
                    if (model->GetTimer() <= 0.0f) {
                        model->SetStep(0.0f);
                    }
                } else if (model->IsFinished()) {
                    model->SetTimer(0.0f);
                    model->SetStep(0.0f);
                }
            }
        }
    }
    ApproachZero(mMoveRate, 0.2f);
    ApproachZero(mArrow, 0.2f);
}

void NewCampPartsOption::Draw() {
    int isActive = 0;
    if (IsActivePage() && mCampTask->IsCameraMove() != 1) {
        isActive = 1;
    }
    SetLayoutVisible(isActive);

    atn::Vector3 offset = mMoveOffset * mMoveRate;
    for (int i = 0; i < mPartNum; i++) {
        LayoutPart* part = &mParts[i];
        UpdatePartMotion(part, 0,
                         atn::MotionBuffer::FLAG_TRANSLATION | atn::MotionBuffer::FLAG_ROTATION |
                         atn::MotionBuffer::FLAG_SCALE, 0.0f);
        if (sIsPagePart[i] != 0 && part->GetInstance() != 0) {
            atn::Matrix3x4 matrix(part->GetInstance()->mMtx);
            matrix.SetTranslation(matrix.GetTranslation() + offset);
            part->GetInstance()->SetMatrix(matrix);
        }
        SetPartRotation(part, "reference");
        PlacePart(part, "reference");
        UpdatePartScale(part);
    }

    for (int i = 0; i < PAGE_NUM; i++) {
        if (mPages[i].mAnime != 0) {
            int part = (i - mPage + PAGE_NUM) % PAGE_NUM + PART_PAGE;
            if (part >= PART_NUM) {
                part = PART_BACK;
            }
            PlaceAnime(&mParts[part], mPages[i].mAnime, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                       "reference");
            for (int j = 0; j < mPages[i].mNum; j++) {
                Item* item = &mPages[i].mItems[j];
                atn::D3AnimeInstance* anime = item->mAnime;
                PlaceAnime(&mParts[part], anime, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                           "reference");
                item->Update(IsCurrentItem(i, j), mPages[i].mAnime);
            }
            if (i == PAGE_COMMAND) {
                PlaceAnime(&mParts[part], mControllerCursor, atn::Vector3(0.0f, 0.0f, 0.0f),
                           atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
            }
        }
    }

    int part = (PAGE_COMMAND - mPage + PAGE_NUM) % PAGE_NUM + PART_PAGE;
    if (part >= PART_NUM) {
        part = PART_BACK;
    }
    Item* command = &mPages[PAGE_COMMAND].mItems[0];
    int layout = atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0) != 0;
    for (int i = 0; i < LAYOUT_NUM; i++) {
        PlaceAnime(&mParts[part], mControllers[i], atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                   "reference");
        if (mControllers[i]->GetModel() != 0) {
            if (layout == i) {
                mControllers[i]->GetModel()->SetTimerStep(1.0f);
            } else {
                mControllers[i]->GetModel()->SetTimerStep(-1.0f);
            }
            mControllers[i]->GetModel()->SetVariableFloat("czAlpha", mCommandAlpha[0]);
            mControllers[i]->GetModel()->SetVariableFloat("udAlpha", mCommandAlpha[1]);
        }
    }
    SetCommandNames(mPages[PAGE_CONTROLLER].mItems[1].mValue);
    command->SetNames(layout);

    atn::D2A_Task* page = mPages[PAGE_CONTROLLER].mAnime->GetModel();
    part = (PAGE_CONTROLLER - mPage + PAGE_NUM) % PAGE_NUM + PART_PAGE;
    if (part >= PART_NUM) {
        part = PART_BACK;
    }
    Item* guard = &mPages[PAGE_CONTROLLER].mItems[0];
    for (int i = 0; i < LAYOUT_NUM; i++) {
        PlaceAnime(&mParts[part], mControllerDives[i], atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                   "reference");
        if (mControllerDives[i]->GetModel() != 0) {
            if (page != 0) {
                atn::D2ARect rect = page->GetRect("controller_point");
                mControllerDives[i]->GetModel()->SetVRect("base_pos", rect);
            }
            if (layout == i) {
                mDiveAlpha[i] = MIN(mDiveAlpha[i] + 0.1f, 1.0f);
            } else {
                mDiveAlpha[i] = MAX(mDiveAlpha[i] - 0.1f, 0.0f);
            }
            mControllerDives[i]->GetModel()->GetVars().SetVariableColor("base_color", 255.0f * mDiveAlpha[i], 0);
            mControllerDives[i]->GetModel()->SetVariableFloat("onGuard", guard->mValue == 0 ? 0.0f : 1.0f);
        }
    }

    SetConfig* config = SetConfig::GetInstance();
    page = mPages[PAGE_CONTROLLER].mAnime->GetModel();
    if (config->GetController().mAttackType == SetConfig::ATTACK_TYPE_MANUAL) {
        page->GetVars().SetVariableFloat("aDive", 0.0f);
        for (int i = 0; i < LAYOUT_NUM; i++) {
            if (mControllerDives[i]->GetModel() != 0) {
                mControllerDives[i]->GetModel()->SetVariableFloat("aDive", 0.0f);
            }
        }
    } else {
        page->GetVars().SetVariableFloat("aDive", 1.0f);
        for (int i = 0; i < LAYOUT_NUM; i++) {
            if (mControllerDives[i]->GetModel() != 0) {
                mControllerDives[i]->GetModel()->SetVariableFloat("aDive", 1.0f);
            }
        }
    }
    if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
        page->GetVars().SetVariableString("dive_desc", GetMenuText(0, 1000102));
        page->GetVars().SetVariableString("dive_desc2", GetMenuText(0, 1000106));
    } else if (config->GetController().mInTacviewType == SetConfig::IN_TACVIEW_TYPE_DOWN) {
        page->GetVars().SetVariableString("dive_desc", GetMenuText(0, 1000100));
        page->GetVars().SetVariableString("dive_desc2", GetMenuText(0, 1000104));
    } else {
        page->GetVars().SetVariableString("dive_desc", GetMenuText(0, 1000101));
        page->GetVars().SetVariableString("dive_desc2", GetMenuText(0, 1000105));
    }

    int isManual = SetConfig::GetInstance()->GetController().mAttackType == SetConfig::ATTACK_TYPE_MANUAL;
    int isClassic = atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0);
    mPages[PAGE_CONTROLLER].mItems[0].mIsShown = !isManual;
    mPages[PAGE_CONTROLLER2].mItems[4].mIsEnabled = isClassic;

    mControllerCursor->SetVisible(0);
    if (isActive && mParts[PART_PAGE].FindModel() != 0 && mParts[PART_PAGE].FindLocatorInstance() != 0) {
        atn::D2ARect rect;
        char name[0x40];
        atn::Matrix3x4 matrix(*mParts[PART_PAGE].FindModel()->GetNodeMatrix("reference"));
        matrix.PreMultiply(mParts[PART_PAGE].FindLocatorInstance()->mMtx);
        sprintf(name, "cursor_point");
        rect = mPages[mPage].mAnime->GetModel()->GetRect(name);
        PlaceCursor(0, 0, &mParts[PART_PAGE], &rect, mOptionState != STATE_PAGE);
        if (mOptionState == STATE_BRIGHTNESS) {
            if (mBrightnessBar != 0) {
                sprintf(name, "null_0053(1)");
                atn::D2ARect point = mBrightnessBar->GetRect(name);
                rect.mX = point.mX + 151.0f;
                rect.mY = point.mY - 6.0f;
                rect.mWidth = 2.1f;
                rect.mHeight = 0.2f;
                rect.mZ = 0.0f;
                MenuCommonTask::instance_->SetCursor(mBrightnessBar, 0, &rect, 0);
            }
        } else if (mOptionState == STATE_COMMAND) {
            if (mIsCommandChange == 0) {
                mControllerCursor->SetVisible(1);
                sprintf(name, "arrow_select%02d", mItemIndex + 1);
                atn::D2A_Task* model;
                if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
                    model = mControllers[1]->GetModel();
                } else {
                    model = mControllers[0]->GetModel();
                }
                atn::D2ARect point = model->GetRect(name);
                mControllerCursor->GetModel()->SetVRect("basePoint", point);
            }
        } else if (mOptionState != STATE_PAGE && mOptionState != STATE_DEFAULT) {
            Item* item = &mPages[mPage].mItems[mItemIndex];
            sprintf(name, "list_point%02d", mItemIndex);
            atn::D2ARect point = mPages[mPage].mAnime->GetModel()->GetRect(name);
            switch (item->mType) {
                case ITEM_SELECT0:
                case ITEM_SELECT1:
                case ITEM_SELECT3:
                case ITEM_SELECT4:
                case ITEM_SELECT5:
                case ITEM_SELECT6:
                case ITEM_SELECT7:
                    if (mOptionState == STATE_CONTROLLER) {
                        item->mAnime->GetModel()->SetVariablePos("pos0012(1)", -94.0f, 0);
                        item->mAnime->GetModel()->SetVariablePos("pos0006(1)", 92.5f, 0);
                        item->mAnime->GetModel()->SetVariablePos("pos0001(1)", -87.0f, 0);
                        item->mAnime->GetModel()->SetVariablePos("pos0001(1)", 1.73f, 2);
                    }
                    // fallthrough
                case ITEM_SELECT8:
                case ITEM_SELECT9:
                    sprintf(name, "cursor_point");
                    rect = item->mAnime->GetModel()->GetRect(name);
                    if (!item->IsEnabled() || !item->IsShown()) {
                        SetPartCursor(item->mAnime->GetModel(), "dummy", &mParts[PART_PAGE], &rect, 0);
                    } else {
                        SetPartCursor(item->mAnime->GetModel(), 0, &mParts[PART_PAGE], &rect, 0);
                    }
                    break;
                case ITEM_BAR:
                case ITEM_BAR2:
                    rect.mX = point.mX + 154.0f;
                    rect.mY = point.mY - 6.0f;
                    rect.mWidth = 2.1f;
                    rect.mHeight = 0.2f;
                    rect.mZ = 0.0f;
                    if (!item->IsEnabled() || !item->IsShown()) {
                        SetPartCursor(item->mAnime->GetModel(), "dummy", &mParts[PART_PAGE], &rect, 0);
                    } else {
                        SetPartCursor(item->mAnime->GetModel(), 0, &mParts[PART_PAGE], &rect, 0);
                    }
                    break;
            }
        }
    }

    if (mStatusSelect != 0 && !mNeedsSetup) {
        if (isActive && mOptionState == STATE_PAGE) {
            mStatusSelect->SetTimerStep(1.0f);
        } else {
            mStatusSelect->SetTimerStep(-1.0f);
        }
        if (mArrow > 0.0f) {
            mStatusSelect->GetVars().SetVariableFloat("arrowR", mArrow);
            mStatusSelect->GetVars().SetVariableFloat("arrowL", 0.0f);
        } else if (mArrow < 0.0f) {
            mStatusSelect->GetVars().SetVariableFloat("arrowR", 0.0f);
            mStatusSelect->GetVars().SetVariableFloat("arrowL", -mArrow);
        } else {
            mStatusSelect->GetVars().SetVariableFloat("arrowR", 0.0f);
            mStatusSelect->GetVars().SetVariableFloat("arrowL", 0.0f);
        }
    }

    mBrightnessBar->FreezeTask();
    if (mBrightnessBase != 0 && mBrightnessBar != 0 && !mNeedsSetup) {
        atn::D2ARect rect;
        rect = mBrightnessBase->GetRect("null_0053(1)");
        mBrightnessBar->SetVRect("base_pos", rect);
        mBrightnessBar->SetTimer(0.0f);
        mBrightnessBar->GetVars().SetVariableFloat("point", mBrightness + BRIGHTNESS_MAX);
        if (mOptionState == STATE_BRIGHTNESS) {
            mBrightnessBase->SetTimerStep(1.0f);
            mBrightnessBar->MeltTask();
        } else {
            mBrightnessBase->SetTimerStep(-1.0f);
        }
    }

    if (isActive) {
        if (mOptionState == STATE_PAGE) {
            MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_SETTING, atn::constant::VEC3_ZERO, 0);
            MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_DEFAULT, atn::constant::VEC3_ZERO, 0);
        } else if (mOptionState != STATE_BRIGHTNESS && mOptionState != STATE_DEFAULT) {
            MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_BACK, atn::constant::VEC3_ZERO, 0);
        }
    }
}

void NewCampPartsOption::SetupLayouts() {
    if (!mNeedsSetup) {
        return;
    }
    int isLoaded = 1;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->IsLoading()) {
            isLoaded = 0;
            break;
        }
    }
    for (int i = 0; i < PAGE_NUM; i++) {
        if (mPages[i].IsLoading()) {
            isLoaded = 0;
        }
    }
    if (mControllerCursor->IsLoading()) {
        isLoaded = 0;
    }
    for (int i = 0; i < LAYOUT_NUM; i++) {
        if (mControllers[i]->IsLoading()) {
            isLoaded = 0;
        }
        if (mControllerDives[i]->IsLoading()) {
            isLoaded = 0;
        }
    }
    if (mControllerInfoFile.IsLoading()) {
        isLoaded = 0;
    }
    if (!mStatusSelect->IsQueriedTask()) {
        isLoaded = 0;
    }
    if (!mBrightnessBase->IsQueriedTask()) {
        isLoaded = 0;
    }
    if (!mBrightnessBar->IsQueriedTask()) {
        isLoaded = 0;
    }
    if (!isLoaded) {
        return;
    }

    ReadCommandNames();
    for (int i = 0; i < mPartNum; i++) {
        StartLayoutAnime(mParts[i].mAnime, 1, 0.0f, 0, 0.0f);
    }
    for (int i = 0; i < PAGE_NUM; i++) {
        mPages[i].Start(sItemTexts[i]);
    }
    StartLayoutAnime(mControllerCursor, 1, 0.0f, 1, 1.0f);
    for (int i = 0; i < LAYOUT_NUM; i++) {
        StartLayoutAnime(mControllers[i], 1, 0.0f, 0, 1.0f);
        StartLayoutAnime(mControllerDives[i], 1, 0.0f, 1, 1.0f);
        mDiveAlpha[i] = 0.0f;
    }
    StartLayoutAnime(mStatusSelect, 1, 0.0f, 0, 1.0f);
    StartLayoutAnime(mBrightnessBase, 1, 0.0f, 0, 1.0f);
    StartLayoutAnime(mBrightnessBar, 1, 0.0f, 0, 0.0f);
    ResetFrameOn();
    mNeedsSetup = false;
}

void NewCampPartsOption::SetLayoutVisible(int visible) {
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mShowWithPage) {
            if (mParts[i].GetAnime() != 0) {
                mParts[i].GetAnime()->SetVisible(visible);
            }
            if (mParts[i].GetLocator() != 0) {
                mParts[i].GetLocator()->mFlag.mIsHidden = visible == 0;
            }
        }
    }
    for (int i = 0; i < PAGE_NUM; i++) {
        int isShown = visible;
        if (i == mPage && visible == 0) {
            isShown = 1;
        }
        mPages[i].SetVisible(isShown);
        if (i == PAGE_COMMAND) {
            for (int j = 0; j < LAYOUT_NUM; j++) {
                mControllers[j]->SetVisible(isShown);
            }
        }
        if (i == PAGE_CONTROLLER) {
            for (int j = 0; j < LAYOUT_NUM; j++) {
                mControllerDives[j]->SetVisible(isShown);
            }
        }
    }
}

void NewCampPartsOption::Open() {
    mNeedsSetup = true;
    mPageCursor = 0;
    mPage = 0;
    mCursor = 0;
    mItemNum = 0;
    mOptionState = STATE_PAGE;
    mLastOptionState = STATE_PAGE;
    mIsCommandChange = 0;
    ResetCommands();
    LoadSettings();
}

void NewCampPartsOption::Close() {
    SaveSettings();
    mOptionState = STATE_PAGE;
    mCursor = 0;
    mPageCursor = 0;
    mPageTimer = -1.0f;
    mIsFirstFrame = false;
    for (int i = 0; i < mPartNum; i++) {
        if (strcmp(sPartNames[i].mFilename, "\0") == 0) {
            mParts[i].mAnime = 0;
        }
    }
    if (mBrightnessBase != 0) {
        mBrightnessBase->SetTimer(0.0f);
    }
    mNeedsSetup = false;
}

void NewCampPartsOption::EnterPage() {
    mPageCursor = 0;
    mPage = 0;
    mCursor = 0;
    mItemNum = 0;
    mOptionState = STATE_PAGE;
    mLastOptionState = STATE_PAGE;
    mIsFirstFrame = true;
    LoadSettings();
}

inline void NewCampPartsOption::UpdateDefault() {
    if (MenuCommonTask::instance_->mQuestionCursor == 0) {
        SetConfig::instance_->SetDefault();
        LoadSettings();
        ReadCommandNames();
        PlaySystemSe(1);
        SetState(STATE_PAGE, 0);
    } else {
        PlaySystemSe(2);
        SetState(STATE_PAGE, 0);
    }
}

inline void NewCampPartsOption::CheckDefault() {
    if (mOptionState == STATE_PAGE && mPageTimer > 0.0f &&
        atn::Pad::GetInstance()->Press(atn::Pad::PORT_0, atn::Pad::KEY_C)) {
        SetState(STATE_DEFAULT, 0);
        PlaySystemSe(1);
    }
}

void NewCampPartsOption::ExecutePage() {
    mPageTimer = 1.0f;
    mIsFirstFrame = false;
    switch (mOptionState) {
        case STATE_PAGE:
            UpdatePage();
            break;
        case STATE_COMMAND:
            UpdateCommand();
            break;
        case STATE_CONTROLLER:
            if (SetConfig::instance_->GetController().mAttackType == SetConfig::ATTACK_TYPE_MANUAL) {
                mItemIndex = 1;
                UpdateItems(1, 1);
            } else {
                UpdateItems(2, 0);
            }
            break;
        case STATE_CONTROLLER2:
            UpdateItems(6, 0);
            break;
        case STATE_SCREEN:
            UpdateItems(8, 0);
            break;
        case STATE_SOUND: {
            SetConfig* config = SetConfig::instance_;
            SetConfig::SoundConfig sound = config->mSound;
            sound.mBgmVolume = 0.1f * mPages[PAGE_SOUND].mItems[0].mValue;
            sound.mSeVolume = 0.1f * mPages[PAGE_SOUND].mItems[1].mValue;
            sound.mVoiceVolume = 0.1f * mPages[PAGE_SOUND].mItems[2].mValue;
            sound.mSoundType = mPages[PAGE_SOUND].mItems[3].mValue;
            config->SetSound(sound);
            UpdateItems(5, 0);
            if (mItemIndex == 4 && atn::Pad::GetInstance()->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                SetState(STATE_BRIGHTNESS, 0);
                PlaySystemSe(1);
            }
            break;
        }
        case STATE_CAMERA:
            UpdateItems(3, 0);
            break;
        case STATE_BRIGHTNESS: {
            atn::Pad* pad = atn::Pad::instance_;
            int brightness = mBrightness;
            mCursor = brightness + BRIGHTNESS_MAX;
            mItemNum = 2 * BRIGHTNESS_MAX + 1;
            MoveCursorHorizontal(0, 3);
            mBrightness = mCursor - BRIGHTNESS_MAX;
            if (brightness != mBrightness) {
                SetConfig::instance_->SetBrightness(mBrightness);
            }
            if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                SetState(STATE_SOUND, 1);
                PlaySystemSe(2);
            }
            break;
        }
        case STATE_DEFAULT:
            UpdateDefault();
            break;
    }
    CheckDefault();
}

void NewCampPartsOption::SaveSettings() {
    SetConfig* config = SetConfig::instance_;
    config->GetController().mAttackType = mPages[PAGE_CONTROLLER].mItems[1].mValue;
    config->GetController().mDiveType = mPages[PAGE_CONTROLLER].mItems[0].mValue;
    config->GetController().mGatheringType = mCommands[0];
    config->GetController().mInTacviewType = mCommands[1];
    config->mCamera.mRollbackSpeed = 0.16f * mPages[PAGE_CONTROLLER2].mItems[0].mValue;
    config->SetFlag(SetConfig::FLAG_STICK_REVERSE_Y, mPages[PAGE_CONTROLLER2].mItems[4].mValue);
    config->SetFlag(SetConfig::FLAG_STICK_REVERSE_X, mPages[PAGE_CONTROLLER2].mItems[5].mValue);
    config->SetFlag(SetConfig::FLAG_AMBIENT_CAMERA, mPages[PAGE_CONTROLLER2].mItems[3].mValue);
    config->mCamera.mAttackTurnSpeed = 0.15f * mPages[PAGE_CONTROLLER2].mItems[2].mValue + 0.25f;
    config->mCamera.mTurnSpeed = 0.15f * mPages[PAGE_CONTROLLER2].mItems[1].mValue + 0.25f;
    config->mCamera.mCameraRotSpeed = 0.2f * mPages[PAGE_CAMERA].mItems[0].mValue;
    config->SetFlag(SetConfig::FLAG_REVERSE_Y, mPages[PAGE_CAMERA].mItems[1].mValue);
    config->SetFlag(SetConfig::FLAG_REVERSE_X, mPages[PAGE_CAMERA].mItems[2].mValue);
    config->mBattleUI.mDrawHateLine = mPages[PAGE_SCREEN].mItems[0].mValue;
    config->mBattleUI.mDrawEnemyHP = mPages[PAGE_SCREEN].mItems[1].mValue;
    config->mBattleUI.mDrawEnemyPopup = mPages[PAGE_SCREEN].mItems[2].mValue;
    config->mBattleUI.mDrawFriendPopup = mPages[PAGE_SCREEN].mItems[3].mValue;
    config->mEventUI.mShowDialog = mPages[PAGE_SCREEN].mItems[4].mValue;
    config->mEventUI.mShowTutorial = mPages[PAGE_SCREEN].mItems[5].mValue;
    config->mEventUI.mEventSkipType = mPages[PAGE_SCREEN].mItems[6].mValue;
    config->mEventUI.mEventCameraControl = mPages[PAGE_SCREEN].mItems[7].mValue;
    config->SetBrightness(mBrightness);
    config->SetSoundMode(mPages[PAGE_SOUND].mItems[3].mValue);
    config->mSound.mBgmVolume = 0.1f * mPages[PAGE_SOUND].mItems[0].mValue;
    config->mSound.mSeVolume = 0.1f * mPages[PAGE_SOUND].mItems[1].mValue;
    config->mSound.mVoiceVolume = 0.1f * mPages[PAGE_SOUND].mItems[2].mValue;
}

void NewCampPartsOption::LoadSettings() {
    SetConfig* config = SetConfig::instance_;
    mPages[PAGE_CONTROLLER].mItems[1].mValue = config->GetController().mAttackType;
    mPages[PAGE_CONTROLLER].mItems[0].mValue = config->GetController().mDiveType;
    mCommands[0] = config->GetController().mGatheringType;
    mCommands[1] = config->GetController().mInTacviewType;
    mPages[PAGE_CONTROLLER2].mItems[0].mValue = 6.26f * config->GetCamera().mRollbackSpeed;
    mPages[PAGE_CONTROLLER2].mItems[3].mValue = config->GetFlag(SetConfig::FLAG_AMBIENT_CAMERA);
    mPages[PAGE_CONTROLLER2].mItems[4].mValue = config->GetFlag(SetConfig::FLAG_STICK_REVERSE_Y);
    mPages[PAGE_CONTROLLER2].mItems[5].mValue = config->GetFlag(SetConfig::FLAG_STICK_REVERSE_X);
    mPages[PAGE_CONTROLLER2].mItems[2].mValue = 10.0f * ((config->GetCamera().mAttackTurnSpeed - 0.25f) / 1.5f);
    mPages[PAGE_CONTROLLER2].mItems[1].mValue = 10.0f * ((config->GetCamera().mTurnSpeed - 0.25f) / 1.5f);
    mPages[PAGE_CAMERA].mItems[0].mValue = 5.0f * config->GetCamera().mCameraRotSpeed;
    mPages[PAGE_CAMERA].mItems[1].mValue = config->GetFlag(SetConfig::FLAG_REVERSE_Y);
    mPages[PAGE_CAMERA].mItems[2].mValue = config->GetFlag(SetConfig::FLAG_REVERSE_X);
    mPages[PAGE_SCREEN].mItems[0].mValue = config->GetBattleUI().mDrawHateLine;
    mPages[PAGE_SCREEN].mItems[1].mValue = config->GetBattleUI().mDrawEnemyHP != 0;
    mPages[PAGE_SCREEN].mItems[2].mValue = config->GetBattleUI().mDrawEnemyPopup != 0;
    mPages[PAGE_SCREEN].mItems[3].mValue = config->GetBattleUI().mDrawFriendPopup != 0;
    mPages[PAGE_SCREEN].mItems[4].mValue = config->GetEventUI().mShowDialog != 0;
    mPages[PAGE_SCREEN].mItems[5].mValue = config->GetEventUI().mShowTutorial != 0;
    mPages[PAGE_SCREEN].mItems[6].mValue = config->GetEventUI().mEventSkipType;
    mPages[PAGE_SCREEN].mItems[7].mValue = config->GetEventUI().mEventCameraControl != 0;
    mBrightness = config->mBrightness;
    mPages[PAGE_SOUND].mItems[3].mValue = config->mSound.mSoundType;
    mPages[PAGE_SOUND].mItems[0].mValue = 10.0f * config->mSound.mBgmVolume;
    mPages[PAGE_SOUND].mItems[1].mValue = 10.0f * config->mSound.mSeVolume;
    mPages[PAGE_SOUND].mItems[2].mValue = 10.0f * config->mSound.mVoiceVolume;
}

void NewCampPartsOption::SetState(int state, int isLast) {
    int isItems = 0;
    mLastOptionState = mOptionState;
    mOptionState = state;
    switch (state) {
        case STATE_PAGE:
            SaveSettings();
            mCursor = mPageCursor;
            mItemNum = PAGE_NUM;
            break;
        case STATE_COMMAND:
            mItemNum = COMMAND_NUM;
            isItems = 1;
            break;
        case STATE_CONTROLLER:
            if (SetConfig::instance_->GetController().mAttackType == SetConfig::ATTACK_TYPE_MANUAL) {
                mItemNum = 1;
                mItemIndex = 1;
            } else {
                mItemNum = 2;
                isItems = 1;
            }
            break;
        case STATE_CONTROLLER2:
            mItemNum = 6;
            isItems = 1;
            break;
        case STATE_SCREEN:
            mItemNum = 8;
            isItems = 1;
            break;
        case STATE_SOUND:
            mItemNum = 5;
            isItems = 1;
            break;
        case STATE_CAMERA:
            mItemNum = 3;
            isItems = 1;
            break;
        case STATE_DEFAULT:
            MenuCommonTask::instance_->SetCheckMessage(8, 1);
            break;
    }
    if (isItems) {
        if (isLast) {
            mItemIndex = mItemNum - 1;
        } else {
            mItemIndex = 0;
        }
    }
}

void NewCampPartsOption::UpdatePage() {
    atn::Pad* pad = atn::Pad::instance_;
    int page = mPage;
    mCursor = page;
    mItemNum = PAGE_NUM;
    MoveCursorHorizontal(1, 10);
    mPage = mCursor;
    if (mPage != page) {
        if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
            pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
            mMoveRate = -1.0f;
            mArrow = -1.0f;
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
            mMoveRate = 1.0f;
            mArrow = 1.0f;
        }
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        mCampTask->ChangePage(NewCampTask::PAGE_TOP);
        PlaySystemSe(8);
        mPageTimer = -1.0f;
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        switch (mPage) {
            case PAGE_COMMAND:
                SetState(STATE_COMMAND, 0);
                break;
            case PAGE_CONTROLLER:
                SetState(STATE_CONTROLLER, 0);
                break;
            case PAGE_CONTROLLER2:
                SetState(STATE_CONTROLLER2, 0);
                break;
            case PAGE_CAMERA:
                SetState(STATE_CAMERA, 0);
                break;
            case PAGE_SCREEN:
                SetState(STATE_SCREEN, 0);
                break;
            case PAGE_SOUND:
                SetState(STATE_SOUND, 0);
                break;
        }
        PlaySystemSe(1);
    }
}

void NewCampPartsOption::UpdateItems(int num, int first) {
    atn::Pad* pad = atn::Pad::GetInstance();
    mItemNum = num;
    mCursor = mItemIndex - first;
    MoveCursorVertical(1, 3);
    mItemIndex = mCursor + first;
    Item* item = &mPages[mPage].mItems[mItemIndex];
    int value = item->mValue;
    mCursor = value;
    mItemNum = item->mNum;
    if (item->IsBar()) {
        MoveCursorHorizontal(0, !item->IsEnabled() ? 11 : 3);
    } else {
        MoveCursorHorizontal(1, !item->IsEnabled() ? 11 : 19);
    }
    if (item->IsEnabled()) {
        item->mValue = mCursor;
    }
    if (value != item->mValue) {
        if (!item->IsBar()) {
            if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
                pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
                item->StartMove(1);
            } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
                       pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
                item->StartMove(-1);
            }
        } else {
            item->StartMove(item->mValue - value);
        }
        SaveSettings();
        if (mPage == PAGE_CONTROLLER && mItemIndex == 1 && item->mValue == 1) {
            GameTask::Order()->SetGlobalFlagOnce(TUTORIAL_MANUAL_MODE);
        }
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        SetState(STATE_PAGE, 0);
        PlaySystemSe(2);
    }
    const ItemText* texts = sItemTexts[mPage];
    if (texts != 0) {
        const ItemText* text = &texts[mItemIndex];
        if (text->mHelp.mIndex >= 0) {
            if (text->mHelp.mIndex == 1000001) {
                if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
                    MenuCommonTask::GetInstance()->SetHelp(GetMenuText(0, 1000024), 1);
                } else {
                    MenuCommonTask::GetInstance()->SetHelp(GetMenuText(&text->mHelp), 1);
                }
            } else {
                MenuCommonTask::GetInstance()->SetHelp(GetMenuText(&text->mHelp), 1);
            }
        }
    }
}

void NewCampPartsOption::UpdateCommand() {
    int isClassic = atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0);
    atn::Pad* pad = atn::Pad::instance_;
    if (mCommandAlphaStep[mItemIndex] < 0.0f) {
        mIsCommandChange = 1;
        mCommandAlpha[mItemIndex] += mCommandAlphaStep[mItemIndex];
        if (mCommandAlpha[mItemIndex] <= 0.0f) {
            mCommandAlpha[mItemIndex] = 0.0f;
            mCommandAlphaStep[mItemIndex] = 0.2f;
            ReadCommandNames();
        }
    } else if (mCommandAlphaStep[mItemIndex] > 0.0f) {
        mIsCommandChange = 1;
        mCommandAlpha[mItemIndex] += mCommandAlphaStep[mItemIndex];
        if (mCommandAlpha[mItemIndex] >= 1.0f) {
            mCommandAlpha[mItemIndex] = 1.0f;
            mCommandAlphaStep[mItemIndex] = 0.0f;
        }
    } else {
        mIsCommandChange = 0;
        mCursor = mItemIndex;
        mItemNum = isClassic ? 1 : 2;
        MoveCursorHorizontal(0, 3);
        if (mCursor >= mItemNum) {
            mCursor = mItemNum - 1;
        }
        mItemIndex = mCursor;
        int value = mCommands[mItemIndex];
        mCursor = value;
        mItemNum = 2;
        MoveCursorVertical(1, 3);
        mCommands[mItemIndex] = mCursor;
        if (value != mCommands[mItemIndex]) {
            mCommandAlphaStep[mItemIndex] = -0.2f;
        } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
            SetState(STATE_PAGE, 1);
            PlaySystemSe(2);
        }
    }
    MenuCommonTask::GetInstance()->SetHelp(GetMenuText(&sCommandHelp[mItemIndex]), 1);
}

void NewCampPartsOption::SetMindows(atn::MindowsFolder* parent) {
    atn::MindowsFolder* folder = parent->AddFolder(mFolderName.c_str());
    folder->AddVector3("MoveOffset", &mMoveOffset, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("OffsetPos", &mOffsetPos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("OffsetScl", &mOffsetScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("LocatorScl", &mLocatorScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("BasePos", &mBasePos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
}

void NewCampPartsOption::ResetFrameOn() {
    float frameOn = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->GetModel() != 0) {
            mParts[i].mAnime->GetModel()->SetVariableFloat("frameOn", frameOn);
        }
    }
    for (int i = 0; i < PAGE_NUM; i++) {
        if (mPages[i].mAnime != 0 && mPages[i].mAnime->GetModel() != 0) {
            mPages[i].mAnime->GetModel()->SetVariableFloat("frameOn", frameOn);
        }
    }
}

// Sets the names of the value and of the one before or after it.
void NewCampPartsOption::Item::SetNames(int value) {
    atn::D2A_TaskInstanceBase<32, 8>* model = mAnime->GetModel();
    if (model != 0 && mNames != 0) {
        if (IsMoving() && model->GetStep() > 0.0f) {
            if (value - 1 >= 0) {
                model->SetVariableString("conf_before", GetMenuText(&mNames[value - 1]));
            }
            model->SetVariableString("conf_after", GetMenuText(&mNames[value]));
        } else {
            model->SetVariableString("conf_before", GetMenuText(&mNames[value]));
            if (value + 1 < mNum) {
                model->SetVariableString("conf_after", GetMenuText(&mNames[value + 1]));
            }
        }
    }
}

void NewCampPartsOption::Item::SetBar(int value) {
    // BUG: StartMove calls this only for a bar, so "bar_idx" is never set.
    if (mAnime != 0 && mAnime->GetModel() != 0 && !IsBar()) {
        mAnime->GetModel()->SetVariableFloat("bar_idx", value);
    }
}

// Moves the names after a change of the value.
void NewCampPartsOption::Item::StartMove(int direction) {
    if (mAnime != 0 && mAnime->GetModel() != 0) {
        if (IsBar()) {
            SetBar(mValue);
        } else if (direction < 0) {
            mAnime->GetModel()->SetTimer(0.0f);
            mAnime->GetModel()->SetStep(1.0f);
        } else if (direction > 0) {
            atn::D2A_TaskInstanceBase<32, 8>* model = mAnime->GetModel();
            model->SetTimer(model->GetLastFrame());
            mAnime->GetModel()->SetStep(-1.0f);
        }
    }
}

void NewCampPartsOption::Item::Update(int isSelected, atn::D3Anime* page) {
    atn::D2A_TaskInstanceBase<32, 8>* model = mAnime->GetModel();
    if (model == 0 || page == 0 || page->GetModel() == 0) {
        return;
    }
    char name[0x20];
    sprintf(name, "list_point%02d", mIndex);
    atn::D2ARect rect = page->GetModel()->GetRect(name);
    model->SetVariableRect("base_pos", rect);
    if (IsBar()) {
        model->SetStep(0.0f);
        if (isSelected) {
            model->SetTimer(0.0f);
        } else {
            model->SetTimer(1.0f);
        }
        model->SetVariableFloat("point", mValue);
    } else {
        SetNames(mValue);
        if (model != 0 && mNames != 0) {
            model->SetVariableFloat("arrowR", 0.0f);
            model->SetVariableFloat("arrowL", 0.0f);
            if (isSelected && IsEnabled()) {
                model->SetVariableFloat("arrowL", 1.0f);
                model->SetVariableFloat("arrowR", 1.0f);
            }
            model->SetVariableFloat("show", IsShown() ? 1.0f : 0.0f);
        }
    }
}

// 0x80526660
NewCampPartsOption::Page::Page() : mAnime(0), mNum(0) {
    mItems.reset();
}

// 0x80526694
NewCampPartsOption::Item::Item()
    : mType(0), mIndex(0), mValue(0), mNum(0), mIsEnabled(1), mIsShown(1), mAnime(0), mNames(0) {}

void NewCampPartsOption::Page::SetItem(int index, int type, atn::Task* parent) {
    Item* item = &mItems[index];
    item->mType = type;
    item->mIndex = index;
    switch (type) {
        case ITEM_NONE:
            break;
        case ITEM_SELECT0:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type0.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_SELECT1:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type1.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_SELECT3:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type3.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_SELECT4:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type4.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_SELECT5:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type5.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_SELECT6:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type6.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_SELECT7:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type7.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_SELECT8:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type8.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_SELECT9:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_select_type9.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_BAR:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_bar.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
        case ITEM_BAR2:
            item->mAnime = atn::D3AnimeInstance::SetTask(parent, "/data/d2anime/option_bar2.d2a", 0);
            item->mAnime->SetTaskPause(1);
            break;
    }
}
