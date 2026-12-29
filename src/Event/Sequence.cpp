// The running event: owns the cuts, the resources and the texts, and goes through the states of loading and playing.
#include "Event/Sequence.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

#include "CharaTask.h"
#include "Config.h"
#include "CrowdManager.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "Event/ActionActor.h"
#include "Event/Actor.h"
#include "Event/Dialog.h"
#include "Event/Manager.h"
#include "GameMessageWindow.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "MapTask.h"
#include "NewStaffRoll.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SetConfig.h"
#include "atn/Crc.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/FadeColor.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MathUtil.h"
#include "atn/Matrix3x4.h"
#include "atn/MemoryManager.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "atn/TextAnimation.h"
#include "db/EventTable.h"

namespace Event {

static const ActionType::Selection s_TypeSelection[] = {
    {"invalid", "invalid"},
    {"main", "main"},
    {"backgound", "backgound"},
    {"in game", "in game"},
};
static const ActionType::Selection s_WaitModeSelection[] = {
    {"continue", "continue"},
    {"freeze", "freeze"},
    {"black out", "black out"},
};
static const ActionType::Selection s_MapTypeSelection[] = {
    {"world", "world"}, {"town", "town"}, {"dungeon", "dungeon"}, {"mp coop", "mp coop"}, {"mp pvp", "mp pvp"},
};

// Attributes of a sequence in its file.
static const ActionType::Param s_Params[] = {
    {"name", CalcCrc32("name", 0), 28, ToParamDefault(""), 0, 0},
    {"type", CalcCrc32("type", 0), 31, ToParamDefault(1), 4, s_TypeSelection},
    {"wait_mode", CalcCrc32("wait_mode", 0), 31, ToParamDefault(0), 3, s_WaitModeSelection},
    {"map_type", CalcCrc32("map_type", 0), 36, ToParamDefault(2), 5, s_MapTypeSelection},
    {"map_id", CalcCrc32("map_id", 0), 37, ToParamDefault(0), 0, 0},
    {"map_sub", CalcCrc32("map_sub", 0), 38, ToParamDefault(0), 0, 0},
    {"msg_file", CalcCrc32("msg_file", 0), 35, ToParamDefault(""), 0, 0},
    {"start_cut", CalcCrc32("start_cut", 0), 26, ToParamDefault(0), 0, 0},
    {"hands", CalcCrc32("hands", 0), 2, ToParamDefault(1), 0, 0},
    {"fov", CalcCrc32("fov", 0), 2, ToParamDefault(1), 0, 0},
    {"origin_x", CalcCrc32("origin_x", 0), 4, ToParamDefault(0.0f), 0, 0},
    {"origin_y", CalcCrc32("origin_y", 0), 5, ToParamDefault(0.0f), 0, 0},
    {"origin_z", CalcCrc32("origin_z", 0), 6, ToParamDefault(0.0f), 0, 0},
    {"pos_x", CalcCrc32("pos_x", 0), 4, ToParamDefault(0.0f), 0, 0},
    {"pos_y", CalcCrc32("pos_y", 0), 5, ToParamDefault(0.0f), 0, 0},
    {"pos_z", CalcCrc32("pos_z", 0), 6, ToParamDefault(0.0f), 0, 0},
    {"angle_y", CalcCrc32("angle_y", 0), 3, ToParamDefault(0.0f), 0, 0},
    {"cut_num", CalcCrc32("cut_num", 0), 0, ToParamDefault(0), 0, 0},
    {"cam_pos_x", CalcCrc32("cam_pos_x", 0), 4, ToParamDefault(0.0f), 0, 0},
    {"cam_pos_y", CalcCrc32("cam_pos_y", 0), 5, ToParamDefault(0.0f), 0, 0},
    {"cam_pos_z", CalcCrc32("cam_pos_z", 0), 6, ToParamDefault(0.0f), 0, 0},
    {"cam_tar_x", CalcCrc32("cam_tar_x", 0), 4, ToParamDefault(0.0f), 0, 0},
    {"cam_tar_y", CalcCrc32("cam_tar_y", 0), 5, ToParamDefault(0.0f), 0, 0},
    {"cam_tar_z", CalcCrc32("cam_tar_z", 0), 6, ToParamDefault(0.0f), 0, 0},
    {"bgm", CalcCrc32("bgm", 0), 2, ToParamDefault(1), 0, 0},
    {"c-event", CalcCrc32("c-event", 0), 2, ToParamDefault(0), 0, 0},
    {"backup_loc", CalcCrc32("backup_loc", 0), 2, ToParamDefault(0), 0, 0},
};

static GameScene* GetGameScene() {
    if (GameTask::instance_ != 0) {
        return GameTask::instance_->GetCurrentScene();
    }
    if (Manager::s_Instance->mScene != 0) {
        return Manager::s_Instance->mScene;
    }
    return 0;
}

static int GetFreeMemory() {
    return atn::MemoryManager::Instance()->mMem1.GetUsedSize() + atn::MemoryManager::Instance()->mMem2.GetUsedSize();
}

Sequence::Sequence(atn::Task* parent)
    : atn::Task(parent), mType(0), mWaitMode(0), mStartCut(0), mOrientation(0.0f), mId(-1), mState(STATE_CREATED),
      mFrame(0.0f), mLastFrame(0.0f), mCurrentCutIndex(0), mLastCutIndex(-1), mMaxLabelId(0), mNotifyFlag(0),
      mCurrentActor(0), mWaitingAction(0), mFileSize(0), mFileBuffer(0), mMessageWindow(0), mDialog(0), mUnk28C(0),
      mUnk290(0) {
    mFlag.mAll = 0;
    SetEmptyHands(1);
    SetCustomFov(1);
    SetBgm(0);
    SetCEvent(0);
    SetBackupLoc(0);
    mOrigin = atn::constant::VEC3_ZERO;
    mPos = atn::constant::VEC3_ZERO;
    mTransition.mType = Transition::TYPE_NONE;
    mTransition.mCut = 0;
    mTransition.mFrame = 0;
    for (int i = 0; i < 4; i++) {
        mTexts[i].Clear();
    }
    strcpy(mSoundBank, "");
    mFreeMemory = mMem = 0;
    mMotions.SetSequence(this);
    mAnimations.SetSequence(this);
    mEffects.SetSequence(this);
    mModels.SetSequence(this);
    mDummies.SetSequence(this);
    mCameras.SetSequence(this);
    mPoses.SetSequence(this);
    mMovies.SetSequence(this);
    mPaths.SetSequence(this);
    mActors.SetSequence(this);
    mActors.Add("!world", 0);
    mCurves.clear();
    mContinueEffects.Create(4, MEMORY_TAG_4, "ContinueEffectList");
}

Sequence::~Sequence() {
    ReleaseResources(0);
}

Sequence* Sequence::SetTask(atn::Task* parent) {
    return new (MEMORY_TAG_4, "", "", 0) Sequence(parent);
}

bool Sequence::Query() {
    return true;
}

void Sequence::SetState(int state) {
    mState = state;
}

void Sequence::StartEvent() {
    if (Manager::s_Instance == 0) {
        return;
    }
    if (mType == TYPE_MAIN || mType == TYPE_IN_GAME) {
        int id = mId;
        db::Event::Table::Entry* entry = db::Event::Table::Instance()->GetEntryById(id);
        if (entry != 0) {
            GameScene* scene = GetGameScene();
            if ((entry->mFlags & db::Event::Table::Entry::FLAG_PLAYER_FRIEND_OFF) ==
                db::Event::Table::Entry::FLAG_PLAYER_FRIEND_OFF && PlayerManager::instance_ != 0) {
                PlayerManager::instance_->FreezeTask();
            }
            if ((entry->mFlags & db::Event::Table::Entry::FLAG_ENEMY_OFF) == db::Event::Table::Entry::FLAG_ENEMY_OFF &&
                EnemyManager::instance_ != 0) {
                if (scene != 0) {
                    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0;
                         enemy = enemy->GetNext()) {
                        if (!enemy->IsFreezeTask()) {
                            GameTask::instance_->GetCurrentScene()->AddFreezeParam(2, enemy->GetScriptId());
                            enemy->SetVisible(0);
                        }
                    }
                }
                EnemyManager::instance_->FreezeTask();
            }
            if ((entry->mFlags & db::Event::Table::Entry::FLAG_TPC_OFF) == db::Event::Table::Entry::FLAG_TPC_OFF &&
                NpcManager::instance_ != 0) {
                NpcManager::instance_->FreezeTask();
            }
            if ((entry->mFlags & db::Event::Table::Entry::FLAG_CROWD_OFF) == db::Event::Table::Entry::FLAG_CROWD_OFF &&
                CrowdManager::sInstance != 0) {
                CrowdManager::sInstance->FreezeTask();
            }
        }
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        for (; player != 0; player = player->GetNext()) {
            player->SetArmsEffects(0, 0);
        }
        EnemyTask* enemy = EnemyManager::instance_ != 0 ? EnemyManager::instance_->GetCharaTop() : 0;
        for (; enemy != 0; enemy = enemy->GetNext()) {
            enemy->SetArmsEffects(0, 0);
        }
        NpcTask* npc = NpcManager::instance_ != 0 ? NpcManager::instance_->GetCharaTop() : 0;
        for (; npc != 0; npc = npc->GetNext()) {
            npc->SetArmsEffects(0, 0);
        }
    }
    SetWaitingAction(0);
    for (int i = 0; i < mActors.GetCount(); i++) {
        mActors[i].SaveState();
    }
    if (mFlag.mEmptyHands) {
        for (int i = 0; i < mActors.GetCount(); i++) {
            if (mActors[i].mFlag.mIsUnused != 1) {
                mActors[i].Equip(-1, 0);
            }
        }
    }
    if (Manager::s_Instance->mStaffRoll != 0 && (mId == db::EVENT_KANAN_SONG || mId == db::EVENT_EMBRACE)) {
        Manager::s_Instance->mStaffRoll->SetTaskPause(0);
        Manager::s_Instance->mStaffRoll->mScrollPos = 0.0f;
    }
    if (mType == TYPE_MAIN || mType == TYPE_IN_GAME) {
        Manager::s_Instance->SaveBackup();
        if (atn::RenderConfig::instance_ != 0) {
            atn::RenderConfig::ColorMatrix& matrix = atn::RenderConfig::instance_->GetColorMatrix();
            matrix.mMonoEnable = 0;
            matrix.mMonoRate = 0.0f;
            atn::RenderConfig::instance_->SetColorMatrix(matrix);
        }
        for (int i = 0; i < 4; i++) {
            Manager::s_Instance->mCameras[i].Reset();
            if (mFlag.mCustomFov == 1) {
                Camera& camera = Manager::s_Instance->mCameras[i];
                camera.mAngleOfView = camera.mFov = atn::math::DegreeToRadian(30.0f);
            } else {
                Camera& camera = Manager::s_Instance->mCameras[i];
                camera.mAngleOfView = camera.mFov = atn::math::DegreeToRadian(60.0f);
            }
        }
        Manager::s_Instance->mActiveCamera = 0;
        if (mDialog != 0) {
            mDialog->Start();
        }
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 && PlayerManager::instance_ != 0) {
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            if (player != 0) {
                GameTask::instance_->GetCurrentMap()->SetHidingPartsVisible(1, player->GetPosition());
            }
        }
    }
}

