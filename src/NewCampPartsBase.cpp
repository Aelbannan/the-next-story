#include "NewCampPartsBase.h"

#include <string.h>

#include <macros.h>

#include "CampCommon.h"
#include "CharaStatus.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "NewCampTask.h"
#include "SetConfig.h"
#include "atn/D2A_Manager.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "db/CharaParam.h"
#include "db/Growth.h"

// Removed by the linker. Reconstructed from the empty text at 0x8075B2B8, the first one of the string pool, in front of
// those of the functions below, and from NewCampPartsGmk::SetTask; the name and body are not proven.
NewCampPartsBase* NewCampPartsBase::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampPartsBase(parent);
    }
    return 0;
}

NewCampPartsBase::NewCampPartsBase(NewCampTask* parent)
    : atn::Task(parent),
      mCampTask(parent),
      mPartNum(0),
      mPageTimer(-1.0f),
      mCameraOfs43(0.0f, 0.0f, 0.0f),
      mCameraOfs169(0.0f, 0.0f, 0.0f),
      mState(0),
      mCursor(0),
      mItemNum(0),
      mTop(0),
      mRowNum(0),
      mUnk90(0),
      mCanClose(true),
      mIsFirstFrame(false),
      mNeedsSetup(false),
      mOffsetPos(0.0f, 0.0f, 0.0f),
      mOffsetScl(1.0f, 1.0f, 1.0f),
      mLocatorScl(1.0f, 1.0f, 1.0f),
      mBasePos(0.0f, 0.0f, 0.0f) {
    mParts.reset(0);
    mMotions.reset(0);
}

NewCampPartsBase::~NewCampPartsBase() {}

void NewCampPartsBase::CreateParts(int num, LayoutPart* parts, const PartName* names, int start, int isInstance) {
    for (int i = 0; i < num; i++) {
        if (strcmp(names[i].mFilename, "\0") == 0) {
            parts[i].mAnime = 0;
        } else {
            parts[i].mIsInstance = isInstance;
            if (parts[i].mIsInstance == 1) {
                parts[i].mAnimeInstance = atn::D3AnimeInstance::SetTask(this, names[i].mFilename, start);
                parts[i].mAnimeInstance->SetTaskPause(1);
            } else {
                parts[i].mAnime = atn::D3Anime::SetTask(this, names[i].mFilename, start);
                parts[i].mAnime->SetTaskPause(1);
            }
        }
    }
}

void NewCampPartsBase::LoadPartsMotions(int num, PartMotion* motions, const MotionName* names) {
    for (int i = 0; i < num; i++) {
        if (strcmp(names[i].mFilename, "\0") != 0) {
            motions[i].mMotion.LoadRequest(names[i].mFilename);
            motions[i].mNodeCrc = atn::crc32(names[i].mNodeName);
        }
    }
}

void NewCampPartsBase::StartParts(int num, LayoutPart* parts, int noWait) {
    for (int i = 0; i < num; i++) {
        if (parts[i].mIsInstance == 1) {
            if (parts[i].mAnimeInstance != 0) {
                parts[i].mAnimeInstance->Start(noWait);
            }
        } else {
            if (parts[i].mAnime != 0) {
                parts[i].mAnime->Start(noWait);
            }
        }
    }
}

bool NewCampPartsBase::IsActivePage() {
    return mCampTask->mCurrentParts == this;
}

void NewCampPartsBase::PlaceParts(MapTask* map, LayoutPart* parts, const PartName* names, int num,
                                  const char* locatorSet) {
    if (num <= 0) {
        return;
    }
    for (MapPartsBase* mapParts = map->mParts; mapParts != 0; mapParts = mapParts->GetNext()) {
        if (mapParts->GetType() == MapPartsBase::TYPE_LOCATOR_SET) {
            MapPartsLocatorSet* set = static_cast<MapPartsLocatorSet*>(mapParts);
            const char* name = set->GetName();
            for (int i = 0; i < num; i++) {
                if (strstr(name, locatorSet) != 0) {
                    PlacePartByName(set, &parts[i], &names[i]);
                }
            }
        }
    }
    for (int i = 0; i < num; i++) {
        if (parts[i].mIsInstance == 1) {
            if (parts[i].mAnimeInstance != 0) {
                parts[i].mAnimeInstance->SetTaskPause(0);
            }
        } else {
            if (parts[i].mAnime != 0) {
                parts[i].mAnime->SetTaskPause(0);
            }
        }
        parts[i].mShowWithPage = names[i].mShowWithPage;
    }
}

