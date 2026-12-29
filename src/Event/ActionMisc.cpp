#include "Event/ActionMisc.h"

#include <algorithm>
#include <float.h>

#include "ColliAttrManager.h"
#include "Config.h"
#include "EnvSeManager.h"
#include "GameBgm.h"
#include "GameMessageWindow.h"
#include "GameSoundControl.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "MapManager.h"
#include "MapTask.h"
#include "NewStaffRoll.h"
#include "SongManager.h"
#include "atn/MathConstant.h"
#include "SoundStreamLimit.h"
#include "Event/Dialog.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "atn/ColliBase.h"
#include "atn/AudioDevice.h"
#include "atn/Crc.h"
#include "atn/EffectManager.h"
#include "atn/ColliUtil.h"
#include "atn/Model.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundCore.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "atn/TextAnimation.h"
#include "db/EventTable.h"

#include <cwchar>

#include <boost/bind.hpp>

namespace Event {

// Number that sets the effects of an action apart from others of the same sequence, which is the key of the group. The
// Wii has the address of the action here. EffectManager keeps an int, so this is the lower half of the address: actions
// cannot have the same one unless they are 4 GB apart, and it is never -1. Must not be turned back into a pointer.
static inline int GetEffectGroup(const Action* action) {
    return (int)(uint32_t)(uintptr_t)action;
}

int ActionEffectPlay::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Sequence* sequence = action->GetSequence();
        int effectId = action->GetParamInt(0);
        int actorId = action->GetParamInt(1);
        unsigned int nodeId = action->GetParamInt(2);
        atn::Vector3 offset;
        offset.x = action->GetParamFloat(3);
        offset.y = action->GetParamFloat(4);
        offset.z = action->GetParamFloat(5);
        float scale = action->GetParamFloat(6);
        int fixRot = action->GetParamInt(7);
        atn::Vector3 angle;
        angle.x = 0.017453292f * action->GetParamFloat(8);
        angle.y = 0.017453292f * action->GetParamFloat(9);
        angle.z = 0.017453292f * action->GetParamFloat(10);
        if (action->GetParamInt(12) != 0) {
            int continueType = action->GetParamInt(13);
            int slot = action->GetParamInt(14);
            if (continueType != CONTINUE_PLAY) {
                break;
            }
            sequence->SetContinueEffect(slot, effectId, GetEffectGroup(action));
        }
        EffectData* effect = sequence->mEffects.Find(effectId);
        Actor* actor = sequence->GetActors().Find(actorId);
        if (actor->GetState() == Actor::STATE_WORLD) {
            offset = sequence->ToWorldPosition(offset);
        }
        atn::Vector3 position = actor->GetPosition() + offset;
        atn::Vector3 rotation = atn::constant::VEC3_ZERO;
        rotation += angle;
        atn::ModelBase* model = actor->GetModel();
        const atn::Matrix3x4* matrix = actor->GetNodeMatrix(nodeId);
        atn::crc32("[weapon]");  // the game does not use the result
        atn::EffectManager::instance_->mDirector.mKind = atn::eff::NB_EMIT::KIND_EVENT;
        if (effect->GetType() == EffectData::TYPE_EFF) {
            const atn::EffFile* eff = effect->GetEff();
            atn::eff::nbEffGroup(sequence, GetEffectGroup(action));
            if (matrix != 0) {
                atn::EffectManager::instance_->PlayEx(eff, -1, 5, matrix, &offset, &rotation, scale, 0, fixRot != 0, -1,
                                                      1);
            } else {
                atn::EffectManager::instance_->PlayEx(eff, -1, 0, 0, &position, &rotation, scale, 0, 0, -1, 1);
            }
        } else {
            const atn::EfpFile* efp = effect->GetEfp();
            atn::eff::nbEffGroup(sequence, GetEffectGroup(action));
            atn::EffectManager::instance_->PlayEfp(*efp, model, offset, rotation, scale);
        }
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        Sequence* sequence = action->GetSequence();
        int group = GetEffectGroup(action);
        int isContinued = action->GetParamInt(12);
        int continueType = action->GetParamInt(13);
        if (isContinued != 0) {
            int slot = action->GetParamInt(14);
            if (continueType == CONTINUE_PLAY) {
                break;
            }
            group = sequence->GetContinueEffect(slot, action->GetParamInt(0));
            if (group == -1) {
                break;
            }
        }
        if ((action->GetLength() > 0 && isContinued == 0) || (isContinued != 0 && continueType == CONTINUE_STOP)) {
            int stop = action->GetParamInt(11);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_EVENT);
            atn::EffectManager::instance_->GroupClear(sequence, group, stop == 0);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        break;
    }
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(action->GetParamInt(1));
        if (actor->GetState() == Actor::STATE_WORLD) {
            action->ParamToWorld(3);
        }
        break;
    }
    }
    return 0;
}

int ActionAnimationPlay::Update(Action* action) {
    action->GetSection();
    Sequence* sequence = action->GetSequence();
    int id = action->GetParamInt(0);
    AnimationData* data = sequence->mAnimations.Find(id);
    if (data->GetType() == AnimationData::TYPE_D2A) {
        atn::D2A_Task* object = data->GetObject();
        if (atn::Pad::instance_ != 0) {
            int classic = atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0);
            const char* name = "contorolClassic";
            atn::d2a::VarManager* vars = &object->mData.mVars;
            float value = classic != 0 ? 1.0f : 0.0f;
            vars->SetVariableFloatCrc(atn::crc32(name), value);
        }
    }
    return 0;
}

int ActionAnimationPlay::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        action->GetSection();
        Sequence* sequence = action->GetSequence();
        int id = action->GetParamInt(0);
        float speed = action->GetParamFloat(1);
        int loop = action->GetParamInt(2);
        AnimationData* data = sequence->mAnimations.Find(id);
        if (data->GetType() == AnimationData::TYPE_D2A) {
            atn::D2A_Task* object = data->GetObject();
            if (object->IsFreezeTask()) {
                object->MeltTask();
            }
            if (speed >= 0.0f) {
                object->SetTimer(0.0f);
            } else {
                object->SetTimer(object->GetLastFrame());
            }
            object->SetTimerStep(speed);
            object->SetLoop(loop);
        }
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        action->GetSection();
        Sequence* sequence = action->GetSequence();
        AnimationData* data = sequence->mAnimations.Find(action->GetParamInt(0));
        if (data->GetType() == AnimationData::TYPE_D2A) {
            atn::D2A_Task* object = data->GetObject();
            if (!object->IsFreezeTask()) {
                object->FreezeTask();
            }
        }
        break;
    }
    }
    return 0;
}

