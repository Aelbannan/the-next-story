#include "Event/Dialog.h"

#include "CharaTask.h"
#include "Config.h"
#include "Event/Action.h"
#include "Event/ActionMisc.h"
#include "Event/Actor.h"
#include "Event/DialogHead.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "GameCamera.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "MemoryTag.h"
#include "atn/Color.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/TextAnimation.h"
#include "db/MapTable.h"
#include "tns/widescreen.hpp"

namespace Event {

static const char* const sNextTextSe = "SE_UICOM_027";

static const Dialog::PlaceInfo sPlaceInfos[4] = {
    { 0.07f, 0.645f, 1 },
    { 0.9f, 0.645f, 2 },
    { 0.6f, 0.4f, 1 },
    { 0.3f, 0.2f, 1 },
};

inline unsigned int Dialog::MakeKey(const Actor* actor, int mood) {
    union {
        unsigned int key;
        struct {
            unsigned short charaNo;
            unsigned char kind;
            unsigned char mood;
        } parts;
    } u;
    u.key = 0;
    const CharaTask* chara = actor->GetChara();
    if (chara != 0) {
        u.parts.kind = chara->GetIdNameType();
        u.parts.charaNo = chara->GetIdNameNumber() / 10000;
        u.parts.mood = mood;
    }
    return u.key;
}

inline Dialog::Head* Dialog::FindHead(const Actor* actor, int mood) {
    int i;
    unsigned int key = MakeKey(actor, mood);
    for (i = 0; i < 16; i++) {
        if (key == mHeads[i].mKey) {
            return &mHeads[i];
        }
    }
    GetModelName(actor, mood);  // the game does not use the name (0x80228BB0)
    return 0;
}

// 0x802280B4
inline void Dialog::SetPlaces() {
    float width = atn::GraphicsDevice::instance_->GetWidth();
    float height = atn::GraphicsDevice::instance_->GetHeight();
    for (int i = 0; i < 4; i++) {
        mPlaces[i].mPos.Set(width * sPlaceInfos[i].mX, height * sPlaceInfos[i].mY);
    }
}

Dialog::Dialog(atn::Task* parent)
    : atn::Task(parent), mTextState(TEXT_STATE_NONE), mTextWait(-1), mSavedFlag(0), mLastPlace(-1), mFilterFrame(-1),
      mIsTextComplete(0), mIsStarted(0) {
    for (int i = 0; i < 4; i++) {
        mPlaces[i].mRate = &sPlaceInfos[i];
        mPlaces[i].mHead = 0;
    }
    for (int i = 0; i < 16; i++) {
        mHeads[i].mTask = 0;
    }
    SetPlaces();
    mIsTextComplete = 0;
    mHeadNum = 0;

    Sequence* sequence = (Sequence*)mParent;
    for (int i = 0; i < sequence->GetCutNum(); i++) {
        Cut* cut = sequence->GetCut(i);
        for (int j = 0; j < cut->GetSectionCount(); j++) {
            Section* section = cut->GetSection(j);
            if (section->GetType() != ActionType::CATEGORY_DIALOG) {
                continue;
            }
            for (int k = 0; k < section->GetChannelCount(); k++) {
                Channel* channel = section->GetChannel(k);
                if (channel->mType != ActionType::TYPE_DIALOG_SPEAKER) {
                    continue;
                }
                for (int l = 0; l < channel->GetActionCount(); l++) {
                    Action* action = channel->GetAction(l);
                    const Actor* actor = sequence->GetActors().Find(action->GetParamInt(0));
                    if (actor == 0) {
                        continue;
                    }
                    int mood = action->GetParamInt(1);
                    int moodId = action->GetParamInt(3);
                    Head* head = FindHead(actor, mood);
                    if (head == 0) {
                        if (mHeadNum >= 16) {
                            break;
                        }
                        mHeads[mHeadNum].mKey = MakeKey(actor, mood);
                        std::string name = GetModelName(actor, mood);
                        if (atn::FileExist(name.c_str())) {
                            mHeads[mHeadNum].mTask = DialogHead::SetTask(this, actor->GetChara());
                            mHeads[mHeadNum].mTask->SetTaskPause(1);
                        }
                        head = &mHeads[mHeadNum++];
                    }
                    if (head->mTask != 0) {
                        head->mTask->LoadFace(mood, moodId);
                    }
                }
            }
        }
    }

    mButton = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_c_event_button.d2a", 0);
    mButton->SetTaskPause(1);
    mFilter.LoadRequest("/data/texture/ui_c_event_under_filter.texture");
    mFilter.SetWrap(0, 0);
    mLipSyncParams.Create(8, MEMORY_TAG_4);
    for (unsigned int i = 0; i < mLipSyncParams.size(); i++) {
        mLipSyncParams[i].mVowel = 5;
        mLipSyncParams[i].mWeight = 1.0f;
    }
    mLipSync.mParams = mLipSyncParams;
}

// 0x802288D0
Dialog* Dialog::SetTask(atn::Task* parent) {
    return new (MEMORY_TAG_1, "", "", 0) Dialog(parent);
}

// 0x80228928
std::string Dialog::GetModelName(const Actor* actor, int mood) {
    const CharaTask* chara = actor->GetChara();
    if (chara == 0) {
        return std::string("");
    }
    if (chara->GetModel()->GetChunk() == 0) {
        return std::string("");
    }
    std::string name(chara->GetModel()->GetName());
    return name;
}

// 0x80228AF4
void Dialog::ShowSpeaker(int place, const Actor* actor, int mood, int moodId, int length, int sceneNo) {
    SetSpeaker(place, actor, mood, moodId, length, sceneNo);
}

// 0x80228AF8
void Dialog::SetSpeaker(int place, const Actor* actor, int mood, int moodId, int length, int sceneNo) {
    Head* head = FindHead(actor, mood);
    if (head == 0) {
        return;
    }
    if (mPlaces[place].mHead != 0) {
        mPlaces[place].mHead->FreezeTask();
    }
    DialogHead* task = head->mTask;
    if (task == 0) {
        return;
    }
    mPlaces[place].mHead = task;
    task->SetFace(mood, moodId, place == 1);
    int scene = 0;
    if (GameTask::instance_ != 0 &&
        ((GameTask::instance_->GetOption().mMapId == db::DUNGEON_CASTLE_2 &&
          GameTask::instance_->GetOption().mMapSubId == 6) ||
         (GameTask::instance_->GetOption().mMapId == db::DUNGEON_CASTLE_ESCAPE &&
          GameTask::instance_->GetOption().mMapSubId == 6))) {
        scene = 1;
    }
    task->SetScene(scene, place == 1);
    task->MeltTask();
    task->SetTaskPause(0);
}

// 0x80228CA0
void Dialog::AddText(int section, const wchar_t* text, int anim, int size, int style, int color, int append,
                     float length, float speed, int line) {
    float fontSize;
    if (size == ActionDialogText::SIZE_SMALL) {
        fontSize = 16.0f;
    } else if (size == ActionDialogText::SIZE_NORMAL) {
        fontSize = 20.0f;
    } else {
        fontSize = 28.0f;
    }

    if (append == ActionDialogText::APPEND_LINE_BREAK) {
        mPlaces[section].mPos.x = atn::GraphicsDevice::instance_->mWidth * mPlaces[section].mRate->mX;
        mPlaces[section].mPos.y += 26.0f;
        if (line == 0) {
            mPlaces[section].mPos.y += 2.0f;
        }
        if (line == 1) {
            mPlaces[section].mPos.y += -2.0f;
        }
        if (line == 2) {
            mPlaces[section].mPos.y += -3.0f;
        }
    } else if (append == ActionDialogText::APPEND_NEXT_WITH_SPACE) {
        mPlaces[section].mPos.x += atn::Font::instance_->GetFontSizeUnicode(fontSize, L"\x3000", true, 1, 0.0f);
    }

    if (mLastPlace != section) {
        atn::TextAnimation::instance_->FadeOut(0);
    }
    mLastPlace = section;

    atn::TextAnimation::Text animText;
    animText.mId = section;
    animText.mTimerMax = length;
    animText.mText = text;
    animText.mPosition = mPlaces[section].mPos;
    animText.mEffect = anim;
    animText.mAlign = mPlaces[section].mRate->mAlign;
    switch (animText.mAlign) {
    case atn::TextAnimation::ALIGN_LEFT:
        animText.mEffect = 1;
        break;
    case atn::TextAnimation::ALIGN_RIGHT:
        animText.mEffect = 2;
        break;
    }
    animText.mFlags = atn::TextAnimation::FLAG_OUTLINE;
    animText.mColor = atn::Color((unsigned int)color);
    animText.mSize = fontSize;
    animText.mSpeed = speed;
    animText.mWait = line;
    atn::TextAnimation::instance_->AddText(animText);

    mPlaces[section].mPos.x += atn::Font::instance_->GetFontSizeUnicode(fontSize, text, true, 1, 0.0f);
}

// 0x80228FD8
void Dialog::Start() {
    Sequence* sequence = (Sequence*)mParent;
    for (int i = 0; i < sequence->GetActors().GetCount(); i++) {
        Actor* actor = &sequence->GetActors()[i];
        if (actor->IsChara()) {
            if (actor->GetChara()->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
                actor->GetChara()->ResetControl(0, 0, 0);
            }
            if (actor->GetChara()->GetCrouch()) {
                actor->GetChara()->SetCrouch(0);
            }
            if (actor->GetChara()->HasCannonball()) {
                actor->GetChara()->ReleaseCannonball();
            }
            actor->SetStandardMotion(CharaTask::BASE_MOTION_WAIT, 1, 20, 1.0f, 0.0f);
        }
    }
    if (GameTask::instance_ != 0) {
        mSavedFlag = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED, 1, 0);
        GameCamera& camera = GameTask::instance_->GetCamera();
        if (camera.GetMode() != GameCamera::MODE_DEFAULT) {
            camera.SetMode(GameCamera::MODE_DEFAULT);
        }
    }
    atn::TextAnimation::instance_->FadeOut(0);
    atn::PostFxManager::instance_->mLayer = atn::RenderManager::LAYER_POST_FX_OVER_2D;
    mFilterFrame = 0;
    mDof = atn::RenderConfig::instance_->GetDof();
    mIsTextComplete = 0;
    mIsStarted = 1;
}

