#include "TutorialTask.h"

#include "CampCommon.h"
#include "CharaTask.h"
#include "Config.h"
#include "EnvSeManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "HomeButtonMenu.h"
#include "MenuCommonTask.h"
#include "SetConfig.h"
#include "TutorialPopup.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/D2A_Task.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/Keyboard.h"
#include "atn/MatrixUtil.h"
#include "atn/MemoryManager.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "db/TutorialInfo.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* const sPageSound = "SE_UICOM_022";

// Function object for the next function; the name is descriptive.
struct ToLower {
    char operator()(char c) const { return tolower(c); }
};

// Stands in for std::transform, which the <algorithm> of the library does not have yet.
template <typename In, typename Out, typename Function>
static inline Out Transform(In first, In last, Out out, Function function) {
    for (; first != last; ++first, ++out) {
        *out = function(*first);
    }
    return out;
}

// 0x805B9ECC
TutorialTask::PageInfo::~PageInfo() {
    if (mVideo != 0) {
        delete mVideo;
    }
}

// 0x805B9F54
TutorialTask* TutorialTask::SetTask(atn::Task* parent, int id, CharaTask* chara) {
    return new (MEMORY_TAG_4, "", "", 0) TutorialTask(parent, id, chara);
}

// 0x805B9FC8
TutorialTask::TutorialTask(atn::Task* parent, int id, CharaTask* chara)
    : atn::Task(parent), mId(id), mInfo(db::GetTutorialInfo(id)), mChara(chara), mTimer(0.0f), mState(STATE_LOAD),
      mLoading(1), mPage(0), mIsManualAttack(0), mFadeCaptureReceiver(0), mShowHelp(0), mIsMovieShown(0) {
    char path[0x100];
    sprintf(path, "database/tutorial/%s", mInfo->mFileName.c_str());
    mFile.LoadRequest(path);
    if (mChara != 0) {
        mChara->GetModel()->SetActiveSetNum(1);
        mChara->GetModel()->SetMotionWeight(0, 1.0f);
        mChara->GetModel()->SetMotionSpeed(0, 0.0f);
    }
}

// 0x805BA16C
bool TutorialTask::Query() {
    if (mLoading != 0) {
        if (!mFile.IsLoading()) {
            mLoading = 0;
            ParseFile();
            mFile.Release();
        }
    } else {
        int loading = 0;
        for (unsigned int i = 0; i < mPages.size(); i++) {
            PageInfo& page = mPages[i];
            if (page.mUsed != 0 && page.mMotion.IsLoading()) {
                loading = 1;
            }
        }
        if (loading == 0 && IsChildTaskAllQueried()) {
            for (unsigned int i = 0; i < mPages.size(); i++) {
                PageInfo& page = mPages[i];
                if (page.mUsed != 0) {
                    page.mLayout->FreezeTask();
                    page.mLayout->SetTaskPause(0);
                    page.mLayout->SetVString("comment", mInfo->mComment.c_str());
                    if (page.mVideo != 0) {
                        page.mLayout->GetVars().SetVariableString("string0009(1)(1)",
                                                                       GetMenuText(0, page.mFirstTextNo));
                        page.mLayout->GetVars().SetVariableString("string0009(1)",
                                                                       GetMenuText(0, page.mSecondTextNo));
                    }
                    if (page.mMovieLayout != 0) {
                        page.mMovieLayout->FreezeTask();
                        page.mMovieLayout->SetTaskPause(0);
                        page.mMovieLayout->SetTimerStep(0.0f);
                        page.mMovieLayout->SetLoop(0);
                    }
                }
            }
            return true;
        }
    }
    return false;
}

