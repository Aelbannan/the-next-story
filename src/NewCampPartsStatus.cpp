#include "NewCampPartsStatus.h"

#include <stdio.h>
#include <string.h>

#include <macros.h>

#include "CampCommon.h"
#include "CharaStatus.h"
#include "CharaTask.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "NewCampTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "TutorialTask.h"
#include "atn/MathConstant.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "db/CharaParam.h"
#include "db/Growth.h"
#include "db/TutorialInfo.h"

static const NewCampPartsBase::PartName sPartNames[NewCampPartsStatus::PART_NUM] = {
    {"option_board01_0001", "status_logo.d2a", false},
    {"option_board03_0002", "", false},
    {"protector_in_board18_8001", "", false},
    {"status_board01_0004", "", true},
    {"status_board01_0003", "", false},
    {"status_board01_0002", "", true},
    {"status_board01_0001", "", true},
    {"status_board01_0005", "", true},
};

static const char* const sLocatorSetName = "status_board";

// Does the part move with the pages.
static const int sIsPagePart[NewCampPartsStatus::PART_NUM] = {0, 0, 0, 1, 1, 1, 1, 1};

// Places of the cursor in the layout of a member, the last one is that of the tension skill.
static const char* const sCursorNames[NewCampPartsStatus::SKILL_NUM] = {
    "lw_list_text_message_0001", "lw_list_text_message_0002", "lw_list_text_message_0003",
    "lw_list_text_message_0004", "lw_list_text_message_0005", "lw_list_text_message_0006",
    "lw_list_text_message_0007", "lw_list_text_message_0008", "lw_list_text_message_0009",
    "lw_list_text_message_0010",
};

// Offset of the parts while the page of the options is open.
static const atn::Vector3 sOptionOffset(500.0f, 0.0f, 0.0f);

NewCampPartsStatus* NewCampPartsStatus::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampPartsStatus(parent);
    }
    return 0;
}

NewCampPartsStatus::NewCampPartsStatus(NewCampTask* parent)
    : NewCampPartsBase(parent),
      mArrow(0.0f),
      mMemberIndex(0),
      mMoveRate(0.0f),
      mSkillIndex(0),
      mPartsOffset(0.0f, 0.0f, 0.0f),
      mMoveOffset(292.0f, 0.0f, 0.0f) {
    mFolderName = "status_board";
    mState = STATE_MEMBER;
    mPartNum = PART_NUM;
    if (mPartNum > 0) {
        mParts.reset(new (MEMORY_TAG_1, "", "", 0) LayoutPart[mPartNum]);
        CreateParts(mPartNum, mParts.get(), sPartNames, 0, 0);
        StartParts(mPartNum, mParts.get(), 1);
    }
    mXsca.LoadRequest("camera/ui/status_camera.xsca");
    for (int i = 0; i < MEMBER_NUM; i++) {
        mPages[i].mAnime = atn::D3Anime::SetTask(this, "/data/d2anime/status_base.d2a", 1);
        mPages[i].mAnime->SetTaskPause(1);
        mPages[i].mAnimeInstance = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/camp_status.d2a", 1);
        mPages[i].mAnimeInstance->SetTaskPause(1);
    }
    mStatusSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/status_select.d2a", 0);
    mStatusSelect->SetTaskPause(1);
    mTutorialTask = 0;
    mTutorialWaitFrame = 0;
}

NewCampPartsStatus::~NewCampPartsStatus() {}

int NewCampPartsStatus::IsLoading() {
    return 0;
}

void NewCampPartsStatus::SetMap(MapTask* map) {
    PlaceParts(map, mParts.get(), sPartNames, mPartNum, sLocatorSetName);
    mPageTimer = -1.0f;
    for (int i = 0; i < MEMBER_NUM; i++) {
        mPages[i].mAnime->SetTaskPause(0);
        mPages[i].mAnimeInstance->SetTaskPause(0);
    }
    SetLayoutVisible(0);
}

void NewCampPartsStatus::Execute() {
    SetupLayouts();
    ApproachZero(mMoveRate, 0.2f);
    ApproachZero(mArrow, 0.1f);
}