void Sequence::EndEvent() {
    if (Manager::s_Instance == 0) {
        return;
    }
    if (Manager::s_Instance->mStaffRoll != 0 && mId != db::EVENT_EMBRACE && mId != db::EVENT_SHIP_MOVIE &&
        mId != db::EVENT_STAFF_ROLL) {
        Manager::s_Instance->mStaffRoll->SetTaskPause(1);
        Manager::s_Instance->mStaffRoll->mScrollPos = 0.0f;
    }
    if (mType == TYPE_MAIN || mType == TYPE_IN_GAME) {
        if (Config::instance_->mIsDemo == 0 || mId != db::EVENT_RETURN_TO_ABYSS) {
            Manager::s_Instance->RestoreBackup(mFlag.mBgm, GetKeepActors());
        }
        for (int i = 0; i < 4; i++) {
            Manager::s_Instance->mCameras[i].Reset();
        }
        Manager::s_Instance->AddCommand(Manager::COMMAND_END_SKIP, 0);
        Manager::s_Instance->EndFlash();
        Manager::s_Instance->EndFadeColor();
        mMessageWindow->CloseChoice();
        Manager::s_Instance->mFadeCaptureState = Event::Manager::FADE_CAPTURE_NONE;
        Manager::s_Instance->EndBlackMask(0);
        Manager::s_Instance->ClearCurves();
        Manager::s_Instance->RemoveLights();
        Manager::s_Instance->HideGradation(0);
        Manager::s_Instance->HideGradation(1);
    }
    if (mDialog != 0) {
        mDialog->End();
    }
    for (int i = 0; i < 4; i++) {
        mTexts[i].Clear();
    }
    if (!mFlag.mKeepActors) {
        RestoreActors();
    }
}

