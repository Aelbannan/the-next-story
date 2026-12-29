#include "Event/SequenceRoot.h"
#include "Event/PostSequence.h"
#include "Event/Manager.h"

#include <algorithm>
#include <boost/bind.hpp>
#include <cstdio>
#include <cstring>
#include <math.h>

#include "BattleTask.h"
#include "CharaTask.h"
#include "ColliAttrManager.h"
#include "Config.h"
#include "CrowdManager.h"
#include "EnemyManager.h"
#include "EnvSeManager.h"
#include "Event/Action.h"
#include "Event/ActionMisc.h"
#include "Event/ActionProcessor.h"
#include "Event/Sequence.h"
#include "FriendManager.h"
#include "GameBgm.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickManager.h"
#include "Inventory.h"
#include "MapManager.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "NewStaffRoll.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SkillEffectManager.h"
#include "atn/MathConstant.h"
#include "Event/Behavior.h"
#include "SoundStreamLimit.h"
#include "atn/AudioDevice.h"
#include "atn/ConstantCurve.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/FadeCapture.h"
#include "atn/FadeColor.h"
#include "atn/File.h"
#include "atn/LightList.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/Quaternion.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SinusCurve.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "atn/TextAnimation.h"
#include "atn/VideoTHP.h"
#include "db/CharaParam.h"
#include "db/EventTable.h"
#include "db/MapTable.h"

#include <nw4r/math/math_triangular.h>

atn::Vector2 gMessagePositions[3] = {
    atn::Vector2(0.5f, 0.81f),
    atn::Vector2(0.5f, 0.5f),
    atn::Vector2(0.95f, 0.8f),
};

namespace Event {

Manager* Manager::s_Instance;
SequenceRoot* SequenceRoot::instance_;
PostSequence* PostSequence::instance_;

// The cut that is played after a cut: the target of its first "check" action (TYPE_CHECK) that leaves it, else the cut
// that follows.
static Cut* GetNextCut(const Sequence* sequence, const Cut* cut) {
    Cut* next = 0;
    Cut* follow = sequence->FindCut(cut->GetNextCutId());
    int frame = 0;
    for (int i = 0; i < cut->GetSectionCount(); i++) {
        Section* section = cut->GetSection(i);
        if (section->mEnabled != 0 && section->GetType() == ActionType::CATEGORY_GENERAL) {
            for (int j = 0; j < section->GetChannelCount(); j++) {
                Channel* channel = section->GetChannel(j);
                if (channel->mEnabled != 0 && channel->mType == ActionType::TYPE_CHECK) {
                    for (int k = 0; k < channel->GetActionCount(); k++) {
                        Action* action = channel->GetAction(k);
                        if (action->GetStartFrame() < frame) {
                            continue;
                        }
                        int type = action->GetParamInt(0);
                        if (type == ActionCheck::TYPE_JUMP) {
                            int id = action->GetParamInt(1);
                            if (id & Sequence::ID_CUT) {
                                int cutId = id & ~Sequence::ID_CUT;
                                if (sequence->FindCut(cutId) != cut) {
                                    next = sequence->FindCut(cutId);
                                }
                            } else {
                                Label* label = sequence->FindLabel(id);
                                if (label->mCut != cut) {
                                    next = label->mCut;
                                } else {
                                    frame = label->mFrame;
                                }
                            }
                        } else if (type == ActionCheck::TYPE_TARGET) {
                            int id = action->GetParamInt(1);
                            if (id & Sequence::ID_CUT) {
                                int cutId = id & ~Sequence::ID_CUT;
                                if (sequence->FindCut(cutId) != cut) {
                                    next = sequence->FindCut(cutId);
                                }
                            } else {
                                Label* label = sequence->FindLabel(id);
                                if (label->mCut != cut) {
                                    next = label->mCut;
                                } else {
                                    frame = label->mFrame;
                                }
                            }
                        } else if (type == ActionCheck::TYPE_KEY_PRESS || type == ActionCheck::TYPE_PAD_MOTION) {
                            int id = action->GetParamInt(5);
                            if (id & Sequence::ID_CUT) {
                                int cutId = id & ~Sequence::ID_CUT;
                                if (sequence->FindCut(cutId) != cut) {
                                    next = sequence->FindCut(cutId);
                                }
                            } else {
                                Label* label = sequence->FindLabel(id);
                                if (label->mCut != cut) {
                                    next = label->mCut;
                                }
                                if (label->mCut == cut) {
                                    frame = label->mFrame;
                                }
                            }
                        }
                        if (next != 0) {
                            break;
                        }
                    }
                    if (next != 0) {
                        break;
                    }
                }
            }
            if (next != 0) {
                break;
            }
        }
    }
    if (next == 0 && follow != cut) {
        next = follow;
    }
    return next;
}

// Length of a cut in frames: up to the first "check" or "cut adjust" action that ends it, without the frames
// that the others skip.
static int GetCutLength(const Sequence* sequence, const Cut* cut) {
    if (sequence == 0 || cut == 0) {
        return 0;
    }
    sequence->FindCut(cut->GetNextCutId());  // the result is not used
    int frame = 0;
    int end = cut->mLength;
    int skipped = 0;
    int isEnd = 0;
    for (int i = 0; i < cut->GetSectionCount(); i++) {
        Section* section = cut->GetSection(i);
        if (section->mEnabled != 0 && section->GetType() == ActionType::CATEGORY_GENERAL) {
            for (int j = 0; j < section->GetChannelCount(); j++) {
                Channel* channel = section->GetChannel(j);
                if (channel->mEnabled != 0 &&
                    (channel->mType == ActionType::TYPE_ADJUST || channel->mType == ActionType::TYPE_CHECK)) {
                    for (int k = 0; k < channel->GetActionCount(); k++) {
                        Action* action = channel->GetAction(k);
                        if (action->GetStartFrame() < frame) {
                            continue;
                        }
                        if (action->GetType() == ActionType::TYPE_CHECK) {
                            int type = action->GetParamInt(0);
                            if (type == ActionCheck::TYPE_JUMP) {
                                int id = action->GetParamInt(1);
                                if (id & Sequence::ID_CUT) {
                                    int cutId = id & ~Sequence::ID_CUT;
                                    if (sequence->FindCut(cutId) != cut) {
                                        end = action->GetStartFrame();
                                        isEnd = 1;
                                        break;
                                    }
                                } else {
                                    Label* label = sequence->FindLabel(id);
                                    if (label->mCut != cut) {
                                        end = action->GetStartFrame();
                                        isEnd = 1;
                                        break;
                                    }
                                    frame = label->mFrame;
                                    skipped += frame - action->GetStartFrame();
                                }
                            } else if (type == ActionCheck::TYPE_TARGET) {
                                int id = action->GetParamInt(1);
                                if (id & Sequence::ID_CUT) {
                                    int cutId = id & ~Sequence::ID_CUT;
                                    if (sequence->FindCut(cutId) != cut) {
                                        end = action->GetStartFrame();
                                        isEnd = 1;
                                        break;
                                    }
                                } else {
                                    Label* label = sequence->FindLabel(id);
                                    if (label->mCut != cut) {
                                        end = action->GetStartFrame();
                                        isEnd = 1;
                                        break;
                                    }
                                    frame = label->mFrame;
                                    skipped += frame - action->GetStartFrame();
                                }
                            } else if (type == ActionCheck::TYPE_KEY_PRESS || type == ActionCheck::TYPE_PAD_MOTION) {
                                int id = action->GetParamInt(5);
                                if (id & Sequence::ID_CUT) {
                                    int cutId = id & ~Sequence::ID_CUT;
                                    if (sequence->FindCut(cutId) != cut) {
                                        end = action->GetStartFrame();
                                        isEnd = 1;
                                        break;
                                    }
                                } else {
                                    Label* label = sequence->FindLabel(id);
                                    if (label->mCut != cut) {
                                        end = action->GetStartFrame();
                                        isEnd = 1;
                                        break;
                                    }
                                    frame = label->mFrame;
                                    skipped += frame - action->GetStartFrame();
                                }
                            }
                        } else if (action->GetType() == ActionType::TYPE_ADJUST) {
                            if (action->GetEndFrame() - action->GetStartFrame() <= 0) {
                                end = action->GetStartFrame();
                                isEnd = 1;
                                break;
                            }
                            skipped += action->GetEndFrame() - action->GetStartFrame();
                            frame = action->GetEndFrame();
                        }
                    }
                    if (isEnd) {
                        break;
                    }
                }
            }
            if (isEnd) {
                break;
            }
        }
    }
    return end - skipped;
}

// The first "multi-audio play" action (TYPE_AUDIO_MULTI) whose first parameter is 0.
static Action* FindMultiAudioAction(Sequence* sequence) {
    for (Cut* cut = Sequence::GetFirstCut(sequence); cut != 0; cut = GetNextCut(sequence, cut)) {
        for (int i = 0; i < cut->GetSectionCount(); i++) {
            Section* section = cut->GetSection(i);
            if (section->GetType() == ActionType::CATEGORY_GENERAL) {
                for (int j = 0; j < section->GetChannelCount(); j++) {
                    Channel* channel = section->GetChannel(j);
                    if (channel->mType == ActionType::TYPE_AUDIO_MULTI) {
                        for (int k = 0; k < channel->GetActionCount(); k++) {
                            Action* action = channel->GetAction(k);
                            if (action->GetParamInt(0) == ActionMultiAudio::TYPE_PLAY) {
                                return action;
                            }
                        }
                    }
                }
            }
        }
    }
    return 0;
}

// Turns the second direction towards the first.
static atn::Vector3 TurnDirection(const atn::Vector3& toDirection, const atn::Vector3& fromDirection, float rate) {
    atn::Quaternion to = atn::EulerQuaternion(atn::GetRotationFromDirection(toDirection));
    atn::Quaternion from = atn::EulerQuaternion(atn::GetRotationFromDirection(fromDirection));
    from = atn::SlerpQuaternion(from, to, rate);
    atn::Vector3 result(0.0f, 0.0f, 1.0f);
    atn::Matrix3x4 matrix;
    PSMTXQuat(matrix.m, (const ::Quaternion*)&from);
    PSMTXMultVec(matrix.m, (const Vec*)&result, (Vec*)&result);
    return result;
}

void Manager::SceneBackup::Get(atn::Scene* scene) {
    mFog = scene->GetFog();
    mAmbient = scene->GetAmbientLight();
    mSurround = scene->GetLightSurround();
    mEffectColor = scene->GetEffectColor();
    mGodRay = scene->GetGodRay();
    mShadow = scene->GetShadow();
    mColorMatrix = scene->GetColorMatrix();
    mHaze = scene->GetHaze();
    mReflect = scene->mReflect;
    mLight = *scene->GetLight(0);
}

void Manager::SceneBackup::Set(atn::Scene* scene) {
    scene->GetFog() = mFog;
    scene->GetAmbientLight() = mAmbient;
    scene->GetLightSurround() = mSurround;
    scene->GetEffectColor() = mEffectColor;
    scene->GetGodRay() = mGodRay;
    scene->GetShadow() = mShadow;
    scene->GetColorMatrix() = mColorMatrix;
    scene->GetHaze() = mHaze;
    scene->SetReflect(mReflect);
    *scene->GetLight(0) = mLight;
}

void Manager::SceneBackup::SetLerp(atn::Scene* scene, float rate) {
    scene->GetFog() = mFog;
    scene->GetAmbientLight() = atn::Lerp(mAmbient, scene->GetAmbientLight(), rate);
    scene->GetLightSurround() = atn::Lerp(mSurround, scene->GetLightSurround(), rate);
    scene->GetEffectColor() = atn::Lerp(mEffectColor, scene->GetEffectColor(), rate);
    scene->GetGodRay().mColor = atn::Lerp(mGodRay.mColor, scene->GetGodRay().mColor, rate);
    scene->GetGodRay().mPosition = atn::Lerp(mGodRay.mPosition, scene->GetGodRay().mPosition, rate);
    scene->GetGodRay().mRadialScale = atn::Lerp(mGodRay.mRadialScale, scene->GetGodRay().mRadialScale, rate);
    scene->GetShadow() = mShadow;
    for (unsigned int i = 0; i < 4; i++) {
        scene->GetColorMatrix().mRow[i] = atn::Lerp(mColorMatrix.mRow[i], scene->GetColorMatrix().mRow[i], rate);
    }
    scene->GetHaze() = mHaze;
    scene->SetReflect(mReflect);
    // BUG: turns the direction of the scene towards the saved one; the colors go the other way.
    scene->GetLight(0)->SetDirection(
        TurnDirection(mLight.GetDirection(), scene->GetLight(0)->GetDirection(), rate));
    scene->GetLight(0)->SetColor(atn::Lerp(mLight.GetColor(), scene->GetLight(0)->GetColor(), rate));
}

Manager::Manager(atn::Task* parent)
    : atn::Task(parent), mSequence(0), mFrameStep(1.0f), mSkip(0), mActiveCamera(0), mPreCamIndex(0), mDebugCamera(0),
      mDebugInfoDisplay(0), mLastDebugInfoDisplay(0), mUnk1A4C(1), mUnk1A50(62), mUnk1A54(0), mFastForwardSpeed(8.0f),
      mScene(0), mFlashEndFrame(0.0f), mFlashEndState(FLASH_END_NONE), mBlackMaskDelay(5), mBlackMaskEnds(0),
      mOverrideCamera(0),
      mOverrideCameraIndex(0), mFadeCapture(0), mDebugInfoPage(0), mHasMultiAudio(0), mEventTime(0.0f),
      mMultiAudioTime(0.0f), mDrawViewEventSphere(0), mShowSeek(0), mIsTargetSeen(0), mSeekFrames(0), mSeekEndFrames(0),
      mFps(30.0f), mPausedSounds(0), mMultiAudioPrepared(0), mMultiAudioFrame(0), mMultiAudioResumeDelayed(0),
      mMultiAudioStartOffset(0), mMultiAudioStartDelay(2), mMultiAudioDelay(0.0f), mMovieDelay(0.0f), mMovie(0),
      mPreloadsVoice(0), mStoppedId(0), mSimulateWave(0), mFixEventDelay(1), mDraw2DMode(0), mDialogCutSkipped(0),
      mStaffRoll(0), mForceInput(0) {
    CreateProcessors();
    CreateBehaviors();
    for (int i = 0; i < 16; i++) {
        mRunningSequences[i] = 0;
    }
    mBackup.mIsSaved = 0;
    mBackup.mIsBlending = 0;
    mSceneRequest.mFrames = -1;
    mSceneRequest.mSequence = 0;
    mSceneRequest.mFlags = 0;
    for (int i = 0; i < 3; i++) {
        mSceneRequest.mMapNo[i] = 0;
    }
    mBlackMask = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_c_black_mask.d2a", 0);
    mBlackMask->SetTaskPause(1);
    mBlackMask->SetCoversWindow(true);
    mStartFlash = atn::D2A_Task::SetTask(this, "/event2/d2anime/ui_event_start_flash.d2a", 0);
    mStartFlash->SetTaskPause(1);
    mFadeColor = atn::FadeColor::SetTask(this, 0, 0, 0);
    mFadeColor->SetTaskPause(1);
    mFadeCaptureState = FADE_CAPTURE_NONE;
    mFadeCaptureFrames = 0;
    mCaptureScheduled = 0;
    SequenceRoot::Create(this);
    PostSequence::Create(this);
    atn::TextAnimation::SetTask(this);

    atn::MindowsFolder* folder = mFolder.CreateFolder("Event");
    folder->AddBool("DebugCamera", &mDebugCamera, 0, 0);
    folder->AddBool("DebugInfoDisplay", &mDebugInfoDisplay, 0, 0);
    folder->AddBool("DrawViewEventSphere", &mDrawViewEventSphere, 0, 0);
    folder->AddBool("SimulateWave", &mSimulateWave, 0, 0);
    folder->AddBool("FixEventDelay", &mFixEventDelay, 0, 0);
    folder->AddInt("MAStartOffset", &mMultiAudioStartOffset, 0, 9999, 1, 0, 0);
    folder->AddInt("MAStartDelay", &mMultiAudioStartDelay, 0, 9999, 1, 0, 0);
    folder->AddInt("Draw2DMode", &mDraw2DMode, 0, 5, 1, 0, 0);
    atn::MindowsFolder* autoLightFix = folder->AddFolder("AutoLightFix");
    autoLightFix->AddInt("Type", &mAutoLightFix.mType, 0, 3, 1, 0, 0);
    autoLightFix->AddFloat("Ratio", &mAutoLightFix.mRatio, 0.0f, 1.0f, 0.1f, 0, 0);
    autoLightFix->AddFloat("KeyIntensity", &mAutoLightFix.mKeyIntensity, 0.0f, 1.0f, 0.1f, 0, 0);
    autoLightFix->AddFloat("AmbientIntensity", &mAutoLightFix.mAmbientIntensity, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddFloat("AcceptAnimeScale", &mAcceptAnime.mScale, 0.0f, 10.0f, 0.1f, 0, 0);
    folder->AddFloat("AcceptAnimeSpeed", &mAcceptAnime.mSpeed, 0.0f, 10.0f, 0.1f, 0, 0);
    folder->AddFloat("FastForwardSpeed", &mFastForwardSpeed, 1.0f, 100.0f, 0.1f, 0, 0);

    mCloudMap.LoadTexture("/data/texture/gm044_000a.texture");
    mCloudMap.mBlendMode = atn::CoverageMap::BLEND_MUL;
    mCloudMap.mCenter = atn::Vector2(0.0f, 0.0f);
    mCloudMap.mSize = atn::Vector2(0.0f, 0.0f);
    mCloudMapFadeIn = 1;
    mColorMatrix.mEnabled = 0;
    mColorMatrix.mRow[0] = atn::Vector4(1.0f, 0.0f, 0.0f, 0.0f);
    mColorMatrix.mRow[1] = atn::Vector4(0.0f, 1.0f, 0.0f, 0.0f);
    mColorMatrix.mRow[2] = atn::Vector4(0.0f, 0.0f, 1.0f, 0.0f);
    mColorMatrix.mRow[3] = atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f);
    mIsMoviePlaying = 0;
    mMapFrozen = 0;
    mPlayerFrozen = 0;
    mEnemyFrozen = 0;
    mNpcFrozen = 0;
    mCrowdFrozen = 0;
    mGradations[0] = atn::D2A_Task::SetTask(this, "/data/d2anime/ev_gradation.d2a", 0);
    mGradations[0]->SetTaskPause(1);
    mGradations[1] = atn::D2A_Task::SetTask(this, "/data/d2anime/ev_gradation.d2a", 0);
    mGradations[1]->SetTaskPause(1);
    mAcceptAnime.mAnime = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_aspect_event.d2a", 0);
    mAcceptAnime.mAnime->SetTaskPause(1);
    mAcceptAnime.mTargetPosition = atn::Vector3(atn::constant::VEC3_ZERO);
    mAcceptAnime.mScale = 5.0f;
    mAcceptAnime.mSpeed = 2.0f;
    mSeek = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_seek.d2a", 0);
    mSeek->SetTaskPause(1);
    mSeekOffset = atn::constant::VEC2_ZERO;
    mSeekOffsetGoal = atn::constant::VEC2_ZERO;
    mArrowAlpha = 0.0f;
    mSeekArrow = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_seek_arow.d2a", 0);
    mSeekArrow->SetTaskPause(1);
    mArrowDirection = atn::Vector3(0.0f, 0.0f, 1.0f);
    mPlayAcceptAnime = 0;
    if (Config::instance_->mPreloadEventMA == 0) {
        mMultiAudioStartOffset = 0;
    }
}

Manager::~Manager() {
    s_Instance = 0;
    ClearCurves();
    DeleteProcessors();
}

Manager* Manager::Create(atn::Task* parent) {
    if (s_Instance == 0) {
        s_Instance = new (MEMORY_TAG_4, "", "", 0) Manager(parent);
    }
    return s_Instance;
}

void Manager::DeleteSequences() {
    for (std::vector<Sequence*>::iterator it = mSequences.begin(); it != mSequences.end(); ++it) {
        (*it)->DeleteTask();
    }
    mSequences.clear();
    for (int i = 0; i < 16; i++) {
        mRunningSequences[i] = 0;
    }
    mSequence = 0;
}

void Manager::StartPreloadVoice() {
    if (Config::instance_->mPreloadEventVoice != 0 && atn::AudioDevice::Order() != 0 &&
        atn::AudioDevice::Order()->IsOpen()) {
        if (mSequence != 0 && mSequence->GetId() == db::EVENT_STAFF_ROLL) {
            return;
        }
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->CancelVoices(0, 0);
        }
        mVoiceIndex = -1;
        if (mVoiceActions.size() != 0) {
            PreloadNextVoice(mVoiceActions[0].mAction, 1);
        }
        mPreloadsVoice = 1;
    }
}