void NewCampPartsStatus::Draw() {
    int isActive = 0;
    if (IsActivePage() && mCampTask->IsCameraMove() != 1) {
        isActive = 1;
    }
    SetLayoutVisible(isActive);

    atn::Vector3 target = mCampTask->GetPage() == NewCampTask::PAGE_OPTION ? sOptionOffset : atn::constant::VEC3_ZERO;
    mPartsOffset = atn::Lerp(mPartsOffset, target, 0.2f);
    atn::Vector3 offset = mMoveOffset * mMoveRate;
    for (int i = 0; i < mPartNum; i++) {
        LayoutPart* part = &mParts[i];
        UpdatePartMotion(part, 0,
                         atn::MotionBuffer::FLAG_TRANSLATION | atn::MotionBuffer::FLAG_ROTATION |
                         atn::MotionBuffer::FLAG_SCALE, 0.0f);
        if (part->GetInstance() != 0) {
            atn::Matrix3x4 matrix(part->GetInstance()->mMtx);
            atn::Vector3 position = matrix.GetTranslation() + mPartsOffset;
            if (sIsPagePart[i] != 0) {
                position += offset;
            }
            matrix.SetTranslation(position);
            part->GetInstance()->SetMatrix(matrix);
        }
        SetPartRotation(part, "reference");
        PlacePart(part, "reference");
        UpdatePartScale(part);
    }

    if (mState == STATE_SKILL && mSkillIndex >= 0) {
        Member* member = &mMembers[mMemberIndex];
        if (mSkillIndex < (int)member->mSkills.size() && member->mSkills[mSkillIndex].mHelp != 0) {
            MenuCommonTask::instance_->SetHelp(member->mSkills[mSkillIndex].mHelp, 0);
        }
    }

    LayoutPart* part = &mParts[PART_PAGE];
    if (isActive && part->GetModel() != 0 && part->GetInstance() != 0) {
        Page* page = &mPages[mMemberIndex];
        Member* member = &mMembers[mMemberIndex];
        if (page->mAnime->GetModel() != 0) {
            char name[0x40];
            sprintf(name, "null_cursor");
            atn::D2ARect rect = page->mAnime->GetModel()->GetRect(name);
            PlaceCursor(0, 0, part, &rect, mState != STATE_MEMBER);
            if (mState != STATE_MEMBER) {
                int line = mSkillIndex;
                if (line >= 0 && line < (int)member->mSkills.size() && member->mSkills[line].mIsTension != 0) {
                    line = SKILL_NUM - 1;
                }
                sprintf(name, "camp_cursor%d", line + 1);
                atn::D2ARect cursor = page->mAnime->GetModel()->GetRect(name);
                PlaceCursor(page->mAnime->GetModel(), sCursorNames[line], part, &cursor, 0);
            }
        }
    }

    if (mStatusSelect != 0 && !mNeedsSetup) {
        if (isActive && mMembers.size() >= 2 && mState == STATE_MEMBER) {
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
    PlaceMembers();
}

void NewCampPartsStatus::SetupLayouts() {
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
    for (int i = 0; i < MEMBER_NUM; i++) {
        if (mPages[i].mAnime->IsLoading()) {
            isLoaded = 0;
        }
        if (mPages[i].mAnimeInstance->IsLoading()) {
            isLoaded = 0;
        }
    }
    if (!mStatusSelect->IsQueriedTask()) {
        isLoaded = 0;
    }
    if (!isLoaded) {
        return;
    }

    for (int i = 0; i < mPartNum; i++) {
        StartLayoutAnime(mParts[i].mAnime, 1, 0.0f, 0, 1.0f);
    }
    for (int i = 0; i < MEMBER_NUM; i++) {
        StartLayoutAnime(mPages[i].mAnime, 1, 1000.0f, 0, 0.0f);
        StartLayoutAnime(mPages[i].mAnimeInstance, 1, 0.0f, 0, 0.0f);
    }
    StartLayoutAnime(mStatusSelect, 1, 0.0f, 0, 1.0f);
    if (mCampTask->mCurrentParts != this) {
        SetLayoutVisible(0);
    }
    ResetFrameOn();
    SetMemberTexts();
    mNeedsSetup = false;
}

void NewCampPartsStatus::Open() {
    SetLayoutVisible(0);
    mMemberIndex = 0;
    mSkillIndex = 0;
    mState = STATE_MEMBER;
    mPartsOffset = atn::constant::VEC3_ZERO;
    mMembers.clear();
    Member member;
    for (int i = 0; i < mCampTask->GetMemberNum(); i++) {
        member.mNo = i;
        member.mPlayerType = mCampTask->GetMember(i).mPlayerType;
        mMembers.push_back(member);
    }
    if (mTutorialTask != 0) {
        mTutorialTask->DeleteTask();
        mTutorialTask = 0;
    }
    mTutorialWaitFrame = 0;
    mNeedsSetup = true;
}

void NewCampPartsStatus::Close() {
    mState = STATE_MEMBER;
    mPageTimer = -1.0f;
    mIsFirstFrame = false;
    for (int i = 0; i < mPartNum; i++) {
        if (strcmp(sPartNames[i].mFilename, "\0") == 0) {
            mParts[i].mAnime = 0;
        }
    }
    if (mTutorialTask != 0) {
        mTutorialTask->DeleteTask();
        mTutorialTask = 0;
    }
    mTutorialWaitFrame = 0;
    mNeedsSetup = false;
}

void NewCampPartsStatus::ExecutePage() {
    mIsFirstFrame = false;
    mPageTimer = 1.0f;
    switch (mState) {
        case STATE_MEMBER:
            UpdateMember();
            if (IsActivePage() && mCampTask->IsCameraMove() != 1 && mMemberIndex >= 0 &&
                mMemberIndex < mMembers.size() && !mMembers[mMemberIndex].mSkills.empty()) {
                MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_SKILL, atn::constant::VEC3_ZERO,
                                                         0);
            }
            break;
        case STATE_SKILL:
            UpdateSkill();
            break;
        case STATE_TUTORIAL:
            if (mTutorialTask == 0) {
                if (--mTutorialWaitFrame <= 0) {
                    SetState(STATE_SKILL);
                }
            } else if (mTutorialTask->IsQueriedTask() && mTutorialTask->mState == TutorialTask::STATE_LOAD) {
                mTutorialTask->Start(mCampTask->mCamera);
            } else if (mTutorialTask->mState == TutorialTask::STATE_END) {
                mTutorialTask->DeleteTask();
                mTutorialTask = 0;
                mTutorialWaitFrame = 15;
            }
            break;
    }
}

void NewCampPartsStatus::EnterPage() {
    mIsFirstFrame = true;
    mMemberIndex = 0;
    mSkillIndex = 0;
    mState = STATE_MEMBER;
    SetMemberTexts();
}

void NewCampPartsStatus::SetMemberTexts() {
    CharaTask* leader = PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_ELZA);
    CharaStatus* leaderStatus = leader != 0 ? leader->GetStatus() : &Inventory::Order()->GetPlayerStatusInfo(0);
    for (unsigned int i = 0; i < mMembers.size(); i++) {
        Member* member = &mMembers[i];
        member->mSkills.clear();
        atn::D2A_Task* task = mPages[i].mAnime->GetModel();
        atn::D2A_TaskInstanceBase<32, 8>* instance = mPages[i].mAnimeInstance->GetModel();
        if (task == 0 || instance == 0) {
            continue;
        }
        CharaTask* chara = PlayerManager::Order()->GetPlayerByType(member->mPlayerType);
        CharaStatus* status =
            chara != 0 ? chara->GetStatus() : &Inventory::Order()->GetPlayerStatusInfo(member->mPlayerType);
        const db::CharaIdTable* id = db::GetCharaIdTableFromCharaId(db::GetCharaIdFromPlayerType(member->mPlayerType));
        Inventory::Order()->GetEquipInfo(member->mPlayerType);  // the result is not used
        GameUI::SetJobAttrIcons(task, db::GetCharaParam(id->mParamName));
        task->SetVariableString("name", id->mShortName);
        task->SetVariableString("nameSub", id->mShortName);
        SetFaceTexture(task, id, 4, 2);
        SetStatusValues(instance, status, member->mPlayerType, chara == 0);

        CharaParamBase param = status->CalcEquipParam(member->mPlayerType, 0, 0, 0, 0, 0, 0);
        instance->SetVariableNumber("atk_param", (int)param.mAtk, 0);
        instance->SetVariableNumber("def_param", (int)param.mDef, 0);
        instance->SetVariableNumber("matk_param", (int)param.mMAtk, 0);
        instance->SetVariableNumber("mdef_param", (int)param.mMDef, 0);
        instance->SetVariableNumber("agi_param", param.mAgi, 0);
        instance->SetVariableFloat("atk_updw_disp", 0.0f);
        instance->SetVariableFloat("def_updw_disp", 0.0f);
        instance->SetVariableFloat("matk_updw_disp", 0.0f);
        instance->SetVariableFloat("mdef_updw_disp", 0.0f);
        instance->SetVariableFloat("agi_updw_disp", 0.0f);

        char name[0x20];
        for (int j = 0; j < SKILL_NUM - 1; j++) {
            sprintf(name, "skillOn%02d", j);
            task->SetVariableFloat(name, 0.0f);
        }
        int num = 0;
        int tension = 0;
        int tutorial = -1;
        status->UpdateLevelSkills(member->mPlayerType);
        switch (member->mPlayerType) {
            case db::PLAYER_TYPE_ELZA:
                if (leaderStatus->IsLearnedSkill(db::SKILL_GROWTH_COMMAND_MODE, 0)) {
                    AddPowerHitSkill(task, &num, member);
                }
                AddSkill(task, status, db::SKILL_GROWTH_GATHERING, &num, member, TUTORIAL_GATHERING_AND_CURE);
                if (status->IsLearnedSkill(db::SKILL_GROWTH_GATHERING_BURST_3, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_GATHERING_BURST_3, &num, member, TUTORIAL_GATHERING_BURST);
                }
                AddSkill(task, status, db::SKILL_GROWTH_CURE, &num, member, TUTORIAL_GATHERING_AND_CURE);
                AddSkill(task, status, db::SKILL_GROWTH_COMMAND_MODE, &num, member, TUTORIAL_COMMAND_MODE);
                AddSkill(task, status, db::SKILL_GROWTH_SLASH, &num, member, TUTORIAL_SLASH);
                AddSkill(task, status, db::SKILL_GROWTH_WIND, &num, member, TUTORIAL_WIND);
                AddSkill(task, status, db::SKILL_GROWTH_VERTICAL_SLICE, &num, member, TUTORIAL_VERTICAL_SLICE);
                AddSkill(task, status, db::SKILL_GROWTH_GUARD_COUNTER, &num, member, TUTORIAL_GUARD_COUNTER);
                tension = db::SKILL_GROWTH_ACCELERATE;
                tutorial = TUTORIAL_ACCELERATE;
                break;
            case db::PLAYER_TYPE_KANAN:
                if (status->IsLearnedSkill(db::SKILL_GROWTH_SHINING, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_SHINING, &num, member, -1);
                } else if (status->IsLearnedSkill(db::SKILL_GROWTH_HOLY, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_HOLY, &num, member, -1);
                }
                if (status->IsLearnedSkill(db::SKILL_GROWTH_RECOVER, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_RECOVER, &num, member, -1);
                } else if (status->IsLearnedSkill(db::SKILL_GROWTH_HEAL, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_HEAL, &num, member, -1);
                }
                tension = db::SKILL_GROWTH_ANCIENT_BARRIER;
                tutorial = TUTORIAL_ANCIENT_BARRIER;
                break;
            case db::PLAYER_TYPE_QUARK:
                if (leaderStatus->IsLearnedSkill(db::SKILL_GROWTH_COMMAND_MODE, 0)) {
                    AddPowerHitSkill(task, &num, member);
                }
                if (status->IsLearnedSkill(db::SKILL_GROWTH_FULL_COUNTER, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_FULL_COUNTER, &num, member, -1);
                } else {
                    AddSkill(task, status, db::SKILL_GROWTH_FULL_GUARD, &num, member, -1);
                }
                AddSkill(task, status, db::SKILL_GROWTH_GUARD_COUNTER_2, &num, member, -1);
                tension = db::SKILL_GROWTH_DEATH_SENTENCE;
                tutorial = TUTORIAL_DEATH_SENTENCE;
                break;
            case db::PLAYER_TYPE_SEIREN:
                if (leaderStatus->IsLearnedSkill(db::SKILL_GROWTH_COMMAND_MODE, 0)) {
                    AddPowerChainSkill(task, &num, member);
                }
                AddSkill(task, status, db::SKILL_GROWTH_FULL_GUARD, &num, member, -1);
                AddSkill(task, status, db::SKILL_GROWTH_GUARD_COUNTER_2, &num, member, -1);
                tension = db::SKILL_GROWTH_SHADOW_STITCH;
                tutorial = TUTORIAL_SHADOW_STITCH;
                break;
            case db::PLAYER_TYPE_YURIS:
                if (status->IsLearnedSkill(db::SKILL_GROWTH_PROMINENCE, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_PROMINENCE, &num, member, -1);
                } else if (status->IsLearnedSkill(db::SKILL_GROWTH_FLARE, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_FLARE, &num, member, -1);
                }
                AddSkill(task, status, db::SKILL_GROWTH_REVERSE, &num, member, -1);
                tension = db::SKILL_GROWTH_METEOR;
                tutorial = TUTORIAL_METEOR;
                break;
            case db::PLAYER_TYPE_MANAMIA:
                if (status->IsLearnedSkill(db::SKILL_GROWTH_RECOVER, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_RECOVER, &num, member, -1);
                } else if (status->IsLearnedSkill(db::SKILL_GROWTH_HEAL, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_HEAL, &num, member, -1);
                }
                if (status->IsLearnedSkill(db::SKILL_GROWTH_FOREST, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_FOREST, &num, member, -1);
                } else if (status->IsLearnedSkill(db::SKILL_GROWTH_PLANT, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_PLANT, &num, member, -1);
                }
                tension = db::SKILL_GROWTH_REVIVE;
                tutorial = TUTORIAL_REVIVE;
                break;
            case db::PLAYER_TYPE_JACKAL:
                if (status->IsLearnedSkill(db::SKILL_GROWTH_BLIZZARD, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_BLIZZARD, &num, member, -1);
                } else if (status->IsLearnedSkill(db::SKILL_GROWTH_FREEZE, 0)) {
                    AddSkill(task, status, db::SKILL_GROWTH_FREEZE, &num, member, -1);
                }
                AddSkill(task, status, db::SKILL_GROWTH_BERSERKER, &num, member, -1);
                AddSkill(task, status, db::SKILL_GROWTH_GUARD_COUNTER_2, &num, member, -1);
                tension = db::SKILL_GROWTH_ABSOLUTE_ZERO;
                tutorial = TUTORIAL_ABSOLUTE_ZERO;
                break;
        }
        if (status->IsLearnedSkill(tension, 0)) {
            const db::SkillGrowth* skill = db::GetSkillGrowth(tension);
            task->SetVariableString("skill_tension", skill->mName.c_str());
            task->SetVariableFloat("tensionSkillOn", 1.0f);
            SkillLine line;
            line.mNo = num;
            line.mHelp = skill->mHelp.c_str();
            line.mIsTension = 1;
            line.mTutorial = tutorial;
            member->mSkills.push_back(line);
        } else {
            task->SetVariableString("skill_tension", L"-");
            task->SetVariableFloat("tensionSkillOn", 0.0f);
        }
    }
}