// 0x802291BC
bool Dialog::WaitForButton() {
    atn::TextAnimation* textAnim = atn::TextAnimation::instance_;
    if (textAnim->GetFade() == 0) {
        return false;
    }
    if (mButton->IsFreezeTask() && textAnim->GetFade() <= -1) {
        mButton->SetTimerStep(1.0f);
        mButton->SetTaskPause(0);
        mButton->MeltTask();
    }
    return true;
}

// 0x80229240
void Dialog::End() {
    atn::PostFxManager::instance_->mLayer = atn::RenderManager::LAYER_POST_FX;
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED, mSavedFlag, 0);
    }
    mFilterFrame = -1;
    Clear(1);
    mIsStarted = 0;
}

// 0x802292AC
void Dialog::Clear(int hideHeads) {
    if (hideHeads != 0) {
        for (int i = 0; i < 4; i++) {
            DialogHead* head = mPlaces[i].mHead;
            if (head != 0) {
                head->FreezeTask();
                head->SetTaskPause(1);
            }
        }
    }
    SetPlaces();
    mIsTextComplete = 0;
    mButton->SetTimerStep(-1.0f);
    mButton->MeltTask();
    mButton->SetTaskPause(0);
    atn::TextAnimation::instance_->FadeOut(10);
    Manager::s_Instance->mDialogCutSkipped = 0;
    mTextState = TEXT_STATE_NONE;
}