// The pointer to the first parameter is inferred from the registers. The lead comes from the public decompilation of
// the European version (TheSoraHD/TheLastStoryDecomp, CC0), which has a reference to the value instead.
int ActionCheck::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START:
        action->mWork.mInt = 0;
        break;
    case MODE_SKIP: {
        Sequence* sequence = action->GetSequence();
        if (action->GetParam(0)->mValue.mInt == TYPE_JUMP) {
            sequence->Jump(action->GetParam(1)->mValue.mInt);
            return 1;
        }
    }
    case MODE_END:
    case MODE_STOP: {
        Param* param = action->GetParam(0);
        if (param->mValue.mInt == TYPE_KEY_PRESS || param->mValue.mInt == TYPE_PAD_MOTION) {
            // Bit 1 is CheckState::mDone. The test by hand is inferred: the registers exclude a copy of the struct
            // here, the word is a plain int.
            int work = action->GetWork();
            if (action->GetParam(6)->mValue.mInt != 0 && ((work >> 1) & 1) == 0) {
                int label = action->GetParam(5)->mValue.mInt;
                Sequence* sequence = action->GetSequence();
                sequence->Jump(label);
                return 1;
            }
        }
        if (param->mValue.mInt == TYPE_TARGET) {
            Manager::s_Instance->EndFlash();
            Manager::s_Instance->mSeekEndFrames = 1;
        }
        break;
    }
    case MODE_IMPORT:
        if (action->GetParam(0)->mValue.mInt == TYPE_TARGET) {
            Sequence* sequence = action->GetSequence();
            Actor* actor = sequence->GetActors().Find(action->GetParam(2)->mValue.mInt);
            if (actor->GetState() == Actor::STATE_WORLD) {
                action->ParamToWorld(4);
            }
        }
        break;
    }
    return 0;
}

int ActionCheck::Update(Action* action) {
    static atn::Pad::AnalogStick sSticks[2] = {atn::Pad::ANALOG_STICK_LEFT_X, atn::Pad::ANALOG_STICK_LEFT_Y};
    static atn::Pad::AnalogStick sTurnSticks[6] = {atn::Pad::ANALOG_STICK_ACC_X, atn::Pad::ANALOG_STICK_ACC_Y,
                                                         atn::Pad::ANALOG_STICK_ACC_Z,
                                                         atn::Pad::ANALOG_STICK_NUNCHUK_ACC_X,
                                                         atn::Pad::ANALOG_STICK_NUNCHUK_ACC_Y,
                                                         atn::Pad::ANALOG_STICK_NUNCHUK_ACC_Z};
    action->GetSection();
    Sequence* sequence = action->GetSequence();
    int type = action->GetParamInt(0);
    switch (type) {
    case TYPE_JUMP:
        sequence->Jump(action->GetParamInt(1));
        return 1;
    case TYPE_TARGET: {
        // The player has to look at a sphere.
        sequence->mFlag.mIsCameraFree = 0;
        atn::Sphere sphere;
        sphere.mCenter = action->GetNodePosition(2);
        sphere.mRadius = action->GetParamFloat(7);
        atn::Vector3 center = atn::RenderManager::instance_->GetScreenPosition(sphere.mCenter);
        atn::Vector3 top =
            atn::RenderManager::instance_->GetScreenPosition(sphere.mCenter + atn::Vector3(0.0f, sphere.mRadius, 0.0f));
        atn::Vector3 bottom = atn::RenderManager::instance_->GetScreenPosition(
            sphere.mCenter + atn::Vector3(0.0f, -sphere.mRadius, 0.0f));
        atn::Vector3 toTop = center - top;
        toTop.z = 0.0f;
        float size = toTop.GetLength();
        atn::Vector3 toBottom = center - bottom;
        // BUG: this should be toBottom.
        toTop.z = 0.0f;
        if (size > toBottom.GetLength()) {
            size = toBottom.GetLength();
        }
        float radius = 50.0f * sphere.mRadius / size;
        sphere.mRadius = atn::Lerp(sphere.mRadius, radius, 0.8f);
        Manager::s_Instance->mIsTargetSeen = 0;
        Manager::s_Instance->ShowSeek(1);
        Manager::s_Instance->mTargetSphere = sphere;
        atn::RenderManager::instance_->mUseCameraPosition = 1;
        atn::Segment segment;
        segment.mStart = Manager::s_Instance->GetActiveCamera()->GetPosition();
        segment.mEnd = Manager::s_Instance->GetActiveCamera()->GetTarget();
        segment.mEnd -= segment.mStart;
        segment.mEnd.Normalize();
        segment.mEnd *= 800.0f;
        segment.mEnd += segment.mStart;
        if (!atn::IsOverlap(segment, sphere) && Manager::s_Instance->mForceInput == 0) {
            break;
        }
        Manager::s_Instance->mIsTargetSeen = 1;
        bool isStill = true;
        for (unsigned int i = 0; i < 2; i++) {
            if (fabsf(atn::Pad::instance_->Analog(atn::Pad::PORT_0, sSticks[i], 0)) < 0.3f) {
                continue;
            }
            isStill = false;
            break;
        }
        unsigned int frames = action->GetWork();
        if (isStill) {
            frames++;
            if (frames > 3) {
                sequence->Jump(action->GetParamInt(1));
                Manager::s_Instance->EndFlash();
                Manager::s_Instance->ShowSeek(0);
                Manager::s_Instance->SetTargetPosition(sphere.mCenter);
                Manager::s_Instance->mAcceptAnime.mTargetRadius = sphere.mRadius;
                Manager::s_Instance->mPlayAcceptAnime = 1;
                return 1;
            }
        } else {
            frames = 0;
        }
        action->mWork.mInt = frames;
        break;
    }
    case TYPE_KEY_PRESS: {
        // The player has to press or hold a button.
        sequence->mFlag.mIsCameraFree = 0;
        atn::Pad::Key key = (atn::Pad::Key)action->GetParamInt(1);
        int keyAction = action->GetParamInt(2);
        int count = action->GetParamInt(3);
        unsigned int timer = action->GetParamInt(4);
        if (count == 0) {
            count = 1;
        }
        Action::CheckState state = action->mWork.mCheck;
        if (keyAction == ACTION_PRESS_COUNT) {
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, key) != 0 || Manager::s_Instance->mForceInput != 0) {
                state.mCount++;
            }
        } else if (keyAction == ACTION_PRESS_TIMER) {
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, key) != 0 || Manager::s_Instance->mForceInput != 0) {
                state.mCount++;
            } else {
                state.mFrame++;
            }
            if (state.mFrame >= timer) {
                state.mCount = state.mFrame = 0;
            }
        } else if (keyAction == ACTION_RELEASE_COUNT) {
            if (atn::Pad::instance_->Release(atn::Pad::PORT_0, key) != 0 || Manager::s_Instance->mForceInput != 0) {
                state.mCount++;
            }
        } else if (keyAction == ACTION_RELEASE_TIMER) {
            if (atn::Pad::instance_->Release(atn::Pad::PORT_0, key) != 0 || Manager::s_Instance->mForceInput != 0) {
                state.mCount++;
            } else {
                state.mFrame++;
            }
            if (state.mFrame >= timer) {
                state.mCount = state.mFrame = 0;
            }
        } else if (keyAction == ACTION_HOLD_COUNT) {
            if (atn::Pad::instance_->On(atn::Pad::PORT_0, key) != 0 || Manager::s_Instance->mForceInput != 0) {
                state.mFrame++;
            } else {
                state.mFrame = 0;
            }
            if (state.mFrame >= timer) {
                state.mCount++;
            }
        }
        if (state.mCount >= count) {
            if (sequence->GetId() != db::EVENT_STAFF_ROLL ||
                (Manager::s_Instance->mStaffRoll != 0 && Manager::s_Instance->mStaffRoll->IsEndReached())) {
                state.mDone = 1;
            }
        }
        action->mWork.mCheck = state;
        int failure = action->GetParamInt(6);
        if (state.mDone == 1 && failure == 0) {
            sequence->Jump(action->GetParamInt(5));
            return 1;
        }
        break;
    }
    case TYPE_PAD_MOTION: {
        // The player has to move a stick to and fro.
        sequence->mFlag.mIsCameraFree = 0;
        unsigned int source = action->GetParamInt(1);
        unsigned int operation = action->GetParamInt(2);
        unsigned int count = action->GetParamInt(3);
        unsigned int timer = action->GetParamInt(4);
        if (count == 0) {
            count = 1;
        }
        Action::CheckState state = action->mWork.mCheck;
        if (operation == OPERATOR_SIGN_CHANGE) {
            bool isTurned = false;
            float value = atn::Pad::instance_->Analog(atn::Pad::PORT_0, sTurnSticks[source], 0);
            if (fabsf(value) > 0.1f) {
                int side = value < 0.0f ? 0 : 1;
                int lastSide = state.mSide;
                if (side != lastSide) {
                    isTurned = true;
                    state.mSide = side == 1;
                }
            }
            if (isTurned || Manager::s_Instance->mForceInput != 0) {
                state.mCount++;
            } else {
                state.mFrame++;
            }
            if (state.mFrame >= timer) {
                state.mCount = state.mFrame = 0;
            }
        }
        if (state.mCount >= count) {
            state.mDone = 1;
        }
        action->mWork.mCheck = state;
        int failure = action->GetParamInt(6);
        if (state.mDone == 1 && failure == 0) {
            sequence->Jump(action->GetParamInt(5));
            return 1;
        }
        break;
    }
    }
    return 0;
}