void NewCampPartsBase::PlacePartByName(MapPartsLocatorSet* set, LayoutPart* part, const PartName* name) {
    for (int i = 0; i < (int)set->GetBuildings().size(); i++) {
        MapLocatorInstance* building = set->GetBuilding(i);
        if (building->GetNameCrc() == atn::crc32(name->mName)) {
            part->mLocator = building;
            if (part->GetModel() != 0 && part->GetModel()->GetNodeMatrix("reference") != 0) {
                atn::Matrix3x4 matrix(*part->GetModel()->GetNodeMatrix("reference"));
                matrix.PreMultiply(part->mLocator->mInstance.mMtx);
                if (part->mIsInstance == 1) {
                    if (part->mAnimeInstance != 0) {
                        part->mAnimeInstance->SetPosition(matrix.GetTranslation());
                    }
                } else {
                    if (part->mAnime != 0) {
                        part->mAnime->SetPosition(matrix.GetTranslation());
                    }
                }
            }
            part->mBaseMatrix = part->GetInstance()->mMtx;
        }
    }
}

bool NewCampPartsBase::Query() {
    bool isQueried = true;
    if (!IsChildTaskAllQueried()) {
        isQueried = false;
    }
    if (mXsca.IsLoading()) {
        isQueried = false;
    }
    if (IsLoading()) {
        isQueried = false;
    }
    return isQueried;
}

void NewCampPartsBase::Execute() {}

void NewCampPartsBase::PlacePart(LayoutPart* part, const char* locator) {
    PlacePartModel(part, part->GetModel(), locator);
}

void NewCampPartsBase::PlacePartModel(LayoutPart* part, atn::ModelBase* model, const char* locator) {
    if (part == 0) {
        return;
    }
    if (part->FindInstance() != 0) {
        atn::Matrix3x4 matrix(part->FindInstance()->mMtx);
        atn::Vector3 position = matrix.GetTranslation();
        position += mOffsetPos;
        const atn::Vector3& base = mBasePos;
        const atn::Vector3& scale = mLocatorScl;
        atn::Vector3 offset = position - base;
        offset *= scale;
        matrix.ClearTranslation();
        position = offset + base;
        matrix.Scale(atn::Vector3(mOffsetScl.x * scale.x, mOffsetScl.y * scale.y, mOffsetScl.z * scale.z));
        matrix.SetTranslation(position);
        part->FindInstance()->SetMatrix(matrix);
    }
    if (part->mLocator != 0 && part->FindInstance() != 0 && model != 0) {
        const atn::Matrix3x4& view = atn::RenderManager::instance_->GetCamera().mViewMtx;
        atn::Vector3 position = part->FindInstance()->mMtx.GetTranslation();
        position.Transform(part->mLocator->mInstance.mMtx);
        position.Transform(view);
        model->mPriority = -position.z;
        if (part->mAnime != 0) {
            atn::Matrix3x4 matrix;
            matrix.SetIdentity();
            if (model->GetNodeMatrix(locator) != 0) {
                matrix = *model->GetNodeMatrix(locator);
                matrix.PreMultiply(part->mLocator->mInstance.mMtx);
            }
            if (part->mIsInstance == 1) {
                part->mAnimeInstance->SetPosition(matrix.GetTranslation());
            } else {
                part->mAnime->SetPosition(matrix.GetTranslation());
            }
        }
    }
}

void NewCampPartsBase::UpdatePartScale(LayoutPart* part) {
    if (part->mAnime != 0 && part->FindInstance() != 0) {
        if (part->mIsInstance == 1) {
            part->mAnimeInstance->SetScale(atn::GetScale(part->FindInstance()->mMtx));
        } else {
            part->mAnime->SetScale(atn::GetScale(part->FindInstance()->mMtx));
        }
    }
}

