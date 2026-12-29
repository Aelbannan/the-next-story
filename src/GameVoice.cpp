#include "GameVoice.h"

#include <stdio.h>
#include <stdlib.h>

#include "CharaTask.h"
#include "Config.h"
#include "FriendManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameTextMessageWindow.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Event/Manager.h"
#include "atn/AudioDevice.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/SE.h"
#include "atn/SoundCore.h"
#include "atn/SoundManager.h"
#include "db/VoiceTable.h"


GameVoice* GameVoice::instance_;

// The names of the static functions are descriptive; all of them are inlined.
static unsigned int GetSoundNumber(const char* name) {
    return name != 0 ? atn::AudioDevice::Order()->GetSoundId(name) : 0;
}

// New core for a sound of a voice. SoundManager does not refuse it if it is too quiet.
static atn::SoundCore* PrepareCore(const char* name, int startOffset) {
    unsigned int id = atn::AudioDevice::Order()->GetSoundId(name);
    atn::SoundManager::instance_->mRefuseSilent = 0;
    atn::SoundCore* core = atn::SoundManager::instance_->GetEmptySoundBuffer(id);
    atn::SoundManager::instance_->mRefuseSilent = 1;
    if (core == 0) {
        return 0;
    }
    core->mPlayerParam = atn::SoundManager::instance_->GetPlayerParam(2);
    core->mCategoryParam = atn::SoundManager::instance_->GetCategoryParam(atn::SoundManager::CATEGORY_VOICE);
    core->SetStartOffset(startOffset);
    core->PrepareSound(name);
    return core;
}

static atn::SoundCore* PrepareCore(const char* name, const atn::Vector3& position, int startOffset) {
    unsigned int id = atn::AudioDevice::Order()->GetSoundId(name);
    atn::SoundManager::instance_->mRefuseSilent = 0;
    atn::SoundCore* core = atn::SoundManager::instance_->GetEmptySoundBuffer(id);
    atn::SoundManager::instance_->mRefuseSilent = 1;
    if (core == 0) {
        return 0;
    }
    core->mPlayerParam = atn::SoundManager::instance_->GetPlayerParam(2);
    core->mCategoryParam = atn::SoundManager::instance_->GetCategoryParam(atn::SoundManager::CATEGORY_VOICE);
    core->SetStartOffset(startOffset);
    core->PrepareSound(name, position);
    return core;
}

static atn::SoundCore* PrepareCore(unsigned int id, int startOffset) {
    atn::SoundManager::instance_->mRefuseSilent = 0;
    atn::SoundCore* core = atn::SoundManager::instance_->GetEmptySoundBuffer(id);
    atn::SoundManager::instance_->mRefuseSilent = 1;
    if (core == 0) {
        return 0;
    }
    core->mPlayerParam = atn::SoundManager::instance_->GetPlayerParam(2);
    core->mCategoryParam = atn::SoundManager::instance_->GetCategoryParam(atn::SoundManager::CATEGORY_VOICE);
    core->SetStartOffset(startOffset);
    core->PrepareSound(id);
    return core;
}

// Stops a prepared voice that is not the wanted one.
static void CheckPrepared(GameVoice::Voice* voice, unsigned int id, const char* name) {
    if (id != voice->mHandle.GetSoundId()) {
        if (atn::ErrorMessage::instance_ != 0) {
            char text[256];
            sprintf(text, "SoundWarning: cannot match [%d:%s] with prepared voice [%d:%s]\0", id, name,
                    voice->mHandle.GetSoundId(),
                    atn::AudioDevice::Order()->GetSoundName(voice->mHandle.GetSoundId()));
            atn::ErrorMessage::instance_->AddError(text);
        }
        voice->Reset();
    }
}

static void CheckPrepared(GameVoice::Voice* voice, unsigned int id) {
    if (id != voice->mHandle.GetSoundId()) {
        if (atn::ErrorMessage::instance_ != 0) {
            const char* name = atn::AudioDevice::Order()->GetSoundName(id);
            char text[256];
            sprintf(text, "SoundWarning: cannot match [%d:%s] with prepared voice [%d:%s]\0", id, name,
                    voice->mHandle.GetSoundId(),
                    atn::AudioDevice::Order()->GetSoundName(voice->mHandle.GetSoundId()));
            atn::ErrorMessage::instance_->AddError(text);
        }
        voice->Reset();
    }
}