// 0x805BA358
void TutorialTask::Start(const atn::Camera& camera) {
    for (unsigned int i = 0; i < mPages.size(); i++) {
        PageInfo& page = mPages[i];
        if (page.mUsed != 0) {
            if (page.mMotion.IsLoaded() && mChara != 0) {
                mChara->GetModel()->CopyMotion(i + MOTION_ID::CH_AI01, page.mMotion);
            }
            page.mLayout->SetTimer(0.0f);
            page.mLayout->FreezeTask();
        }
    }
    mPage = 0;
    mCamera = camera;
    mNextCamera = mCamera;
    if (mChara != 0) {
        mPosition = mChara->GetPosition();
        mRotation = mChara->GetRotation();
    } else {
        mPosition = atn::constant::VEC3_ZERO;
        mRotation = atn::constant::VEC3_ZERO;
    }
    StartPage();
}

// 0x805BA938
void TutorialTask::StartPage() {
    mTimer = 0.0f;
    mIsManualAttack = 0;
    mIsMovieShown = 0;
    if (mPages[mPage].mType == 1) {
        mIsManualAttack = !SetConfig::GetInstance()->IsAutoAttack();
    }
    mState = STATE_PAGE;
    FindFreePlace();
    atn::SE::Play(sPageSound, 0.5f, 0, -1);
    mShowHelp = 1;
    HomeButtonMenu::instance_->mIsEnabled = 1;
    if (mPages[mPage].mVideo != 0) {
        mShowHelp = 0;
        mPages[mPage].mVideo->Open();
        mPages[mPage].mLayout->UpdateParts();
        atn::D2ARect rect = mPages[mPage].mLayout->GetRect("tt_mv");
        float depth = rect.mZ;
        mPages[mPage].mVideo->mPosition = atn::Vector2(rect.mX, rect.mY);
        mPages[mPage].mVideo->mDepth = depth;
        mPages[mPage].mVideo->mLayout = 1;
        mPages[mPage].mVideo->mLoop = 1;
        rect.mX -= 256.0f;
        rect.mY -= 112.0f;
        rect.mZ -= 0.0001f;
        mPages[mPage].mMovieLayout->GetVars().SetVariablePos("basePoint", rect.mX, 0);
        mPages[mPage].mMovieLayout->GetVars().SetVariablePos("basePoint", rect.mY, 1);
        mPages[mPage].mMovieLayout->GetVars().SetVariablePos("basePoint", rect.mZ, 4);
        if (atn::SoundManager::instance_ != 0 &&
            atn::SoundManager::instance_->GetStreamSoundNum(atn::SoundManager::CATEGORY_BGM, 0) > 0 &&
            EnvSeManager::instance_ != 0) {
            EnvSeManager::instance_->SetSoundStopFlags(0, 8, 15);
            EnvSeManager::instance_->SetMusicStopFlags(0, 8, 15);
        }
        HomeButtonMenu::instance_->mIsEnabled = 0;
    }
}