void Manager::EndPreloadVoice() {
    CancelPreloadedVoice();
    mPreloadsVoice = 0;
}

Sequence* Manager::GetSequence(int id) {
    if (mSequence != 0 && id == mSequence->GetId()) {
        return mSequence;
    }
    for (int i = 0; i < (int)mSequences.size(); i++) {
        Sequence* sequence = mSequences[i];
        if (id == sequence->GetId()) {
            return sequence;
        }
    }
    return 0;
}

Sequence* Manager::AddSequence() {
    Sequence* sequence = Sequence::SetTask(SequenceRoot::instance_);
    mSequences.push_back(sequence);
    return sequence;
}

int Manager::Request(int id) {
    if (GetSequence(id) == 0) {
        db::Event::Table::Entry* entry = db::Event::Table::Instance()->GetEntryById(id);
        if (entry == 0) {
            return 0;
        }
        char fileName[256];
        sprintf(fileName, "event2/%s.event", entry->mName.c_str());
        Sequence* sequence = AddSequence();
        sequence->mId = id;
        sequence->Import(fileName, 0);
    }
    return 1;
}

int Manager::Prepare(int id, int wait) {
    if (wait && !mPrepareRequests.full()) {
        mPrepareRequests.push_back(PrepareData(id));
    } else {
        Sequence* sequence = GetSequence(id);
        if (sequence == 0) {
            return 0;
        }
        sequence->Prepare();
    }
    return 1;
}

void Manager::PrepareSound(int id) {
    Sequence* sequence = GetSequence(id);
    if (sequence != 0 && sequence->mFlag.mSoundPrepared != 1 &&
        (sequence->mType == Event::Sequence::TYPE_MAIN || sequence->mType == Event::Sequence::TYPE_IN_GAME)) {
        if (Config::instance_->mPreloadEventMA != 0) {
            mMultiAudioName.clear();
            mMultiAudioResumeDelayed = 0;
            PrepareMultiAudio(sequence, 0, 0, 0);
        }
        s_Instance->CreateVoiceList(sequence);
        s_Instance->StartPreloadVoice();
        sequence->mFlag.mSoundPrepared = 1;
    }
}

int Manager::Play(int id, atn::Vector3 position, float rotation, int notifyFlag) {
    Sequence* sequence = GetSequence(id);
    if (sequence == 0) {
        return 0;
    }
    if (sequence->mType == Event::Sequence::TYPE_MAIN || sequence->mType == Event::Sequence::TYPE_IN_GAME) {
        if (mSequence != 0) {
            return 0;
        }
        mCommands.clear();
        AddCommand(COMMAND_END_SKIP, 0);
        mSequence = sequence;
        mActiveCamera = 0;
        mPreCamIndex = 0;
        mShowSeek = 0;
        mSeekEndFrames = 0;
        mIsTargetSeen = 0;
        if (sequence->mType == Event::Sequence::TYPE_MAIN) {
            if (BattleTask::instance_ != 0) {
                BattleTask::instance_->ClearBullets();
            }
            if (SkillEffectManager::instance_ != 0) {
                SkillEffectManager::instance_->FinishAll(0);
            }
            atn::EffectManager::instance_->KillKind(0);
            atn::EffectManager::instance_->KillKind(3);
            atn::EffectManager::instance_->KillKind(5);
        }
        PrepareSound(id);
        for (int i = 0; i < (int)sequence->mCuts.size(); i++) {
            Cut* cut = sequence->GetCut(i);
            if (sequence->mFlag.mCEvent == 1) {
                cut->mSkip = Event::Cut::SKIP_NONE;
            } else if (sequence->mMovies.GetCount() > 0) {
                if (cut->mSkip != Event::Cut::SKIP_NONE) {
                    cut->mSkip = Event::Cut::SKIP_ALL;
                }
            } else if (cut->mSkip == Event::Cut::SKIP_NEXT || cut->mSkip == Event::Cut::SKIP_ALL) {
                cut->mSkip = Event::Cut::SKIP_FAST;
            }
            if ((id == db::EVENT_LANDMARK_FOUNTAIN || id == db::EVENT_ROBE_MAN) &&
                cut->mSkip != Event::Cut::SKIP_NONE) {
                cut->mSkip = Event::Cut::SKIP_NONE;
            }
        }
        if (mBlackMaskEnds != 0) {
            mBlackMaskEnds = 0;
        }
    } else {
        AddRunningSequence(sequence);
    }
    sequence->SetCurrentCutIndex(sequence->GetCutIndex(sequence->FindCut(sequence->mStartCut)));
    sequence->mNotifyFlag = notifyFlag;
    sequence->Play();
    for (atn::static_deque<PrepareData, 8>::iterator it = mPrepareRequests.begin(); it != mPrepareRequests.end();
         ++it) {
        if (id == it->mId) {
            mPrepareRequests.erase(it);
            break;
        }
    }
    return 1;
}

int Manager::Stop(int id, int keepActors) {
    Sequence* sequence = GetSequence(id);
    if (sequence == 0) {
        return 0;
    }
    if (sequence->mType == Event::Sequence::TYPE_MAIN || sequence->mType == Event::Sequence::TYPE_IN_GAME) {
        mSequence = 0;
        mCommands.clear();
        if (mSequence == 0) {
            if (!keepActors) {
                if (mHasMultiAudio != 0 || mPausedSounds != 0) {
                    if (mPausedSounds & PAUSED_BY_ACTION) {
                        ResumeSounds(sequence, 60);
                    } else {
                        ResumeSounds(sequence, 15);
                    }
                }
                StopMultiAudio(60);
            }
            EndPreloadVoice();
            ClearVoiceList();
        }
    } else {
        RemoveRunningSequence(sequence);
    }
    if (keepActors) {
        int id = sequence->GetId();
        Sequence* found = GetSequence(id);
        if (found != 0 &&
            (found->mType == Event::Sequence::TYPE_MAIN || found->mType == Event::Sequence::TYPE_IN_GAME)) {
            mStoppedId = id;
        }
    }
    sequence->Stop(keepActors);
    sequence->Execute();
    sequence->RequestRelease(keepActors);
    return 1;
}

int Manager::IsPrepared(int id) {
    Sequence* sequence = GetSequence(id);
    if (sequence == 0) {
        return 1;
    }
    return sequence->GetState() >= Event::Sequence::STATE_UNPREPARED ||
           sequence->GetState() == Event::Sequence::STATE_ERROR;
}

int Manager::IsPlaying(int id) {
    Sequence* sequence = GetSequence(id);
    if (sequence == 0) {
        return 0;
    }
    return sequence->GetState() == Event::Sequence::STATE_PLAYING;
}

int Manager::IsFinished(int id) {
    Sequence* sequence = GetSequence(id);
    if (sequence == 0) {
        return 1;
    }
    return sequence->IsFinished() || sequence->GetState() == Event::Sequence::STATE_ERROR;
}

int Manager::IsMain(int id) {
    Sequence* sequence = GetSequence(id);
    if (sequence == 0) {
        return 1;
    }
    return sequence->mType == Event::Sequence::TYPE_MAIN;
}

int Manager::IsInGame(int id) {
    Sequence* sequence = GetSequence(id);
    if (sequence == 0) {
        return 1;
    }
    return sequence->mType == Event::Sequence::TYPE_IN_GAME;
}