void NewCampPartsStatus::AddSkill(atn::D2A_Task* task, CharaStatus* status, int skill, int* num, Member* member,
                                  int tutorial) {
    if (status->IsLearnedSkill(skill, 0)) {
        char name[0x20];
        sprintf(name, "skillOn%02d", *num);
        task->GetVars().SetVariableFloat(name, 1.0f);
        sprintf(name, "skill%02d", *num);
        const db::SkillGrowth* growth = db::GetSkillGrowth(skill);
        task->GetVars().SetVariableString(name, growth->mName.c_str());
        SkillLine line;
        line.mNo = *num;
        line.mHelp = growth->mHelp.c_str();
        line.mIsTension = 0;
        line.mTutorial = tutorial;
        member->mSkills.push_back(line);
        (*num)++;
    }
}

void NewCampPartsStatus::AddPowerHitSkill(atn::D2A_Task* task, int* num, Member* member) {
    char name[0x20];
    sprintf(name, "skillOn%02d", *num);
    task->GetVars().SetVariableFloat(name, 1.0f);
    sprintf(name, "skill%02d", *num);
    task->GetVars().SetVariableString(name, GetMenuText(1, ID_DUMMY_SKL_NAME_POWERHIT));
    SkillLine line;
    line.mNo = *num;
    line.mHelp = GetMenuText(1, ID_DUMMY_SKL_DESC2_POWERHIT);
    line.mIsTension = 0;
    line.mTutorial = -1;
    member->mSkills.push_back(line);
    (*num)++;
}