void Sequence::RestoreActors() {
    if (Manager::s_Instance == 0) {
        return;
    }
    for (int i = 0; i < mActors.GetCount(); i++) {
        mActors[i].RestoreState();
    }
    if (mType == TYPE_MAIN || mType == TYPE_IN_GAME) {
        db::Event::Table::Entry* entry = db::Event::Table::Instance()->GetEntryById(mId);
        if (entry != 0) {
            GameScene* scene = GetGameScene();
            if (scene != 0) {
                scene->ApplyFreezeParams();
            }
            if ((entry->mFlags & db::Event::Table::Entry::FLAG_PLAYER_FRIEND_OFF) ==
                db::Event::Table::Entry::FLAG_PLAYER_FRIEND_OFF && PlayerManager::instance_ != 0) {
                PlayerManager::instance_->MeltTask();
            }
            if ((entry->mFlags & db::Event::Table::Entry::FLAG_ENEMY_OFF) == db::Event::Table::Entry::FLAG_ENEMY_OFF &&
                EnemyManager::instance_ != 0) {
                EnemyManager::instance_->MeltTask();
            }
            if ((entry->mFlags & db::Event::Table::Entry::FLAG_TPC_OFF) == db::Event::Table::Entry::FLAG_TPC_OFF &&
                NpcManager::instance_ != 0) {
                NpcManager::instance_->MeltTask();
            }
            if ((entry->mFlags & db::Event::Table::Entry::FLAG_CROWD_OFF) == db::Event::Table::Entry::FLAG_CROWD_OFF &&
                CrowdManager::sInstance != 0) {
                CrowdManager::sInstance->MeltTask();
            }
        }
        if (Config::instance_->mIsDemo == 0 || mId != db::EVENT_RETURN_TO_ABYSS) {
            Manager::s_Instance->RestoreSounds(mFlag.mBgm);
        }
    }
}