int Manager::IsCEvent(int id) {
    Sequence* sequence = GetSequence(id);
    if (sequence == 0) {
        return 1;
    }
    return sequence->mFlag.mCEvent;
}

int Manager::EndStoppedSequence() {
    if (mStoppedId > 0) {
        const int& id = mStoppedId;  // inferred: a reference, the game reads the member a second time
        Sequence* sequence = GetSequence(id);
        if (sequence != 0) {
            if (mHasMultiAudio != 0 || mPausedSounds != 0) {
                if (mPausedSounds & PAUSED_BY_ACTION) {
                    ResumeSounds(sequence, 60);
                } else {
                    ResumeSounds(sequence, 15);
                }
            }
            StopMultiAudio(60);
            sequence->RestoreKeptActors();
            sequence->RequestActorRelease();
            if (sequence == mSequence) {
                mSequence = 0;
            }
        }
        mStoppedId = 0;
        return 1;
    }
    return 0;
}

int Manager::AdvanceFadeCapture(int frame) {
    mFadeCaptureFrames = frame;
    if (mFadeCaptureState == FADE_CAPTURE_NONE) {
        mFadeCaptureState = FADE_CAPTURE_REQUESTED;
    } else if (mFadeCaptureState == FADE_CAPTURE_READY) {
        mFadeCaptureState = FADE_CAPTURE_START;
    }
    return mFadeCaptureState;
}

void Manager::StartScheduledCapture() {
    if (mCaptureScheduled != 0) {
        if (mFadeCaptureState == FADE_CAPTURE_NONE) {
            mFadeCaptureState = FADE_CAPTURE_REQUESTED;
        } else if (mFadeCaptureState == FADE_CAPTURE_READY) {
            mFadeCaptureState = FADE_CAPTURE_START;
        }
        if (mFadeCaptureState == FADE_CAPTURE_START) {
            mCaptureScheduled = 0;
        }
    }
}

void Manager::UpdateFadeCapture() {
    atn::FadeCapture* fade = GameTask::instance_ != 0 ? GameTask::instance_->mFadeCapture : mFadeCapture;
    if (mFadeCaptureState == FADE_CAPTURE_REQUESTED) {
        fade->SetHold(0);
        fade->mStart = 0;
        fade->mColorStart = 0xFFFFFFFF;
        fade->mColorEnd = 0x00FFFFFF;
        fade->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
        fade->mDuration = mFadeCaptureFrames;
        fade->mStep = 1;
        fade->CaptureScreen();
        mFadeCaptureState = FADE_CAPTURE_READY;
    } else if (mFadeCaptureState == FADE_CAPTURE_START) {
        fade->MeltTask();
        fade->mTime = 0;
        fade->mDepth = -100.0f;
        fade->mActive = 1;
        mFadeCaptureState = FADE_CAPTURE_FADING;
    } else if (mFadeCaptureState == FADE_CAPTURE_FADING) {
        fade->mStep = (int)(0.2f + GetFrameStep());
        if (fade->IsEnd()) {
            fade->mStep = 1;
            fade->mActive = 0;
            mFadeCaptureState = FADE_CAPTURE_NONE;
        }
    }
}

void Manager::StartFadeColor(int duration, unsigned int colorStart, unsigned int colorEnd) {
    mFadeColor->mDuration = duration;
    mFadeColor->mColorStart = colorStart;
    mFadeColor->mColorEnd = colorEnd;
    mFadeColor->mTime = 0;
    mFadeColor->mActive = 1;
    mFadeColor->mStart = 0;
}

void Manager::ScheduleCapture(int frame) {
    if (frame > 0) {
        mCaptureScheduled = 1;
        mFadeCaptureFrames = frame;
    }
}

void Manager::SetFadeColorDepth(float depth) {
    mFadeColor->mDepth = depth;
}

void Manager::EndFadeColor() {
    mFadeColor->mActive = 0;
}

void Manager::PauseFades(int pause) {
    if (mFadeColor != 0) {
        mFadeColor->SetTaskPause(pause);
    }
    if (mFadeCapture != 0) {
        mFadeCapture->SetTaskPause(pause);
    }
}

void Manager::SkipSequence() {
    Sequence* sequence = GetCurrentSequence();
    if (sequence != 0) {
        sequence->SkipToEnd();
        Stop(sequence->GetId(), 0);
        sequence->SetState(Sequence::STATE_FINISHED);
        EndMovie();
    }
}

void Manager::SetSpeed(float speed) {
    mFrameStep = speed;
    atn::RenderConfig::instance_->SetFrameStep(speed);
}

void Manager::AddCommand(int command, int now) {
    if (command == COMMAND_SKIP && Config::instance_->mIsDemo != 0 && mSequence != 0 &&
        mSequence->mId == db::EVENT_RETURN_TO_ABYSS) {
        GameTask::instance_->StartFadeColor(-1, 0, 0, 0.0f);
        mSequence->SetState(Sequence::STATE_PAUSE);
        return;
    }
    mCommands.push_back(command);
    if (now) {
        ExecCommands();
    }
}

// Passed to boost::bind; the name is descriptive.
static void StopSoundHandle(atn::SoundCore& core, int fadeFrames) {
    core.mHandle.Stop(fadeFrames);
}

void Manager::StartSkip() {
    atn::RenderConfig::MBlur motionBlur;
    motionBlur.mEnabled = 1;
    motionBlur.mDebug = 0;
    motionBlur.mFrozen = 0;
    motionBlur.mScale = 1.0f;
    motionBlur.mShift = 0.0f;
    atn::RenderConfig::instance_->SetMotionBlur(motionBlur);
    SetSpeed(mFastForwardSpeed);
    mSkip = 1;
    if (strlen(mMultiAudioName.c_str()) != 0) {
        StopMultiAudio(30);
        mMultiAudioPrepared = 0;
    }
    atn::SoundManager::instance_->ForEachPlayerSound(boost::bind(StopSoundHandle, _1, 10),
                                                     atn::SoundManager::PLAYER_VOICE);
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->CancelVoices(1, 0);
    }
}

void Manager::ExecCommands() {
    while (!mCommands.empty()) {
        int command = mCommands.front();
        mCommands.pop_front();
        if (command == COMMAND_SKIP_SEQUENCE) {
            SkipSequence();
        } else if (command == COMMAND_SKIP) {
            Sequence* sequence = GetCurrentSequence();
            if (sequence != 0 && sequence->mType == Event::Sequence::TYPE_MAIN &&
                sequence->GetState() == Event::Sequence::STATE_PLAYING) {
                switch (sequence->GetCurrentCut()->mSkip) {
                case Event::Cut::SKIP_NEXT: {
                    Sequence* current = GetCurrentSequence();
                    if (current != 0) {
                        current->SkipCurrentCut();
                    }
                    break;
                }
                case Event::Cut::SKIP_ALL:
                    SkipSequence();
                    break;
                case Event::Cut::SKIP_FAST:
                    StartSkip();
                    break;
                }
                Cut* cut = sequence->GetCurrentCut();
                atn::SoundManager::instance_->StopCategory(atn::SoundManager::CATEGORY_EVENT, 10,
                                                           cut->mSkip == Event::Cut::SKIP_FAST);
            }
        } else if (command == COMMAND_END_SKIP) {
            if (mSkip != 0) {
                atn::RenderConfig::instance_->SetMotionBlur(mBackup.mMotionBlur);
                SetSpeed(1.0f);
                mSkip = 0;
                Sequence* sequence = GetCurrentSequence();
                if (strlen(mMultiAudioName.c_str()) != 0) {
                    if (sequence == 0 || sequence->GetId() != db::EVENT_EMBRACE || sequence->GetCurrentCut() == 0 ||
                        (sequence->GetCurrentCut()->GetId() != Cut::CUT_EMBRACE_08 &&
                         sequence->GetCurrentCut()->GetId() != Cut::CUT_EMBRACE_09)) {
                        PrepareResumeMultiAudio(60);
                    }
                }
            }
        }
    }
}

CharaTask* Manager::CreateChara(int kind, int charaId, const atn::Vector3& position, float rotation) {
    if (charaId >= db::CHARA_ID_PARTY_FIRST && charaId <= db::CHARA_ID_PARTY_LAST) {
        charaId = db::GetCharaIdFromPlayerType(Inventory::instance_->GetPlayerOrder(charaId % 100));
    }
    CharaTask* chara;
    if (kind == CharaTask::TYPE_PLAYER) {
        chara = PlayerManager::instance_->GetFirstPlayer();
        if (mMaps.size() != 0) {
            chara->SetTaskPause(0);
        }
    } else {
        chara = NpcTask::SetTask(NpcManager::instance_, charaId);
        chara->SetType(kind);
        if (chara->GetParam() != 0) {
            for (int i = 0; i < 4; i++) {
                chara->EquipArms(chara->GetParam()->mArmsCategories[i], chara->GetParam()->mArmsNumbers[i], -1);
            }
        }
    }
    if (chara == 0) {
        return 0;
    }
    chara->SetPosition(position);
    chara->SetRotation(atn::Vector3(0.0f, rotation, 0.0f));
    chara->GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GRAVITY);
    chara->SetControlMode(CharaTask::CONTROL_MODE_MOTION);
    chara->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
    mCharas.push_back(chara);
    return chara;
}

int Manager::IsSceneReady() {
    if (mSceneRequest.mFrames >= 0) {
        return 0;
    }
    for (int i = 0; i < (int)mMaps.size(); i++) {
        if (!mMaps[i]->IsQueriedTask()) {
            return 0;
        }
    }
    for (int i = 0; i < (int)mCharas.size(); i++) {
        if (!mCharas[i]->IsQueriedTask()) {
            return 0;
        }
    }
    return 1;
}

MapTask* Manager::GetMap() {
    if (mMaps.size() != 0) {
        return mMaps[0];
    }
    return GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentMap() : 0;
}

void Manager::RequestMap(Sequence* sequence, unsigned int flags) {
    if (mSceneRequest.mMapNo[0] == sequence->GetMapInfo().mType &&
        mSceneRequest.mMapNo[1] == sequence->GetMapInfo().mId &&
        mSceneRequest.mMapNo[2] == sequence->GetMapInfo().mSub) {
        if (mSceneRequest.mMapNo[0] != MapTask::MAP_TYPE_TOWN) {
            flags |= CREATE_KEEP_MAP;
        }
    }
    if (flags != 0) {
        for (int i = 0; i < (int)mCharas.size(); i++) {
            mCharas[i]->DeleteTask();
        }
        mCharas.clear();
        if (!(flags & CREATE_KEEP_MAP)) {
            if (mScene != 0) {
                mScene->DeleteTask();
                mScene = 0;
            }
            for (int i = 0; i < (int)mMaps.size(); i++) {
                mMaps[i]->DeleteTask();
            }
            mMaps.clear();
        }
    }
    mSceneRequest.mFrames = 2;
    mSceneRequest.mSequence = sequence;
    mSceneRequest.mFlags = flags;
}

void Manager::Clear() {
    mPrepareRequests.clear();
    mCharas.clear();
    EndStoppedSequence();
}

static std::string GetTownBlockName(int id, int x, int y) {
    return atn::Format("map\\tw%02d\\tw%02d_%02d_%02d.map", id, id, x, y);
}