// 0x805BAC18
void TutorialTask::Execute() {
    PageInfo& page = mPages[mPage];
    switch (mState) {
    case STATE_PAGE: {
        if (page.mMotion.IsLoaded() && mChara != 0) {
            atn::RenderConfig::Order()->SetMotionBlurEnabled(1);
            mTimer += 1.0f;
            float rate = 1.0f < mTimer / 15.0f ? 1.0f : mTimer / 15.0f;
            atn::Vector3 cameraPosition(page.mCameraPosition);
            atn::Vector3 cameraTarget(page.mCameraTarget);
            atn::Vector3 position = atn::Lerp(mPosition, mNextPosition, 1.0f < 1.5f * rate ? 1.0f : 1.5f * rate);
            atn::Quaternion oldRotation = atn::RotQuaternionY(mRotation.y);
            atn::Quaternion newRotation = atn::RotQuaternionY(mNextRotation.y);
            atn::Quaternion rotation =
                atn::SlerpQuaternion(oldRotation, newRotation, 1.0f < 1.5f * rate ? 1.0f : 1.5f * rate);
            atn::Matrix3x4 matrix = atn::QuatMatrix(rotation);
            atn::Matrix3x4 newMatrix = atn::QuatMatrix(newRotation);
            cameraPosition.Transform(newMatrix);
            cameraTarget.Transform(newMatrix);
            atn::Vector3 oldDirection = mCamera.GetTarget() - mCamera.GetPosition();
            atn::Vector3 newDirection = cameraTarget - cameraPosition;
            atn::Quaternion oldAngle = atn::RotQuaternion(atn::GetRotationFromDirection(oldDirection));
            atn::Quaternion newAngle = atn::RotQuaternion(atn::GetRotationFromDirection(newDirection));
            atn::Quaternion angle = atn::SlerpQuaternion(oldAngle, newAngle, rate);
            atn::Vector3 direction(0.0f, 0.0f,
                                   atn::Lerp(oldDirection.GetLength(), newDirection.GetLength(), rate));
            direction.Transform(atn::QuatMatrix(angle));
            cameraTarget = atn::Lerp(mCamera.GetTarget(), position + cameraTarget, rate);
            cameraPosition = cameraTarget - direction;
            float angleOfView = atn::Lerp(mCamera.GetAngleOfView(), page.mAngleOfView, rate);
            mNextCamera.SetPosition(cameraPosition);
            mNextCamera.SetTarget(cameraTarget);
            mNextCamera.SetAngleOfView(angleOfView);
            mNextCamera.CalcMatrix();
            atn::RenderManager::Order()->SetCamera(mNextCamera);

            atn::Matrix3x4 world = atn::TransMatrix(position);
            world = matrix.GetPreMultiplied(world);
            world.Scale(mChara->GetScale());
            mChara->GetModel()->SetMatrix(world);
            mChara->GetModel()->SetMotion(0, mPage + MOTION_ID::CH_AI01, 0.0f, 1, 0, 0.1f, 1);
            mChara->GetModel()->SetMotionFrame(0, page.mMotionFrame);
            mChara->GetModel()->UpdateMotion(1);
            mChara->GetModel()->CalcMatrixStack(0);
            mChara->UpdateEquipModels(10.0f);
        } else if (mTimer < 15.0f) {
            mTimer = 15.0f;
        }

        if (mTimer >= 15.0f) {
            if (page.mLayout->IsFreezeTask()) {
                page.mLayout->MeltTask();
                if (page.mVideo != 0) {
                    page.mVideo->Start();
                    page.mMovieLayout->MeltTask();
                }
            }
            if (page.mVideo != 0 && page.mVideo->IsEnded()) {
                mIsMovieShown = 1;
            }
            int finished = page.mLayout->IsFinished();
            if (page.mType != 0 && page.mLayout->GetTimer() >= page.mLoopFrame - 1.0f) {
                if (mIsManualAttack == 0) {
                    if (page.mLayout->GetTimer() >= 1.0f + page.mLoopFrame) {
                        page.mLayout->SetTimerStep(-1.0f);
                    } else {
                        page.mLayout->SetTimerStep(1.0f);
                        page.mLayout->SetTimer(page.mLoopFrame - 1.0f);
                        finished = 1;
                    }
                } else {
                    page.mLayout->SetTimerStep(1.0f);
                }
            }
            if (page.mVideo != 0) {
                if (!page.mLayout->IsFinished() && page.mVideo->GetState() == atn::Video::STATE_PLAY) {
                    page.mVideo->Pause();
                } else if (page.mLayout->IsFinished() && page.mVideo->GetState() == atn::Video::STATE_PAUSE) {
                    page.mVideo->Resume();
                }
                if (page.mMovieLayout != 0) {
                    page.mMovieLayout->SetTimer((unsigned int)page.mVideo->GetFrame());
                }
            }
            if (finished != 0) {
                if (mPages[mPage].mType == 1) {
                    if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_TUTORIAL_AUTO)) {
                        SetConfig::GetInstance()->GetController().mAttackType = SetConfig::ATTACK_TYPE_NORMAL;
                    }
                    if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_TUTORIAL_MANUAL)) {
                        SetConfig::GetInstance()->GetController().mAttackType = SetConfig::ATTACK_TYPE_MANUAL;
                    }
                    mIsManualAttack = !SetConfig::GetInstance()->IsAutoAttack();
                }
                int close = 0;
                if (page.mVideo != 0) {
                    if (mShowHelp == 0) {
                        if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_TUTORIAL_HELP)) {
                            mShowHelp = 1;
                        }
                        if (atn::Keyboard::Order() != 0 &&
                            atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 0xF1B1)) {
                            mShowHelp = 1;
                        }
                    } else {
                        if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_TUTORIAL_CLOSE)) {
                            close = 1;
                        }
                        if (atn::Keyboard::Order() != 0 &&
                            atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 0xF1B1)) {
                            close = 1;
                        } else if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_CANCEL)) {
                            mShowHelp = 0;
                        }
                    }
                } else {
                    if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_DECIDE)) {
                        close = 1;
                    }
                    if (atn::Keyboard::Order() != 0 &&
                        atn::Keyboard::Order()->Press(atn::Keyboard::PORT_0, 0xF1B1)) {
                        close = 1;
                    }
                }
                if (mIsMovieShown != 0) {
                    mShowHelp = 1;
                }
                if (mShowHelp != 0 && MenuCommonTask::GetInstance() != 0) {
                    if (page.mVideo != 0) {
                        MenuCommonTask::GetInstance()->AddButtonHint(MenuCommonTask::BUTTON_HINT_SKIP_DECIDE,
                                                                     atn::constant::VEC3_ZERO, 0);
                    } else {
                        MenuCommonTask::GetInstance()->AddButtonHint(MenuCommonTask::BUTTON_HINT_SKIP,
                                                                     atn::constant::VEC3_ZERO, 0);
                    }
                }
                if (close != 0) {
                    atn::RenderConfig::Order()->SetMotionBlurEnabled(0);
                    if (mFadeCaptureReceiver != 0) {
                        mFadeCaptureReceiver->SetFadeCaptureLayer(atn::RenderManager::LAYER_2D_OBJECT);
                    } else {
                        GameTask::Order()->SetFadeCaptureLayer(atn::RenderManager::LAYER_2D_OBJECT);
                    }
                    if (page.mVideo != 0 && page.mMovieLayout != 0) {
                        page.mMovieLayout->FreezeTask();
                    }
                    mState = STATE_CLOSE;
                }
            }
        }
        break;
    }
    case STATE_CLOSE:
        if (mFadeCaptureReceiver != 0) {
            mFadeCaptureReceiver->StartFadeCapture(-1, 0xFFFFFF, 0, 0, 15);
        } else {
            GameTask::Order()->StartFadeCapture(-1, 0xFFFFFF, 0, 0, 15);
        }
        ClosePage();
        break;
    case STATE_NEXT_PAGE:
        mTimer += 1.0f;
        if (mTimer >= 15.0f) {
            mCamera = mNextCamera;
            mPosition = mNextPosition;
            mRotation = mNextRotation;
            StartPage();
        }
        break;
    }
}