static bool IsTextNearer(float distance) {
    if (GameUI::instance_ != 0) {
        GameTextMessageWindow* window = GameUI::instance_->GetTextMessageWindow();
        if (window != 0 && window->mState != 0 && window->mPriority < distance) {
            return false;
        }
    }
    return true;
}

inline void GameVoice::Voice::Reset(int fadeFrames, int keepOwner) {
    mHandle.Stop(fadeFrames, 0);
    if (!keepOwner) {
        if (mOwner != 0 && mLipSync.mParams.size() != 0 && mOwner->GetLipControl().GetData() == &mLipSync) {
            mOwner->GetLipControl().SetData(0);
        }
        mBinary.Release();
        mOwner = 0;
    }
    mPosition = atn::constant::VEC3_ZERO;
    mFrame = 0;
    mIsPrepared = false;
    mIsLipSyncRequested = false;
}

static void LoadLipSync(GameVoice::Voice* voice, const char* name) {
    char path[256];
    sprintf(path, "/database/lip/%s.lip\0", name);
    if (atn::FileExist(path)) {
        voice->mBinary.LoadRequest(path);
    }
    voice->mIsLipSyncRequested = true;
}

GameVoice* GameVoice::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_10, "", "", 0) GameVoice(parent);
    }
    return instance_;
}

GameVoice::~GameVoice() {
    for (int i = 0; i < VOICE_MAX; i++) {
        Voice& voice = mVoices[i];
        voice.mHandle.Stop(0, 0);
        voice.mHandle.Release();
    }
    instance_ = 0;
}

bool GameVoice::Query() {
    return IsChildTaskAllQueried() != 0;
}

void GameVoice::Execute() {
    for (BattleVoice* voice = mBattleVoices.begin(); voice != mBattleVoices.end();) {
        if (voice->mFrame >= voice->mDelay) {
            if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_PLAY &&
                Event::Manager::s_Instance != 0 &&
                Event::Manager::s_Instance->GetCurrentSequence() == 0) {
                voice->mChara->SetLastVoice(voice->mVoice);
                PlayCharaVoice(voice->mChara, voice->mName, voice->mIs3D, voice->mReplace, 0, voice->mVolume);
            }
            mBattleVoices.erase(voice);
        } else {
            voice->mFrame++;
            ++voice;
        }
    }

    for (Command* command = mCommands.begin(); command != mCommands.end();) {
        switch (command->mState) {
            case Command::STATE_LOAD:
                if (command->mVoice == 0 ||
                    (!command->mVoice->mHandle.IsLoading() && !command->mVoice->mBinary.IsLoading())) {
                    if (command->mVoice != 0) {
                        if (command->mChara != 0) {
                            for (unsigned int i = 0; i < VOICE_MAX; i++) {
                                Voice* voice = &mVoices[i];
                                if (voice->mHandle.GetCore() != 0 && voice != command->mVoice &&
                                    voice->mOwner == command->mChara) {
                                    voice->Reset(5);
                                }
                            }
                        }
                        command->mVoice->mHandle.StartPrepared();
                        if (command->mVoice->mHandle.GetCore() != 0) {
                            command->mVoice->mHandle.GetCore()->UpdateVolume(0);
                        }
                        if (command->mChara != 0 && command->mVoice->mBinary.GetBuffer() != 0) {
                            unsigned int size = command->mVoice->mBinary.GetSize();
                            command->mVoice->mLipSync.Analyze(command->mVoice->mBinary.GetBuffer(), size);
                            command->mVoice->mBinary.Release();
                            command->mChara->GetLipControl().SetData(&command->mVoice->mLipSync);
                        }
                    }
                    command->mState = Command::STATE_PLAY;
                }
                break;
            case Command::STATE_RELEASE:
                if (command->mVoice != 0) {
                    command->mVoice->mHandle.Release();
                }
                command->mState = Command::STATE_NONE;
                break;
            case Command::STATE_PLAY: {
                if (command->mChara != 0 && command->mVoice != 0) {
                    command->mVoice->mHandle.SetPosition(command->mChara->GetPosition());
                }
                bool isEnd = false;
                if (command->mLength > 0) {
                    if (command->mLength <= command->mFrame) {
                        isEnd = true;
                    }
                } else if (command->mVoice != 0) {
                    if (!command->mVoice->mHandle.IsAttachedSound()) {
                        if (command->mChara == 0 || command->mChara->GetLipControl().IsEnd()) {
                            isEnd = true;
                        }
                    }
                } else {
                    isEnd = true;
                }
                if (isEnd) {
                    command->mVoice->Reset();
                    command->mState = Command::STATE_NONE;
                } else {
                    command->mFrame++;
                    if (command->mVoice != 0) {
                        command->mVoice->mFrame = command->mFrame;
                    }
                }
                break;
            }
        }
        if (command->mState == Command::STATE_NONE) {
            mCommands.erase(command);
        } else {
            ++command;
        }
    }
}