void Manager::CreateMap(Sequence* sequence, unsigned int flags) {
    int type = sequence->GetMapInfo().mType;
    int id = sequence->GetMapInfo().mId;
    int sub = sequence->GetMapInfo().mSub;
    const db::MapIDTable* table = db::GetMapIdTableFromId(type, id, sub);
    if ((flags & CREATE_SCENE) && (flags & CREATE_KEEP_MAP) == 0 && table != 0) {
        char fileName[0x100];
        char name[0x100];
        unsigned int size;
        MapTask::GetMapNameFromId(name, type, id, sub);
        sprintf(fileName, "/game_scene/%s.gs", name);
        char* file = atn::FileReadBuffer(fileName, size, false);
        mScene = GameScene::SetTask(this, type, id, sub);
        mScene->FreezeTask();
        mScene->LoadScene(file, size, 0);
        atn::FileFreeBuffer(file, false);
        if (type == MapTask::MAP_TYPE_TOWN && Config::instance_->mLoadTownSubScript != 0) {
            sprintf(fileName, "/game_scene/tw_subquest.gs");
            if (atn::FileExist(fileName)) {
                char* subFile = atn::FileReadBuffer(fileName, size, false);
                mScene->LoadScene(subFile, size, 1);
                atn::FileFreeBuffer(subFile, false);
            }
            sprintf(fileName, "/game_scene/tw_hintnpc.gs");
            if (atn::FileExist(fileName)) {
                char* subFile = atn::FileReadBuffer(fileName, size, false);
                mScene->LoadScene(subFile, size, 2);
                atn::FileFreeBuffer(subFile, false);
            }
        }
        if (GimmickManager::instance_ == 0) {
            GimmickManager::SetTask(this);
        }
        mScene->CreateGimmicks();
    }
    if ((flags & CREATE_MAP) && (flags & CREATE_KEEP_MAP) == 0 && table != 0 && (flags & CREATE_NO_MAP) == 0) {
        const atn::static_vector<MapTask*, 64>& maps = MapManager::GetInstance()->GetMaps();
        for (int i = 0; i < (int)maps.size(); i++) {
            MapManager::GetInstance()->RemoveMap(maps[i]);
        }
        if (type == MapTask::MAP_TYPE_TOWN) {
            std::string fileName = atn::Format("database\\map\\tw%02d_%02d.twn", id, sub);
            mMaps.push_back(MapTask::SetTask(this, fileName.c_str()));
            mMaps[0]->SetMapType(type);
            mMaps[0]->mId = id;
            mMaps[0]->mSubId = sub;
            for (int i = 0; i < (int)(sequence->mTownBlocks.size() / 2); i++) {
                fileName = GetTownBlockName(id, sequence->mTownBlocks[i * 2 + 1], sequence->mTownBlocks[i * 2]);
                mMaps.push_back(MapTask::SetTask(this, fileName.c_str()));
            }
        } else {
            mMaps.push_back(MapTask::SetTask(this, type, id, sub));
        }
        if (atn::AudioDevice::Order() != 0) {
            atn::AudioDevice::Order()->ReleaseBankStatic();
            atn::AudioDevice::Order()->ReleaseBankAll();
            const char* groups[2] = {"GROUP_SYSTEM", "GROUP_PC001"};
            atn::AudioDevice::Order()->LoadBankStatic(groups, 2);
        }
        if (table != 0) {
            atn::SE::LoadBank(table->mSoundBank);
        }
        if (ColliAttrManager::instance_ == 0) {
            ColliAttrManager::SetTask(this);
        }
        ColliAttrManager::instance_->CreateColliAttrListFromMapID(type, id, sub);
        if (GameBgm::GetInstance() == 0) {
            GameBgm::SetTask(this);
        }
        if (GameVoice::instance_ == 0) {
            GameVoice::SetTask(this);
        }
    }
    if (flags & CREATE_PLAYER) {
        if (PlayerManager::instance_ == 0) {
            PlayerManager::SetTask(this);
        }
        if (Inventory::instance_ == 0) {
            Inventory::Initialize();
        }
        PlayerManager::instance_->CreatePlayer(type);
        CreateChara(CharaTask::TYPE_PLAYER, db::CHARA_ID_ELZA, atn::constant::VEC3_ZERO, 0.0f);
    }
    if (flags & CREATE_CHARAS) {
        if (NpcManager::instance_ == 0) {
            NpcManager::SetTask(this);
        }
        if (EnemyManager::instance_ == 0) {
            EnemyManager::SetTask(this);
        }
        if (FriendManager::instance_ == 0) {
            FriendManager::SetTask(this);
        }
        if (Inventory::instance_ == 0) {
            Inventory::Initialize();
        }
        GameScene* scene = mScene;
        if (scene != 0) {
            if (flags & CREATE_ONLY_ACTORS) {
                for (int i = 0; i < (int)scene->mNpcSetPointList.size(); i++) {
                    if (sequence->HasCharaActor(CharaTask::TYPE_NPC, scene->mNpcSetPointList[i].mId)) {
                        CharaTask* chara =
                            CreateChara(CharaTask::TYPE_NPC, scene->mNpcSetPointList[i].mCharaId,
                                        scene->mNpcSetPointList[i].mPosition,
                                        scene->mNpcSetPointList[i].mRotationY);
                        chara->SetScriptId(scene->mNpcSetPointList[i].mId);
                    }
                }
                for (int i = 0; i < (int)scene->GetEnemySetPointList().size(); i++) {
                    if (sequence->HasCharaActor(CharaTask::TYPE_ENEMY, scene->GetEnemySetPointList()[i].mId)) {
                        CharaTask* chara = CreateChara(CharaTask::TYPE_ENEMY, scene->GetEnemySetPointList()[i].mCharaId,
                                                       scene->GetEnemySetPointList()[i].mPosition,
                                                       scene->GetEnemySetPointList()[i].mRotationY);
                        chara->SetScriptId(scene->GetEnemySetPointList()[i].mId);
                    }
                }
                for (int i = 0; i < (int)scene->mFriendSetPointList.size(); i++) {
                    if (sequence->HasCharaActor(CharaTask::TYPE_FRIEND, scene->mFriendSetPointList[i].mId)) {
                        CharaTask* chara = CreateChara(CharaTask::TYPE_FRIEND, scene->mFriendSetPointList[i].mCharaId,
                                                       scene->mFriendSetPointList[i].mPosition,
                                                       scene->mFriendSetPointList[i].mRotationY);
                        chara->SetScriptId(scene->mFriendSetPointList[i].mId);
                    }
                }
            } else {
                for (int i = 0; i < (int)scene->mNpcSetPointList.size(); i++) {
                    CharaTask* chara =
                        CreateChara(CharaTask::TYPE_NPC, scene->mNpcSetPointList[i].mCharaId,
                                    scene->mNpcSetPointList[i].mPosition,
                                    scene->mNpcSetPointList[i].mRotationY);
                    chara->SetScriptId(scene->mNpcSetPointList[i].mId);
                }
                for (int i = 0; i < (int)scene->GetEnemySetPointList().size(); i++) {
                    CharaTask* chara = CreateChara(CharaTask::TYPE_ENEMY, scene->GetEnemySetPointList()[i].mCharaId,
                                                   scene->GetEnemySetPointList()[i].mPosition,
                                                   scene->GetEnemySetPointList()[i].mRotationY);
                    chara->SetScriptId(scene->GetEnemySetPointList()[i].mId);
                }
                for (int i = 0; i < (int)scene->mFriendSetPointList.size(); i++) {
                    CharaTask* chara =
                        CreateChara(CharaTask::TYPE_FRIEND, scene->mFriendSetPointList[i].mCharaId,
                                    scene->mFriendSetPointList[i].mPosition,
                                    scene->mFriendSetPointList[i].mRotationY);
                    chara->SetScriptId(scene->mFriendSetPointList[i].mId);
                }
            }
        }
    }
}

void Manager::UpdateBlackMask() {
    Sequence* sequence = GetCurrentSequence();
    Cut* cut = sequence != 0 ? sequence->GetCurrentCut() : 0;
    if (cut != 0 && sequence->GetState() == Event::Sequence::STATE_PLAYING) {
        if (cut->mCinematic != 0 && mBlackMask->IsFreezeTask()) {
            if (mBlackMask->IsFreezeTask() != 0) {
                mBlackMask->SetTimer(1.0f);
                mBlackMask->SetTimerStep(1.0f);
                mBlackMask->MeltTask();
            }
        } else if (cut->mCinematic == 0 && IsBlackMaskActive()) {
            if (mBlackMaskEnds == 0) {
                mBlackMaskEnds = 1;
                mBlackMaskDelay = 5;
            }
        }
    }
    if (IsBlackMaskActive() && mBlackMask->GetTimerStep() < 0.0f && mBlackMask->GetTimer() <= 1.0f) {
        mBlackMask->FreezeTask();
    }
    if (mBlackMaskEnds != 0) {
        if (mBlackMaskDelay == -1) {
            mBlackMaskEnds = 0;
            mBlackMask->SetTimerStep(-1.0f);
        } else {
            mBlackMaskDelay--;
        }
    }
}

int Manager::IsBlackMaskActive() {
    return !mBlackMask->IsFreezeTask();
}

int Manager::IsBlackMaskShown() {
    return IsBlackMaskActive() && mBlackMask->GetTimerStep() >= 0.0f;
}

void Manager::EndBlackMask(int now) {
    if (now == 0) {
        if (mBlackMaskEnds == 0) {
            mBlackMaskEnds = 1;
            mBlackMaskDelay = 5;
        }
    } else {
        mBlackMask->SetTimer(0.0f);
        mBlackMask->FreezeTask();
        mBlackMaskEnds = 0;
        mBlackMaskDelay = -1;
    }
}

void Manager::StartFlash() {
    if (mStartFlash->IsFreezeTask()) {
        mStartFlash->SetTimer(0.0f);
        mStartFlash->SetTimerStep(1.0f);
        mStartFlash->MeltTask();
        atn::RenderConfig::DamageEffect param;
        param.mDebug = atn::RenderConfig::instance_->GetDamage().mDebug;
        param.mEnabled = 1;
        param.mAngle = 0.0f;
        param.mColor.Set(0.7f, 0.9f, 0.95f, 1.0f);
        param.mScale = -2.0f;
        param.mZoom = 0.05f;
        atn::RenderConfig::instance_->SetDamage(param);
    }
}

void Manager::EndFlash() {
    if (!mStartFlash->IsFreezeTask()) {
        mStartFlash->FreezeTask();
        mFlashEndState = FLASH_END_WAIT;
    }
}

void Manager::ShowSeek(int value) {
    mShowSeek = value;
    if (value != 0) {
        mSeekEndFrames = 0;
    }
}

void Manager::StartFlashEnd() {
    if (mFlashEndState == FLASH_END_WAIT) {
        atn::RenderConfig::DamageEffect param = atn::RenderConfig::instance_->GetDamage();
        if (param.mEnabled == 0) {
            mFlashEndState = FLASH_END_NONE;
            return;
        }
        mFlashEndState = FLASH_END_RUN;
        mFlashEndFrame = mSequence->mFrame;
        if (mPlayAcceptAnime != 0) {
            atn::SE::Play("SE_UICOM_011", 1.0f, 0, -1);
            mAcceptAnime.mAnime->FreezeTask();
            atn::Vector2 position(320.0f, 224.0f);
            atn::Vector2 scale(mAcceptAnime.mScale, mAcceptAnime.mScale);
            mAcceptAnime.mAnime->mData.mVars.SetVariablePos("basePos", position.x, 0);
            mAcceptAnime.mAnime->mData.mVars.SetVariablePos("basePos", position.y, 1);
            mAcceptAnime.mAnime->mData.mVars.SetVariablePos("basePos", scale.x, 2);
            mAcceptAnime.mAnime->mData.mVars.SetVariablePos("basePos", scale.y, 3);
            mAcceptAnime.mAnime->SetTimerStep(mAcceptAnime.mSpeed);
            mAcceptAnime.mAnime->SetTimer(0.0f);
            mAcceptAnime.mAnime->SetLoop(0);
            mAcceptAnime.mAnime->MeltTask();
            mPlayAcceptAnime = 0;
        }
    }
}


void Manager::UpdateFlashEnd() {
    if (mFlashEndState == FLASH_END_RUN) {
        float time = mSequence->mFrame - mFlashEndFrame;
        atn::RenderConfig::DamageEffect param = atn::RenderConfig::instance_->GetDamage();
        if (param.mEnabled == 0) {
            mFlashEndState = FLASH_END_NONE;
            return;
        }
        param.mZoom = atn::Lerp(0.05f, -0.6f, MIN(MAX(time / 20.0f, 0.0f), 1.0f));
        if (time >= 20.0f) {
            mFlashEndState = FLASH_END_NONE;
            param.mEnabled = 0;
        }
        atn::RenderConfig::instance_->SetDamage(param);
    }
}

// Functions for MapManager::ForEachArea, names descriptive. The second argument is the data of the caller.
static void SaveAreaBackup(MapArea* area, void* data) {
    Manager::BackupData* backups = (Manager::BackupData*)data;
    Manager::SceneBackup backup;
    backup.Get(&area->mScene);
    backup.mArea = area->mNameCrc;
    backups->mAreas.push_back(backup);
}

// Data of RestoreAreaBackup and RestoreAreaSurroundLight.
struct AreaRestore {
    AreaRestore(Manager::BackupData* backups) : mBackups(backups), mIndex(0), mLerp(false) {}  // 0x80483E80
    AreaRestore(Manager::BackupData* backups, float rate)                                   // 0x80487BB4
        : mBackups(backups), mIndex(0), mLerp(true), mRate(rate) {}

    Manager::BackupData* mBackups;  // +0x00
    int mIndex;                  // +0x04: used by RestoreAreaSurroundLight
    bool mLerp;                  // +0x08
    float mRate;                 // +0x0C
};

static void RestoreAreaBackup(MapArea* area, void* data) {
    AreaRestore* restore = (AreaRestore*)data;
    for (unsigned int i = 0; i < restore->mBackups->mAreas.size(); i++) {
        if (area->mNameCrc == restore->mBackups->mAreas[i].mArea) {
            if (restore->mLerp) {
                restore->mBackups->mAreas[i].SetLerp(&area->mScene, restore->mRate);
            } else {
                restore->mBackups->mAreas[i].Set(&area->mScene);
            }
            return;
        }
    }
}

static void SetAreaCloudMap(MapArea* area, void* data) {
    area->mScene.SetCloudMap((atn::CoverageMap*)data);
    area->mScene.mCloudTargets = -1;
}

// Data of BlendAreaColorMatrix.
struct ColorMatrixBlend {
    ColorMatrixBlend(atn::RenderConfig::ColorMatrix& param, float rate) {
        mIndex = 0;
        mRate = rate;
        mParam = param;
        mAreas.clear();
    }

    std::vector<atn::RenderConfig::ColorMatrix> mAreas;  // +0x00
    int mIndex;                                 // +0x0C
    atn::RenderConfig::ColorMatrix mParam;               // +0x10
    float mRate;                                // +0x60
};

static void BlendAreaColorMatrix(MapArea* area, void* data) {
    ColorMatrixBlend* blend = (ColorMatrixBlend*)data;
    if (blend->mIndex < (int)blend->mAreas.size()) {
        atn::RenderConfig::ColorMatrix param = blend->mAreas[blend->mIndex];
        atn::RenderConfig::ColorMatrix target = blend->mParam;
        float rate = blend->mRate;
        for (int i = 0; i < 4; i++) {
            param.mRow[i].x = atn::Blend(param.mRow[i].x, target.mRow[i].x, rate);
            param.mRow[i].y = atn::Blend(param.mRow[i].y, target.mRow[i].y, rate);
            param.mRow[i].z = atn::Blend(param.mRow[i].z, target.mRow[i].z, rate);
            param.mRow[i].w = atn::Blend(param.mRow[i].w, target.mRow[i].w, rate);
        }
        area->mScene.SetColorMatrix(param);
        blend->mIndex++;
    }
}

static void SetAreaSunLight(MapArea* area, void* data) {
    atn::Light* source = (atn::Light*)data;
    atn::Light* light = area->mScene.GetLight(0);
    light->SetDirection(source->GetDirection());
    light->SetColor(source->GetColor());
}

static void SetAreaGodRay(MapArea* area, void* data) {
    atn::RenderConfig::GodRay* source = (atn::RenderConfig::GodRay*)data;
    area->mScene.GetGodRay().mColor = source->mColor;
    area->mScene.GetGodRay().mBlurHeight = source->mBlurHeight;
    area->mScene.GetGodRay().mBlurWidth = source->mBlurWidth;
}

static void SetAreaSurroundLight(MapArea* area, void* data) {
    area->mScene.mLightSurround = *(atn::Color*)data;
}

static void RestoreAreaSurroundLight(MapArea* area, void* data) {
    AreaRestore* restore = (AreaRestore*)data;
    if (restore->mIndex < (int)restore->mBackups->mAreas.size()) {
        atn::Color color = restore->mBackups->mAreas[restore->mIndex].mSurround;
        area->mScene.mLightSurround = color;
        restore->mIndex++;
    }
}