// 0x805BB5A0
void TutorialTask::Draw() {
    if (mState == STATE_PAGE && mPage < mPages.size() && mPages[mPage].mVideo != 0) {
        atn::D2ARect rect = mPages[mPage].mLayout->GetRect("tt_mv");
        if (mPages[mPage].mLayout->GetTimer() >= rect.mWidth) {
            mPages[mPage].mVideo->DrawRegister();
        }
    }
}

// Movies that exist once for every language.
static const char* sLanguageMovies[] = { "tt005", "tt006", "tt007", "tt007b", "tt009" };

// 0x805BB658
void TutorialTask::ParseFile() {
    atn::Csv csv(mFile.GetBuffer(), mFile.GetSize());
    while (csv.NextLine()) {
        int no = atoi(csv.GetNextCell()) - 1;
        if (no >= 0 && no < (int)mPages.size()) {
            PageInfo& page = mPages[no];
            page.mUsed = 1;
            page.mLayout = atn::D2A_Task::SetTask(this, csv.GetNextCell(), 0);
            page.mLayout->SetTaskPause(1);
            page.mLayout->SetLoop(0);
            page.mType = atoi(csv.GetNextCell());
            page.mLoopFrame = atn::atof(csv.GetNextCell());
            const char* motion = csv.GetNextCell();
            if (*motion != 0) {
                page.mMotion.LoadRequest(motion);
            }
            page.mMotionFrame = atn::atof(csv.GetNextCell());
            page.mCameraPosition.x = atn::atof(csv.GetNextCell());
            page.mCameraPosition.y = atn::atof(csv.GetNextCell());
            page.mCameraPosition.z = atn::atof(csv.GetNextCell());
            page.mCameraTarget.x = atn::atof(csv.GetNextCell());
            page.mCameraTarget.y = atn::atof(csv.GetNextCell());
            page.mCameraTarget.z = atn::atof(csv.GetNextCell());
            page.mAngleOfView = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            if (strcmp(csv.GetNextCell(), "") != 0) {
                std::string name = csv.GetCurrentCell();
                std::string path = "movie/" + name;
                if (atn::GetLangType() != 0 && atn::GetLangType() != 1) {
                    std::string movie = atn::FileGetNameWithoutExtension(name);
                    Transform(movie.begin(), movie.end(), &movie[0], ToLower());
                    for (unsigned int i = 0; i < 5; i++) {
                        if (movie == sLanguageMovies[i]) {
                            path = "movie/" + movie + "_" + atn::GetLangTypeStr() + "." + atn::FileGetExtension(name);
                            break;
                        }
                    }
                }
                page.mVideo = new (MEMORY_TAG_6, "", "", 0) atn::VideoTHP(path.c_str());
                page.mFirstTextNo = atoi(csv.GetNextCell());
                page.mSecondTextNo = atoi(csv.GetNextCell());
                std::string layout = "mv_" + atn::FileChangeExtension(name, "d2b");
                page.mMovieLayout = atn::D2A_Task::SetTask(this, layout.c_str(), 0);
                page.mMovieLayout->SetTaskPause(1);
                page.mMovieLayout->SetLoop(0);
            }
        }
    }
}