void Sequence::Execute() {
    UpdateState();
    for (int i = 0; i < mActors.GetCount(); i++) {
        mActors[i].Update();
    }
    if (mDialog != 0 && GetState() >= STATE_UNPREPARED && !IsPaused()) {
        mDialog->Update();
    }
}

void Sequence::UpdateState() {
    switch (mState) {
    case STATE_LOADING_XML:
    case STATE_LOADING_BIN:
        if (!mFile.IsLoading()) {
            CreateFromFileData();
            FreeFile();
            MarkUnusedActors();
            mState = STATE_LOADED;
            SetLightCommandInfos();
        }
        break;
    case STATE_LOADED:
        mState = STATE_UNPREPARED;
        if (mFlag.mPrepareWhenLoaded == 1) {
            Prepare();
            mFlag.mPrepareWhenLoaded = 0;
        } else {
            FreezeTask();
        }
        break;
    case STATE_PREPARING:
        Manager::s_Instance->PreloadNextVoice(0, 0);
        if (mFlag.mIsPackLoading) {
            if (!mPack.IsLoading()) {
                LoadResources();
                mFlag.mIsPackLoading = 0;
            }
        } else if (IsPrepareComplete()) {
            mPack.Release();
            if (IsPlayWhenReady()) {
                mState = STATE_PLAY;
                mFlag.mPlayWhenReady = 0;
            } else {
                mState = STATE_READY;
            }
        }
        break;
    case STATE_STOP:
        EndEvent();
        mState = STATE_READY;
        break;
    case STATE_PLAY:
        if (Manager::s_Instance->mStoppedId > 0) {
            Manager::s_Instance->EndStoppedSequence();
        }
        StartEvent();
        mState = STATE_PLAYING;
        if (mId >= db::EVENT_LANDMARK_FIRST && mId <= db::EVENT_LANDMARK_LAST) {
            atn::D2A_Task* task = mAnimations[0].GetObject();
            float width = atn::Font::instance_->GetFontSizeUnicode(
                20.0f, task->GetVars().GetVariableString("mapName")->GetValue(0, 0).c_str(), true, 1, 0.0f);
            task->SetVariableFloat("strLength", width);
        }
        // fall through
    case STATE_PLAYING:
        UpdateActions();
        break;
    case STATE_PAUSE:
        mState = STATE_PAUSED;
        mDemoEndFrames = 0;
        // fall through
    case STATE_PAUSED:
        if (Config::instance_->mIsDemo != 0 && mId == db::EVENT_RETURN_TO_ABYSS) {
            if (mDemoEndFrames > 0) {
                if (--mDemoEndFrames == 0) {
                    mState = STATE_FINISH;
                }
            } else {
                mDemoEnd->SetTaskPause(0);
                if (mDemoEnd->IsFinished() && Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE)) {
                    mDemoEnd->SetTimerStep(-1.5f);
                    mDemoEndFrames = 30;
                    atn::FadeColor* fade = atn::FadeColor::SetTask(this, 30, 0xFFFFFFFF, 0xFF000000);
                    fade->mActive = 1;
                    fade->SetHold(10);
                    fade->mDeleteAtEnd = 1;
                    fade->mDepth = -0.01f;
                }
            }
        }
        break;
    case STATE_FINISH:
        EndEvent();
        mState = STATE_FINISHED;
        break;
    }
}

void Sequence::Draw() {
    if (mState == STATE_PLAYING) {
        for (int i = 0; i < 4; i++) {
            if (mTexts[i].mMessage != 0) {
                float frame = mFrame;
                float start = mTexts[i].mStart;
                float end = mTexts[i].mLength + mTexts[i].mStart;
                if ((frame < start || end < frame) && !(mTexts[i].mFlags & Text::FLAG_STAY)) {
                    mTexts[i].Clear();
                } else {
                    float alpha = 1.0f;
                    if (frame < start + 5.0f && !(mTexts[i].mFlags & Text::FLAG_NO_FADE_IN)) {
                        alpha = (frame - start) / 5.0f;
                    } else if (frame > end - 5.0f && !(mTexts[i].mFlags & Text::FLAG_STAY)) {
                        alpha = (end - frame) / 5.0f;
                    }
                    DrawText(mTexts[i].mMessage->mText, mTexts[i].mX, mTexts[i].mY, alpha, mTexts[i].mLayout,
                             mTexts[i].mAlign, mTexts[i].mColor, mTexts[i].mFlags);
                }
            }
        }
    }
    if (mFlag.mReleaseRequested == 1) {
        ReleaseResources(1);
        mFlag.mReleaseRequested = 0;
    }
    if (mFlag.mActorReleaseRequested == 1) {
        if (mFlag.mIsLoaded == 1) {
            mActors.Release();
            mFlag.mIsLoaded = 0;
            mFlag.mKeepActors = 0;
            mFlag.mActorReleaseRequested = 0;
        }
        mFlag.mActorReleaseRequested = 0;
    }
}