static void SetAreaAmbientLight(MapArea* area, void* data) {
    area->mScene.mAmbient = *(atn::Color*)data;
}

// The map of the game, or the first one without a game. Inlined in the next two functions; the name is descriptive.
static inline MapTask* GetCurrentMap() {
    MapTask* map = 0;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        map = GameTask::instance_->GetCurrentMap();
    }
    if (map == 0 && MapManager::instance_ != 0 && MapManager::instance_->GetMapCount() != 0) {
        map = MapManager::instance_->GetMap(0);
    }
    return map;
}

void Manager::SaveBackup() {
    if (GetBackup().mIsSaved != 0) {
        return;
    }
    atn::RenderConfig* config = atn::RenderConfig::instance_;
    if (config == 0) {
        return;
    }
    atn::RenderManager* manager = atn::RenderManager::instance_;
    if (manager != 0) {
        GetBackup().mBloom = config->GetBloom();
        GetBackup().mDof = config->GetDof();
        GetBackup().mMotionBlur = config->mMotionBlur;
        GetBackup().mDamage = config->GetDamage();
        config->SetDamage(atn::RenderConfig::DamageEffect());
        GetBackup().mRain = config->mRain;
        GetBackup().mMainScene.Get(manager->GetMainScene());
        GetBackup().mAreas.clear();
        MapManager::instance_->ForEachArea(SaveAreaBackup, &GetBackup());
        GetBackup().mCoverageMap = atn::RenderManager::instance_->GetMainScene()->mCloudMapOverride;
        MapTask* map = GetCurrentMap();
        if (map != 0) {
            GetBackup().mBrightness = map->mBrightness;
        }
        GetBackup().mBgmNumber = GameBgm::instance_ != 0 ? GameBgm::instance_->GetNumber() : -1;
        GetBackup().mBgmVolume = GameBgm::instance_ != 0 ? GameBgm::instance_->mCurrent.mVolume : 0.0f;
        GetBackup().mIsSaved = 1;
    }
}

void Manager::RestoreBackup(int changeBgm, int keep) {
    if (mBackup.mIsSaved == 0) {
        return;
    }
    atn::RenderConfig* config = atn::RenderConfig::instance_;
    if (config == 0) {
        return;
    }
    atn::RenderManager* manager = atn::RenderManager::instance_;
    if (manager != 0) {
        RestoreMotionBlur();
        config->SetBloom(mBackup.mBloom);
        config->SetDof(mBackup.mDof);
        config->SetDamage(mBackup.mDamage);
        config->mRain = mBackup.mRain;
        // Inferred: the order of the registers shows that a variable of the function held this 0.
        // The name is descriptive.
        bool isBlending = false;
        mBackup.mIsBlending = isBlending;
        mBackup.mMainScene.Set(manager->GetMainScene());
        AreaRestore restore(&mBackup);
        MapManager::instance_->ForEachArea(RestoreAreaBackup, &restore);
        RestoreBrightness();
        if (mSkip != 0) {
            SetSpeed(1.0f);
            mSkip = 0;
        }
        atn::RenderManager::instance_->GetMainScene()->SetCloudMap(mBackup.mCoverageMap);
        atn::TextAnimation::instance_->FadeOut(0);
        if (keep == 0) {
            RestoreSounds(changeBgm);
            mBackup.mIsSaved = 0;
        }
    }
}

void Manager::RestoreSounds(int changeBgm) {
    if (mBackup.mIsSaved == 0) {
        return;
    }
    if (changeBgm != 0 && mBackup.mBgmNumber != -1 && GameBgm::instance_ != 0) {
        GameBgm::instance_->ChangeBgm(mBackup.mBgmNumber, mBackup.mBgmVolume, 60, 1, 0);
    }
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->StopCategory(atn::SoundManager::CATEGORY_EVENT, 60, 0);
    }
    if (EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->SetMusicStopFlags(1, 4, 60);
        EnvSeManager::instance_->SetSoundStopFlags(1, 4, 60);
    }
    if (ColliAttrManager::instance_ != 0 && ColliAttrManager::instance_->mEnableSe == 0) {
        ColliAttrManager::instance_->mEnableSe = 1;
    }
    mBackup.mIsSaved = 0;
}

atn::RenderConfig::ColorMatrix* Manager::GetCurrentColorMatrix() {
    atn::Sphere sphere;
    sphere.mCenter = s_Instance->GetActiveCamera()->GetTarget();
    sphere.mRadius = 30.0f;
    atn::RenderConfig::ColorMatrix* param = &atn::RenderConfig::instance_->mColorMatrix;
    if (MapManager::instance_ != 0) {
        MapArea* area = MapManager::instance_->FindArea(sphere);
        if (area != 0) {
            *param = area->mScene.GetColorMatrix();
        }
    }
    return param;
}

void Manager::BlendColorMatrix(atn::RenderConfig::ColorMatrix& param, float rate) {
    ColorMatrixBlend blend(param, rate);
    for (int i = 0; i < (int)mBackup.mAreas.size(); i++) {
        blend.mAreas.push_back(mBackup.mAreas[i].mColorMatrix);
    }
    MapManager::instance_->ForEachArea(BlendAreaColorMatrix, &blend);
}

void Manager::SetSunLight(const atn::Vector3& direction, unsigned int argb) {
    atn::Light* light = atn::RenderManager::instance_->GetMainScene()->GetLight(0);
    light->SetDirection(direction);
    light->SetColor(atn::Color(argb));
    MapManager::instance_->ForEachArea(SetAreaSunLight, light);
}

// Removed by the linker. Reconstructed from the place of RenderManager::GetKeyLight (0x804848C4): it is inline
// (LastWorld_tools.rso has its own copy), so a function between SetSunLight and GetCurrentLight uses it. The name and
// the body are not proven.
atn::Light* Manager::GetSunLight() {
    return atn::RenderManager::Order()->GetKeyLight();
}

atn::Light Manager::GetCurrentLight() {
    s_Instance->GetMap();
    atn::Sphere sphere;
    sphere.mCenter = s_Instance->GetActiveCamera()->GetTarget();
    sphere.mRadius = 30.0f;
    MapArea* area = MapManager::instance_->FindArea(sphere);
    if (area != 0) {
        return *area->mScene.GetLight(0);
    }
    return *atn::RenderManager::instance_->GetKeyLight();
}

void Manager::SetAmbientLight(unsigned int argb) {
    atn::Color color(argb);
    MapManager::instance_->ForEachArea(SetAreaAmbientLight, &color);
}

void Manager::StartCloudMap() {
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(&mCloudMap);
    atn::Scene* scene = atn::RenderManager::instance_->GetMainScene();
    scene->mCloudTargets = -1;
    MapManager::instance_->ForEachArea(SetAreaCloudMap, &mCloudMap);
}

void Manager::SetCloudMap(atn::Vector2 size, atn::Vector2 center, float rate) {
    mCloudMapRate = rate;
    mCloudMap.mCenter.x = center.x;
    mCloudMap.mCenter.y = center.y;
    mCloudMap.mSize = size;
}

void Manager::UpdateCloudMap(atn::Vector2 size, atn::Vector2 center) {
    mCloudMap.mCenter.x = center.x;
    mCloudMap.mCenter.y = center.y;
    if (mCloudMapFadeIn != 0) {
        if (mCloudMap.mSize.x < size.x && mCloudMap.mSize.y < size.y) {
            mCloudMap.mSize += size * mCloudMapRate;
        } else {
            mCloudMap.mSize = size;
        }
    } else if (mCloudMap.mSize.x > 0.0f && mCloudMap.mSize.y > 0.0f) {
        mCloudMap.mSize -= size * mCloudMapRate;
    } else {
        // BUG: takes nothing away, the size stays below 0.
        mCloudMap.mSize -= size * 0.0f;
    }
}

void Manager::EndCloudMap() {
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(0);
    if (MapManager::instance_ != 0) {
        MapManager::instance_->ForEachArea(SetAreaCloudMap, 0);
    }
}

void Manager::RemoveLights() {
    int count = atn::LightList::instance_->mLights.size();
    for (int i = 0; i < count; i++) {
        atn::LightList::instance_->Remove(0);
    }
    mLightIds.clear();
}

// Numbers of the lights without one of their own.
enum {
    LIGHT_SPOT = -1,
    LIGHT_DIRECTIONAL = -2
};

void Manager::AddPointLight(int id, const atn::Vector3& position, float radius, unsigned int argb) {
    for (int i = 0; i < (int)mLightIds.size(); i++) {
        if (id == mLightIds[i]) {
            mLightIds.erase(mLightIds.begin() + i);
            atn::LightList::instance_->Remove(i);
            break;
        }
    }
    mLightIds.push_back(id);
    atn::Light light;
    light.SetPoint(position, radius, atn::Color(argb));
    atn::LightList::instance_->Add(light);
}

void Manager::AddSpotLight(const atn::Vector3& position, const atn::Vector3& direction, float length, float angle,
                           unsigned int argb) {
    for (int i = 0; i < (int)mLightIds.size(); i++) {
        if (mLightIds[i] == LIGHT_SPOT) {
            mLightIds.erase(mLightIds.begin() + i);
            atn::LightList::instance_->Remove(i);
            break;
        }
    }
    mLightIds.push_back(LIGHT_SPOT);
    atn::Light light;
    light.SetSpot(position, direction, length, angle, atn::Color(argb));
    atn::LightList::instance_->Add(light);
}

inline void Manager::RemoveDirectionalLight() {
    for (int i = 0; i < (int)mLightIds.size(); i++) {
        if (mLightIds[i] == LIGHT_DIRECTIONAL) {
            mLightIds.erase(mLightIds.begin() + i);
            atn::LightList::instance_->Remove(i);
            break;
        }
    }
}

void Manager::AddDirectionalLight(const atn::Vector3& direction, unsigned int argb) {
    RemoveDirectionalLight();
    mLightIds.push_back(LIGHT_DIRECTIONAL);
    atn::Light light;
    light.SetDirectional(direction, atn::Color(argb));
    atn::LightList::instance_->Add(light);
}

void Manager::SetGodRay(unsigned int argb, float blur) {
    atn::RenderConfig::GodRay& param = atn::RenderManager::instance_->GetMainScene()->GetGodRay();
    param.mColor = atn::Color(argb);
    param.mBlurWidth = blur;
    param.mBlurHeight = blur;
    MapManager::instance_->ForEachArea(SetAreaGodRay, &param);
}

void Manager::SetSurroundLight(unsigned int argb) {
    atn::Color& color = atn::RenderManager::instance_->GetMainScene()->GetLightSurround();
    color = atn::Color(argb);
    MapManager::instance_->ForEachArea(SetAreaSurroundLight, &color);
}

void Manager::RestoreSurroundLight() {
    AreaRestore restore(&mBackup);
    MapManager::instance_->ForEachArea(RestoreAreaSurroundLight, &restore);
}

void Manager::SetBrightness(unsigned int brightness) {
    if (brightness <= 3) {
        MapTask* map = GetCurrentMap();
        if (map != 0) {
            map->mBrightness = brightness;
        }
    }
}

void Manager::RestoreBrightness() {
    MapTask* map = GetCurrentMap();
    if (map != 0) {
        map->mBrightness = mBackup.mBrightness;
    }
}

bool Manager::Query() {
    if (GameTask::instance_ == 0 && mFadeCapture == 0) {
        mFadeCapture = atn::FadeCapture::SetTask(this, 10, 0xFFFFFFFF, 0x00FFFFFF, 0);
        mFadeCapture->SetTaskPause(1);
        mFadeCapture->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
    }
    if (!mBlackMask->IsQueriedTask()) {
        return false;
    }
    if (!mStartFlash->IsQueriedTask()) {
        return false;
    }
    if (!mFadeColor->IsQueriedTask()) {
        return false;
    }
    if (mFadeCapture != 0 && !mFadeCapture->IsQueriedTask()) {
        return false;
    }
    if (mCloudMap.IsLoading()) {
        return false;
    }
    if (!mGradations[0]->IsQueriedTask()) {
        return false;
    }
    if (!mGradations[1]->IsQueriedTask()) {
        return false;
    }
    if (!mSeek->IsQueriedTask()) {
        return false;
    }
    if (!mSeekArrow->IsQueriedTask()) {
        return false;
    }
    if (!mAcceptAnime.mAnime->IsQueriedTask()) {
        return false;
    }
    mBlackMask->SetTaskPause(0);
    mBlackMask->FreezeTask();
    mBlackMask->SetLoop(0);
    mStartFlash->SetTaskPause(0);
    mStartFlash->FreezeTask();
    mStartFlash->SetLoop(0);
    mFadeColor->SetTaskPause(0);
    mFadeColor->mActive = 0;
    mGradations[0]->SetTaskPause(0);
    mGradations[0]->FreezeTask();
    mGradations[0]->SetLoop(0);
    mGradations[1]->SetTaskPause(0);
    mGradations[1]->FreezeTask();
    mGradations[1]->SetLoop(0);
    mAcceptAnime.mAnime->SetTaskPause(0);
    mAcceptAnime.mAnime->FreezeTask();
    mAcceptAnime.mAnime->SetLoop(0);
    if (mFadeCapture != 0) {
        mFadeCapture->SetTaskPause(0);
        mFadeCapture->FreezeTask();
        mFadeCapture->mFreezeAtEnd = 1;
    }
    mSeek->SetTaskPause(0);
    mSeek->SetLoop(0);
    mSeek->FreezeTask();
    mSeekArrow->SetTaskPause(0);
    mSeekArrow->SetLoop(1);
    mSeekArrow->FreezeTask();
    return true;
}