void NewCampPartsStatus::AddPowerChainSkill(atn::D2A_Task* task, int* num, Member* member) {
    char name[0x20];
    sprintf(name, "skillOn%02d", *num);
    task->GetVars().SetVariableFloat(name, 1.0f);
    sprintf(name, "skill%02d", *num);
    task->GetVars().SetVariableString(name, GetMenuText(1, ID_DUMMY_SKL_NAME_POWERCHAIN));
    SkillLine line;
    line.mNo = *num;
    line.mHelp = GetMenuText(1, ID_DUMMY_SKL_DESC2_POWERCHAIN);
    line.mIsTension = 0;
    line.mTutorial = -1;
    member->mSkills.push_back(line);
    (*num)++;
}

void NewCampPartsStatus::UpdateMemberCursor() {
    atn::Pad* pad = atn::Pad::instance_;
    int member = mMemberIndex;
    mCursor = member;
    mItemNum = mMembers.size();
    MoveCursorHorizontal(1, 17);
    mMemberIndex = mCursor;
    if (mMemberIndex != member) {
        if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
            pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
            mMoveRate = -1.0f;
            mArrow = -1.0f;
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
            mMoveRate = 1.0f;
            mArrow = 1.0f;
        }
    } else if (pad->IsClassicController(atn::Pad::PORT_0)) {
        if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_CL_R)) {
            mMemberIndex = (mMemberIndex + 1) % mItemNum;
            if (mMemberIndex != member) {
                PlaySystemSe(17);
                mMoveRate = 1.0f;
                mArrow = 1.0f;
            }
        } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_CL_L)) {
            mMemberIndex = (mItemNum + mMemberIndex - 1) % mItemNum;
            if (mMemberIndex != member) {
                PlaySystemSe(17);
                mMoveRate = -1.0f;
                mArrow = -1.0f;
            }
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_C)) {
        mMemberIndex = (mMemberIndex + 1) % mItemNum;
        if (mMemberIndex != member) {
            PlaySystemSe(17);
            mMoveRate = 1.0f;
            mArrow = 1.0f;
        }
    }
}