int ActionNotify::Notify(Action* action, int mode) {
    if (mode == MODE_SKIP || mode == MODE_START) {
        if (GameTask::instance_ == 0) {
            return 2;
        }
        int index = action->GetSequence()->mNotifyFlag;
        if (index == -1) {
            return 2;
        }
        int value = GameTask::instance_->GetLocalFlag(index);
        int operation = action->GetParamInt(0);
        int operand = action->GetParamInt(1);
        if (operation == OPERATOR_SET) {
            value = operand;
        } else if (operation == OPERATOR_ADD) {
            value += operand;
        } else if (operation == OPERATOR_SUBTRACT) {
            value -= operand;
        } else if (operation == OPERATOR_MULTIPLY) {
            value *= operand;
        } else if (operation == OPERATOR_DIVIDE) {
            value /= operand;
        }
        GameTask::instance_->SetLocalFlag(index, value);
    }
    return 0;
}

int ActionMessageChoice::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START:
        if (Manager::s_Instance->mDraw2DMode <= 0) {
            action->GetSection();
            Sequence* sequence = action->GetSequence();
            const GameMessage* text = sequence->mMessages.GetMessage(action->GetParamInt(0));
            sequence->mMessageWindow->OpenChoice(text);
        }
        break;
    case MODE_END:
    case MODE_STOP: {
        action->GetSection();
        Sequence* sequence = action->GetSequence();
        sequence->Jump(action->GetParamInt(4));
        sequence->mMessageWindow->CloseChoice();
        break;
    }
    }
    return 0;
}

int ActionMessageChoice::Update(Action* action) {
    action->GetSection();
    GameMessageWindow* window;
    Sequence* sequence = action->GetSequence();
    window = sequence->mMessageWindow;
    if (window->GetChoice()->IsAnswered()) {
        int labels[3];
        labels[0] = action->GetParamInt(1);
        labels[1] = action->GetParamInt(2);
        labels[2] = action->GetParamInt(3);
        int answer = window->GetChoice()->GetAnswer();
        if (answer >= 0 && answer < 3) {
            sequence->Jump(labels[answer]);
        }
        window->CloseChoice();
    }
    return 0;
}

int ActionMessageWindow::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START:
        if (Manager::s_Instance->mDraw2DMode <= 0) {
            action->GetSection();
            Sequence* sequence = action->GetSequence();
            const GameMessage* text = sequence->mMessages.GetMessage(action->GetParamInt(0));
            GameMessageWindow* window = sequence->mMessageWindow;
            if (window->IsOpen()) {
                window->OpenNext(*text, 0);
            } else {
                window->Open(*text, 0);
            }
        }
        break;
    case MODE_END:
    case MODE_STOP: {
        action->GetSection();
        GameMessageWindow* window = action->GetSequence()->mMessageWindow;
        if (action->GetParamInt(1) == 0 && window->IsOpen()) {
            window->Close(0);
        }
        break;
    }
    }
    return 0;
}

int ActionMessagePrint::Update(Action* action) {
    return 0;
}

int ActionMessagePrint::Notify(Action* action, int mode) {
    if (mode == MODE_START && Manager::s_Instance->mDraw2DMode <= 0) {
        action->GetSection();
        Sequence* sequence = action->GetSequence();
        int index = action->GetParamInt(0);
        int id = action->GetParamInt(1);
        int layout = action->GetParamInt(4);
        int align = action->GetParamInt(5);
        int color = action->GetParamInt(6);
        int isContinued = action->GetParamInt(7);
        float x = 0.5f;
        float y = 0.5f;
        if (layout >= 0 && layout <= 2) {
            x = gMessagePositions[layout].x;
            y = gMessagePositions[layout].y;
        }
        const GameMessage* text = sequence->mMessages.GetMessage(id);
        if (layout == LAYOUT_BOTTOM_CENTER && align == ALIGN_CENTER && sequence->mType == Sequence::TYPE_IN_GAME &&
            GameUI::instance_ != 0 &&
            GameUI::instance_->GetTextMessageWindow() != 0) {
            GameUI::instance_->OpenMessage(text, action->GetLength(), 0.0f);
        } else {
            int flags = Sequence::Text::FLAG_OUTLINE;
            if (isContinued != 0) {
                flags |= Sequence::Text::FLAG_STAY;
            }
            float start = action->GetStartFrame();
            float length = action->GetLength();
            sequence->SetText(index, text, layout, align, color, flags, start, length, x, y);
        }
    }
    return 0;
}