void Manager::Execute() {
    if (mBackup.mIsBlending != 0) {
        mBackup.mBlendRate -= 0.1f;
        if (mBackup.mBlendRate <= 0.0f) {
            mBackup.mMainScene.Set(atn::RenderManager::Order()->GetMainScene());
            AreaRestore restore(&mBackup);
            MapManager::GetInstance()->ForEachArea(RestoreAreaBackup, &restore);
            mBackup.mIsBlending = 0;
        } else {
            mBackup.mMainScene.SetLerp(atn::RenderManager::Order()->GetMainScene(), mBackup.mBlendRate);
            AreaRestore restore(&mBackup, mBackup.mBlendRate);
            MapManager::GetInstance()->ForEachArea(RestoreAreaBackup, &restore);
        }
    }
    if (mSceneRequest.mSequence != 0 && mSceneRequest.mFrames >= 0) {
        if (mSceneRequest.mFrames == 0) {
            mSceneRequest.mMapNo[0] = mSceneRequest.mSequence->GetMapInfo().mType;
            mSceneRequest.mMapNo[1] = mSceneRequest.mSequence->GetMapInfo().mId;
            mSceneRequest.mMapNo[2] = mSceneRequest.mSequence->GetMapInfo().mSub;
            CreateMap(mSceneRequest.mSequence, mSceneRequest.mFlags);
        }
        mSceneRequest.mFrames--;
    }
    if (mShowSeek != 0) {
        mSeek->MeltTask();
        mSeekArrow->MeltTask();
        mSeekFrames++;
        atn::Vector2 stick = atn::constant::VEC2_ZERO;
        if (atn::Pad::GetInstance() != 0) {
            stick.x = -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
            stick.y = atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
        }
        if (mIsTargetSeen != 0) {
            mSeek->SetVariableFloat("colorR", 195.0f);
            mSeek->SetVariableFloat("colorG", 65.0f);
            mSeek->SetVariableFloat("colorB", 80.0f);
            mSeek->SetTimerStep(1.0f);
            mSeekOffsetGoal = atn::constant::VEC2_ZERO;
        } else {
            mSeek->SetVariableFloat("colorR", 104.0f);
            mSeek->SetVariableFloat("colorG", 121.0f);
            mSeek->SetVariableFloat("colorB", 166.0f);
            mSeek->SetTimerStep(-1.0f);
            mSeekOffsetGoal = stick * -6.0f;
        }
        mSeekOffset = atn::Lerp(mSeekOffset, mSeekOffsetGoal, 0.1f);
        mSeek->SetVariablePos("centerPos", mSeekOffset.x, 0);
        mSeek->SetVariablePos("centerPos", mSeekOffset.y, 1);
        mSeekArrow->SetVariablePos("centerPos", 320.0f + mSeekOffset.x, 0);
        mSeekArrow->SetVariablePos("centerPos", 224.0f + mSeekOffset.y, 1);
        atn::Vector3 direction(0.0f, 0.0f, 1.0f);
        if (mSeekFrames >= 150) {
            if (mIsTargetSeen != 0) {
                mArrowAlpha = MAX(0.0f, mArrowAlpha - 0.1f);
            } else {
                mArrowAlpha = MIN(1.0f, mArrowAlpha + 0.1f);
                const atn::Camera& camera = atn::RenderManager::Order()->GetCamera();
                atn::Vector3 front = camera.GetDirection();
                direction = mTargetSphere.mCenter - camera.GetPosition();
                if (direction.IsZero()) {
                    direction.Set(0.0f, 0.0f, 1.0f);
                }
                direction.Normalize();
                atn::Matrix3x4 matrix = atn::RotMatrixY(atn::GetRotationFromDirection(front).y);
                direction = direction - front;
                direction.Transform(atn::GetInverse(matrix));
                direction.z = 0.0f;
                if (direction.IsZero()) {
                    direction.Set(0.0f, 1.0f, 0.0f);
                }
                direction.Normalize();
                direction.Set(-direction.x, 0.0f, direction.y);
            }
        } else {
            mArrowAlpha = MAX(0.0f, mArrowAlpha - 0.1f);
        }
        mSeekArrow->SetVariableFloat("arrowA", mArrowAlpha);
        mArrowDirection = atn::Lerp(mArrowDirection, direction, 0.15f);
        float angle = 0.0f;
        if (!mArrowDirection.IsZero()) {
            angle = atn::RadToDeg(atn::GetRotationFromDirection(mArrowDirection).y);
        }
        mSeek->SetVariableFloat("arrowRot", angle);
        mSeekArrow->SetVariableFloat("arrowRot", angle);
        if (mSeekEndFrames > 0) {
            mSeekEndFrames++;
            if (mSeekEndFrames >= 3) {
                mShowSeek = 0;
            }
        }
    } else {
        mSeek->ResetTimer();
        mSeek->FreezeTask();
        mSeekFrames = 0;
        mSeekOffset = atn::constant::VEC2_ZERO;
        mSeekOffsetGoal = atn::constant::VEC2_ZERO;
        mSeekArrow->FreezeTask();
        mArrowAlpha = 0.0f;
        mArrowDirection = atn::Vector3(0.0f, 0.0f, 1.0f);
    }
    if (!mPrepareRequests.empty()) {
        PrepareData& request = mPrepareRequests.front();
        if (atn::SoundManager::Order() == 0 ||
            atn::SoundManager::Order()->GetStreamSoundNum(atn::SoundManager::CATEGORY_VOICE, 0) <= 0) {
            request.mFrames++;
        } else {
            request.mFrames = 0;
        }
        if (request.mFrames > 10) {
            Prepare(request.mId, 0);
            mPrepareRequests.pop_front();
        }
    }
    if (mMovieDelay > 0.0f) {
        mMovieDelay -= atn::RenderConfig::Order()->GetFrameStep();
        if (mMovieDelay <= 0.0f) {
            mMovieDelay = 0.0f;
        }
    }
    if (GetCurrentSequence() != 0 && !GetCurrentSequence()->IsFinished() &&
        GetCurrentSequence()->GetId() == db::EVENT_ELZA_DEPRESSED &&
        GameBgm::GetInstance() != 0 && !GameBgm::GetInstance()->IsPaused()) {
        GameBgm::GetInstance()->SetPause(1, atn::SoundManager::PAUSE_EVENT, 0);
    }
}

void PostSequence::Execute() {
    if (Manager::s_Instance->mOverrideCamera != 0) {
        Manager::s_Instance->mCameras[Manager::s_Instance->mOverrideCameraIndex].SetCamera(
            *Manager::s_Instance->mOverrideCamera);
        Manager::s_Instance->mCameras[Manager::s_Instance->mOverrideCameraIndex].Update(1);
    }
    Sequence* sequence = Manager::s_Instance->GetCurrentSequence();
    if (sequence != 0 && (sequence->GetState() == Event::Sequence::STATE_PLAYING || sequence->IsPaused())) {
        for (int i = 0; i < 4; i++) {
            Manager::s_Instance->mCameras[i].Update(i == Manager::s_Instance->mActiveCamera);
        }
        if (sequence->mFlag.mPauseRequested == 1) {
            sequence->Pause();
            sequence->mFlag.mPauseRequested = 0;
        }
    }
    Manager::s_Instance->mPreCamIndex = Manager::s_Instance->mActiveCamera;
    Manager::s_Instance->ExecCommands();
    Manager::s_Instance->UpdateBlackMask();
    Manager::s_Instance->UpdateFadeCapture();
}

void Manager::Draw() {
    if (mSequence != 0) {
        if (mDebugInfoDisplay != 0) {
            mDebugInfo.Draw(mDebugInfoPage);
        }
        if (mLastDebugInfoDisplay != mDebugInfoDisplay) {
            if (mLastDebugInfoDisplay != 0 && mDebugInfoDisplay == 0) {
                Config::instance_->mDrawSystemInfo = 0;
            }
            mLastDebugInfoDisplay = mDebugInfoDisplay;
        }
        if (mDrawViewEventSphere != 0 && mShowSeek != 0) {
            atn::DrawHelper::instance_->DrawLineSphere(mTargetSphere.mCenter, mTargetSphere.mRadius, 0.0f, 0xFFFFFF00);
        }
    }
}

void Manager::PauseSoundsForAction(Sequence* sequence, Action* action) {
    if (sequence == 0) {
        sequence = action->GetSequence();
    }
    int id = action->GetParamInt(1);
    float volume = action->GetParamFloat(2);
    int stopBgm = action->GetParamInt(3);
    int stop2d = action->GetParamInt(4);
    int stop3d = action->GetParamInt(5);
    int stopStep = action->GetParamInt(6);
    StringData* name = sequence->mStrings.Find(id);
    if (name != 0) {
        int frame = action->GetFadeIn();
        PauseSounds(sequence, name->GetName().c_str(), volume, frame, stopBgm, stop2d, stop3d, stopStep, 0,
                    PAUSED_BY_ACTION);
    }
}

void Manager::PauseSounds(Sequence* sequence, const char* name, float volume, int frame, int stopBgm, int stop2d,
                          int stop3d, int stopStep, int charas, unsigned int flags) {
    if ((mPausedSounds & PAUSED_ANY) != 0 && mStoppedId > 0) {
        Sequence* last = GetSequence(mStoppedId);
        if (last != 0) {
            if ((mPausedSounds & PAUSED_BY_ACTION) != 0) {
                ResumeSounds(last, 60);
            } else {
                ResumeSounds(last, 15);
            }
        }
    }
    flags |= mPausedSounds;
    if (frame <= 0) {
        frame = 60;
    }
    if ((flags & PAUSED_ANY) == 0) {
        mHasMultiAudio = 1;
        mPlayingAudioName.assign(name);
        flags |= PAUSED_ANY;
        mEventTime = mMultiAudioTime = 0.0f;
    }
    if ((flags & PAUSED_BGM) == 0 && stopBgm != 0) {
        if (GameBgm::instance_ != 0) {
            GameBgm::instance_->SetPause(1, atn::SoundManager::PAUSE_EVENT, frame);
        }
        flags |= PAUSED_BGM;
    }
    if ((flags & PAUSED_ENV_MUSIC) == 0 && stop2d != 0) {
        if (EnvSeManager::instance_ != 0) {
            EnvSeManager::instance_->SetMusicStopFlags(0, 4, frame);
        }
        flags |= PAUSED_ENV_MUSIC;
    }
    if ((flags & PAUSED_ENV_SOUND) == 0 && stop3d != 0) {
        if (EnvSeManager::instance_ != 0) {
            EnvSeManager::instance_->SetSoundStopFlags(0, 4, frame);
        }
        flags |= PAUSED_ENV_SOUND;
    }
    if ((flags & PAUSED_ACTORS) == 0 && stopStep != 0) {
        bool ready = true;
        for (int i = 0; i < sequence->GetActors().GetCount(); i++) {
            if (sequence->GetActors()[i].GetState() == Event::Actor::STATE_NONE) {
                ready = false;
                break;
            }
        }
        if (ready) {
            for (int i = 0; i < sequence->GetActors().GetCount(); i++) {
                Actor& actor = sequence->GetActors()[i];
                if (actor.IsChara()) {
                    actor.SetMotionSound(0);
                }
            }
            if (ColliAttrManager::instance_ != 0) {
                ColliAttrManager::instance_->mEnableSe = 0;
            }
            flags |= PAUSED_ACTORS;
        }
    }
    if ((flags & PAUSED_CHARAS) == 0 && charas != 0) {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        while (player != 0) {
            player->mMotionCommand.mSeEnabled = 0;
            player = player->GetNext();
        }
        EnemyTask* enemy = EnemyManager::instance_ != 0 ? EnemyManager::instance_->GetCharaTop() : 0;
        while (enemy != 0) {
            enemy->mMotionCommand.mSeEnabled = 0;
            enemy = enemy->GetNext();
        }
        NpcTask* npc = NpcManager::instance_ != 0 ? NpcManager::instance_->GetCharaTop() : 0;
        while (npc != 0) {
            npc->mMotionCommand.mSeEnabled = 0;
            npc = npc->GetNext();
        }
        if (ColliAttrManager::instance_ != 0) {
            ColliAttrManager::instance_->mEnableSe = 0;
        }
        flags |= PAUSED_CHARAS;
    }
    mPausedSounds = flags;
}

void Manager::ResumeSounds(Sequence* sequence, int frame) {
    mHasMultiAudio = 0;
    if (Config::instance_->mIsDemo != 0 && sequence->GetId() == db::EVENT_RETURN_TO_ABYSS) {
        return;
    }
    unsigned int flags = mPausedSounds;
    if ((flags & PAUSED_BGM) != 0 && GameBgm::instance_ != 0) {
        GameBgm::instance_->SetPause(0, atn::SoundManager::PAUSE_EVENT, frame);
    }
    if ((flags & PAUSED_ENV_MUSIC) != 0 && EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->SetMusicStopFlags(1, 4, frame);
    }
    if ((flags & PAUSED_ENV_SOUND) != 0 && EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->SetSoundStopFlags(1, 4, frame);
    }
    if ((flags & PAUSED_ACTORS) != 0) {
        if (ColliAttrManager::instance_ != 0) {
            ColliAttrManager::instance_->mEnableSe = 1;
        }
        for (int i = 0; i < sequence->GetActors().GetCount(); i++) {
            Actor& actor = sequence->GetActors()[i];
            if (actor.IsChara()) {
                actor.SetMotionSound(1);
            }
        }
    }
    if ((flags & PAUSED_CHARAS) != 0) {
        if (ColliAttrManager::instance_ != 0) {
            ColliAttrManager::instance_->mEnableSe = 1;
        }
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        while (player != 0) {
            player->mMotionCommand.mSeEnabled = 1;
            player = player->GetNext();
        }
        EnemyTask* enemy = EnemyManager::instance_ != 0 ? EnemyManager::instance_->GetCharaTop() : 0;
        while (enemy != 0) {
            enemy->mMotionCommand.mSeEnabled = 1;
            enemy = enemy->GetNext();
        }
        NpcTask* npc = NpcManager::instance_ != 0 ? NpcManager::instance_->GetCharaTop() : 0;
        while (npc != 0) {
            npc->mMotionCommand.mSeEnabled = 1;
            npc = npc->GetNext();
        }
    }
    mPausedSounds = 0;
}