void Sequence::Prepare() {
    mFreeMemory = GetFreeMemory();
    if (mState < STATE_UNPREPARED) {
        mFlag.mPrepareWhenLoaded = 1;
    } else if (mFlag.mIsLoaded != 1) {
        char path[256];
        sprintf(path, "/eventpacks/%s", mPackName.c_str());
        if (atn::FileExist(path)) {
            mPack.Load(path, 0, 1, 0);
            mFlag.mIsPackLoading = 1;
        } else {
            LoadResources();
            mFlag.mIsPackLoading = 0;
        }
        sprintf(mSoundBank, "GROUP_EV%04d\0", mId);
        atn::SE::LoadBank(mSoundBank);
        mFlag.mIsLoaded = 1;
        mState = STATE_PREPARING;
        MeltTask();
    }
}

void Sequence::LoadResources() {
    mMotions.Load();
    mAnimations.Load();
    mEffects.Load();
    mModels.Load();
    mDummies.Load();
    mCameras.Load();
    mPoses.Load();
    mMovies.Load();
    mPaths.Load();
    mActors.Load();
    if (!mMessageFile.empty()) {
        int position = mMessageFile.find_last_of('_');
        if (position == std::string::npos) {
            mMessageFile = atn::FileGetNameWithoutExtension(mMessageFile) + "_xx.u16";
        } else if (mMessageFile.substr(position).size() == 7) {
            mMessageFile = mMessageFile.substr(0, position) + "_xx.u16";
        } else {
            mMessageFile = atn::FileGetNameWithoutExtension(mMessageFile) + "_xx.u16";
        }
        mMessages.LoadRequest(mMessageFile.c_str());
    }
    if (mMessageWindow == 0) {
        mMessageWindow = GameMessageWindow::SetTask(this);
        if (mDialog == 0) {
            if (mFlag.mCEvent == 1 && (mType == TYPE_MAIN || mType == TYPE_IN_GAME)) {
                mDialog = Dialog::SetTask(this);
            }
            for (int i = 0; i < GetCutNum(); i++) {
                Cut* cut = GetCut(i);
                for (int j = 0; j < cut->GetSectionCount(); j++) {
                    Section* section = cut->GetSection(j);
                    if (section->GetType() == ActionType::CATEGORY_ACTOR) {
                        for (int k = 0; k < section->GetChannelCount(); k++) {
                            Channel* channel = section->GetChannel(k);
                            if (channel->mType == ActionType::TYPE_ACTOR_SETTING) {
                                for (int l = 0; l < channel->GetActionCount(); l++) {
                                    Action* action = channel->GetAction(l);
                                    if (action->GetParamInt(0) == ActionActorSetting::TYPE_EQUIP) {
                                        Actor* actor = mActors.Find(section->GetId());
                                        int category = action->GetParam(1)->GetEquipmentCategory();
                                        actor->HasEquipment(category, action->GetParam(1)->GetEquipmentNo());
                                    }
                                }
                            }
                        }
                    }
                }
            }
            if (mId == db::EVENT_KANAN_SONG) {
                Manager::s_Instance->CreateStaffRoll();
                Manager::s_Instance->mStaffRoll->SetTaskPause(1);
            }
            if (mId == db::EVENT_EMBRACE) {
                Manager::s_Instance->CreateStaffRoll();
                Manager::s_Instance->mStaffRoll->SetTaskPause(1);
                Manager::s_Instance->mStaffRoll->mSpeed /= 1.31f;
                Manager::s_Instance->mStaffRoll->mStartWaitTime = 1763.0f;
            }
            if (Config::instance_->mIsDemo != 0 && mId == db::EVENT_RETURN_TO_ABYSS) {
                mDemoEnd = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_demo_end.d2a", 0);
                mDemoEnd->SetTaskPause(1);
                mDemoEnd->SetLoop(0);
            }
        }
    }
}