// A sound that fades out at the end of the action.
static inline bool HasFadeOut(Action* action) {
    int forget = action->GetParam(10)->GetFlag();
    return forget == 0 && action->mWork.mSound != 0;
}

int ActionSoundPlay::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Action::Work work;
        work.mSound = 0;
        if (Manager::s_Instance->IsSkipping() == 0) {
            action->GetSection();
            Sequence* sequence = action->GetSequence();
            StringData* name = sequence->GetStrings().Find(action->GetParamInt(0));
            int is3D = action->GetParamInt(1);
            atn::Vector3 position = action->GetNodePosition(2);
            float volume = action->GetParamFloat(7);
            float reverb = action->GetParamFloat(8);
            float pitch = action->GetParamFloat(9);
            int forget = action->GetParamInt(10);
            int speaker = action->GetParamInt(11);
            if (name != 0) {
                if (name->GetName() == "SONG_PLAY") {
                    if (SongManager::instance_ != 0) {
                        SongManager::instance_->mFadeFrame = action->GetFadeIn();
                        SongManager::instance_->SetState(1);
                        SongManager::instance_->mFadeFrame = 0;
                    }
                    work.mSound = 0;
                } else if (name->GetName() == "SONG_STOP") {
                    if (SongManager::instance_ != 0) {
                        SongManager::instance_->mFadeFrame = action->GetFadeOut();
                        SongManager::instance_->SetState(0);
                        SongManager::instance_->mFadeFrame = 0;
                    }
                    work.mSound = 0;
                } else {
                    atn::AudioDevice* device = atn::AudioDevice::Order();
                    unsigned int number = device != 0 ? device->GetSoundId(name->GetName().c_str()) : 0;
                    if (number != 0 && (number == atn::AudioDevice::Order()->GetSoundId("SE_EV0605_001") ||
                                        number == atn::AudioDevice::Order()->GetSoundId("SE_EV2527_001"))) {
                        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_SYSTEM;
                    } else {
                        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_EVENT;
                    }
                    atn::SoundHandle sound;
                    if (CanPlaySound(name->GetName().c_str(), atn::SoundManager::CATEGORY_EVENT, 0) != 0) {
                        if (is3D != 0) {
                            sound = atn::SE::Play(name->GetName().c_str(), position, volume, 0, -1);
                            sound.SetFxSend(reverb, 0.0f, 0.0f);
                        } else {
                            sound = atn::SE::Play(name->GetName().c_str(), volume, 0, -1);
                        }
                    }
                    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
                    if (action->GetFadeIn() > 0) {
                        sound.FadeIn(action->GetFadeIn());
                    }
                    if (speaker != 0) {
                        sound.SetOutputLine(2);
                    }
                    sound.SetPitch(pitch, 0);
                    if (forget != 0) {
                        work.mSound = 0;
                    } else {
                        work.mSound = sound.GetCore();
                        if (work.mSound != 0) {
                            work.mSound->mRefCount++;
                        } else {
                            work.mSound = 0;
                        }
                    }
                }
            }
        }
        action->mWork = work;
        break;
    }
    case MODE_FADE_OUT:
        if (HasFadeOut(action)) {
            atn::SoundHandle sound;
            sound.Set(action->mWork.mSound);
            sound.GetCore()->mRefCount--;
            sound.Stop(action->GetFadeOut(), 0);
        }
        break;
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(action->GetParamInt(2));
        if (actor->GetState() == Actor::STATE_WORLD) {
            action->ParamToWorld(4);
        }
        break;
    }
    }
    return 0;
}

int ActionSoundPlay::Update(Action* action) {
    if (action->mWork.mSound != 0) {
        atn::SoundHandle sound;
        sound.Set(action->mWork.mSound);
        sound.GetCore()->mRefCount--;
        int frame = action->GetSequence()->mFrame;
        float volume = action->GetParamFloat(7);
        sound.SetVolume(volume * action->GetForce(action->GetRate(frame)), 0);
    }
    return 0;
}

int ActionEnvSound::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Sequence* sequence = action->GetSequence();
        int type = action->GetParamInt(0);
        if (type == TYPE_EVENT_PLAY) {
            if (Manager::s_Instance->IsSkipping() == 0) {
                int slot = action->GetParamInt(1);
                StringData* name = sequence->mStrings.Find(action->GetParamInt(2));
                float volume = action->GetParamFloat(3);
                float reverb = action->GetParamFloat(4);
                float pitch = action->GetParamFloat(5);
                atn::SoundHandle* sound = sequence->GetEnvSound(slot);
                if (name != 0 && sound != 0) {
                    sound->Stop(0, 0);
                    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_EVENT;
                    atn::SoundManager::instance_->mRefuseSilent = 0;
                    *sound = atn::SE::Play(name->GetName().c_str(), volume, 0, -1);
                    atn::SoundManager::instance_->mRefuseSilent = 1;
                    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
                    if (action->GetFadeIn() > 0) {
                        sound->FadeIn(action->GetFadeIn());
                    }
                    sound->SetPitch(pitch, 0);
                }
            }
        } else if (type == TYPE_EVENT_STOP) {
            atn::SoundHandle* sound = sequence->GetEnvSound(action->GetParamInt(1));
            if (sound != 0) {
                sound->Stop(action->GetFadeOut(), 0);
            }
        } else if (type == TYPE_MAP_AMBIENT) {
            int enable = action->GetParamInt(1);
            if (EnvSeManager::instance_ != 0) {
                EnvSeManager::instance_->SetMusicStopFlags(enable, 4, action->GetFadeIn() + action->GetFadeOut());
            }
        } else if (type == TYPE_MAP_3D) {
            int enable = action->GetParamInt(1);
            if (EnvSeManager::instance_ != 0) {
                EnvSeManager::instance_->SetSoundStopFlags(enable, 4, action->GetFadeIn() + action->GetFadeOut());
            }
        } else if (type == TYPE_FOOT_STEP) {
            int enable = action->GetParamInt(1);
            if (ColliAttrManager::instance_ != 0) {
                ColliAttrManager::instance_->mEnableSe = enable;
            }
        }
        break;
    }
    }
    return 0;
}