// Frames from the first cut to the start of another one. Inlined in the next functions; the name is descriptive.
static inline int GetCutStart(Sequence* sequence, Cut* end) {
    int frame = 0;
    for (Cut* cut = Sequence::GetFirstCut(sequence); cut != 0 && cut != end; cut = GetNextCut(sequence, cut)) {
        frame += GetCutLength(sequence, cut);
    }
    return frame;
}

void Manager::PrepareMultiAudio(Sequence* sequence, const char* name, int frame, int startTime) {
    if (name == 0) {
        Action* action = FindMultiAudioAction(sequence);
        if (action == 0) {
            return;
        }
        StringData* data = sequence->mStrings.Find(action->GetParamInt(1));
        if (data == 0) {
            return;
        }
        int start = GetCutStart(sequence, action->GetCut());
        mMultiAudioFrame = action->GetStartFrame() + start + mMultiAudioStartDelay;
        if (mMultiAudioFrame <= mMultiAudioStartDelay + 3 && sequence->GetState() != Event::Sequence::STATE_PLAYING) {
            PauseSoundsForAction(sequence, action);
        }
        name = data->GetName().c_str();
    }
    if (mMultiAudio.mHandle.GetCore() != 0) {
        StopMultiAudio(frame);
    }
    CanPlaySound(name, atn::SoundManager::CATEGORY_EVENT_MULTI, 0);
    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_EVENT_MULTI;
    mMultiAudio.mPlayer = 1;
    mMultiAudio.Load(name, startTime + mMultiAudioStartOffset);
    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
    mMultiAudioPrepared = 1;
    mMultiAudioName = name;
}

void Manager::StartMultiAudio(const char* name, int frame, float volume) {
    if (mMultiAudio.mHandle.GetCore() == 0 ||
        (atn::AudioDevice::Order() != 0 &&
         mMultiAudio.GetSound() != atn::AudioDevice::Order()->GetSoundId(name))) {
        PrepareMultiAudio(mSequence, name, frame, 0);
    }
    mMultiAudio.Start(1.0f, 0);
    if (mMultiAudioStartDelay > 0) {
        mMultiAudio.mHandle.SetPause(1, atn::SoundManager::PAUSE_EVENT, 0);
        mMultiAudioDelay = mMultiAudioStartDelay;
    }
    mMultiAudioResumeDelayed = 0;
}

void Manager::PrepareResumeMultiAudio(int frame) {
    if (mSequence == 0 || mSequence->GetCurrentCut() == 0 || strlen(mMultiAudioName.c_str()) == 0) {
        return;
    }
    Cut* cut = mSequence->GetCurrentCut();
    if (cut == 0) {
        return;
    }
    mMultiAudioResumeDelayed = 0;
    Cut* next = GetNextCut(mSequence, cut);
    if (next != 0 && mSequence->mFrame > cut->mLength - 60) {
        next = GetNextCut(mSequence, next);
        mMultiAudioResumeDelayed = 1;
    }
    if (next != 0) {
        int time = 1000.0f * (GetCutStart(mSequence, next) - mMultiAudioFrame) / 30.0f;
        PrepareMultiAudio(mSequence, mMultiAudioName.c_str(), frame, mMultiAudioStartOffset + MAX(time, 0));
        if (time >= 0) {
            mMultiAudio.Start(1.0f, frame);
            mMultiAudio.mHandle.SetPause(1, atn::SoundManager::PAUSE_EVENT, 0);
        }
    }
}

void Manager::ResumeMultiAudio() {
    mMultiAudio.mHandle.SetPause(0, atn::SoundManager::PAUSE_EVENT, 0);
}

void Manager::StopMultiAudio(int frame) {
    mMultiAudio.Stop(frame);
    mMultiAudio.mHandle.Release();
}

void Manager::UpdateMultiAudio() {
    if (mMultiAudioDelay > 0.0f) {
        mMultiAudioDelay -= atn::RenderConfig::Order()->GetFrameStep();
        if (mMultiAudioDelay <= 0.0f) {
            mMultiAudioDelay = 0.0f;
            mMultiAudio.mHandle.SetPause(0, atn::SoundManager::PAUSE_EVENT, 0);
        }
    }
}

// Order of the voices. The name is descriptive.
struct VoiceActionLess {
    bool operator()(const Manager::VoiceAction& a, const Manager::VoiceAction& b) const { return a.mFrame < b.mFrame; }
};

void Manager::CreateVoiceList(const Sequence* sequence) {
    ClearVoiceList();
    const Cut* cut = sequence->FindCut(sequence->mStartCut);
    int start = 0;
    while (cut != 0) {
        for (int i = 0; i < cut->GetSectionCount(); i++) {
            Section* section = cut->GetSection(i);
            if (section->mEnabled != 0 && section->GetType() == ActionType::CATEGORY_GENERAL) {
                for (int j = 0; j < section->GetChannelCount(); j++) {
                    Channel* channel = section->GetChannel(j);
                    if (channel->mEnabled != 0 && channel->mType == ActionType::TYPE_AUDIO_VOICE) {
                        for (int k = 0; k < channel->GetActionCount(); k++) {
                            Action* action = channel->GetAction(k);
                            const StringData* name = sequence->GetStrings().Find(action->GetParamInt(0));
                            if (name == 0 || name->GetName().empty()) {
                                continue;
                            }
                            if (atn::AudioDevice::Order() != 0 &&
                                !atn::AudioDevice::Order()->HasSound(name->GetName().c_str())) {
                                continue;
                            }
                            if (!mVoiceActions.empty() && sequence->GetId() == db::EVENT_SEIREN_TRAPPED) {
                                const StringData* last = sequence->GetStrings().Find(
                                    mVoiceActions.back().mAction->GetParamInt(0));
                                if (name->GetName() == last->GetName()) {
                                    continue;
                                }
                            }
                            int frame = start + action->GetStartFrame();
                            mVoiceActions.push_back(VoiceAction(action, frame));
                        }
                    }
                }
            }
        }
        start += cut->mLength;
        cut = GetNextCut(sequence, cut);
    }
    std::sort(mVoiceActions.begin(), mVoiceActions.end(), VoiceActionLess());
    mVoiceIndex = -1;
}

void Manager::CancelPreloadedVoice() {
    mVoiceIndex = -1;
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->CancelVoices(0, 1);
    }
}

void Manager::PreloadNextVoice(Action* action, int now) {
    if (Config::instance_->mPreloadEventVoice == 0 || atn::AudioDevice::Order() == 0 ||
        !atn::AudioDevice::Order()->IsOpen()) {
        return;
    }
    if (GameVoice::instance_ != 0 &&
        (GameVoice::instance_->HasPreparedVoice() != 0 || GameVoice::instance_->HasFreeVoice() == 0)) {
        return;
    }
    if (mSequence == 0) {
        return;
    }
    const Action* next = 0;
    if (action == 0) {
        if (mVoiceIndex >= 0 || mPreloadsVoice != 0) {
            int index = mVoiceIndex + 1;
            if (index >= 0 && index < (int)mVoiceActions.size()) {
                next = mVoiceActions[index].mAction;
            }
        }
    } else {
        for (unsigned int i = 0; i < mVoiceActions.size(); i++) {
            VoiceAction& voice = mVoiceActions[i];
            if (action == voice.mAction) {
                if (now == 0) {
                    mVoiceIndex = i;
                }
                int index = mVoiceIndex + 1;
                if (index >= 0 && index < (int)mVoiceActions.size()) {
                    next = mVoiceActions[index].mAction;
                }
                break;
            }
        }
    }
    if (next != 0) {
        int id = next->GetParamInt(0);
        const StringData* name = next->GetSequence()->mStrings.Find(id);
        if (name != 0 && CanPlaySound(name->GetName().c_str(), atn::SoundManager::CATEGORY_VOICE, 0) != 0 &&
            GameVoice::instance_ != 0 &&
            GameVoice::instance_->HasPreparedVoice() == 0 &&
            GameVoice::instance_->PrepareVoice(name->GetName().c_str(), 0) != 0) {
            mVoiceIndex++;
            if (mPreloadsVoice == 0) {
                mPreloadsVoice = 1;
            }
        }
    }
}

void Manager::SkipDialogCut() {
    mDialogCutSkipped = 1;
    Sequence* sequence = GetCurrentSequence();
    if (sequence != 0) {
        sequence->SkipCurrentCut();
    }
}

void Manager::MoveCurve::SetType(int type) {
    if (mCurve != 0) {
        delete mCurve;
        mCurve = 0;
    }
    if (mCurve2 != 0) {
        delete mCurve2;
        mCurve2 = 0;
    }
    if (mPoints != 0) {
        delete mPoints;
        mPoints = 0;
    }
    switch (type) {
    case TYPE_LINEAR:
        mCurve = new (MEMORY_TAG_1, "", "", 0) atn::ConstantCurve(1.0f);
        break;
    case TYPE_EASE_IN_OUT:
        mCurve = new (MEMORY_TAG_1, "", "", 0) atn::SinusCurve(1.0f, (float)M_PI, 0.0f);
        break;
    case TYPE_EASE_IN_OUT_SOFT:
        mCurve = new (MEMORY_TAG_1, "", "", 0) atn::SinusCurve(1.0f, (float)M_PI, 0.0f);
        mCurve2 = new (MEMORY_TAG_1, "", "", 0) atn::ConstantCurve(0.5f);
        break;
    case TYPE_SLOW_MIDDLE:
        mCurve = new (MEMORY_TAG_1, "", "", 0) atn::SinusCurve(1.0f, (float)M_PI, (float)M_PI);
        mCurve2 = new (MEMORY_TAG_1, "", "", 0) atn::ConstantCurve(1.5f);
        break;
    case TYPE_EASE_IN:
        mCurve = new (MEMORY_TAG_1, "", "", 0) atn::SinusCurve(1.0f, (float)M_PI / 2.0f, 0.0f);
        break;
    case TYPE_EASE_OUT:
        mCurve = new (MEMORY_TAG_1, "", "", 0) atn::SinusCurve(1.0f, (float)M_PI / 2.0f, (float)M_PI / 2.0f);
        break;
    case TYPE_EASE_IN_SMOOTH:
        mCurve = new (MEMORY_TAG_1, "", "", 0) atn::SinusCurve(1.0f, (float)M_PI, -(float)M_PI / 2.0f);
        mCurve2 = new (MEMORY_TAG_1, "", "", 0) atn::ConstantCurve(1.0f);
        break;
    case TYPE_EASE_OUT_SMOOTH:
        mCurve = new (MEMORY_TAG_1, "", "", 0) atn::SinusCurve(1.0f, (float)M_PI, (float)M_PI / 2.0f);
        mCurve2 = new (MEMORY_TAG_1, "", "", 0) atn::ConstantCurve(1.0f);
        break;
    default:
        if (type >= TYPE_SEQUENCE) {
            mPoints = new (MEMORY_TAG_1, "", "", 0) atn::BezierCubicCurve;
        }
        break;
    }
    if (mCurve != 0) {
        if (mCurve2 != 0) {
            float area = mCurve->GetArea(0.0f, 1.0f);
            float area2 = mCurve2->GetArea(0.0f, 1.0f);
            mCurve->Scale(1.0f / (area + area2));
            mCurve2->Scale(1.0f / (area + area2));
        } else {
            mCurve->Scale(1.0f / mCurve->GetArea(0.0f, 1.0f));
        }
    } else if (mPoints != 0) {
        Sequence* sequence;
        if (Manager::GetInstance() != 0 && (sequence = Manager::GetInstance()->GetCurrentSequence()) != 0) {
            atn::BezierCubicCurve* source = sequence->FindCurve(type - TYPE_SEQUENCE);
            if (source != 0) {
                std::vector<atn::Vector3> points;
                for (int i = 0; i < source->GetCount(); i++) {
                    points.push_back(source->GetPoint(i));
                }
                mPoints->SetPoints(points);
            }
        }
    }
}

int Manager::AddMoveCurve(int type) {
    int id = 1;
    for (int i = 0; i < (int)mMoveCurves.size(); i++) {
        if (mMoveCurves[i].mId >= id) {
            id = mMoveCurves[i].mId + 1;
        }
    }
    mMoveCurves.push_back(MoveCurve(id));
    mMoveCurves.back().SetType(type);
    return id;
}

int Manager::AddTransCurve(int type) {
    int id = 1;
    for (int i = 0; i < (int)mTransCurves.size(); i++) {
        if (mTransCurves[i].mId >= id) {
            id = mTransCurves[i].mId + 1;
        }
    }
    mTransCurves.push_back(MoveCurve(id));
    mTransCurves.back().SetType(type);
    return id;
}

float Manager::GetCurveValue(MoveCurve& curve, float rate) {
    float result = rate;
    if (curve.mCurve != 0) {
        result = curve.mCurve->GetArea(0.0f, rate);
        if (curve.mCurve2 != 0) {
            result += curve.mCurve2->GetArea(0.0f, rate);
        }
    } else if (curve.mPoints != 0) {
        // Looks for the point with this x.
        rate = 0.5f;
        float step = 0.5f;
        atn::Vector3 point(0.0f, 0.0f, 0.0f);
        for (int i = 0; i < 10; i++) {
            point = curve.mPoints->GetPosition(rate);
            if (fabsf(result - point.x) < 0.001f) {
                break;
            }
            step *= 0.5f;
            if (result > point.x) {
                rate += step;
            } else {
                rate -= step;
            }
        }
        result = point.y;
    }
    return result;
}

float Manager::GetMoveCurveValue(int id, float rate) {
    int index = -1;
    for (int i = 0; i < (int)mMoveCurves.size(); i++) {
        if (id == mMoveCurves[i].mId) {
            index = i;
        }
    }
    if (index == -1) {
        return 0.0f;
    }
    return GetCurveValue(mMoveCurves[index], rate);
}

float Manager::GetTransCurveValue(int id, float rate) {
    int index = -1;
    for (int i = 0; i < (int)mTransCurves.size(); i++) {
        if (id == mTransCurves[i].mId) {
            index = i;
        }
    }
    if (index == -1) {
        return 0.0f;
    }
    return GetCurveValue(mTransCurves[index], rate);
}