// 0x80229414
void Dialog::UpdateInput() {
    if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) || Manager::s_Instance->mForceInput != 0) {
        if (mTextState == TEXT_STATE_APPEARS && atn::TextAnimation::instance_->GetFade() <= -1) {
            if (atn::TextAnimation::instance_->IsShownAll()) {
                Manager::s_Instance->SkipDialogCut();
                atn::TextAnimation::instance_->ShowAll();
                mTextState = TEXT_STATE_WAITS;
            } else {
                Manager::s_Instance->SkipDialogCut();
                atn::TextAnimation::instance_->ShowAll();
                mTextState = TEXT_STATE_COMPLETE;
                mTextWait = 2;
                mIsTextComplete = 1;
            }
        }
        if (mTextState == TEXT_STATE_WAITS) {
            atn::SE::Play(sNextTextSe, 1.0f, 0, -1);
            Clear(0);
            for (int i = 0; i < 4; i++) {
                if (mPlaces[i].mHead != 0) {
                    mPlaces[i].mHead->SetLipSync(&mLipSync);
                }
            }
            if (GameVoice::instance_ != 0) {
                GameVoice::instance_->StopAll(15, 1);
            }
        }
    }
    if (mTextState == TEXT_STATE_APPEARS && atn::TextAnimation::instance_->GetFade() <= -1 &&
        atn::TextAnimation::instance_->IsShownAll()) {
        Manager::s_Instance->SkipDialogCut();
        atn::TextAnimation::instance_->ShowAll();
        mTextState = TEXT_STATE_COMPLETE;
        mTextWait = 2;
        mIsTextComplete = 1;
    }
    if (mTextState == TEXT_STATE_NONE && Manager::GetInstance()->GetCurrentSequence() != 0 &&
        Manager::GetInstance()->GetCurrentSequence()->GetState() == Event::Sequence::STATE_PLAYING) {
        mTextState = TEXT_STATE_APPEARS;
    }
    if (mTextState == TEXT_STATE_COMPLETE) {
        if (mTextWait == 0) {
            mTextState = TEXT_STATE_WAITS;
        }
        if (mTextWait > 0) {
            mTextWait--;
        }
    }
}