int ActionMusicPlay::Notify(Action* action, int mode) {
    if (mode == MODE_SKIP || mode == MODE_START) {
        action->GetSection();
        Sequence* sequence = action->GetSequence();
        int number = action->GetParamInt(0);
        float volume = action->GetParamFloat(1);
        int frame = action->GetFadeIn() + action->GetFadeOut();
        if (GameBgm::instance_ != 0) {
            if (Manager::s_Instance->IsSkipping() != 0) {
                if (sequence->GetId() == db::EVENT_MOVIE_4) {
                    frame = frame / 2;
                } else {
                    frame = frame * 2 / 3;
                }
            }
            GameBgm::instance_->ChangeBgm(number, volume, frame, 1, 0);
        }
    }
    return 0;
}

int ActionAudioEffect::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        action->GetSection();
        action->GetSequence();
        int reverb = action->GetParamInt(0);
        if (EnvSeManager::instance_ != 0) {
            EnvSeManager::instance_->ChangeReverb(reverb, 1.0f);
        }
    }
    return 0;
}

int ActionVoicePlay::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        action->GetSection();
        Sequence* sequence = action->GetSequence();
        StringData* name = sequence->mStrings.Find(action->GetParamInt(0));
        if (name == 0 || name->GetName().length() == 0) {
            break;
        }
        atn::AudioDevice* device = atn::AudioDevice::Order();
        if (device != 0 && !device->HasSound(name->GetName().c_str())) {
            break;
        }
        atn::Vector3 position = action->GetNodePosition(2);
        float volume = action->GetParamFloat(7);
        action->GetParamFloat(8);
        float pitch = action->GetParamFloat(9);
        int forget = action->GetParamInt(10);
        int lips = action->GetParamInt(11);
        if (GameVoice::instance_->IsPrepared(name->GetName().c_str()) == 0) {
            Manager::s_Instance->CancelPreloadedVoice();
        }
        if (Config::instance_->mVoiceLimitLevel >= 3) {
            volume = 0.0f;
        }
        atn::SoundHandle sound;
        int actorId = action->GetParamInt(2);
        Actor* actor = sequence->mActors.Find(actorId);
        CharaTask* chara = actor != 0 ? actor->GetChara() : 0;
        if (sequence->mFlag.mCEvent == 1) {
            chara = sequence->mDialog->GetSpeaker(actor);
        }
        if (name != 0) {
            if (lips != 0 && chara != 0) {
                sound = GameVoice::instance_->PlayCharaVoice(chara, name->GetName().c_str(), 0, 1, 0, volume);
            } else {
                sound = GameVoice::instance_->Play(name->GetName().c_str(), volume, 0, 1);
            }
        }
        Manager::s_Instance->PreloadNextVoice(action, 0);
        if (action->GetFadeIn() > 0) {
            sound.FadeIn(action->GetFadeIn());
        }
        sound.SetPitch(pitch, 0);
        if (Manager::s_Instance->IsSkipping() != 0) {
            sound.SetVolume(0.0f, 10);
        }
        atn::SoundCore* core = 0;
        if (forget == 0 && sound.GetCore() != 0) {
            sound.GetCore()->mRefCount++;
            core = sound.GetCore();
        }
        action->mWork.mSound = core;
        break;
    }
    case MODE_FADE_OUT:
        if (HasFadeOut(action)) {
            atn::SoundHandle sound;
            sound.Set(action->mWork.mSound);
            sound.GetCore()->mRefCount--;
            sound.Stop(action->GetFadeOut(), 0);
        }
        break;
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->mActors.Find(action->GetParamInt(2));
        if (actor->GetState() == Actor::STATE_WORLD) {
            action->ParamToWorld(4);
        }
        break;
    }
    }
    return 0;
}

int ActionMultiAudio::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START:
        if (action->GetParamInt(0) == TYPE_PLAY) {
            action->GetSection();
            Sequence* sequence = action->GetSequence();
            int id = action->GetParamInt(1);
            float volume = action->GetParamFloat(2);
            StringData* name = sequence->mStrings.Find(id);
            if (name != 0) {
                Manager::s_Instance->PauseSoundsForAction(sequence, action);
                int frame = action->GetFadeIn() > 0 ? action->GetFadeIn() : 60;
                if (Manager::s_Instance->IsSkipping() == 0) {
                    Manager::s_Instance->StartMultiAudio(name->GetName().c_str(), frame, volume);
                }
            }
        }
        break;
    case MODE_END:
        if (action->GetParamInt(0) != TYPE_PLAY) {
            Manager::s_Instance->StopMultiAudio(action->GetFadeOut());
        }
        break;
    }
    return 0;
}

int ActionMultiAudio::Update(Action* action) {
    if (action->GetParamInt(0) == TYPE_PLAY) {
        if (Manager::s_Instance->IsMultiAudioLoading()) {
            return RESULT_WAIT;
        }
    }
    return 0;
}

int ActionMoviePlay::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Sequence* sequence = action->GetSequence();
        int id = action->GetParamInt(0);
        int loop = action->GetParamInt(2);
        float volume = action->GetParamFloat(3);
        MovieData* data = sequence->mMovies.Find(id);
        atn::VideoTHP* player = data != 0 ? data->GetPlayer() : 0;
        if (player != 0) {
            if (loop != 0) {
                player->mLoop = 1;
            } else {
                player->mLoop = 0;
            }
            player->SetVolume(action->GetFadeIn(), volume);
            int stopBgm = 1;
            if (GameBgm::instance_ != 0 && GameBgm::instance_->GetNumber() > 0) {
                atn::Bgm* bgm = GameBgm::instance_->mActivePlayers[0];
                if (bgm != 0 && bgm->mHandle.GetCore() != 0 && bgm->mHandle.IsStreamSound() == 0 &&
                    IsTownLikeMap(0, 0, 0) == 0) {
                    stopBgm = 0;
                }
            }
            if (sequence->GetId() == db::EVENT_SHIP_MOVIE) {
                stopBgm = 0;
            }
            Manager::s_Instance->PauseSounds(sequence, "", 1.0f, 10, stopBgm, 1, 1, 1, 1, 0x400000);
            if (sequence->GetId() == db::EVENT_MOVIE_4 && GameBgm::instance_ != 0) {
                if (GameBgm::instance_->mActivePlayers[0] != 0) {
                    GameBgm::instance_->mActivePlayers[0]->Stop(0);
                }
                if (GameBgm::instance_->mActivePlayers[1] != 0) {
                    GameBgm::instance_->mActivePlayers[1]->Stop(0);
                }
            }
        }
        Manager::s_Instance->SetMovie(player, 10);
        break;
    }
    case MODE_FADE_OUT:
        if (action->GetFadeOut() > 0) {
            Sequence* sequence = action->GetSequence();
            MovieData* data = sequence->mMovies.Find(action->GetParamInt(0));
            if (data != 0) {
                atn::VideoTHP* player = data->GetPlayer();
                if (player != 0) {
                    float volume = 0.0f;
                    player->SetVolume(action->GetFadeOut(), volume);
                }
            }
        }
        break;
    case MODE_END:
    case MODE_STOP:
    case MODE_SKIP: {
        Sequence* sequence = action->GetSequence();
        MovieData* data = sequence->mMovies.Find(action->GetParamInt(0));
        if (data != 0) {
            atn::VideoTHP* player = data->GetPlayer();
            if (player != 0 && player->mState == atn::Video::STATE_PLAY) {
                player->mState = atn::Video::STATE_STOP;
            }
        }
        Manager::s_Instance->EndMovie();
        if (Config::instance_->mIsDemo != 0 && sequence->GetId() == db::EVENT_RETURN_TO_ABYSS) {
            GameTask::instance_->StartFadeColor(-1, 0, 0, 0.0f);
            sequence->SetState(Sequence::STATE_PAUSE);
        } else {
            sequence->SetState(Sequence::STATE_FINISH);
        }
        break;
    }
    }
    return 0;
}