// 0x805BBD80
void TutorialTask::ClosePage() {
    HomeButtonMenu::instance_->mIsEnabled = 1;
    mPages[mPage].mLayout->FreezeTask();
    if (mPages[mPage].mVideo != 0) {
        mPages[mPage].mVideo->Close();
        if (mPages[mPage].mMovieLayout != 0) {
            mPages[mPage].mMovieLayout->FreezeTask();
        }
        if (EnvSeManager::instance_ != 0) {
            EnvSeManager::instance_->SetSoundStopFlags(1, 8, 15);
            EnvSeManager::instance_->SetMusicStopFlags(1, 8, 15);
        }
    }
    mPage++;
    while (mPage < mPages.size()) {
        if (mPages[mPage].mUsed != 0) {
            break;
        }
        mPage++;
    }
    if (mPage < mPages.size()) {
        if (mPages[mPage].mMotion.IsLoaded()) {
            mState = STATE_NEXT_PAGE;
            mTimer = 0.0f;
        } else {
            mCamera = mNextCamera;
            mPosition = mNextPosition;
            mRotation = mNextRotation;
            StartPage();
        }
    } else {
        mState = STATE_END;
        for (unsigned int i = 0; i < mPages.size(); i++) {
            PageInfo& page = mPages[i];
            if (page.mUsed != 0) {
                if (mChara != 0) {
                    mChara->GetModel()->ReleaseMotion(i + MOTION_ID::CH_AI01);
                }
                page.mLayout->FreezeTask();
            }
        }
    }
}