void NewCampPartsStatus::SetState(int state) {
    mLastState = mState;
    mState = state;
    switch (state) {
        case STATE_SKILL:
            if (mLastState == STATE_MEMBER) {
                mSkillIndex = 0;
            }
            break;
        case STATE_TUTORIAL: {
            const db::TutorialInfo* info = db::GetTutorialInfo(mMembers[mMemberIndex].mSkills[mSkillIndex].mTutorial);
            if (info != 0) {
                if (info->mIsPopup != 0) {
                    if (GameTask::instance_ != 0) {
                        GameTask::instance_->ClearTutorialPopup();
                        GameTask::instance_->StartTutorial(info->mNo);
                    }
                    SetState(STATE_SKILL);
                } else {
                    mTutorialTask = TutorialTask::SetTask(this, info->mNo, 0);
                }
            } else {
                SetState(STATE_SKILL);
            }
            break;
        }
    }
}

void NewCampPartsStatus::UpdateMember() {
    UpdateMemberCursor();
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        mCampTask->ChangePage(NewCampTask::PAGE_TOP);
        PlaySystemSe(8);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mMembers[mMemberIndex].mSkills.empty()) {
            PlaySystemSe(11);
        } else {
            SetState(STATE_SKILL);
            PlaySystemSe(1);
        }
    }
}

