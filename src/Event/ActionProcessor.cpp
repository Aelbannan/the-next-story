#include "Config.h"
#include "Event/ActionActor.h"
#include "Event/ActionActorBehavior.h"
#include "Event/ActionCamera.h"
#include "Event/ActionMisc.h"
#include "Event/Dialog.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "GameTask.h"
#include "SetConfig.h"
#include "Event/Behavior.h"
#include "atn/MemoryManager.h"
#include "db/EventTable.h"

// The objects that run the actions of an event, and the methods of Event::Sequence that use them. The name of the
// file is descriptive, that of the class ActionProcessor is known from its RTTI.
namespace Event {

// One object of every class, from the last class to the first (the order in .sbss, 0x8087F8B0).
ActionActorMaterial* ActionActorMaterial::instance_;
ActionActorWind* ActionActorWind::instance_;
ActionActorSetting* ActionActorSetting::instance_;
ActionActorNode* ActionActorNode::instance_;
ActionActorHeading* ActionActorHeading::instance_;
ActionActorPose* ActionActorPose::instance_;
ActionActorEyes* ActionActorEyes::instance_;
ActionActorFacial* ActionActorFacial::instance_;
ActionActorMotion* ActionActorMotion::instance_;
ActionActorPosition* ActionActorPosition::instance_;
ActionActorBehavior* ActionActorBehavior::instance_;
ActionCameraInertia* ActionCameraInertia::instance_;
ActionCameraMotion* ActionCameraMotion::instance_;
ActionCameraFocus* ActionCameraFocus::instance_;
ActionCameraSetting* ActionCameraSetting::instance_;
ActionCameraShake* ActionCameraShake::instance_;
ActionCameraEffect* ActionCameraEffect::instance_;
ActionCameraMode* ActionCameraMode::instance_;
ActionCutAdjust* ActionCutAdjust::instance_;
ActionDialogText* ActionDialogText::instance_;
ActionDialogSpeaker* ActionDialogSpeaker::instance_;
ActionGameSetting* ActionGameSetting::instance_;
ActionMapReflect* ActionMapReflect::instance_;
ActionLocatorHide* ActionLocatorHide::instance_;
ActionCameraChange* ActionCameraChange::instance_;
ActionColorGradation* ActionColorGradation::instance_;
ActionColorMatrix* ActionColorMatrix::instance_;
ActionBrightness* ActionBrightness::instance_;
ActionLightSurround* ActionLightSurround::instance_;
ActionSpotLight* ActionSpotLight::instance_;
ActionPointLight* ActionPointLight::instance_;
ActionCloudMap* ActionCloudMap::instance_;
ActionAmbientLight* ActionAmbientLight::instance_;
ActionSunLight* ActionSunLight::instance_;
ActionGodRay* ActionGodRay::instance_;
ActionMoviePlay* ActionMoviePlay::instance_;
ActionMultiAudio* ActionMultiAudio::instance_;
ActionVoicePlay* ActionVoicePlay::instance_;
ActionAudioEffect* ActionAudioEffect::instance_;
ActionMusicPlay* ActionMusicPlay::instance_;
ActionEnvSound* ActionEnvSound::instance_;
ActionSoundPlay* ActionSoundPlay::instance_;
ActionMessagePrint* ActionMessagePrint::instance_;
ActionMessageWindow* ActionMessageWindow::instance_;
ActionMessageChoice* ActionMessageChoice::instance_;
ActionNotify* ActionNotify::instance_;
ActionCheck* ActionCheck::instance_;
ActionAnimationPlay* ActionAnimationPlay::instance_;
ActionEffectPlay* ActionEffectPlay::instance_;

// The same objects by the type of the action. The first parameter of ActionActorBehavior selects the object.
enum { ACTION_TYPE_NUM = 55 };
static ActionProcessor* sProcessors[ACTION_TYPE_NUM];

// Inlined in the next two functions, the name is descriptive.
static inline void ClearProcessors() {
    for (int i = 0; i < ACTION_TYPE_NUM; i++) {
        sProcessors[i] = 0;
    }
}

static inline ActionProcessor* GetProcessor(Action* action) {
    if (action->GetType() == ActionType::TYPE_ACTOR_BEHAVIOR) {
        return GetBehavior(action->GetParamInt(0));
    }
    return sProcessors[action->GetType()];
}

void CreateProcessors() {
    ActionEffectPlay::Create();
    ActionAnimationPlay::Create();
    ActionMessageChoice::Create();
    ActionMessageWindow::Create();
    ActionMessagePrint::Create();
    ActionSoundPlay::Create();
    ActionEnvSound::Create();
    ActionMusicPlay::Create();
    ActionAudioEffect::Create();
    ActionVoicePlay::Create();
    ActionMultiAudio::Create();
    ActionMoviePlay::Create();
    ActionCheck::Create();
    ActionNotify::Create();
    ActionGodRay::Create();
    ActionSunLight::Create();
    ActionAmbientLight::Create();
    ActionCloudMap::Create();
    ActionPointLight::Create();
    ActionSpotLight::Create();
    ActionLightSurround::Create();
    ActionBrightness::Create();
    ActionColorMatrix::Create();
    ActionColorGradation::Create();
    ActionLocatorHide::Create();
    ActionCameraChange::Create();
    ActionMapReflect::Create();
    ActionGameSetting::Create();
    ActionCameraMode::Create();
    ActionCameraEffect::Create();
    ActionCameraShake::Create();
    ActionCameraSetting::Create();
    ActionCameraFocus::Create();
    ActionCameraMotion::Create();
    ActionCameraInertia::Create();
    ActionActorBehavior::Create();
    ActionActorPosition::Create();
    ActionActorMotion::Create();
    ActionActorFacial::Create();
    ActionActorEyes::Create();
    ActionActorPose::Create();
    ActionActorHeading::Create();
    ActionActorNode::Create();
    ActionActorSetting::Create();
    ActionActorWind::Create();
    ActionActorMaterial::Create();
    ActionDialogSpeaker::Create();
    ActionDialogText::Create();
    ActionCutAdjust::Create();
    ClearProcessors();
    sProcessors[ActionType::TYPE_EFFECT_PLAY] = ActionEffectPlay::instance_;
    sProcessors[ActionType::TYPE_ANIM_PLAY] = ActionAnimationPlay::instance_;
    sProcessors[ActionType::TYPE_MESSAGE_CHOICE] = ActionMessageChoice::instance_;
    sProcessors[ActionType::TYPE_MESSAGE_WINDOW] = ActionMessageWindow::instance_;
    sProcessors[ActionType::TYPE_MESSAGE_PRINT] = ActionMessagePrint::instance_;
    sProcessors[ActionType::TYPE_AUDIO_SOUND] = ActionSoundPlay::instance_;
    sProcessors[ActionType::TYPE_AUDIO_ENV] = ActionEnvSound::instance_;
    sProcessors[ActionType::TYPE_AUDIO_MUSIC] = ActionMusicPlay::instance_;
    sProcessors[ActionType::TYPE_AUDIO_EFFECT] = ActionAudioEffect::instance_;
    sProcessors[ActionType::TYPE_AUDIO_VOICE] = ActionVoicePlay::instance_;
    sProcessors[ActionType::TYPE_AUDIO_MULTI] = ActionMultiAudio::instance_;
    sProcessors[ActionType::TYPE_MOVIE_PLAY] = ActionMoviePlay::instance_;
    sProcessors[ActionType::TYPE_CHECK] = ActionCheck::instance_;
    sProcessors[ActionType::TYPE_NOTIFY] = ActionNotify::instance_;
    sProcessors[ActionType::TYPE_GOD_RAY] = ActionGodRay::instance_;
    sProcessors[ActionType::TYPE_LIGHT_SUN] = ActionSunLight::instance_;
    sProcessors[ActionType::TYPE_LIGHT_AMBIENT] = ActionAmbientLight::instance_;
    sProcessors[ActionType::TYPE_LIGHT_SPOT] = ActionCloudMap::instance_;
    sProcessors[ActionType::TYPE_LIGHT_POINT] = ActionPointLight::instance_;
    sProcessors[ActionType::TYPE_LIGHT_SPOT2] = ActionSpotLight::instance_;
    sProcessors[ActionType::TYPE_LIGHT_SURROUND] = ActionLightSurround::instance_;
    sProcessors[ActionType::TYPE_BRIGHTNESS] = ActionBrightness::instance_;
    sProcessors[ActionType::TYPE_COLOR_MATRIX] = ActionColorMatrix::instance_;
    sProcessors[ActionType::TYPE_COLOR_GRADATION] = ActionColorGradation::instance_;
    sProcessors[ActionType::TYPE_LOCATOR_HIDE] = ActionLocatorHide::instance_;
    sProcessors[ActionType::TYPE_CAMERA_CHANGE] = ActionCameraChange::instance_;
    sProcessors[ActionType::TYPE_MAP_REFLECT] = ActionMapReflect::instance_;
    sProcessors[ActionType::TYPE_SETTING] = ActionGameSetting::instance_;
    sProcessors[ActionType::TYPE_CAMERA_MODE] = ActionCameraMode::instance_;
    sProcessors[ActionType::TYPE_CAMERA_EFFECT] = ActionCameraEffect::instance_;
    sProcessors[ActionType::TYPE_CAMERA_SHAKE] = ActionCameraShake::instance_;
    sProcessors[ActionType::TYPE_CAMERA_SETTING] = ActionCameraSetting::instance_;
    sProcessors[ActionType::TYPE_CAMERA_FOCUS] = ActionCameraFocus::instance_;
    sProcessors[ActionType::TYPE_CAMERA_MOTION] = ActionCameraMotion::instance_;
    sProcessors[ActionType::TYPE_CAMERA_INERTIA] = ActionCameraInertia::instance_;
    sProcessors[ActionType::TYPE_ACTOR_BEHAVIOR] = ActionActorBehavior::instance_;
    sProcessors[ActionType::TYPE_ACTOR_POSITION] = ActionActorPosition::instance_;
    sProcessors[ActionType::TYPE_ACTOR_MOTION] = ActionActorMotion::instance_;
    sProcessors[ActionType::TYPE_ACTOR_FACIAL] = ActionActorFacial::instance_;
    sProcessors[ActionType::TYPE_ACTOR_EYES] = ActionActorEyes::instance_;
    sProcessors[ActionType::TYPE_ACTOR_POSE] = ActionActorPose::instance_;
    sProcessors[ActionType::TYPE_ACTOR_HEADING] = ActionActorHeading::instance_;
    sProcessors[ActionType::TYPE_ACTOR_NODE] = ActionActorNode::instance_;
    sProcessors[ActionType::TYPE_ACTOR_SETTING] = ActionActorSetting::instance_;
    sProcessors[ActionType::TYPE_ACTOR_WIND] = ActionActorWind::instance_;
    sProcessors[ActionType::TYPE_ACTOR_MATERIAL] = ActionActorMaterial::instance_;
    sProcessors[ActionType::TYPE_DIALOG_SPEAKER] = ActionDialogSpeaker::instance_;
    sProcessors[ActionType::TYPE_DIALOG_TEXT] = ActionDialogText::instance_;
    sProcessors[ActionType::TYPE_ADJUST] = ActionCutAdjust::instance_;
}

void DeleteProcessors() {
    ActionEffectPlay::Delete();
    ActionAnimationPlay::Delete();
    ActionMessageChoice::Delete();
    ActionMessageWindow::Delete();
    ActionMessagePrint::Delete();
    ActionSoundPlay::Delete();
    ActionEnvSound::Delete();
    ActionMusicPlay::Delete();
    ActionAudioEffect::Delete();
    ActionVoicePlay::Delete();
    ActionMultiAudio::Delete();
    ActionMoviePlay::Delete();
    ActionCheck::Delete();
    ActionNotify::Delete();
    ActionGodRay::Delete();
    ActionSunLight::Delete();
    ActionAmbientLight::Delete();
    ActionCloudMap::Delete();
    ActionPointLight::Delete();
    ActionSpotLight::Delete();
    ActionLightSurround::Delete();
    ActionBrightness::Delete();
    ActionColorMatrix::Delete();
    ActionColorGradation::Delete();
    ActionLocatorHide::Delete();
    ActionCameraChange::Delete();
    ActionMapReflect::Delete();
    ActionGameSetting::Delete();
    ActionCameraMode::Delete();
    ActionCameraEffect::Delete();
    ActionCameraShake::Delete();
    ActionCameraSetting::Delete();
    ActionCameraFocus::Delete();
    ActionCameraMotion::Delete();
    ActionCameraInertia::Delete();
    ActionActorBehavior::Delete();
    ActionActorPosition::Delete();
    ActionActorMotion::Delete();
    ActionActorFacial::Delete();
    ActionActorEyes::Delete();
    ActionActorPose::Delete();
    ActionActorHeading::Delete();
    ActionActorNode::Delete();
    ActionActorSetting::Delete();
    ActionActorWind::Delete();
    ActionActorMaterial::Delete();
    ActionDialogSpeaker::Delete();
    ActionDialogText::Delete();
    ActionCutAdjust::Delete();
    ClearProcessors();
}

void Sequence::Play() {
    if (GetState() == STATE_LOADED) {
        mFlag.mPrepareWhenLoaded = 1;
        mFlag.mPlayWhenReady = 1;
    } else if (GetState() == STATE_UNPREPARED) {
        Prepare();
        mFlag.mPlayWhenReady = 1;
    } else if (GetState() == STATE_PREPARING) {
        mFlag.mPlayWhenReady = 1;
    } else if (GetState() == STATE_READY || GetState() == STATE_FINISHED) {
        if (IsPrepareComplete()) {
            mFrame = 0.0f;
            mLastFrame = 0.0f;
            SetState(STATE_PLAY);
        } else {
            SetState(STATE_PREPARING);
            mFlag.mPlayWhenReady = 1;
        }
    } else if (GetState() == STATE_PAUSED) {
        SetState(STATE_PLAYING);
    }
    MeltTask();
    Manager::GetInstance()->SetSpeed(1.0f);
}

void Sequence::Pause() {
    if (GetState() == STATE_PLAYING) {
        SetState(STATE_PAUSE);
    }
    Manager::GetInstance()->SetSpeed(0.0f);
}

void Sequence::Stop(int keepActors) {
    if (GetState() == STATE_PLAYING || GetState() == STATE_PAUSED) {
        StopActions();
        mFrame = 0.0f;
        mLastFrame = 0.0f;
        mLastCutIndex = -1;
        SetState(STATE_STOP);
    } else if (GetState() == STATE_FINISHED) {
        mFrame = 0.0f;
        mLastFrame = 0.0f;
        mLastCutIndex = -1;
        SetState(STATE_FINISHED);
    }
    Manager::GetInstance()->SetSpeed(1.0f);
    if (keepActors) {
        mFlag.mKeepActors = 1;
    }
}

void Sequence::RestoreKeptActors() {
    if (mFlag.mKeepActors == 1) {
        RestoreActors();
    }
}

void Sequence::ExecTransition(int stopActions) {
    if (mTransition.mType != Transition::TYPE_NONE) {
        if (mTransition.mType == Transition::TYPE_JUMP) {
            if (mTransition.mCut != mCurrentCutIndex) {
                if (stopActions) {
                    StopActions();
                }
                if (GetCut(mCurrentCutIndex)->mSkip != Event::Cut::SKIP_FAST ||
                    GetCut(mTransition.mCut)->mSkip != Event::Cut::SKIP_FAST) {
                    Manager::GetInstance()->ClearCommands();
                    Manager::GetInstance()->AddCommand(Manager::COMMAND_END_SKIP, 1);
                }
                mCurrentCutIndex = mTransition.mCut;
                if (strlen(Manager::GetInstance()->mMultiAudioName.c_str()) != 0) {
                    if (Manager::GetInstance()->GetMultiAudioResumeDelayed() != 0) {
                        Manager::GetInstance()->SetMultiAudioResumeDelayed(0);
                    } else if (Manager::GetInstance()->HasSoundFlags(Manager::PAUSED_ANY)) {
                        Manager::GetInstance()->ResumeMultiAudio();
                    }
                }
            }
            mLastFrame = mTransition.mFrame;
            mFrame = mTransition.mFrame;
            for (int i = 0; i < mActors.GetCount(); i++) {
                Actor* actor = &mActors[i];
                if (actor != 0) {
                    actor->ClearMotions();
                }
            }
            if (mId == db::EVENT_ELZA_WAKES_UP || mId == db::EVENT_ELZA_ROOM_2 ||
                (mId == db::EVENT_LEAD_FRIENDS && GetCurrentCut() != 0 &&
                 GetCurrentCut()->GetId() == Cut::CUT_LEAD_FRIENDS_01) ||
                (mId == db::EVENT_STAFF_ROLL && GetCurrentCut() != 0 &&
                 GetCurrentCut()->GetId() == Cut::CUT_STAFF_ROLL_04)) {
                mFlag.mIsCameraFree = 0;
            }
        } else {
            if (mTransition.mCut != mCurrentCutIndex) {
                if (stopActions) {
                    StopActions();
                }
                if (GetCut(mCurrentCutIndex)->mSkip != Event::Cut::SKIP_FAST ||
                    GetCut(mTransition.mCut)->mSkip != Event::Cut::SKIP_FAST) {
                    Manager::GetInstance()->ClearCommands();
                    Manager::GetInstance()->AddCommand(Manager::COMMAND_END_SKIP, 1);
                }
                mCurrentCutIndex = mTransition.mCut;
                mLastFrame = 0.0f;
            }
            mFrame = mTransition.mFrame;
        }
        mTransition.mType = Transition::TYPE_NONE;
    }
}

void Sequence::UpdateFade() {
    Cut* cut = GetCurrentCut();
    if (cut != 0 && (mType == TYPE_MAIN || mType == TYPE_IN_GAME)) {
        int fadeIn = cut->mInDuration;
        if (mLastCutIndex != mCurrentCutIndex) {
            switch (cut->mInEffect) {
            case Event::Cut::EFFECT_NONE:
                Manager::GetInstance()->EndFadeColor();
                break;
            case Event::Cut::EFFECT_BLACK:
                Manager::GetInstance()->StartFadeColor(fadeIn, 0xFF000000, 0);
                break;
            case Event::Cut::EFFECT_WHITE:
                Manager::GetInstance()->StartFadeColor(fadeIn, 0xFFFFFFFF, 0x00FFFFFF);
                break;
            case Event::Cut::EFFECT_CAPTURE:
                Manager::GetInstance()->ScheduleCapture(fadeIn);
                break;
            }
        }
        int fadeOut = cut->mOutDuration;
        if (mFrame >= (float)(cut->mLength - fadeOut) && mLastFrame < (float)(cut->mLength - fadeOut)) {
            switch (cut->mOutEffect) {
            case Event::Cut::EFFECT_BLACK:
                Manager::GetInstance()->StartFadeColor(fadeOut, 0, 0xFF000000);
                break;
            case Event::Cut::EFFECT_WHITE:
                Manager::GetInstance()->StartFadeColor(fadeOut, 0x00FFFFFF, 0xFFFFFFFF);
                break;
            }
        }
        if (fadeOut != 0 && mFrame >= (float)(cut->mLength - fadeOut / 2) &&
            mLastFrame < (float)(cut->mLength - fadeOut / 2)) {
            if (cut->mOutEffect == Event::Cut::EFFECT_CAPTURE) {
                Manager::GetInstance()->ScheduleCapture(fadeOut);
            }
        }
        Manager::GetInstance()->StartScheduledCapture();
    }
    mLastCutIndex = mCurrentCutIndex;
}

void Sequence::SetWaitingAction(Action* action) {
    if (mWaitingAction == 0 && action != 0) {
        Manager::GetInstance()->PauseFades(1);
    } else if (mWaitingAction != 0 && action == 0) {
        Manager::GetInstance()->PauseFades(0);
    }
    mWaitingAction = action;
}

// Goes on with the action that stopped the sequence; is it still not finished. Inlined below, the name is descriptive.
inline int Sequence::RunWaitingAction() {
    if (mWaitingAction != 0) {
        ActionProcessor* processor = GetProcessor(mWaitingAction);
        if (processor == 0) {
            return 0;
        }
        if (processor->Update(mWaitingAction) == ActionProcessor::RESULT_WAIT) {
            return 1;
        }
        SetWaitingAction(0);
    }
    return 0;
}


void Sequence::UpdateActions() {
    mFlag.mIsCameraFree = 1;
    if (SetConfig::GetInstance() != 0 && SetConfig::GetInstance()->mEventUI.mEventCameraControl == 0) {
        mFlag.mIsCameraFree = 0;
    }
    if (RunWaitingAction()) {
        return;
    }
    ExecTransition(1);
    mFrame += Manager::GetInstance()->GetFrameStep();
    if (mLastFrame > mFrame) {
        mLastFrame = 0.0f;
    }
    UpdateFade();
    if (mType == TYPE_MAIN || mType == TYPE_IN_GAME) {
        Manager::GetInstance()->UpdateFlashEnd();
        Manager::GetInstance()->PreloadNextVoice(0, 0);
        Manager::GetInstance()->UpdateMultiAudio();
    }
    Cut* cut = GetCurrentCut();
    if (cut != 0) {
        for (int i = 0; i < cut->GetSectionCount(); i++) {
            Section* section = cut->GetSection(i);
            if (section->mEnabled != 0) {
                if (section->GetType() == ActionType::CATEGORY_ACTOR) {
                    mCurrentActor = GetActors().Find(section->GetId());
                } else {
                    mCurrentActor = 0;
                }
                for (int j = 0; j < section->GetChannelCount(); j++) {
                    Channel* channel = section->GetChannel(j);
                    if (channel->mEnabled != 0) {
                        for (int k = 0; k < channel->GetActionCount(); k++) {
                            Action* action = channel->GetAction(k);
                            action->mIndex = k;
                            ActionProcessor* processor = GetProcessor(action);
                            if (processor != 0) {
                                float start = action->mStartFrame;
                                float fadeInEnd = action->mStartFrame + action->GetFadeIn();
                                float fadeOutStart = action->GetEndFrame() - action->GetFadeOut();
                                float end = action->GetEndFrame();
                                int isStart = IsPassed(start);
                                int isFadeInEnd = IsPassed(fadeInEnd);
                                int isFadeOutStart = IsPassed(fadeOutStart);
                                int isEnd = IsPassed(end);
                                int result = 0;
                                if (isStart && isEnd) {
                                    processor->Notify(action, ActionProcessor::MODE_START);
                                    processor->Notify(action, ActionProcessor::MODE_FADE_IN_END);
                                    result = processor->Update(action);
                                    processor->Notify(action, ActionProcessor::MODE_FADE_OUT);
                                    processor->Notify(action, ActionProcessor::MODE_END);
                                } else {
                                    if (isStart) {
                                        processor->Notify(action, ActionProcessor::MODE_START);
                                    }
                                    if (isFadeInEnd) {
                                        processor->Notify(action, ActionProcessor::MODE_FADE_IN_END);
                                    }
                                    if (mLastFrame >= start && mFrame <= end) {
                                        result = processor->Update(action);
                                    }
                                    if (isFadeOutStart) {
                                        processor->Notify(action, ActionProcessor::MODE_FADE_OUT);
                                    }
                                    if (isEnd) {
                                        processor->Notify(action, ActionProcessor::MODE_END);
                                    }
                                }
                                if (result == ActionProcessor::RESULT_WAIT) {
                                    SetWaitingAction(action);
                                }
                            }
                        }
                    }
                }
            }
        }
        ExecTransition(0);
        if (mType == TYPE_MAIN || mType == TYPE_IN_GAME) {
            Manager::GetInstance()->ApplyAutoLightFix(cut);
        }
        Cut* current = GetCurrentCut();
        if (current != 0 && mFrame > (float)current->mLength) {
            mFrame = current->mLength;
            if (mFlag.mCEvent != 1 || (mDialog != 0 && !mDialog->WaitForButton())) {
                if (current->GetNextCutId() != -1) {
                    JumpToCut(GetCutIndex(FindCut(current->GetNextCutId())), 0);
                    if (mType == TYPE_MAIN || mType == TYPE_IN_GAME) {
                        Manager::GetInstance()->RemoveLights();
                        Manager::GetInstance()->RestoreBrightness();
                        Manager::GetInstance()->RestoreSurroundLight();
                        Manager::GetInstance()->HideGradation(0);
                        Manager::GetInstance()->HideGradation(1);
                        Manager::GetInstance()->ResetAutoLightFix();
                    }
                    if (mDialog != 0) {
                        mDialog->Update();
                    }
                    if (current->GetNextCutId() != current->GetId()) {
                        UpdateActions();
                    }
                } else if (Config::Order()->mIsDemo != 0 && mId == db::EVENT_RETURN_TO_ABYSS) {
                    GameTask::Order()->StartFadeColor(-1, 0, 0, 0.0f);
                    SetState(STATE_PAUSE);
                } else {
                    SetState(STATE_FINISH);
                }
            }
        }
    }
    mLastFrame = mFrame;
}

void Sequence::StopActions() {
    Cut* cut = GetCurrentCut();
    if (cut == 0) {
        return;
    }
    for (int i = 0; i < cut->GetSectionCount(); i++) {
        Section* section = cut->GetSection(i);
        if (section->mEnabled == 0) {
            return;
        }
        if (section->GetType() == ActionType::CATEGORY_ACTOR) {
            mCurrentActor = GetActors().Find(section->GetId());
        } else {
            mCurrentActor = 0;
        }
        for (int j = 0; j < section->GetChannelCount(); j++) {
            Channel* channel = section->GetChannel(j);
            if (channel->mEnabled == 0) {
                return;
            }
            for (int k = 0; k < channel->GetActionCount(); k++) {
                Action* action = channel->GetAction(k);
                ActionProcessor* processor = GetProcessor(action);
                if (processor != 0) {
                    float start = action->GetStartFrame();
                    float end = action->GetEndFrame();
                    if (start <= mLastFrame && end >= mLastFrame) {
                        processor->Notify(action, ActionProcessor::MODE_STOP);
                    }
                }
            }
        }
    }
}

void Sequence::SkipToEnd() {
    int finished = 0;
    while (!finished) {
        Cut* cut = GetCurrentCut();
        mFrame = cut->mLength;
        for (int i = 0; i < cut->GetSectionCount(); i++) {
            Section* section = cut->GetSection(i);
            if (section->mEnabled == 0) {
                return;
            }
            if (section->GetType() == ActionType::CATEGORY_ACTOR) {
                mCurrentActor = GetActors().Find(section->GetId());
            } else {
                mCurrentActor = 0;
            }
            for (int j = 0; j < section->GetChannelCount(); j++) {
                Channel* channel = section->GetChannel(j);
                if (channel->mEnabled == 0) {
                    return;
                }
                for (int k = 0; k < channel->GetActionCount(); k++) {
                    Action* action = channel->GetAction(k);
                    ActionProcessor* processor = GetProcessor(action);
                    if (processor != 0) {
                        float start = action->GetStartFrame();
                        float end = action->GetEndFrame();
                        if ((start <= mLastFrame && end >= mFrame) || (start > mLastFrame && start <= mFrame) ||
                            (end > mLastFrame && end <= mFrame)) {
                            processor->Notify(action, ActionProcessor::MODE_SKIP);
                        }
                    }
                }
            }
        }
        if (cut->GetNextCutId() != -1) {
            JumpToCut(GetCutIndex(FindCut(cut->GetNextCutId())), 0);
        }
        if (mTransition.mType != Transition::TYPE_NONE) {
            if (mTransition.mType == Transition::TYPE_JUMP) {
                if (mTransition.mCut != mCurrentCutIndex) {
                    mCurrentCutIndex = mTransition.mCut;
                }
                mLastFrame = mTransition.mFrame;
                mFrame = mTransition.mFrame;
                for (int i = 0; i < mActors.GetCount(); i++) {
                    Actor* actor = &mActors[i];
                    if (actor != 0) {
                        actor->ClearMotions();
                    }
                }
            } else {
                if (mTransition.mCut != mCurrentCutIndex) {
                    mCurrentCutIndex = mTransition.mCut;
                    mLastFrame = 0.0f;
                }
                mFrame = mTransition.mFrame;
            }
            mTransition.mType = Transition::TYPE_NONE;
        } else {
            finished = 1;
        }
    }
    SetState(STATE_FINISH);
}

}  // namespace Event