void Manager::RemoveMoveCurve(int id) {
    for (int i = 0; i < (int)mMoveCurves.size(); i++) {
        if (id == mMoveCurves[i].mId) {
            DeleteMoveCurve(i);
            mMoveCurves.erase(mMoveCurves.begin() + i);
            break;
        }
    }
}

void Manager::RemoveTransCurve(int id) {
    for (int i = 0; i < (int)mTransCurves.size(); i++) {
        if (id == mTransCurves[i].mId) {
            DeleteTransCurve(i);
            mTransCurves.erase(mTransCurves.begin() + i);
            break;
        }
    }
}

void Manager::DeleteMoveCurve(int index) {
    if (mMoveCurves[index].mCurve != 0) {
        delete mMoveCurves[index].mCurve;
        mMoveCurves[index].mCurve = 0;
    }
    if (mMoveCurves[index].mCurve2 != 0) {
        delete mMoveCurves[index].mCurve2;
        mMoveCurves[index].mCurve2 = 0;
    }
    if (mMoveCurves[index].mPoints != 0) {
        delete mMoveCurves[index].mPoints;
        mMoveCurves[index].mPoints = 0;
    }
}

void Manager::DeleteTransCurve(int index) {
    if (mTransCurves[index].mCurve != 0) {
        delete mTransCurves[index].mCurve;
        mTransCurves[index].mCurve = 0;
    }
    if (mTransCurves[index].mCurve2 != 0) {
        delete mTransCurves[index].mCurve2;
        mTransCurves[index].mCurve2 = 0;
    }
    if (mTransCurves[index].mPoints != 0) {
        delete mTransCurves[index].mPoints;
        mTransCurves[index].mPoints = 0;
    }
}

void Manager::ClearCurves() {
    for (int i = 0; i < (int)mMoveCurves.size(); i++) {
        DeleteMoveCurve(i);
    }
    for (int i = 0; i < (int)mTransCurves.size(); i++) {
        DeleteTransCurve(i);
    }
    mMoveCurves.clear();
    mTransCurves.clear();
}

void Manager::SetMovie(atn::VideoTHP* movie, int frame) {
    mMovie = movie;
    mMovieDelay = 1.0f + frame;
}

void Manager::StartMovie() {
    if (mIsMoviePlaying) {
        return;
    }
    if (mMovie != 0) {
        mMovie->Open();
        mMovie->mState = atn::Video::STATE_START;
    }
    mIsMoviePlaying = 1;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        mMapFrozen = GameTask::instance_->GetCurrentMap()->IsFreezeTask();
        GameTask::instance_->GetCurrentMap()->FreezeTask();
    }
    if (PlayerManager::instance_ != 0) {
        mPlayerFrozen = PlayerManager::instance_->IsFreezeTask();
        PlayerManager::instance_->FreezeTask();
    }
    if (EnemyManager::instance_ != 0) {
        mEnemyFrozen = EnemyManager::instance_->IsFreezeTask();
        EnemyManager::instance_->FreezeTask();
    }
    if (NpcManager::instance_ != 0) {
        mNpcFrozen = NpcManager::instance_->IsFreezeTask();
        NpcManager::instance_->FreezeTask();
    }
    if (CrowdManager::sInstance != 0) {
        mCrowdFrozen = CrowdManager::sInstance->IsFreezeTask();
        CrowdManager::sInstance->FreezeTask();
    }
    if (atn::EffectManager::instance_ != 0) {
        mEffectFrozen = atn::EffectManager::instance_->IsFreezeTask();
        atn::EffectManager::instance_->FreezeTask();
    }
    if (GimmickManager::instance_ != 0) {
        mGimmickFrozen = GimmickManager::instance_->IsFreezeTask();
        GimmickManager::instance_->FreezeTask();
    }
    mSavedGamma = atn::RenderConfig::instance_->mDebugParam.mGamma;
    mSavedFilter = atn::RenderConfig::instance_->mFilter != 0;
    if (mSequence != 0) {
        switch (mSequence->GetId()) {
        case db::EVENT_MOVIE_1:
        case db::EVENT_MOVIE_6:
        case db::EVENT_JILL_ASKS_ON:
        case db::EVENT_MOVIE_4:
        case db::EVENT_TOWN_REBUILT: {
            atn::RenderConfig::instance_->SetGammaValue(
                MAX(atn::RenderConfig::instance_->GetGammaValue(),
                    MIN(atn::RenderConfig::instance_->GetGammaValue() + 1, 11)));
            break;
        }
        case db::EVENT_CONTROL_REALM: {
            atn::RenderConfig::instance_->SetGammaValue(
                MAX(atn::RenderConfig::instance_->GetGammaValue(),
                    MIN(atn::RenderConfig::instance_->GetGammaValue() + 2, 12)));
            break;
        }
        }
    }
}

// Inlined for each task in Event::Manager::EndMovie; the name is descriptive.
static inline void SetFreeze(atn::Task* task, int freeze) {
    if (freeze) {
        task->FreezeTask();
    } else {
        task->MeltTask();
    }
}

void Manager::EndMovie() {
    if (!mIsMoviePlaying) {
        return;
    }
    if (mMovie != 0) {
        mMovie = 0;
    }
    mIsMoviePlaying = 0;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        SetFreeze(GameTask::instance_->GetCurrentMap(), mMapFrozen);
    }
    if (PlayerManager::instance_ != 0) {
        SetFreeze(PlayerManager::instance_, mPlayerFrozen);
    }
    if (EnemyManager::instance_ != 0) {
        SetFreeze(EnemyManager::instance_, mEnemyFrozen);
    }
    if (NpcManager::instance_ != 0) {
        SetFreeze(NpcManager::instance_, mNpcFrozen);
    }
    if (CrowdManager::sInstance != 0) {
        SetFreeze(CrowdManager::sInstance, mCrowdFrozen);
    }
    if (atn::EffectManager::instance_ != 0) {
        SetFreeze(atn::EffectManager::instance_, mEffectFrozen);
    }
    if (GimmickManager::instance_ != 0) {
        SetFreeze(GimmickManager::instance_, mGimmickFrozen);
    }
    atn::RenderConfig::instance_->mDebugParam.mGamma = mSavedGamma;
    atn::RenderConfig::instance_->mFilter = mSavedFilter;
}

void Manager::ShowGradation(int index, unsigned int argb, float x, float y, float width, float height, float rotation,
                            float ratio) {
    if (index < 0 || index > 1) {
        return;
    }
    if (index == 0) {
        if (mGradations[0]->IsFreezeTask()) {
            mGradations[0]->SetVColor("col0001(1)", argb);
            mGradations[0]->mData.mVars.SetVariablePos("pos0001(1)", x, 0);
            mGradations[0]->mData.mVars.SetVariablePos("pos0001(1)", y, 1);
            mGradations[0]->mData.mVars.SetVariablePos("pos0001(1)", width, 2);
            mGradations[0]->mData.mVars.SetVariablePos("pos0001(1)", height, 3);
            mGradations[0]->mData.mVars.SetVariablePos("pos0001(1)", 0.8f, 4);
            mGradations[0]->mData.mVars.SetVariableFloat("rot0001(1)", rotation);
            mGradations[0]->SetTimerStep(0.0f);
            float last = mGradations[0]->GetLastFrame();
            mGradations[0]->SetTimer(last * ratio);
            mGradations[0]->MeltTask();
        }
    } else {
        if (mGradations[1]->IsFreezeTask()) {
            mGradations[1]->SetVColor("col0001(1)", argb);
            mGradations[1]->mData.mVars.SetVariablePos("pos0001(1)", x, 0);
            mGradations[1]->mData.mVars.SetVariablePos("pos0001(1)", y, 1);
            mGradations[1]->mData.mVars.SetVariablePos("pos0001(1)", width, 2);
            mGradations[1]->mData.mVars.SetVariablePos("pos0001(1)", height, 3);
            mGradations[1]->mData.mVars.SetVariablePos("pos0001(1)", 0.8f, 4);
            mGradations[1]->mData.mVars.SetVariableFloat("rot0001(1)", rotation);
            mGradations[1]->SetTimerStep(0.0f);
            float last = mGradations[1]->GetLastFrame();
            mGradations[1]->SetTimer(last * ratio);
            mGradations[1]->MeltTask();
        }
    }
}

void Manager::HideGradation(int index) {
    if (index < 0 || index > 1) {
        return;
    }
    if (index == 0) {
        if (!mGradations[0]->IsFreezeTask()) {
            mGradations[0]->FreezeTask();
        }
    } else {
        if (!mGradations[1]->IsFreezeTask()) {
            mGradations[1]->FreezeTask();
        }
    }
}

// Data of TurnAreaLight, constructor 0x8048FC38.
struct AreaLightTurn {
    AreaLightTurn(const atn::Camera* camera, Manager::BackupData* backups, int type, float rate)
        : mCamera(camera), mBackups(backups), mType(type), mRate(rate) {}

    const atn::Camera* mCamera;         // +0x00
    Manager::BackupData* mBackups;      // +0x04
    int mType;                          // +0x08
    float mRate;                        // +0x0C
};

static void TurnAreaLight(MapArea* area, void* data) {
    AreaLightTurn* turn = (AreaLightTurn*)data;
    switch (turn->mType) {
    case AutoLightFix::TYPE_CAMERA:
        for (unsigned int i = 0; i < turn->mBackups->mAreas.size(); i++) {
            if (area->mNameCrc == turn->mBackups->mAreas[i].mArea) {
                atn::Vector3 direction = TurnDirection(turn->mCamera->GetDirection(),
                                                       turn->mBackups->mAreas[i].mLight.GetDirection(), turn->mRate);
                area->mScene.GetLight(0)->SetDirection(direction);
                break;
            }
        }
        break;
    }
}

// Data of ScaleAreaLight, constructor 0x8048FC4C.
struct AreaLightScale {
    AreaLightScale(Manager::BackupData* backups, float light, float ambient, Cut::LightCommandInfo info)
        : mBackups(backups), mLight(light), mAmbient(ambient), mInfo(info) {}

    Manager::BackupData* mBackups;     // +0x00
    float mLight;                      // +0x04
    float mAmbient;                    // +0x08
    Cut::LightCommandInfo mInfo;        // +0x0C
};

static void ScaleAreaLight(MapArea* area, void* data) {
    AreaLightScale* scale = (AreaLightScale*)data;
    for (unsigned int i = 0; i < scale->mBackups->mAreas.size(); i++) {
        if (area->mNameCrc == scale->mBackups->mAreas[i].mArea) {
            if (scale->mInfo.mSun == 0 && scale->mInfo.mPoint == 0 && scale->mInfo.mSpot == 0) {
                atn::Color color = scale->mBackups->mAreas[i].mLight.GetColor() * scale->mLight;
                area->mScene.GetLight(0)->SetColor(color);
            }
            if (scale->mInfo.mAmbient == 0) {
                area->mScene.mAmbient = scale->mBackups->mAreas[i].mAmbient * scale->mAmbient;
            }
            break;
        }
    }
}

void Manager::ApplyAutoLightFix(const Cut* cut) {
    Cut::LightCommandInfo info = cut->GetLightCommandInfo();
    if (info.mSun == 0 && info.mPoint == 0 && info.mSpot == 0) {
        switch (mAutoLightFix.mType) {
        case AutoLightFix::TYPE_CAMERA: {
            Camera* camera = Manager::GetInstance()->GetActiveCamera();
            atn::Vector3 direction = TurnDirection(camera->GetDirection(), mBackup.mMainScene.mLight.GetDirection(),
                                                   mAutoLightFix.mRatio);
            atn::RenderManager::Order()->GetKeyLight()->SetDirection(direction);
            AreaLightTurn turn(camera, &mBackup, mAutoLightFix.mType, mAutoLightFix.mRatio);
            MapManager::GetInstance()->ForEachArea(TurnAreaLight, &turn);
            break;
        }
        case AutoLightFix::TYPE_ADD: {
            Camera* camera = Manager::GetInstance()->GetActiveCamera();
            AddDirectionalLight(camera->GetDirection(), (GetCurrentLight().GetColor() * mAutoLightFix.mRatio).ToArgb());
            break;
        }
        }
    }
    if (mAutoLightFix.mKeyIntensity != 1.0f || mAutoLightFix.mAmbientIntensity != 1.0f) {
        if (info.mSun == 0 && info.mPoint == 0 && info.mSpot == 0) {
            atn::RenderManager::Order()->GetKeyLight()->SetColor(mBackup.mMainScene.mLight.GetColor() *
                                                                       mAutoLightFix.mKeyIntensity);
        }
        if (info.mAmbient == 0) {
            atn::RenderManager::Order()->GetMainScene()->GetAmbientLight() =
                mBackup.mMainScene.mAmbient * mAutoLightFix.mAmbientIntensity;
        }
        AreaLightScale scale(&mBackup, mAutoLightFix.mKeyIntensity, mAutoLightFix.mAmbientIntensity, info);
        MapManager::GetInstance()->ForEachArea(ScaleAreaLight, &scale);
    }
}

void Manager::ResetAutoLightFix() {
    switch (mAutoLightFix.mType) {
    case AutoLightFix::TYPE_CAMERA: {
        Camera* camera = Manager::GetInstance()->GetActiveCamera();
        atn::RenderManager::Order()->GetKeyLight()->SetDirection(mBackup.mMainScene.mLight.GetDirection());
        AreaLightTurn turn(camera, &mBackup, mAutoLightFix.mType, 0.0f);
        MapManager::GetInstance()->ForEachArea(TurnAreaLight, &turn);
        break;
    }
    case AutoLightFix::TYPE_ADD:
        RemoveDirectionalLight();
        break;
    }
}

void Manager::CreateStaffRoll() {
    if (mStaffRoll == 0) {
        mStaffRoll = NewStaffRoll::SetTask(this);
        mStaffRoll->SetTaskPause(1);
    }
}

void Manager::DeleteStaffRoll() {
    if (mStaffRoll != 0) {
        mStaffRoll->DeleteTask();
        mStaffRoll = 0;
    }
}

int Manager::IsStaffRollLoading() {
    if (mStaffRoll != 0 && !mStaffRoll->IsQueriedTask()) {
        return 1;
    }
    return 0;
}

}  // namespace Event