int Sequence::IsPrepareComplete() {
    if (mFlag.mIsLoaded != 1) {
        return 0;
    }
    if (mFlag.mIsPackLoading) {
        return 0;
    }
    for (int i = 0; i < mActors.GetCount(); i++) {
        Actor* actor = &mActors[i];
        if (actor != 0 && actor->IsChara()) {
            CharaTask* chara = actor->GetChara();
            if (chara != 0 && chara->IsLoading()) {
                return 0;
            }
        }
    }
    if (!mMotions.Check()) {
        return 0;
    }
    if (!mAnimations.Check()) {
        return 0;
    }
    if (!mEffects.Check()) {
        return 0;
    }
    if (!mModels.Check()) {
        return 0;
    }
    if (!mDummies.Check()) {
        return 0;
    }
    if (!mCameras.Check()) {
        return 0;
    }
    if (!mPoses.Check()) {
        return 0;
    }
    if (!mMovies.Check()) {
        return 0;
    }
    if (!mActors.Check()) {
        return 0;
    }
    if (mMessages.IsLoading()) {
        return 0;
    }
    if (!mMessageWindow->IsQueriedTask()) {
        return 0;
    }
    if (mDialog != 0 && !mDialog->IsQueriedTask()) {
        return 0;
    }
    if (atn::SE::IsLoadingBank(mSoundBank)) {
        return 0;
    }
    if (GameVoice::instance_ != 0 && GameVoice::instance_->IsLoading()) {
        return 0;
    }
    if (Manager::s_Instance->IsMultiAudioLoading()) {
        return 0;
    }
    int memory = mFreeMemory - GetFreeMemory();
    mMem = memory != 0 ? memory : mMem;
    for (int i = 0; i < mPoses.GetCount(); i++) {
        mPoses[i].CreateElements();
    }
    return !Manager::s_Instance->IsStaffRollLoading();
}

void Sequence::RequestRelease(int keepActors) {
    if (mFlag.mIsLoaded == 1) {
        mFlag.mReleaseRequested = 1;
    }
    if (!keepActors) {
        RequestActorRelease();
    }
}

void Sequence::RequestActorRelease() {
    if (mFlag.mIsLoaded == 1) {
        mFlag.mActorReleaseRequested = 1;
    }
}

void Sequence::ReleaseResources(int deleteTasks) {
    if (mFlag.mIsLoaded != 1) {
        return;
    }
    mFlag.mDeleteTasks = deleteTasks != 0;
    mPack.Release();
    mMotions.Release();
    mAnimations.Release();
    mEffects.Release();
    mModels.Release();
    mDummies.Release();
    mCameras.Release();
    mPoses.Release();
    mMovies.Release();
    mPaths.Release();
    if (!mFlag.mKeepActors) {
        mActors.Release();
    }
    mMessages.Destroy();
    if (deleteTasks) {
        if (mMessageWindow != 0) {
            mMessageWindow->DeleteTask();
            mMessageWindow = 0;
        }
        if (mDialog != 0) {
            mDialog->DeleteTask();
            mDialog = 0;
        }
        if (Manager::s_Instance->mStaffRoll != 0 && mId != db::EVENT_EMBRACE && mId != db::EVENT_SHIP_MOVIE) {
            Manager::s_Instance->DeleteStaffRoll();
        }
    }
    atn::SE::ReleaseBank(mSoundBank);
    mFrame = 0.0f;
    mLastFrame = 0.0f;
    if (!mFlag.mKeepActors) {
        mFlag.mIsLoaded = 0;
    }
    mFlag.mSoundPrepared = 0;
    mState = STATE_LOADED;
}

Cut* Sequence::AddCut() {
    int id = 0;
    for (int i = 0; i < (int)mCuts.size(); i++) {
        if (mCuts[i]->GetId() >= id) {
            id = mCuts[i]->GetId() + 1;
        }
    }
    mCuts.push_back(boost::shared_ptr<Cut>(new (MEMORY_TAG_4, "", "", 0) Cut(this, id)));
    return mCuts.back().get();
}

// Removed by the linker. Reconstructed from the texts "Memory allocation failure" at 0x8079449C to 0x80794598, one for
// each kind of resource, between that of AddCut and that of AddCurve: a member of DataManager that is inlined asked for
// the memory of all vectors; the name and body are not proven.
void Sequence::ReserveData(DataKind kind, int count) {
    switch (kind) {
    case DATA_MOTION:
        mMotions.Reserve(count);
        break;
    case DATA_ANIMATION:
        mAnimations.Reserve(count);
        break;
    case DATA_EFFECT:
        mEffects.Reserve(count);
        break;
    case DATA_MODEL:
        mModels.Reserve(count);
        break;
    case DATA_DUMMY:
        mDummies.Reserve(count);
        break;
    case DATA_STRING:
        mStrings.Reserve(count);
        break;
    case DATA_CAMERA:
        mCameras.Reserve(count);
        break;
    case DATA_POSE:
        mPoses.Reserve(count);
        break;
    case DATA_MOVIE:
        mMovies.Reserve(count);
        break;
    case DATA_PATH:
        mPaths.Reserve(count);
        break;
    case DATA_ACTOR:
        mActors.Reserve(count);
        break;
    }
}

int Sequence::GetCutIndex(const Cut* cut) const {
    for (unsigned int i = 0; i < mCuts.size(); i++) {
        if (cut == mCuts[i].get()) {
            return i;
        }
    }
    return -1;
}

const Cut* Sequence::GetCurrentCut() const {
    if (mCurrentCutIndex < 0 || mCurrentCutIndex >= (short)mCuts.size()) {
        return 0;
    }
    return mCuts[mCurrentCutIndex].get();
}