atn::SoundHandle GameVoice::Play(const char* name, const atn::Vector3& position, float volume, int startOffset,
                                 int replace) {
    atn::SoundHandle handle;
    if (mCommands.full()) {
        return handle;
    }
    Voice* voice = GetFreeVoice(GetSoundNumber(name), replace);
    if (voice == 0) {
        return handle;
    }
    if (voice->mIsPrepared) {
        CheckPrepared(voice, GetSoundNumber(name), name);
    }
    if (!voice->mIsPrepared) {
        voice->Reset();
        voice->mHandle.Set(PrepareCore(name, position, startOffset));
        if (voice->mHandle.GetCore() == 0) {
            return handle;
        }
    }
    voice->mIsPrepared = false;
    voice->mIsLipSyncRequested = false;
    voice->mHandle.SetVolume(volume, 0);
    voice->mHandle.SetFxSend(1.0f, 1.0f, 1.0f);
    if (atn::AudioDevice::Order()->IsFxSendOff(name) != 0) {
        voice->mHandle.SetFxSend(0.0f, 0.0f, 0.0f);
    }
    voice->mPosition = position;
    Command command;
    command.mState = Command::STATE_LOAD;
    command.mVoice = voice;
    mCommands.push_back(command);
    return voice->mHandle;
}

atn::SoundHandle GameVoice::Play(const char* name, float volume, int startOffset, int replace) {
    atn::SoundHandle handle;
    if (mCommands.full()) {
        return handle;
    }
    Voice* voice = GetFreeVoice(GetSoundNumber(name), replace);
    if (voice == 0) {
        return handle;
    }
    if (voice->mIsPrepared) {
        CheckPrepared(voice, GetSoundNumber(name), name);
    }
    if (!voice->mIsPrepared) {
        voice->Reset();
        voice->mHandle.Set(PrepareCore(name, startOffset));
        if (voice->mHandle.GetCore() == 0) {
            return handle;
        }
    }
    voice->mIsPrepared = false;
    voice->mIsLipSyncRequested = false;
    voice->mHandle.SetVolume(volume, 0);
    voice->mHandle.SetFxSend(1.0f, 1.0f, 1.0f);
    if (atn::AudioDevice::Order()->IsFxSendOff(name) != 0) {
        voice->mHandle.SetFxSend(0.0f, 0.0f, 0.0f);
    }
    Command command;
    command.mState = Command::STATE_LOAD;
    command.mVoice = voice;
    mCommands.push_back(command);
    return voice->mHandle;
}

atn::SoundHandle GameVoice::Play(int id, float volume, int startOffset, int replace) {
    atn::SoundHandle handle;
    if (mCommands.full()) {
        return handle;
    }
    Voice* voice = GetFreeVoice(id, replace);
    if (voice == 0) {
        return handle;
    }
    if (voice->mIsPrepared) {
        CheckPrepared(voice, id);
    }
    if (!voice->mIsPrepared) {
        voice->Reset();
        voice->mHandle.Set(PrepareCore(id, startOffset));
        if (voice->mHandle.GetCore() == 0) {
            return handle;
        }
    }
    voice->mIsPrepared = false;
    voice->mIsLipSyncRequested = false;
    voice->mHandle.SetVolume(volume, 0);
    voice->mHandle.SetFxSend(1.0f, 1.0f, 1.0f);
    Command command;
    command.mState = Command::STATE_LOAD;
    command.mVoice = voice;
    mCommands.push_back(command);
    return voice->mHandle;
}