// 0x805BC1C4
void TutorialTask::FindFreePlace() {
    if (GameTask::instance_ != 0 && mChara != 0) {
        GameScene* scene = GameTask::instance_->GetCurrentScene();
        int no = scene->FindMovePoint(mPosition, mChara->GetColliMask(), 0, 0, -1.0f, 1);
        atn::Vector3 position = scene->GetMovePointByNo(no)->mPosition;
        atn::Vector3 rotation = mRotation;
        atn::Vector3 cameraPosition = mPages[mPage].mCameraPosition;
        atn::Vector3 cameraTarget = mPages[mPage].mCameraTarget;
        float angle = -atn::GetRotationFromDirection(cameraTarget - cameraPosition).y;
        // The camera needs 20 units of free space in front of the character: first at the place where it is, then at
        // the nearest MovePoint in four directions.
        for (int i = -1; i < 4; i++) {
            position = i == -1 ? mPosition : scene->GetMovePointByNo(no)->mPosition;
            atn::Vector3 point = position;
            point.y += 5.0f;
            atn::Vector3 front(0.0f, 0.0f, 1.0f);
            front.Transform(atn::RotMatrix('y', rotation.y + angle));
            atn::Vector3 end = point + front * 20.0f;
            if (!atn::ColliList::GetInstance()->FindSegmentHit(0, point, end,
                                                               atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                               atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                break;
            }
            if (i >= 0) {
                rotation.y = atn::NormalizeAngle(rotation.y + (float)(M_PI / 2));
            }
        }
        mNextPosition = position;
        mNextRotation = rotation;
    } else {
        mNextPosition = mPosition;
        mNextRotation = mRotation;
    }
}

// 0x805BC6CC
TutorialPopup* TutorialPopup::SetTask(atn::Task* parent, int id, CharaTask* chara) {
    return new (MEMORY_TAG_4, "", "", 0) TutorialPopup(parent, id, chara);
}

// 0x805BC740
TutorialPopup::TutorialPopup(atn::Task* parent, int id, CharaTask* chara)
    : atn::Task(parent), mId(id), mInfo(db::GetTutorialInfo(id)), mChara(chara), mTimer(0.0f), mState(STATE_LOAD),
      mLoading(1), mPage(0), mTimerStep(0.65f), mShadow(0) {
    char path[0x100];
    if (atn::FileGetExtension(mInfo->mFileName.c_str()) == "d2b") {
        sprintf(path, "database/tutorial/tutorial_popup_temp.csv");
    } else {
        sprintf(path, "database/tutorial/%s", mInfo->mFileName.c_str());
    }
    mFile.LoadRequest(path);
    if (id != TUTORIAL_AUTO_SAVE) {
        mShadow = atn::D2A_Task::SetTask(this, "tips_shd.d2a", 0);
        mShadow->SetTaskPause(1);
    }
}

// 0x805BC9F4
bool TutorialPopup::Query() {
    if (mLoading != 0) {
        if (!mFile.IsLoading()) {
            mLoading = 0;
            ParseFile();
            mFile.Release();
        }
    } else if (IsChildTaskAllQueried()) {
        float y = -16.0f;
        if (Config::instance_ != 0) {
            y = Config::instance_->GetUI().mTipsYOffset;
        }
        if (mId == TUTORIAL_AUTO_EQUIP) {
            y = 0.0f;
        }
        for (unsigned int i = 0; i < mPages.size(); i++) {
            PageInfo& page = mPages[i];
            if (page.mUsed != 0) {
                page.mLayout->FreezeTask();
                page.mLayout->SetTaskPause(0);
                page.mLayout->SetVString("comment", mInfo->mComment.c_str());
                page.mLayout->GetVars().SetVariablePos("basePoint", y, 1);
            }
        }
        if (mShadow != 0) {
            mShadow->SetTaskPause(0);
            mShadow->SetTimerStep(0.0f);
            mShadow->SetLoop(0);
            mShadow->SetTimer(0.0f);
            mShadow->GetVars().SetVariablePos("basePoint", y, 1);
            atn::Font* font = atn::Font::Order();
            float width = font->GetFontSizeUnicode(15.0f, GetMenuText(0, 0x895472), true, 1, 0.0f);
            mShadow->GetVars().SetVariablePos("pos0011(1)", 445.0f - width, 0);
            mShadow->GetVars().SetVariablePos("pos0002(1)", 404.0f - width, 0);
        }
        for (unsigned int i = 0; i < mPages.size(); i++) {
            PageInfo& page = mPages[i];
            if (page.mUsed != 0) {
                page.mLayout->SetTimer(0.0f);
                page.mLayout->FreezeTask();
            }
        }
        mPage = 0;
        if (mPages[mPage].mType == PageInfo::TYPE_MANUAL_ATTACK &&
            SetConfig::instance_->GetController().mAttackType != SetConfig::ATTACK_TYPE_NORMAL) {
            mPage = 1;
        }
        mPages[mPage].mLayout->MeltTask();
        mTimer = 0.0f;
        mState = STATE_OPEN;
        return true;
    }
    return false;
}

inline bool TutorialPopup::IsWaiting() const {
    if (mPages[mPage].mType == PageInfo::TYPE_WAIT) {
        return mChara == 0 || mChara->GetCrouch() || mChara->IsHidingAtSide();
    }
    return false;
}

// 0x805BCD00
void TutorialPopup::Execute() {
    if (mState == STATE_END) {
        return;
    }
    PageInfo& page = mPages[mPage];
    switch (mState) {
    case STATE_OPEN:
        if (page.mLayout->IsFinished()) {
            mTimer = 0.0f;
            mState = STATE_WAIT;
        }
        break;
    case STATE_WAIT:
        mTimer += mTimerStep;
        if (atn::Keyboard::instance_ != 0 && atn::Keyboard::instance_->Press(atn::Keyboard::PORT_0, 0xF1B1)) {
            mTimer = page.mFrame;
        }
        if (atn::Pad::instance_ != 0 && Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_POPUP_CLOSE)) {
            mTimer = page.mFrame;
        }
        if (mTimer >= page.mFrame || IsWaiting()) {
            mState = STATE_CLOSE;
            page.mLayout->SetTimerStep(-1.0f);
        }
        break;
    case STATE_CLOSE:
        if (page.mLayout->GetTimer() <= 1.0f) {
            NextPage();
        }
        break;
    }
    if (mShadow != 0) {
        mShadow->SetTimer(page.mLayout->GetTimer());
    }
}