Cut* Sequence::GetCurrentCut() {
    if (mCurrentCutIndex < 0 || mCurrentCutIndex >= (short)mCuts.size()) {
        return 0;
    }
    return mCuts[mCurrentCutIndex].get();
}

void Sequence::SetCurrentCutIndex(int cut) {
    mCurrentCutIndex = cut;
    mLastCutIndex = -1;
    mFrame = 0.0f;
    mLastFrame = 0.0f;
    if (mState == STATE_PLAYING) {
        for (int i = 0; i < mActors.GetCount(); i++) {
            Actor* actor = &mActors[i];
            if (actor != 0) {
                actor->ClearMotions();
            }
        }
    }
}

Label* Sequence::FindLabel(int id) const {
    for (int i = 0; i < GetCutNum(); i++) {
        Cut* cut = GetCut(i);
        for (int j = 0; j < cut->GetLabelCount(); j++) {
            Label* label = cut->GetLabel(j);
            if (id == label->mId) {
                return label;
            }
        }
    }
    return 0;
}

inline void Sequence::JumpToLabel(const Label* label) {
    const Cut* cut = label->mCut;
    JumpToCut(GetCutIndex(cut), label->mFrame);
}

void Sequence::Jump(int id) {
    if (id == -1) {
        return;
    }
    if (id & ID_CUT) {
        JumpToCut(GetCutIndex(FindCut(id & ~ID_CUT)), 0);
    } else {
        Label* label = FindLabel(id);
        if (label != 0) {
            JumpToLabel(label);
        }
    }
}

void Sequence::JumpToCut(int cut, int frame) {
    mTransition.mType = Transition::TYPE_JUMP;
    mTransition.mCut = cut;
    mTransition.mFrame = frame;
}

void Sequence::SkipToFrame(int cut, int frame) {
    mTransition.mType = Transition::TYPE_SKIP;
    mTransition.mCut = cut;
    mTransition.mFrame = frame;
}

void Sequence::SetText(int index, const GameMessage* message, int layout, int align, unsigned int color,
                       unsigned int flags, float start, float length, float x, float y) {
    mTexts[index].mMessage = message;
    mTexts[index].mStart = start;
    mTexts[index].mLength = length;
    mTexts[index].mX = x;
    mTexts[index].mY = y;
    mTexts[index].mLayout = layout;
    mTexts[index].mAlign = align;
    mTexts[index].mColor = color;
    if (mTexts[index].mFlags & Text::FLAG_STAY) {
        flags |= Text::FLAG_NO_FADE_IN;
    }
    mTexts[index].mFlags = flags;
}