atn::SoundHandle GameVoice::PlayCharaVoice(CharaTask* chara, const char* name, int is3D, int replace, int startOffset,
                                           float volume) {
    atn::SoundHandle handle;
    if (mCommands.full()) {
        return handle;
    }
    Voice* voice = GetCharaVoice(chara, name, replace);
    if (voice == 0) {
        return handle;
    }
    if (voice->mIsPrepared) {
        CheckPrepared(voice, GetSoundNumber(name), name);
    }
    if (!voice->mIsPrepared) {
        voice->Reset();
        atn::AudioDevice* device = atn::AudioDevice::Order();
        if (device->IsStreamSound(device->GetSoundId(name))) {
            if (is3D && chara != 0) {
                voice->mHandle.Set(PrepareCore(name, chara->GetPosition(), 0));
            } else {
                voice->mHandle.Set(PrepareCore(name, 0));
            }
        } else if (is3D && chara != 0) {
            voice->mHandle = atn::SE::Play(name, chara->GetPosition(), volume, startOffset, 2);
        } else {
            voice->mHandle = atn::SE::Play(name, volume, startOffset, 2);
        }
    }
    voice->mIsPrepared = false;
    if (!voice->mIsLipSyncRequested) {
        LoadLipSync(voice, name);
    }
    voice->mIsLipSyncRequested = false;
    Command command;
    command.mState = Command::STATE_LOAD;
    command.mVoice = voice;
    command.mChara = chara;
    voice->mOwner = chara;
    command.mVoice->mHandle.SetVolume(volume, 0);
    command.mVoice->mHandle.SetFxSend(1.0f, 1.0f, 1.0f);
    if (atn::AudioDevice::Order()->IsFxSendOff(name) != 0) {
        command.mVoice->mHandle.SetFxSend(0.0f, 0.0f, 0.0f);
    }
    mCommands.push_back(command);
    return voice->mHandle;
}

void GameVoice::PlayBattleVoice(CharaTask* chara, int voice, int delay, float volume, float priority) {
    if (GameTask::instance_ != 0 && !GameTask::instance_->IsBattleVoiceEnabled()) {
        return;
    }
    if ((GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_EVENT) ||
        (Event::Manager::s_Instance != 0 && Event::Manager::s_Instance->mSequence != 0)) {
        return;
    }
    if (GameTask::instance_ != 0 &&
        GameTask::instance_->GetNextSceneInfo().mStep != GameTask::NextSceneInfo::STEP_NONE) {
        return;
    }
    if (!IsTextNearer(priority)) {
        return;
    }
    if (mBattleVoices.full()) {
        return;
    }
    if (!HasFreeVoice()) {
        return;
    }
    if (chara == 0 && FriendManager::instance_ != 0) {
        int friendNum = PlayerManager::instance_->GetCount() - 1;
        if (friendNum > 0) {
            PlayerTask* speaker;
            PlayerTask* first = PlayerManager::instance_->GetIndexChara(rand() % friendNum + 1);
            speaker = first;
            do {
                if (speaker->CanPlayVoice(voice) && speaker->mVoiceTable->GetVoiceName(voice) != 0) {
                    chara = speaker;
                    break;
                }
                speaker = speaker->GetNext();
                if (speaker == 0) {
                    speaker = FriendManager::instance_->GetFriendTop();
                }
            } while (speaker != first);
        }
    }
    if (chara == 0 || !chara->CanPlayVoice(voice)) {
        return;
    }
    const char* name = chara->mVoiceTable->GetVoiceName(voice);
    if (name == 0) {
        return;
    }
    if (Config::instance_->mVoiceLimitLevel >= 1) {
        volume = 0.0f;
    }
    int replace = voice == db::VoiceTable::VOICE_TENSION_MAX_1 || voice == db::VoiceTable::VOICE_GAME_OVER_1 ||
                  voice == db::VoiceTable::VOICE_LEVEL_UP_1;
    int is3D = voice != db::VoiceTable::VOICE_TENSION_MAX_1 && voice != db::VoiceTable::VOICE_GAME_OVER_1 &&
               voice != db::VoiceTable::VOICE_LEVEL_UP_1;
    BattleVoice battleVoice;
    battleVoice.mChara = chara;
    battleVoice.mVoice = voice;
    battleVoice.mName = name;
    battleVoice.mVolume = volume;
    battleVoice.mPriority = priority;
    battleVoice.mIs3D = is3D;
    battleVoice.mReplace = replace;
    battleVoice.mDelay = delay;
    mBattleVoices.push_back(battleVoice);
}