int ActionMoviePlay::Update(Action* action) {
    Sequence* sequence = action->GetSequence();
    int id = action->GetParamInt(0);
    MovieData* data = sequence->mMovies.Find(id);
    if (!Manager::s_Instance->mIsMoviePlaying) {
        if (!Manager::s_Instance->IsMovieWaiting()) {
            Manager::s_Instance->StartMovie();
        } else {
            return RESULT_WAIT;
        }
    } else if (data != 0) {
        atn::VideoTHP* player = data->GetPlayer();
        if (player != 0 && player->mState == atn::Video::STATE_READY) {
            Notify(action, MODE_END);
        }
    }
    return 0;
}

int ActionGodRay::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        int argb = action->GetParamInt(0);
        float blur = action->GetParamFloat(1);
        Manager::s_Instance->SetGodRay(argb, blur);
    }
    return 0;
}

int ActionSunLight::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        action->GetSequence();
        atn::Vector3 direction = action->GetWorldDirection(2);
        Manager::s_Instance->SetSunLight(direction, action->GetParamInt(5));
        break;
    }
    case MODE_IMPORT:
        action->ParamToWorldDirection(2);
        break;
    }
    return 0;
}

int ActionAmbientLight::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        Manager::s_Instance->SetAmbientLight(action->GetParamInt(1));
    }
    return 0;
}

// Position of an actor or one of its nodes with an offset, seen from above. The name is descriptive.
atn::Vector2 ActionCloudMap::GetCenter(Action* action) {
    Sequence* sequence = action->GetSequence();
    int id = action->GetParamInt(0);
    int nodeId = action->GetParamInt(1);
    atn::Vector3 offset = action->GetParamVector(2);
    float scale = action->GetParamFloat(5);
    Actor* actor = sequence->GetActors().Find(id);
    if (actor == 0) {
        return atn::Vector2(0.0f, 0.0f);
    }
    atn::Vector3 position = actor->GetPosition();
    if (actor->GetState() == Actor::STATE_WORLD) {
        offset = sequence->ToWorldPosition(offset);
    }
    atn::ModelBase* model = actor->GetModel();
    if (model != 0) {
        atn::Matrix3x4* mtx = model->GetNodeMatrixByCrc(nodeId);
        if (mtx != 0) {
            position = mtx->GetTranslation();
        }
    }
    position += offset;
    atn::Vector2 result(position.x, position.z);
    return result;
}

int ActionCloudMap::Update(Action* action) {
    float scale = action->GetParamFloat(5);
    atn::Vector2 position = GetCenter(action);
    atn::Vector2 size(scale, scale);
    Manager::s_Instance->UpdateCloudMap(size, position);
    return 0;
}

int ActionCloudMap::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        float scale = action->GetParamFloat(5);
        atn::Vector2 position = GetCenter(action);
        atn::Vector2 size(scale, scale);
        float rate = action->GetFadeIn() > 0 ? 1.0f / action->GetFadeIn() : 1.0f;
        size.x *= rate;
        size.y *= rate;
        Manager::s_Instance->StartCloudMap();
        Manager::s_Instance->SetCloudMapFadeIn(1);
        Manager::s_Instance->SetCloudMap(size, position, rate);
        break;
    }
    case MODE_FADE_OUT:
        if (action->GetFadeOut() > 0) {
            float scale = action->GetParamFloat(5);
            atn::Vector2 position = GetCenter(action);
            atn::Vector2 size(scale, scale);
            float rate = action->GetFadeOut() > 0 ? 1.0f / action->GetFadeOut() : 1.0f;
            Manager::s_Instance->SetCloudMapFadeIn(0);
            Manager::s_Instance->SetCloudMap(size, position, rate);
        }
        break;
    case MODE_END:
        Manager::s_Instance->EndCloudMap();
        break;
    }
    return 0;
}

int ActionPointLight::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        int index = action->GetParamInt(0);
        atn::Vector3 position = action->GetNodePosition(1);
        float radius = action->GetParamFloat(6);
        Manager::s_Instance->AddPointLight(index, position, radius, action->GetParamInt(7));
        break;
    }
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        int id = action->GetParamInt(1);
        Actor* actor = sequence->GetActors().Find(id);
        if (actor->GetState() == Actor::STATE_WORLD) {
            action->ParamToWorld(3);
        }
        break;
    }
    }
    return 0;
}

int ActionSpotLight::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        atn::Vector3 position = action->GetNodePosition(0);
        atn::Vector3 direction = action->GetWorldDirection(5);
        float length = action->GetParamFloat(8);
        float angle = action->GetParamFloat(9);
        Manager::s_Instance->AddSpotLight(position, direction, length, angle, action->GetParamInt(10));
        break;
    }
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        int id = action->GetParamInt(0);
        Actor* actor = sequence->GetActors().Find(id);
        if (actor->GetState() == Actor::STATE_WORLD) {
            action->ParamToWorld(2);
        }
        break;
    }
    }
    return 0;
}

int ActionLightSurround::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        Manager::s_Instance->SetSurroundLight(action->GetParamInt(0));
    }
    return 0;
}

int ActionBrightness::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        Manager::s_Instance->SetBrightness(action->GetParamInt(0));
    }
    return 0;
}