// 0x805BCF08
void TutorialPopup::ParseFile() {
    atn::Csv csv(mFile.GetBuffer(), mFile.GetSize());
    while (csv.NextLine()) {
        int no = atoi(csv.GetNextCell()) - 1;
        if (no >= 0 && no < (int)mPages.size()) {
            PageInfo& page = mPages[no];
            page.mUsed = 1;
            std::string path = atn::GetLanguagePath(mInfo->mFileName.c_str());
            if (atn::FileGetExtension(mInfo->mFileName.c_str()) == "d2b" && atn::FileExist(path.c_str())) {
                csv.GetNextCell();
                page.mLayout = atn::D2A_Task::SetTask(this, path.c_str(), 0);
            } else {
                page.mLayout = atn::D2A_Task::SetTask(this, csv.GetNextCell(), 0);
            }
            page.mLayout->SetTaskPause(1);
            page.mLayout->SetLoop(0);
            page.mFrame = atn::atof(csv.GetNextCell());
            page.mType = atoi(csv.GetNextCell());
        }
    }
}

// 0x805BD29C
void TutorialPopup::NextPage() {
    mPages[mPage].mLayout->FreezeTask();
    mPage++;
    while (mPage < mPages.size()) {
        if (mPages[mPage].mUsed != 0) {
            break;
        }
        mPage++;
    }
    if (mPage < mPages.size() && mPages[mPage].mType != PageInfo::TYPE_MANUAL_ATTACK) {
        mPages[mPage].mLayout->MeltTask();
        mTimer = 0.0f;
        mState = STATE_OPEN;
    } else {
        mState = STATE_END;
        for (unsigned int i = 0; i < mPages.size(); i++) {
            PageInfo& page = mPages[i];
            if (page.mUsed != 0) {
                page.mLayout->FreezeTask();
            }
        }
    }
}

// 0x805BD3B0
TutorialTask::~TutorialTask() {}

// 0x805BD450
TutorialPopup::~TutorialPopup() {}