void GameVoice::OpenVoiceMessage(CharaTask* chara, int voice, float priority) {
    atn::SoundHandle handle;
    if (GameTask::instance_ != 0 &&
        GameTask::instance_->GetNextSceneInfo().mStep != GameTask::NextSceneInfo::STEP_NONE) {
        return;
    }
    if (!IsTextNearer(priority)) {
        return;
    }
    if (chara == 0) {
        return;
    }
    const db::VoiceTable* table = chara->mVoiceTable;
    if (table == 0 || table->GetMessageId(voice) <= 0) {
        return;
    }
    GameScene* scene;
    if (GameTask::instance_ != 0) {
        scene = GameTask::instance_->GetCurrentScene();
    } else {
        scene = 0;
    }
    const GameMessage* message = scene != 0 ? scene->GetMessage(table->GetMessageId(voice)) : 0;
    if (message == 0) {
        return;
    }
    GameUI::instance_->OpenMessage(message, 0, priority);
    GameUI::instance_->mSpeaker = chara;
}

CharaTask* GameVoice::GetSpeaker() {
    if (GameUI::instance_ != 0) {
        return GameUI::instance_->mSpeaker;
    }
    return 0;
}

void GameVoice::RemoveChara(CharaTask* chara) {
    if (GameUI::instance_ != 0 && (GameUI::instance_->GetSpeaker() == chara || chara == 0)) {
        GameUI::instance_->SetSpeaker(0);
    }
    for (Command* command = mCommands.begin(); command != mCommands.end();) {
        if (command->mChara == chara) {
            command->mVoice->Reset();
            mCommands.erase(command);
        } else {
            ++command;
        }
    }
    RemoveBattleVoices(chara);
}

void GameVoice::RemoveBattleVoices(CharaTask* chara) {
    for (BattleVoice* voice = mBattleVoices.begin(); voice != mBattleVoices.end();) {
        if (voice->mChara == chara || chara == 0) {
            mBattleVoices.erase(voice);
        } else {
            ++voice;
        }
    }
}

int GameVoice::PrepareVoice(const char* name, int startOffset) {
    Voice* voice = GetFreeVoice(GetSoundNumber(name), 0);
    if (voice == 0 || voice->mIsPrepared || voice->mIsLipSyncRequested) {
        return 0;
    }
    voice->Reset();
    voice->mHandle.Set(PrepareCore(name, startOffset));
    if (voice->mHandle.GetCore() != 0) {
        voice->mIsPrepared = true;
    }
    LoadLipSync(voice, name);
    return 1;
}

int GameVoice::IsLoading() {
    for (int i = 0; i < VOICE_MAX; i++) {
        Voice& voice = mVoices[i];
        if (voice.mHandle.IsLoading() || voice.mBinary.IsLoading()) {
            return 1;
        }
    }
    return 0;
}

int GameVoice::IsPrepared(const char* name) {
    unsigned int id = GetSoundNumber(name);
    for (int i = 0; i < VOICE_MAX; i++) {
        Voice& voice = mVoices[i];
        if (voice.mIsPrepared && id == voice.mHandle.GetSoundId()) {
            return 1;
        }
    }
    return 0;
}

int GameVoice::HasPreparedVoice() {
    for (int i = 0; i < VOICE_MAX; i++) {
        Voice& voice = mVoices[i];
        if (voice.mIsPrepared) {
            return 1;
        }
    }
    return 0;
}

void GameVoice::StopPreparedVoice(const char* name) {
    unsigned int id = GetSoundNumber(name);
    for (int i = 0; i < VOICE_MAX; i++) {
        Voice& voice = mVoices[i];
        if (voice.mIsPrepared && id == voice.mHandle.GetSoundId()) {
            voice.Reset();
        }
    }
}