int ActionCameraChange::Update(Action* action) {
    unsigned int timer = action->GetParamInt(5);
    int type = action->GetParamInt(0);
    int wait;
    if (type == TYPE_PAD) {
        if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_C)) {
            int cameras[4];
            int count = 3;
            int active = Manager::s_Instance->mActiveCamera;
            int selected = 0;
            for (int i = 0; i < 4; i++) {
                cameras[i] = action->GetParamInt(i + 1);
                if (active == cameras[i] - 1) {
                    selected = i;
                }
                if (cameras[i] == CAMERA_NONE) {
                    count = i;
                    break;
                }
            }
            selected++;
            // BUG: with fewer than four cameras this also takes the empty entry behind the last one.
            if (selected > count) {
                selected = 0;
            }
            Manager::s_Instance->SetActiveCamera(cameras[selected] - 1);
        }
    } else if (type == TYPE_NEAREST) {
        wait = action->mWork.mInt;
        if (wait == 0) {
            float nearest = FLT_MAX;
            int selected = 0;
            for (int i = 0; i < 4; i++) {
                int number = action->GetParamInt(i + 1);
                if (number == CAMERA_NONE) {
                    break;
                }
                Camera* camera = &Manager::s_Instance->mCameras[number - 1];
                float distance = (camera->GetTarget() - camera->GetPosition()).GetLength();
                if (distance < nearest) {
                    nearest = distance;
                    selected = number - 1;
                }
            }
            if (selected != Manager::s_Instance->mActiveCamera) {
                Manager::s_Instance->SetActiveCamera(selected);
                wait = timer;
            }
        } else {
            wait--;
        }
        action->mWork.mInt = wait;
    } else if (type == TYPE_NO_COLLIDE) {
        wait = action->mWork.mInt;
        if (wait == 0) {
            int selected = 0;
            for (int i = 0; i < 4; i++) {
                int number = action->GetParamInt(i + 1);
                if (number == CAMERA_NONE) {
                    break;
                }
                Camera* camera = &Manager::s_Instance->mCameras[number - 1];
                const atn::ColliBase* ignored = 0;
                if (camera->mTargetLocalisation.mActor != 0) {
                    ignored = camera->mTargetLocalisation.mActor->GetColli();
                }
                atn::Vector3 hit;
                int hitFront =
                    atn::ColliList::instance_->FindSegmentHitPosition(&hit, camera->GetPosition(), camera->GetTarget(),
                                                                      0, ignored, 0);
                int hitBack =
                    atn::ColliList::instance_->FindSegmentHitPosition(&hit, camera->GetTarget(), camera->GetPosition(),
                                                                      0, ignored, 0);
                if (hitFront == 0 && hitBack == 0) {
                    selected = number - 1;
                    break;
                }
            }
            if (selected != Manager::s_Instance->mActiveCamera) {
                Manager::s_Instance->SetActiveCamera(selected);
                wait = timer;
            }
        } else {
            wait--;
        }
        action->mWork.mInt = wait;
    }
    return 0;
}

int ActionCameraChange::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START:
        action->mWork.mInt = 0;
        break;
    case MODE_END:
    case MODE_STOP:
        Manager::s_Instance->mActiveCamera = 0;
        break;
    }
    return 0;
}

// Matrices for the types 1 to 12 of ActionColorMatrix.
static atn::Vector4 sColorMatrices[12][4] = {
    // unchanged
    {atn::Vector4(1.0f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 1.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 1.0f, 0.0f),
     atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    // grey
    {atn::Vector4(0.299f, 0.299f, 0.299f, 0.0f), atn::Vector4(0.587f, 0.587f, 0.587f, 0.0f),
     atn::Vector4(0.114f, 0.114f, 0.114f, 0.0f), atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    // sepia
    {atn::Vector4(0.393f, 0.349f, 0.272f, 0.0f), atn::Vector4(0.769f, 0.686f, 0.534f, 0.0f),
     atn::Vector4(0.189f, 0.168f, 0.131f, 0.0f), atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    // negative
    {atn::Vector4(-1.0f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, -1.0f, 0.0f, 0.0f),
     atn::Vector4(0.0f, 0.0f, -1.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    // darker
    {atn::Vector4(1.0f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 1.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 1.0f, 0.0f),
     atn::Vector4(-0.5f, -0.5f, -0.5f, 1.0f)},
    {atn::Vector4(1.0f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 1.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 1.0f, 0.0f),
     atn::Vector4(-0.2f, -0.2f, -0.2f, 1.0f)},
    {atn::Vector4(1.0f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 1.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 1.0f, 0.0f),
     atn::Vector4(0.2f, 0.2f, 0.2f, 1.0f)},
    // brighter
    {atn::Vector4(1.0f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 1.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 1.0f, 0.0f),
     atn::Vector4(0.5f, 0.5f, 0.5f, 1.0f)},
    // less contrast
    {atn::Vector4(0.5f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.5f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 0.5f, 0.0f),
     atn::Vector4((1.0f - 0.5f) / 2.0f, (1.0f - 0.5f) / 2.0f, (1.0f - 0.5f) / 2.0f, 0.0f)},
    {atn::Vector4(0.8f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.8f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 0.8f, 0.0f),
     atn::Vector4((1.0f - 0.8f) / 2.0f, (1.0f - 0.8f) / 2.0f, (1.0f - 0.8f) / 2.0f, 0.0f)},
    {atn::Vector4(1.2f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 1.2f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 1.2f, 0.0f),
     atn::Vector4((1.0f - 1.2f) / 2.0f, (1.0f - 1.2f) / 2.0f, (1.0f - 1.2f) / 2.0f, 0.0f)},
    // more contrast
    {atn::Vector4(2.0f, 0.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 2.0f, 0.0f, 0.0f), atn::Vector4(0.0f, 0.0f, 2.0f, 0.0f),
     atn::Vector4((1.0f - 2.0f) / 2.0f, (1.0f - 2.0f) / 2.0f, (1.0f - 2.0f) / 2.0f, 0.0f)},
};

void ActionColorMatrix::SetAreaColorMatrix(MapArea* area, void* param) {
    area->mScene.GetColorMatrix() = *(const atn::RenderConfig::ColorMatrix*)param;
}

int ActionColorMatrix::Update(Action* action) {
    Sequence* sequence = action->GetSequence();
    if (sequence == 0) {
        return 0;
    }
    float rate = action->GetFadeRate(sequence->mFrame, action->GetStartFrame(), action->GetEndFrame());
    atn::RenderConfig::ColorMatrix param;
    param.mEnabled = 1;
    atn::RenderConfig::ColorMatrix last;
    last.mEnabled = 1;
    Manager* manager = Manager::s_Instance;
    for (int i = 0; i < 4; i++) {
        last.mRow[i] = manager->mColorMatrix.mRow[i];
    }
    int preset = action->GetParamInt(0);
    if (preset == PRESET_CUSTOM) {
        for (int i = 0; i < 4; i++) {
            float x = action->GetParamFloat(i * 3 + 1);
            float y = action->GetParamFloat(i * 3 + 2);
            float z = action->GetParamFloat(i * 3 + 3);
            param.mRow[i] = atn::Vector4(x, y, z, 1.0f);
        }
    } else if (preset == PRESET_DEFAULT) {
        Manager::s_Instance->BlendColorMatrix(last, rate);
        return 0;
    } else {
        for (int i = 0; i < 4; i++) {
            param.mRow[i] = sColorMatrices[preset - 1][i];
        }
    }
    for (int i = 0; i < 4; i++) {
        param.mRow[i].x = atn::Blend(param.mRow[i].x, last.mRow[i].x, rate);
        param.mRow[i].y = atn::Blend(param.mRow[i].y, last.mRow[i].y, rate);
        param.mRow[i].z = atn::Blend(param.mRow[i].z, last.mRow[i].z, rate);
        param.mRow[i].w = atn::Blend(param.mRow[i].w, last.mRow[i].w, rate);
    }
    atn::RenderManager::instance_->GetMainScene()->ChangeColorMatrix(param);
    MapManager::instance_->ForEachArea(boost::bind(&ActionColorMatrix::SetAreaColorMatrix, this, _1, _2), &param);
    return 0;
}

int ActionColorMatrix::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        atn::RenderConfig::ColorMatrix param = *Manager::s_Instance->GetCurrentColorMatrix();
        param.mEnabled = 1;
        Manager::s_Instance->SetColorMatrix(param);
    }
    return 0;
}

int ActionColorGradation::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        int enable = action->GetParamInt(0);
        int index = action->GetParamInt(1);
        float x = action->GetParamFloat(2);
        float y = action->GetParamFloat(3);
        float width = action->GetParamFloat(4);
        float height = action->GetParamFloat(5);
        float rotation = action->GetParamFloat(6);
        int argb = action->GetParamInt(7);
        float ratio = action->GetParamFloat(8);
        if (enable != 0) {
            Manager::s_Instance->ShowGradation(index, argb, x, y, width, height, rotation, ratio);
        } else {
            Manager::s_Instance->HideGradation(index);
        }
    }
    return 0;
}

int ActionLocatorHide::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Sequence* sequence = action->GetSequence();
        MapTask* map = Manager::s_Instance->GetMap();
        for (int i = 0; i < 12; i++) {
            StringData* name = sequence->mStrings.Find(action->GetParamInt(i));
            if (name != 0) {
                MapLocatorInstance* locator = map->FindLocator(name->GetName());
                if (locator != 0) {
                    locator->mFlag.mIsHidden = 1;
                }
            }
        }
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        Sequence* sequence = action->GetSequence();
        MapTask* map = Manager::s_Instance->GetMap();
        for (int i = 0; i < 12; i++) {
            StringData* name = sequence->mStrings.Find(action->GetParamInt(i));
            if (name != 0) {
                MapLocatorInstance* locator = map->FindLocator(name->GetName());
                if (locator != 0) {
                    locator->mFlag.mIsHidden = 0;
                }
            }
        }
        break;
    }
    }
    return 0;
}