void NewCampPartsBase::SetPartRotation(LayoutPart* part, const char* name) {
    if (part->mLocator != 0 && part->mAnime != 0 && part->FindModel() != 0 &&
        part->FindModel()->GetNodeMatrix(name) != 0) {
        atn::Matrix3x4 matrix(*part->FindModel()->GetNodeMatrix(name));
        matrix.PreMultiply(part->mLocator->mInstance.mMtx);
        matrix.ClearTranslation();
        atn::Vector3 scale = atn::GetScale(matrix);
        matrix.Scale(1.0f / scale.x, 1.0f / scale.y, 1.0f / scale.z);
        if (part->mIsInstance == 1) {
            part->mAnimeInstance->SetRotation(matrix);
        } else {
            part->mAnime->SetRotation(matrix);
        }
    }
}

void NewCampPartsBase::UpdatePartMotion(LayoutPart* part, PartMotion* motion, unsigned int flags, float step) {
    if (part == 0 || part->FindInstance() == 0) {
        return;
    }
    bool hasMotion = true;
    if (motion == 0 || !motion->mMotion.IsLoaded()) {
        hasMotion = false;
    }
    if (hasMotion) {
        atn::Vector3 scale(1.0f, 1.0f, 1.0f);
        if (motion->mMotion.IsLoaded()) {
            motion->mFrame += step;
            if (motion->mFrame >= motion->mMotion.GetLastFrame()) {
                motion->mFrame = motion->mMotion.GetLastFrame();
            }
            if (motion->mFrame <= 0.0f) {
                motion->mFrame = 0.0f;
            }
            motion->mMotion.CalcNodeByCrc(&motion->mPose, motion->mNodeCrc, motion->mLastFrames, motion->mFrame);
            atn::Matrix3x4 matrix;
            matrix.SetIdentity();
            if ((flags & atn::MotionBuffer::FLAG_ROTATION) == atn::MotionBuffer::FLAG_ROTATION &&
                0.0f != motion->mPose.mRotation.w) {
                matrix = atn::QuatMatrix(motion->mPose.mRotation);
            }
            if ((flags & atn::MotionBuffer::FLAG_SCALE) == atn::MotionBuffer::FLAG_SCALE) {
                matrix.Scale(motion->mPose.mScale);
            }
            if ((flags & atn::MotionBuffer::FLAG_TRANSLATION) == atn::MotionBuffer::FLAG_TRANSLATION) {
                matrix.SetTranslation(motion->mPose.mTranslation);
            }
            matrix = part->mBaseMatrix * matrix;
            part->FindInstance()->SetMatrix(matrix);
            if (part->mAnime != 0) {
                if (part->mIsInstance == 1) {
                    part->mAnimeInstance->SetScale(motion->mPose.mScale);
                } else {
                    part->mAnime->SetScale(motion->mPose.mScale);
                }
            }
        }
    } else {
        part->GetInstance()->SetMatrix(part->mBaseMatrix);
    }
}

void NewCampPartsBase::Draw() {
    if (mPartNum > 0) {
        for (int i = 0; i < mPartNum; i++) {
            SetPartRotation(&mParts[i], "reference");
            PlacePart(&mParts[i], "reference");
        }
    }
}

void NewCampPartsBase::MoveCursorVertical(int loop, int sound) {
    if (mItemNum <= 0) {
        return;
    }
    atn::Pad* pad = atn::Pad::instance_;
    int cursor = mCursor;
    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
        mCursor--;
        if (mCursor < 0) {
            if (loop) {
                mCursor = mItemNum - 1;
            } else {
                mCursor = 0;
            }
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
        mCursor++;
        if (mCursor >= mItemNum) {
            if (loop) {
                mCursor = 0;
            } else {
                mCursor = mItemNum - 1;
            }
        }
    }
    if (mCursor != cursor) {
        PlaySystemSe(sound);
    }
}

void NewCampPartsBase::MoveCursorHorizontal(int loop, int sound) {
    atn::Pad* pad = atn::Pad::instance_;
    int cursor = mCursor;
    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
        mCursor--;
        if (mCursor < 0) {
            if (loop) {
                mCursor = mItemNum - 1;
            } else {
                mCursor = 0;
            }
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
        mCursor++;
        if (mCursor >= mItemNum) {
            if (loop) {
                mCursor = 0;
            } else {
                mCursor = mItemNum - 1;
            }
        }
    }
    if (mCursor != cursor) {
        PlaySystemSe(sound);
    }
}