void Sequence::DrawText(const wchar_t* text, float x, float y, float alpha, int layout, int align, unsigned int color,
                        unsigned int flags) {
    if (layout == 0 && align == 0 && SetConfig::instance_->GetEventUI().mShowDialog == 0) {
        return;
    }
    float width = atn::GraphicsDevice::instance_->GetWidth();
    float height = atn::GraphicsDevice::instance_->GetHeight();
    int length = wcslen(text);
    if (length == 0) {
        return;
    }
    wchar_t buffer[256];
    wcscpy(buffer, text);
    int lineNum = 1;
    for (int i = 0; i < length - 1; i++) {
        if (buffer[i] == L'\\' && buffer[i + 1] == L'n') {
            buffer[i] = buffer[i + 1] = L'\n';
            lineNum++;
        }
    }
    float offset = lineNum > 1 ? 20.0f * -(lineNum - 1) / 2.0f : 0.0f;
    atn::Color textColor(color);
    textColor.a = alpha;
    int shadowAlpha = 255.0f * alpha;
    wchar_t* next;
    int i = 0;
    wchar_t* line = atn::wcstok(buffer, L"\n", &next);
    while (line != 0) {
        float left;
        switch (align) {
        case atn::TextAnimation::ALIGN_CENTER:
            left = width * x - 0.5f * atn::Font::instance_->GetFontSizeUnicode(20.0f, line, true, 1, 0.0f);
            break;
        case atn::TextAnimation::ALIGN_LEFT:
            left = width * x;
            break;
        case atn::TextAnimation::ALIGN_RIGHT:
            left = width * x - atn::Font::instance_->GetFontSizeUnicode(20.0f, line, true, 1, 0.0f);
            break;
        }
        float lineTop = 20.0f * i++;
        float top = height * y + lineTop + offset;
        if (flags & Text::FLAG_OUTLINE) {
            atn::DrawHelper::instance_->DrawFontU(left - 1.0f, top - 1.0f, -1.0f, 20.0f, 20.0f, line, shadowAlpha << 24,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(left - 1.0f, top + 1.0f, -1.0f, 20.0f, 20.0f, line, shadowAlpha << 24,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(left + 1.0f, top + 1.0f, -1.0f, 20.0f, 20.0f, line, shadowAlpha << 24,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(left + 1.0f, top - 1.0f, -1.0f, 20.0f, 20.0f, line, shadowAlpha << 24,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        } else if (flags & Text::FLAG_SHADOW) {
            atn::DrawHelper::instance_->DrawFontU(left + 1.0f, top + 1.0f, -1.0f, 20.0f, 20.0f, line, shadowAlpha << 24,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        }
        atn::DrawHelper::instance_->DrawFontU(left, top, -1.0f, 20.0f, 20.0f, line, textColor.ToArgb(), true, 1, 0.0f,
                                              false, 0, 0.0f, 0.0f, 0xFF000000);
        line = atn::wcstok(0, L"\n", &next);
    }
}

atn::Vector3 Sequence::ToWorldPosition(const atn::Vector3& position) const {
    atn::Vector3 result = position;
    float angle = mOrientation;
    result -= mOrigin;
    atn::Matrix3x4 matrix = atn::RotMatrix('y', angle);
    result.Transform(matrix);
    result += mPos;
    return result;
}

atn::Vector3 Sequence::ToWorldDirection(const atn::Vector3& direction) const {
    float angle = mOrientation;
    atn::Vector3 result = direction;
    atn::Matrix3x4 matrix = atn::RotMatrix('y', angle);
    result.Transform(matrix);
    return result;
}

float Sequence::ToWorldAngle(float angle) const {
    return angle + mOrientation;
}

int Sequence::HasCharaActor(int kind, int id) {
    for (int i = 0; i < mActors.GetCount(); i++) {
        Actor* actor = &mActors[i];
        if (actor->GetName().length() == 0 || actor->GetName()[0] == '!') {
            continue;
        }
        int found = 0;
        unsigned short prefix = (actor->GetName()[0] << 8) | actor->GetName()[1];
        switch (prefix) {
        case 'em':
            found = kind == CharaTask::TYPE_ENEMY;
            break;
        case 'fr':
            found = kind == CharaTask::TYPE_FRIEND;
            break;
        case 'np':
            found = kind == CharaTask::TYPE_NPC;
            break;
        }
        if (found) {
            char text[32];
            memset(text, 0, sizeof(text));
            int length = 0;
            for (int j = 2; j < (int)actor->GetName().length(); j++) {
                if (actor->GetName()[j] >= '0' && actor->GetName()[j] <= '9') {
                    text[length++] = actor->GetName()[j];
                }
            }
            int number = atoi(text);
            if (number == id) {
                return 1;
            }
        }
    }
    return 0;
}

void Sequence::MarkUnusedActors() {
    for (int i = 0; i < mActors.GetCount(); i++) {
        mActors[i].mFlag.mIsUnused = 1;
    }
    for (int i = 0; i < GetCutNum(); i++) {
        Cut* cut = GetCut(i);
        for (int j = 0; j < cut->GetSectionCount(); j++) {
            Section* section = cut->GetSection(j);
            if (section->GetType() == ActionType::CATEGORY_ACTOR) {
                Actor* actor = GetActors().Find(section->GetId());
                if (actor != 0) {
                    actor->mFlag.mIsUnused = 0;
                }
            }
        }
    }
}

void Sequence::AddCurve(int id, const atn::BezierCubicCurve& curve) {
    BezierCurve entry;
    std::vector<atn::Vector3> points;
    for (int i = 0; i < curve.GetCount(); i++) {
        points.push_back(curve.GetPoint(i));
    }
    if (!points.empty()) {
        entry.mCurve.SetPoints(points);
    }
    entry.mId = id;
    mCurves.push_back(entry);
}

atn::BezierCubicCurve* Sequence::FindCurve(int id) {
    for (int i = 0; i < (int)mCurves.size(); i++) {
        if (id == mCurves[i].mId) {
            return &mCurves[i].mCurve;
        }
    }
    return 0;
}

void Sequence::SetContinueEffect(unsigned int index, int effectId, int group) {
    if (index <= 3) {
        ContinueEffectData& effect = mContinueEffects[index];
        effect.mEffectId = effectId;
        effect.mGroup = group;
    }
}

int Sequence::GetContinueEffect(unsigned int index, int effectId) {
    if (index <= 3 && effectId == mContinueEffects[index].mEffectId) {
        return mContinueEffects[index].mGroup;
    }
    return -1;
}

// Removed by the linker. Reconstructed from the functions of vector<Path> that this file still emits (0x8054474C,
// 0x80545294, 0x805455D0 and 0x80545B94) while push_back_slow, construct and append are only in the file of the parser:
// the vector was made longer here without a push_back. The copy constructors 0x80543730, 0x805437E8 and 0x80543C04
// stand in the order that a member of DataManager outside of the class gives; the name and body are not proven.
void Sequence::ResizePaths(int count) {
    mPaths.Resize(count);
}

int StringData::check() const {
    return 1;
}

void StringData::release() {}

void StringData::load() {}

int DummyData::check() const {
    return 1;
}

void DummyData::release() {}

void DummyData::load() {}

}  // namespace Event