void ActionMapReflect::SetAreaReflect(MapArea* area, const void* action) {
    area->mScene.SetReflect(((const Action*)action)->GetParamInt(0));
}

int ActionMapReflect::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        atn::Scene* scene = atn::RenderManager::instance_->GetMainScene();
        scene->SetReflect(action->GetParamInt(0));
        MapManager::instance_->ForEachArea(boost::bind(&ActionMapReflect::SetAreaReflect, this, _1, _2), action);
    }
    return 0;
}

int ActionGameSetting::Update(Action* action) {
    return 0;
}

int ActionGameSetting::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        float speed = action->GetParamFloat(0);
        if (atn::RenderConfig::instance_ != 0) {
            atn::RenderConfig::instance_->SetFrameStep(speed);
        }
        break;
    }
    case MODE_END:
    case MODE_STOP:
        if (atn::RenderConfig::instance_ != 0) {
            atn::RenderConfig::instance_->SetFrameStep(1.0f);
        }
        break;
    }
    return 0;
}

int ActionDialogSpeaker::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        if (sequence->mDialog != 0) {
            Dialog* dialog = sequence->mDialog;
            int id = action->GetParamInt(0);
            int mood = action->GetParamInt(1);
            int replace = action->GetParamInt(2);
            int moodId = action->GetParamInt(3);
            Actor* actor = sequence->GetActors().Find(id);
            if (actor != 0) {
                int scene = action->GetParamInt(4);
                if (replace != 0) {
                    dialog->SetSpeaker(section->GetId(), actor, mood, moodId, action->GetLength(), scene);
                } else {
                    dialog->ShowSpeaker(section->GetId(), actor, mood, moodId, action->GetLength(), scene);
                }
            }
        }
        break;
    }
    }
    return 0;
}

int ActionDialogText::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Dialog* dialog = sequence->mDialog;
        if (dialog != 0) {
            int id = action->GetParamInt(0);
            int anim = action->GetParamInt(1);
            int size = action->GetParamInt(2);
            int style = action->GetParamInt(3);
            int color = action->GetParamInt(4);
            int append = action->GetParamInt(5);
            float speed = 1.2f * action->GetParamFloat(6);
            const GameMessage* message = sequence->mMessages.GetMessage(id);
            if (message != 0) {
                wchar_t text[256];
                wcscpy(text, message->mText);
                // The two characters of an escaped line break become two line breaks.
                int length = wcslen(text);
                for (int i = 0; i < length - 1; i++) {
                    if (text[i] == L'\\' && text[i + 1] == L'n') {
                        text[i] = text[i + 1] = L'\n';
                    }
                }
                wchar_t* next;
                int number = 0;
                wchar_t* line = atn::wcstok(text, L"\n", &next);
                while (line != 0) {
                    dialog->AddText(section->GetId(), line, anim, size, style, color, append,
                                action->GetLength(), speed, number);
                    append = 0;
                    wchar_t copy[256];
                    wcscpy(copy, line);
                    line = atn::wcstok(0, L"\n", &next);
                    number++;
                }
                if (Manager::s_Instance->mDialogCutSkipped != 0) {
                    atn::TextAnimation::instance_->ShowAll();
                }
            }
        }
    }
    return 0;
}

int ActionCutAdjust::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        action->GetSection();
        Sequence* sequence = action->GetSequence();
        int start = action->GetStartFrame();
        int length = action->GetEndFrame() - start;
        if (length == 0) {
            int id = sequence->GetCurrentCut()->GetNextCutId();
            sequence->JumpToCut(sequence->GetCutIndex(sequence->FindCut(id)), 0);
            return 1;
        }
        sequence->mFrame = (float)(start + length);
    }
    return 0;
}

}  // namespace Event