// 0x8022960C
CharaTask* Dialog::GetSpeaker(const Actor* actor) {
    if (actor == 0 || actor->GetChara() == 0) {
        return 0;
    }
    for (int i = 0; i < mHeadNum; i++) {
        if (mHeads[i].mTask != 0 && !mHeads[i].mTask->IsFreezeTask() &&
            mHeads[i].mTask->GetChara() == actor->GetChara()) {
            return mHeads[i].mTask;
        }
    }
    return 0;
}

// 0x802296BC
bool Dialog::Query() {
    for (int i = 0; i < mHeadNum; i++) {
        if (mHeads[i].mTask != 0) {
            if (mHeads[i].mTask->IsQueriedTask()) {
                mHeads[i].mTask->SetTaskPause(0);
                mHeads[i].mTask->FreezeTask();
            } else {
                return false;
            }
        }
    }
    if (!mButton->IsQueriedTask()) {
        return false;
    }
    if (mFilter.IsLoading() != 0) {
        return false;
    }
    mButton->FreezeTask();
    mButton->SetLoop(0);
    return true;
}

// 0x802297AC
void Dialog::Update() {
    if (!mButton->IsFreezeTask() && mButton->GetTimerStep() < 0.0f && mButton->GetTimer() <= 1.0f) {
        mButton->FreezeTask();
    }
    if (Config::Order() != 0) {
        atn::Vector4 uv = Config::Order()->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE);
        mButton->SetVariableUv("btnUv", uv);
        mButton->SetVariableUv("btnUvMask", uv);
    }
    UpdateInput();
    atn::TextAnimation::instance_->Update();
    if (Config::Order() != 0) {
        Config::Order()->GetKeyInput().Update(0);
    }
    if (mFilterFrame >= 0) {
        mFilterFrame++;
        if (mFilterFrame <= 30) {
            float rate = MIN(1.0f, mFilterFrame / 30.0f);
            atn::RenderConfig::Dof dof = mDof;
            dof.mEnabled = 1;
            dof.mStart = atn::Lerp(mDof.mStart, 1.0f, rate);
            dof.mEnd = atn::Lerp(mDof.mEnd, 500.0f, rate);
            dof.mNearStart = atn::Lerp(mDof.mNearStart, 30.0f, rate);
            dof.mNearEnd = atn::Lerp(mDof.mNearEnd, 10.0f, rate);
            dof.mBlurWidth = atn::Lerp(mDof.mBlurWidth, 0.8f, rate);
            // BUG: starts from mBlurWidth instead of mBlurHeight.
            dof.mBlurHeight = atn::Lerp(mDof.mBlurWidth, 0.8f, rate);
            atn::RenderConfig::instance_->SetDof(dof);

            atn::RenderConfig::ColorMatrix colorMatrix = atn::RenderConfig::Order()->GetColorMatrix();
            colorMatrix.mEnabled = 1;
            colorMatrix.mMonoEnable = 1;
            colorMatrix.mMonoRate = atn::Lerp(0.0f, 0.3f, rate);
            atn::RenderConfig::instance_->SetColorMatrix(colorMatrix);
        }
    }
}

// 0x80229AC0
void Dialog::Draw() {
    if (mFilterFrame >= 0) {
        float width = atn::GraphicsDevice::instance_->GetWidth();
        float height = atn::GraphicsDevice::instance_->GetHeight();
        float rate = MIN(1.0f, mFilterFrame / 30.0f);
        atn::Color color(0.0f, 0.0f, 0.0f, 0.75f * rate);
        float x = 0.0f, y = height - 256.0f, w = width, h = 256.0f;
        tns::widescreen::extendRect(x, y, w, h, width, height);
        atn::DrawHelper::instance_->DrawD2UVWholeMask(x, y, 100.0f, w, h, 0.0f, 0.0f, 1.0f, 1.0f, color.ToArgb(), 0,
                                                      &mFilter);
    }
}

// 0x80229D20
Dialog::~Dialog() {}

// 0x80229DEC
void Dialog::Execute() {}

}  // namespace Event