void NewCampPartsBase::MoveCursorGrid(int loop, int sound) {
    atn::Pad* pad = atn::Pad::instance_;
    int cursor = mCursor;
    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
        mCursor--;
        if (mCursor < 0) {
            if (loop) {
                mCursor = mItemNum - 1;
            } else {
                mCursor = 0;
            }
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
        mCursor++;
        if (mCursor >= mItemNum) {
            if (loop) {
                mCursor = 0;
            } else {
                mCursor = mItemNum - 1;
            }
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT)) {
        mCursor -= mRowNum;
        if (mCursor < 0) {
            if (loop) {
                mCursor = cursor % mRowNum + (mItemNum - 1) / mRowNum * mRowNum;
            } else {
                mCursor = cursor;
            }
            if (mCursor >= mItemNum) {
                mCursor = mItemNum - 1;
            }
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT)) {
        mCursor += mRowNum;
        if (mCursor >= mItemNum) {
            if (loop) {
                mCursor = cursor % mRowNum;
            } else {
                mCursor = cursor;
            }
            if (mCursor >= mItemNum) {
                mCursor = mItemNum - 1;
            }
        }
    }
    mTop = mCursor / mRowNum * mRowNum;
    if (mCursor != cursor) {
        PlaySystemSe(sound);
    }
}

void NewCampPartsBase::SetLayoutVisible(int visible) {
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mAnime != 0 && mParts[i].mShowWithPage) {
            mParts[i].mAnime->SetVisible(visible);
        }
    }
}

void NewCampPartsBase::PlaceAnime(LayoutPart* part, atn::D3Anime* anime, atn::Vector3 offset,
                                  atn::Vector3 scale, const char* locator) {
    SetAnimePlace(part, anime, offset, scale, locator);
}

void NewCampPartsBase::PlaceAnime(LayoutPart* part, atn::D3AnimeInstance* anime, atn::Vector3 offset,
                                  atn::Vector3 scale, const char* locator) {
    SetAnimePlace(part, anime, offset, scale, locator);
}