void NewCampPartsStatus::UpdateSkill() {
    atn::Pad* pad = atn::Pad::instance_;
    mCursor = mSkillIndex;
    mItemNum = mMembers[mMemberIndex].mSkills.size();
    MoveCursorVertical(1, 3);
    mSkillIndex = mCursor;
    const db::TutorialInfo* info = db::GetTutorialInfo(mMembers[mMemberIndex].mSkills[mSkillIndex].mTutorial);
    if (info != 0) {
        MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_TUTORIAL, atn::constant::VEC3_ZERO, 0);
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (info != 0) {
            SetState(STATE_TUTORIAL);
            PlaySystemSe(1);
        } else {
            PlaySystemSe(11);
        }
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        SetState(STATE_MEMBER);
        PlaySystemSe(2);
    }
}

void NewCampPartsStatus::PlaceMembers() {
    int num = mMembers.size();
    int previous = mMemberIndex - 1;
    if (previous < 0) {
        previous = num - 1;
    }
    int next = mMemberIndex + 1;
    if (next >= num) {
        next = 0;
    }
    for (int i = 0; i < (int)mMembers.size(); i++) {
        int index;
        if (i == mMemberIndex) {
            index = PART_PAGE;
        } else if (i == next) {
            index = PART_NEXT;
        } else if (i == previous) {
            index = PART_PREVIOUS;
        } else {
            mPages[i].mAnime->SetVisible(0);
            mPages[i].mAnimeInstance->SetVisible(0);
            continue;
        }
        LayoutPart* part = &mParts[index];
        atn::D2ARect rect;
        if (mPages[i].mAnime->GetModel() != 0) {
            rect = mPages[i].mAnime->GetModel()->GetRect("status_point");
        }
        if (mPages[i].mAnimeInstance->GetModel() != 0) {
            mPages[i].mAnimeInstance->GetModel()->SetVariableRect("basePos", rect);
        }
        PlaceAnime(part, mPages[i].mAnime, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                   "reference");
        PlaceAnime(part, mPages[i].mAnimeInstance, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                   "reference");
    }
}