void GameVoice::CancelVoices(int keepOwner, int keepCommands) {
    for (int i = 0; i < VOICE_MAX; i++) {
        Voice& voice = mVoices[i];
        if (voice.mIsPrepared || voice.mIsLipSyncRequested) {
            voice.Reset();
        }
    }
    mBattleVoices.clear();
    if (!keepCommands) {
        for (unsigned int i = 0; i < mCommands.size(); i++) {
            if (mCommands[i].mVoice != 0) {
                mCommands[i].mVoice->Reset(10, keepOwner);
            }
        }
        mCommands.clear();
    }
}

GameVoice::Voice* GameVoice::GetCharaVoice(CharaTask* chara, const char* name, int replace) {
    unsigned int id = GetSoundNumber(name);
    Voice* result = 0;
    if (id != 0) {
        for (int i = 0; i < mVoiceNum; i++) {
            Voice& voice = mVoices[i];
            if (id == voice.mHandle.GetSoundId()) {
                result = &voice;
                break;
            }
        }
    }
    if (result == 0 && chara != 0) {
        for (int i = 0; i < mVoiceNum; i++) {
            Voice& voice = mVoices[i];
            if (voice.mOwner == chara) {
                voice.Reset(5);
                result = &voice;
                break;
            }
        }
    }
    return result != 0 ? result : GetFreeVoice(id, replace);
}

GameVoice::Voice* GameVoice::GetFreeVoice(unsigned int id, int replace) {
    for (int i = 0; i < VOICE_MAX; i++) {
        Voice& voice = mVoices[i];
        if (voice.mIsPrepared && voice.mHandle.GetCore() == 0) {
            if (atn::ErrorMessage::instance_ != 0) {
                const char* name = atn::AudioDevice::Order()->GetSoundName(voice.mHandle.GetSoundId());
                char text[256];
                sprintf(text, "SoundWarning: stopped invalid prepared voice [%d:%s]\0", voice.mHandle.GetSoundId(),
                        name);
                atn::ErrorMessage::instance_->AddError(text);
            }
            voice.Reset();
        }
    }
    Voice* result = 0;
    if (id != 0) {
        for (int i = 0; i < mVoiceNum; i++) {
            Voice& voice = mVoices[i];
            if (id == voice.mHandle.GetSoundId()) {
                result = &voice;
                break;
            }
        }
    }
    if (result == 0) {
        for (int i = 0; i < mVoiceNum; i++) {
            Voice& voice = mVoices[i];
            if (!voice.mHandle.IsAttachedSound() && voice.mOwner == 0) {
                result = &voice;
                break;
            }
        }
    }
    if (result == 0) {
        for (int i = 0; i < mVoiceNum; i++) {
            Voice& voice = mVoices[i];
            if (!voice.mHandle.IsAttachedSound()) {
                result = &voice;
                break;
            }
        }
    }
    if (result == 0 && replace) {
        int frame = -1;
        for (int i = 0; i < mVoiceNum; i++) {
            Voice& voice = mVoices[i];
            if (voice.mFrame > frame) {
                frame = voice.mFrame;
                result = &voice;
            }
        }
    }
    return result;
}

bool GameVoice::HasFreeVoice() {
    for (int i = 0; i < mVoiceNum; i++) {
        Voice& voice = mVoices[i];
        if (!voice.mHandle.IsAttachedSound()) {
            return true;
        }
    }
    return false;
}

void GameVoice::StopAll(int fadeFrames, int keepPrepared) {
    for (int i = 0; i < VOICE_MAX; i++) {
        Voice& voice = mVoices[i];
        if (!keepPrepared || !voice.mIsPrepared) {
            voice.Reset(fadeFrames);
        }
    }
    mCommands.clear();
    mBattleVoices.clear();
}

void GameVoice::ClearCommandChara(CharaTask* chara) {
    for (unsigned int i = 0; i < mCommands.size(); i++) {
        Command& command = mCommands[i];
        if (command.mChara == chara) {
            command.mChara = 0;
        }
    }
}

bool GameVoice::HasSound(const char* name) {
    return atn::AudioDevice::instance_ != 0 ? atn::AudioDevice::instance_->GetSoundId(name) != 0 : false;
}