void NewCampPartsBase::SetMindows(atn::MindowsFolder* folder) {
    atn::MindowsFolder* pageFolder = folder->AddFolder(mFolderName.c_str());
    pageFolder->AddVector3("OffsetPos", &mOffsetPos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    pageFolder->AddVector3("OffsetScl", &mOffsetScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    pageFolder->AddVector3("LocatorScl", &mLocatorScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    pageFolder->AddVector3("BasePos", &mBasePos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
}

// 0x80511668, name descriptive; type: 1 text, 2 texture, 4 window
void ChangeCampFontColor(int type, atn::Color* color, atn::Color* shadowColor);

// Called before the parts of a layout are drawn; they color the texts that the cursor marks.
// 0x8051166C, name descriptive
void TextColorCallback(atn::D2A_Common* part, atn::Color* color, atn::Color* shadowColor);
// 0x80511708, name descriptive
void WindowColorCallback(atn::D2A_Common* part, atn::Color* color, atn::Color* shadowColor);
// 0x80511710, name descriptive
void TextureColorCallback(atn::D2A_Common* part, atn::Color* color, atn::Color* shadowColor);

void StartLayoutAnime(atn::D3Anime* anime, int visible, float timer, int loop, float step) {
    if (anime != 0) {
        anime->SetTaskPause(0);
        anime->SetVisible(visible);
        if (anime->GetModel() != 0) {
            anime->GetModel()->SetLoop(loop);
            anime->GetModel()->SetTimerStep(step);
            anime->GetModel()->SetTimer(timer);
            anime->GetModel()->mData.SetTextCallback(TextColorCallback);
            anime->GetModel()->mData.SetWindowCallback(WindowColorCallback);
            anime->GetModel()->mData.SetTextureCallback(TextureColorCallback);
        }
    }
}

void StartLayoutAnime(atn::D3AnimeInstance* anime, int visible, float timer, int loop, float step) {
    if (anime != 0) {
        anime->SetTaskPause(0);
        anime->SetVisible(visible);
        if (anime->GetModel() != 0) {
            anime->GetModel()->SetLoop(loop);
            anime->GetModel()->SetStep(step);
            anime->GetModel()->SetTimer(timer);
            anime->GetModel()->GetData()->SetTextCallback(TextColorCallback);
            anime->GetModel()->GetData()->SetWindowCallback(WindowColorCallback);
            anime->GetModel()->GetData()->SetTextureCallback(TextureColorCallback);
        }
    }
}

void StartLayoutAnime(atn::D2A_Task* task, int visible, float timer, int loop, float step) {
    if (task != 0) {
        task->SetTaskPause(0);
        task->SetLoop(loop);
        task->SetTimerStep(step);
        task->SetTimer(timer);
        task->mData.SetTextCallback(TextColorCallback);
        task->mData.SetWindowCallback(WindowColorCallback);
        task->mData.SetTextureCallback(TextureColorCallback);
    }
}

// Empty in the game: SetConfig::GetCampVariation always gives 0, so the compiler dropped everything behind the test.
// Reconstructed from the callers, which pass the bits of the column 「タイプID」 of camp_font_conf.csv, and from the
// colors of that table, which are loaded and never read; the name and body are not proven.
void ChangeCampFontColor(int type, atn::Color* color, atn::Color* shadowColor) {
    if (SetConfig::instance_->GetCampVariation() == 0) {
        return;
    }
    if (color != 0) {
        unsigned int alpha = color->ToArgb() & 0xFF000000;
        unsigned int rgb = color->ToArgb() & 0x00FFFFFF;
        for (unsigned int i = 0; i < NewCampTask::sFontConfs.size(); i++) {
            const CampFontConf& conf = NewCampTask::sFontConfs[i];
            if ((conf.mTypeId & type) != 0 && rgb == (conf.mBase.mR << 16 | conf.mBase.mG << 8 | conf.mBase.mB)) {
                color->Set(alpha | conf.mAfter.mR << 16 | conf.mAfter.mG << 8 | conf.mAfter.mB);
                if (shadowColor != 0) {
                    shadowColor->Set(conf.mAfterSdw.mA << 24 | conf.mAfterSdw.mR << 16 | conf.mAfterSdw.mG << 8 |
                                     conf.mAfterSdw.mB);
                }
                break;
            }
        }
    }
}

void TextColorCallback(atn::D2A_Common* part, atn::Color* color, atn::Color* shadowColor) {
    ChangeCampFontColor(1, color, shadowColor);
    atn::D2A_Manager* manager = atn::D2A_Manager::instance_;
    if (manager != 0 && MenuCommonTask::instance_ != 0) {
        if (manager->mDrawInstance != 0) {
            MenuCommonTask::instance_->ColorInstanceText(manager->mDrawInstance, part, color, shadowColor);
        } else if (manager->mDrawTask != 0) {
            MenuCommonTask::instance_->ColorTaskText(manager->mDrawTask, part, color, shadowColor);
        }
    }
}

void WindowColorCallback(atn::D2A_Common* part, atn::Color* color, atn::Color* shadowColor) {
    ChangeCampFontColor(4, color, shadowColor);
}

void TextureColorCallback(atn::D2A_Common* part, atn::Color* color, atn::Color* shadowColor) {
    ChangeCampFontColor(2, color, shadowColor);
}

// The game has the constant 0 here. Reconstructed: NewCampTask::ResetModelMaterialSet tests its number for 0 to 2, and
// the number is the camp variation, see there; not proven.
void NewCampPartsBase::ResetMaterialSet() {
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].GetModel() != 0) {
            mCampTask->ResetModelMaterialSet(SetConfig::instance_->GetCampVariation(), mParts[i].GetModel());
        }
    }
}

// NewCampTask::RefreshPages calls this after a change of the camp variation, and nothing in the menu gives "frameOn"
// another value: the variation that was switched off probably had one, which is unknown.
void NewCampPartsBase::ResetFrameOn() {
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
}

void NewCampPartsBase::PlaceCursor(atn::D2A_Task* task, const char* name, LayoutPart* part, const atn::D2ARect* rect,
                                   int isDecided) {
    atn::Matrix3x4 matrix(*part->FindModel()->GetNodeMatrix("reference"));
    matrix.PreMultiply(part->GetInstance()->mMtx);
    MenuCommonTask::instance_->SetCursor3D(task, name, matrix, rect->mX, rect->mY, rect->mWidth, rect->mHeight,
                              rect->mZ, isDecided);
}

void NewCampPartsBase::SetPartCursor(atn::D2A_TaskInstanceBase<32, 8>* task, const char* name, LayoutPart* part,
                                     const atn::D2ARect* rect, int isDecided) {
    atn::Matrix3x4 matrix(*part->FindModel()->GetNodeMatrix("reference"));
    matrix.PreMultiply(part->GetInstance()->mMtx);
    MenuCommonTask::instance_->SetCursor3D(task, name, matrix, rect->mX, rect->mY, rect->mWidth, rect->mHeight,
                              rect->mZ, isDecided);
}

void SetStatusValues(atn::D2A_Task* task, CharaStatus* status, int playerType, int isFull) {
    if (task != 0) {
        CharaParamBase param = status->CalcEquipParam(playerType, 0, 0, 0, 0, 0, 0);
        float expRate = status->mGrowth.mExp / MAX(1.0f, (float)(status->mGrowth.mExp + status->GetRestExp()));
        if (param.mLv >= 99) {
            expRate = 0.0f;
        }
        if (isFull) {
            task->SetVInt("nowHP", param.mMaxHP, 0);
            task->SetVariableFloat("hpRate", 1.0f);
        } else {
            task->SetVInt("nowHP", (int)status->mHP, 0);
            task->SetVariableFloat("hpRate", status->mHP / MAX(1.0f, (float)param.mMaxHP));
        }
        task->SetVInt("nowLv", param.mLv, 0);
        task->SetVariableFloat("expRate", expRate);
        task->SetVariableFloat("tpRate", MIN(1.0f, MAX(0.0f, status->mTension)));
        const db::Skill* skill = db::GetPlayerSkill(playerType, status->mNakedParam.mLv,
                                                    PlayerSkillParam::SKILL_TENSION_MAX);
        task->SetVariableFloat("tpOn", skill != 0);
    }
}

void SetStatusValues(atn::D2A_TaskInstanceBase<32, 8>* task, CharaStatus* status, int playerType, int isFull) {
    if (task != 0) {
        CharaParamBase param = status->CalcEquipParam(playerType, 0, 0, 0, 0, 0, 0);
        float expRate = status->mGrowth.mExp / MAX(1.0f, (float)(status->mGrowth.mExp + status->GetRestExp()));
        if (param.mLv >= 99) {
            expRate = 0.0f;
        }
        if (isFull) {
            task->SetVariableNumber("nowHP", param.mMaxHP, 0);
            task->SetVariableFloat("hpRate", 1.0f);
        } else {
            task->SetVariableNumber("nowHP", (int)status->mHP, 0);
            task->SetVariableFloat("hpRate", status->mHP / MAX(1.0f, (float)param.mMaxHP));
        }
        task->SetVariableNumber("nowLv", param.mLv, 0);
        task->SetVariableFloat("expRate", expRate);
        task->SetVariableFloat("tpRate", MIN(1.0f, MAX(0.0f, status->mTension)));
        const db::Skill* skill = db::GetPlayerSkill(playerType, status->mNakedParam.mLv,
                                                    PlayerSkillParam::SKILL_TENSION_MAX);
        task->SetVariableFloat("tpOn", skill != 0);
    }
}

void NewCampPartsBase::ChangeState(int value) {
    mState = value;
}

void NewCampPartsBase::ExecutePage() {}

void NewCampPartsBase::SetupLayouts() {}

template <class T>
void NewCampPartsBase::SetAnimePlace(LayoutPart* part, T* anime, atn::Vector3 offset, atn::Vector3 scale,
                                     const char* locator) {
    if (anime == 0 || part->FindInstance() == 0 || part->FindModel() == 0 ||
        part->FindModel()->GetNodeMatrix(locator) == 0 || part->mLocator == 0) {
        return;
    }
    anime->SetTaskPause(0);
    anime->MeltTask();
    atn::Matrix3x4 matrix(*part->FindModel()->GetNodeMatrix(locator));
    matrix.PreMultiply(part->mLocator->mInstance.mMtx);
    matrix.ClearTranslation();
    atn::Vector3 nodeScale = atn::GetScale(matrix);
    matrix.Scale(1.0f / nodeScale.x, 1.0f / nodeScale.y, 1.0f / nodeScale.z);
    anime->SetRotation(matrix);
    matrix = *part->FindModel()->GetNodeMatrix(locator);
    matrix.PreMultiply(part->mLocator->mInstance.mMtx);
    atn::Vector3 position = matrix.GetTranslation();
    anime->SetPosition(position + offset);
    atn::Vector3 partScale = atn::GetScale(part->FindInstance()->mMtx);
    partScale *= scale;
    anime->SetScale(partScale);
}