void NewCampPartsStatus::SetLayoutVisible(int visible) {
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
    for (unsigned int i = 0; i < MEMBER_NUM; i++) {
        int isShown = visible;
        if (i == mMemberIndex && visible == 0) {
            isShown = 1;
        }
        if (i >= mMembers.size()) {
            isShown = 0;
        }
        mPages[i].mAnime->SetVisible(isShown);
        mPages[i].mAnimeInstance->SetVisible(isShown);
    }
}

void NewCampPartsStatus::SetMindows(atn::MindowsFolder* parent) {
    atn::MindowsFolder* folder = parent->AddFolder(mFolderName.c_str());
    folder->AddVector3("MoveOffset", &mMoveOffset, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("OffsetPos", &mOffsetPos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("OffsetScl", &mOffsetScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("LocatorScl", &mLocatorScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("BasePos", &mBasePos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
}

void NewCampPartsStatus::ResetFrameOn() {
    float frameOn = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->GetModel() != 0) {
            mParts[i].mAnime->GetModel()->GetVars().SetVariableFloat("frameOn", frameOn);
        }
    }
    for (int i = 0; i < MEMBER_NUM; i++) {
        if (mPages[i].mAnime != 0 && mPages[i].mAnime->GetModel() != 0) {
            mPages[i].mAnime->GetModel()->GetVars().SetVariableFloat("frameOn", frameOn);
        }
    }
}
