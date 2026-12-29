#include "GameMessageWindow.h"

#include "Config.h"
#include "GameEventScript.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameTextMessageWindow.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "MemoryTag.h"
#include "atn/Pad.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/Vector4.h"
#include "atn/WordWrap.h"
#include "db/CharaParam.h"
#include "db/VoiceLength.h"
#include "std/basic_string.h"
#include "std/vector.h"

static const char* const sLayout = "/data/d2anime/ui_talk.d2a";
static const char* const sFriendLayout = "/data/d2anime/ui_friend_mes.d2a";
static const char* const sMenuSe[] = {"SE_UICOM_003", "SE_UICOM_027"};  // 0x8074FCE8, name descriptive

// Plays a sound of the menus.
// 0x803B42E8, name descriptive; the same code as PlayEventSe (0x803935AC)
atn::SoundHandle PlayMenuSe(const char* name, float volume) {
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_SYSTEM;
    }
    atn::SoundHandle sound = atn::SE::Play(name, volume, 0, -1);
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
    }
    return sound;
}

// The same by the number in the list above.
atn::SoundHandle PlayMenuSe(int no, float volume) {  // 0x803B4338, name descriptive
    return PlayMenuSe(sMenuSe[no], volume);
}

// The ROM has no copy of this function: its only call is inlined, and the linker removes what is not used.
GameChoiceWindow* GameChoiceWindow::SetTask(atn::Task* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) GameChoiceWindow(parent);
    }
    return 0;
}

GameChoiceWindow::GameChoiceWindow(atn::Task* parent)
    : atn::Task(parent), mMessage(0), mTime(0), mState(STATE_CLOSED), mAnswer(0), mChoiceNum(0) {
    mBase = Layout::SetTask(this, "/data/d2anime/ui_select_4.d2a");
    mBase->SetLoop(false);
    mBase->SetTaskPause(1);
    mChoices[0] = Layout::SetTask(this, "/data/d2anime/ui_select_4_l.d2a");
    mChoices[0]->SetTaskPause(1);
    mChoices[1] = Layout::SetTask(this, "/data/d2anime/ui_select_4_r.d2a");
    mChoices[1]->SetTaskPause(1);
    mChoices[2] = Layout::SetTask(this, "/data/d2anime/ui_select_4_u.d2a");
    mChoices[2]->SetTaskPause(1);
    mChoices[3] = Layout::SetTask(this, "/data/d2anime/ui_select_4_d.d2a");
    mChoices[3]->SetTaskPause(1);
    mSelected = 0;
}

GameChoiceWindow::~GameChoiceWindow() {}

bool GameChoiceWindow::Query() {
    if (IsChildTaskAllQueried()) {
        mBase->SetTaskPause(0);
        mBase->FreezeTask();
        mBase->SetLoop(false);
        mSelected = 0;
        for (int i = 0; i < CHOICE_MAX; i++) {
            mChoices[i]->SetTaskPause(0);
            mChoices[i]->FreezeTask();
            mChoices[i]->SetLoop(false);
            mChoices[i]->SetStep(0.0f);
        }
        return true;
    }
    return false;
}

void GameChoiceWindow::Execute() {
    switch (mState) {
    case STATE_OPENING:
        mTime++;
        for (int i = 0; i < CHOICE_MAX; i++) {
            mChoices[i]->SetTimer(mTime);
        }
        if (mTime >= 15.0f) {
            mState = STATE_OPEN;
            mTime = 0;
            mStickFree = Config::instance_->GetKeyInput().GetStick(0) < 0.4f;
        }
        break;
    case STATE_CLOSING:
        for (int i = 0; i < CHOICE_MAX; i++) {
            mChoices[i]->SetTimer(31.0f + mTime);
        }
        if (mSelected != 0) {
            mSelected->SetTimer(16.0f + mTime);
        }
        mTime++;
        if (mSelected != 0) {
            if (mTime >= 15.0f) {
                mState = STATE_CLOSED;
                mSelected = 0;
            }
        } else {
            mState = STATE_CLOSED;
        }
        break;
    case STATE_OPEN:
        for (int i = 0; i < CHOICE_MAX; i++) {
            mChoices[i]->SetTimer(15.0f);
        }
        if (mStickFree) {
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT)) {
                Select(0);
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT)) {
                Select(1);
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
                Select(2);
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
                Select(3);
            }
        } else {
            mStickFree = Config::instance_->GetKeyInput().GetStick(0) < 0.4f;
        }
        break;
    case STATE_ANSWERED:
        for (int i = 0; i < CHOICE_MAX; i++) {
            mChoices[i]->SetTimer(15.0f);
        }
        break;
    }

    if (mState == STATE_CLOSED) {
        mBase->FreezeTask();
        for (int i = 0; i < CHOICE_MAX; i++) {
            mChoices[i]->FreezeTask();
        }
    } else {
        mBase->MeltTask();
        for (int i = 0; i < CHOICE_MAX; i++) {
            if (mEnabled[i]) {
                mChoices[i]->MeltTask();
            } else {
                mChoices[i]->FreezeTask();
            }
        }
    }

    atn::D2ARect rect;
    rect = mBase->GetRect("select_left");
    mChoices[0]->SetVariablePosNoSize("basePoint", rect);
    mChoices[0]->SetVariableFloat("canSelect", 1.0f);
    mChoices[0]->SetVariableFloat("skipSelect", 0.0f);
    rect = mBase->GetRect("select_right");
    mChoices[1]->SetVariablePosNoSize("basePoint", rect);
    mChoices[1]->SetVariableFloat("canSelect", 1.0f);
    mChoices[1]->SetVariableFloat("skipSelect", 0.0f);
    rect = mBase->GetRect("select_up");
    mChoices[2]->SetVariablePosNoSize("basePoint", rect);
    mChoices[2]->SetVariableFloat("canSelect", 1.0f);
    mChoices[2]->SetVariableFloat("skipSelect", 0.0f);
    rect = mBase->GetRect("select_down");
    mChoices[3]->SetVariablePosNoSize("basePoint", rect);
    mChoices[3]->SetVariableFloat("canSelect", 1.0f);
    mChoices[3]->SetVariableFloat("skipSelect", 0.0f);
}

bool GameChoiceWindow::IsAnswered() const {
    return mState == STATE_ANSWERED;
}

// Size of the text of a choice. Set from an integer, as in chr/ControlCdn.cpp: the compiler then keeps it as a variable
// in front of the constants of the next function, as the game does (0x80885C38). The name is descriptive.
static const float CHOICE_TEXT_SIZE = 13;

// Divides the text into the four choices. A choice without a text is left out; the first one stays if all are empty.
void GameChoiceWindow::SetChoices() {
    mAnswer = -1;
    mChoiceNum = 1;

    std::wstring text(mMessage->mText);
    ReplaceTextValues(text);
    std::vector<std::wstring> lines;
    WrapTextLines(lines, text.c_str(), 100000.0f, CHOICE_TEXT_SIZE, true, 1, 0.0f, 0);
    mChoiceNum = lines.size();
    while (lines.size() < CHOICE_MAX) {
        lines.push_back(L"\0");
    }

    bool isEmpty = true;
    for (int i = 0; i < CHOICE_MAX; i++) {
        mEnabled[i] = lines[i].c_str()[0] != 0;
        if (mEnabled[i]) {
            isEmpty = false;
        }
    }
    if (isEmpty) {
        mEnabled[0] = 1;
    }

    mChoices[0]->SetVariableString("text", lines[0].c_str());
    mChoices[1]->SetVariableString("text", lines[1].c_str());
    mChoices[2]->SetVariableString("text", lines[2].c_str());
    mChoices[3]->SetVariableString("text", lines[3].c_str());
    mChoices[0]->SetVariableString("textSub", lines[0].c_str());
    mChoices[1]->SetVariableString("textSub", lines[1].c_str());
    mChoices[2]->SetVariableString("textSub", lines[2].c_str());
    mChoices[3]->SetVariableString("textSub", lines[3].c_str());
    mChoices[0]->SetVariableFloat("iconOn", 0.0f);
    mChoices[1]->SetVariableFloat("iconOn", 0.0f);
    mChoices[2]->SetVariableFloat("iconOn", 0.0f);
    mChoices[3]->SetVariableFloat("iconOn", 0.0f);
    mChoices[2]->SetVariableFloat("tensionOn", 0.0f);
}

inline GameMessageWindow::GameMessageWindow(atn::Task* parent)
    : atn::Task(parent), mMessage(0), mState(STATE_CLOSED), mTime(0) {
    mWindow = atn::D2A_TaskInstanceBase<32, 8>::SetTask(this, sLayout);
    mWindow->SetLoop(false);
    mWindow->SetTaskPause(1);
    mChoice = GameChoiceWindow::SetTask(this);
}

GameMessageWindow* GameMessageWindow::SetTask(atn::Task* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) GameMessageWindow(parent);
    }
    return 0;
}

GameMessageWindow::~GameMessageWindow() {}

bool GameMessageWindow::Query() {
    if (IsChildTaskAllQueried()) {
        mWindow->SetTaskPause(0);
        mWindow->FreezeTask();
        return true;
    }
    return false;
}

void GameMessageWindow::Execute() {
    switch (mState) {
    case STATE_OPENING:
        if (mWindow->GetTimer() >= mWindow->GetLastFrame()) {
            mState = STATE_OPEN;
        }
        break;
    case STATE_CLOSING:
        if (mWindow->IsFreezeTask() || mWindow->GetTimer() <= 1.0f) {
            mState = STATE_CLOSED;
            mWindow->FreezeTask();
        }
        break;
    case STATE_OPEN:
        if (mTime > 0) {
            if (--mTime == 0) {
                mState = STATE_CLOSING;
                mWindow->SetStep(-1.5f);
            }
        }
        break;
    }

    atn::Vector4 uv = Config::instance_->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE);
    mWindow->SetVariableUv("btnUv", uv);
    mWindow->SetVariableUv("btnUvMask", uv);
}

void GameMessageWindow::Open(const GameMessage& message, int time) {
    mMessage = &message;
    mState = STATE_OPENING;
    mWindow->SetTimer(0.0f);
    mWindow->SetStep(1.5f);
    mWindow->MeltTask();
    mTime = time;
    SetMessage();
}

void GameMessageWindow::Close(int now) {
    if (now == 0) {
        mState = STATE_CLOSING;
        mWindow->SetStep(-1.5f);
    } else {
        mState = STATE_CLOSED;
        mWindow->FreezeTask();
    }
}

void GameMessageWindow::CloseChoice() {
    mChoice->Close();
    if (IsOpen()) {
        mState = STATE_OPEN;
    }
}

void GameMessageWindow::OpenNext(const GameMessage& message, int time) {
    mMessage = &message;
    mTime = time;
    SetMessage();
}

void GameMessageWindow::OpenChoice(int id) {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
        const GameMessage* message = GameTask::instance_->GetCurrentScene()->GetMessage(id);
        if (message != 0) {
            OpenChoice(message);
        }
    }
}

void GameMessageWindow::OpenChoice(const GameMessage* message) {
    mChoice->Open(message);
    if (IsOpen()) {
        mState = STATE_CHOICE;
    }
}

int GameMessageWindow::IsDecided() const {
    if (mState == STATE_OPEN) {
        return atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A);
    }
    return 0;
}

void GameMessageWindow::SetMessage() {
    float width = 640.0f;
    float size = 20.0f;
    atn::d2a::VarFloat* var = mWindow->GetVariableFloat("textWidth");
    if (var != 0) {
        width = var->GetValue(0, 0);
    }
    var = mWindow->GetVariableFloat("fontSize_text");
    if (var != 0) {
        size = var->GetValue(0, 0);
    }

    std::wstring text(mMessage->mText);
    ReplaceTextValues(text);
    text = WrapText(text.c_str(), width, size, true, 1, 0.0f, 0, false);

    std::wstring line1;
    std::wstring line2;
    std::wstring line3;
    int end1 = text.find(L'\n');
    line1 = text.substr(0, end1);
    if (end1 != std::wstring::npos) {
        int end2 = text.find(L'\n', end1 + 1);
        line2 = text.substr(end1 + 1, end2 - (end1 + 1));
        if (end2 != std::wstring::npos) {
            int end3 = text.find(L'\n', end2 + 1);
            line3 = text.substr(end2 + 1, end3 - (end2 + 1));
        }
    }

    const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(mMessage->mCharaId);
    mWindow->SetVariableFloat("showMsg", 1.0f);
    if (table != 0 && mMessage->mCharaId != 0) {
        mWindow->SetVariableFloat("talkerOn", 1.0f);
        mWindow->SetVariableString("nameText", table->mName);
        mWindow->SetVariableString("messageText1", line1.c_str());
        mWindow->SetVariableString("messageText2", line2.c_str());
        mWindow->SetVariableString("messageText3", line3.c_str());
    } else {
        mWindow->SetVariableFloat("talkerOn", 0.0f);
        mWindow->SetVariableString("nameText", L"\xFF1F\xFF1F\xFF1F");
        mWindow->SetVariableString("messageText11", line1.c_str());
        mWindow->SetVariableString("messageText12", line2.c_str());
        mWindow->SetVariableString("messageText13", line3.c_str());
    }
}

static wchar_t sEmptyText[] = L"";  // 0x8087F468, name descriptive: empty text

// Is there a voice for the message.
inline bool GameTextMessageWindow::HasVoice() const {
    return mMessage != 0 && !mMessage->mVoiceName.empty() && GameVoice::instance_ != 0 &&
           GameVoice::instance_->HasSound(mMessage->mVoiceName.c_str());
}

// Can the player close the window with a key. The actions with doors and treasures in an event script prevent it.
inline bool GameTextMessageWindow::IsKeyActive() {
    bool active = false;
    if (Config::instance_->GetKeyInput().IsPadDisable()) {
        active = true;
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0 &&
            GameTask::instance_->GetCurrentScene()->mEventScript != 0) {
            const gs::Command* command = GameTask::instance_->GetCurrentScene()->mEventScript->GetCurrentCommand();
            if (command != 0 &&
                (command->mId == gs::Command::COMMAND_DOOR_ACTION ||
                 command->mId == gs::Command::COMMAND_TREASURE_ACTION)) {
                active = false;
            }
        }
    }
    return active;
}

// The order of the two sounds on the stack of Execute shows that this is a function.
inline void GameTextMessageWindow::PlayVoice() {
    mVoice.Stop(0, 0);
    float volume = 1.0f;
    if (Config::instance_->mVoiceLimitLevel >= 2) {
        volume = 0.0f;
    }
    mVoice = GameVoice::instance_->Play(mMessage->mVoiceName.c_str(), volume, 0, 1);
}

inline void GameTextMessageWindow::Start() {
    mWindow->SetTimer(0.0f);
    mWindow->SetStep(1.0f);
    mWindow->MeltTask();
    mUsesMessageWindow = false;
    if (GameUI::instance_ != 0 && IsKeyActive()) {
        GameMessageWindow* window = GameUI::instance_->GetMessageWindow();
        if (window != 0 && !window->IsOpen()) {
            mUsesMessageWindow = true;
            mWindowMessage.mText = sEmptyText;
            window->Open(mWindowMessage, mTime);
        }
    }
}

GameTextMessageWindow* GameTextMessageWindow::SetTask(atn::Task* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) GameTextMessageWindow(parent);
    }
    return 0;
}

GameTextMessageWindow::GameTextMessageWindow(atn::Task* parent)
    : atn::Task(parent),
      mWindow(0),
      mMessage(0),
      mState(STATE_CLOSED),
      mOpenWaitFrame(0),
      mTime(0),
      mVoiceWaitFrame(0),
      mPriority(0.0f),
      mUnk64(15),
      mUnk68(0.0f),
      mUsesMessageWindow(false),
      mHasEndFlag(false),
      mIsEndFlagGlobal(0),
      mEndFlagNo(0) {
    mWindow = atn::D2A_TaskInstanceBase<32, 8>::SetTask(this, sFriendLayout);
    mWindow->SetLoop(false);
    mWindow->SetTaskPause(1);
}

GameTextMessageWindow::~GameTextMessageWindow() {}

bool GameTextMessageWindow::Query() {
    if (IsChildTaskAllQueried()) {
        mWindow->SetTaskPause(0);
        mWindow->FreezeTask();
        return true;
    }
    return false;
}

void GameTextMessageWindow::Execute() {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_EVENT) {
        mWindow->FreezeTask();
        return;
    }

    if (mUsesMessageWindow && (mState == STATE_OPENING || mState == STATE_OPEN) && !IsKeyActive()) {
        GameMessageWindow* window = GameUI::instance_ != 0 ? GameUI::instance_->GetMessageWindow() : 0;
        if (window != 0 && window->IsOpen()) {
            window->Close(0);
        }
    }

    switch (mState) {
    case STATE_OPENING:
        if (mOpenWaitFrame > 0 && --mOpenWaitFrame <= 0) {
            if (HasVoice() && GameVoice::instance_->IsLoading() && mVoiceWaitFrame < VOICE_WAIT_MAX) {
                mOpenWaitFrame = 1;
                mVoiceWaitFrame++;
            } else {
                if (mVoiceWaitFrame >= VOICE_WAIT_MAX && GameVoice::instance_ != 0) {
                    GameVoice::instance_->StopPreparedVoice(mMessage->mVoiceName.c_str());
                }
                Start();
            }
        }
        if (mWindow->GetTimer() >= mWindow->GetLastFrame()) {
            mState = STATE_OPEN;
            if (mVoiceWaitFrame < VOICE_WAIT_MAX && HasVoice()) {
                PlayVoice();
            }
        }
        break;
    case STATE_CLOSING:
        if (mWindow->GetTimer() <= 1.0f) {
            if (mNextMessages.empty()) {
                mState = STATE_CLOSED;
                mWindow->FreezeTask();
                mVoice.Stop(15, 0);
                SetEndFlag();
            } else {
                const GameMessage* next = mNextMessages.front();
                mNextMessages.pop_front();
                Open(*next, 0, mPriority);
            }
        }
        break;
    case STATE_OPEN:
        if (mTime > 0 && --mTime == 0) {
            Close(0);
        }
        if (IsKeyActive() && atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            PlayMenuSe(1, 0.8f);
            Close(0);
        }
        break;
    }
}

void GameTextMessageWindow::Open(const GameMessage& message, int time, float priority) {
    if (IsReady(priority)) {
        mState = STATE_OPENING;
        mMessage = &message;
        mOpenWaitFrame = message.mWaitFrame;
        mTime = time;
        mPriority = priority;
        if (message.mTime > 0) {
            mTime = message.mTime;
        }
        if (mTime <= 0) {
            if (!mMessage->mVoiceName.empty()) {
                int length = db::GetVoiceLength(mMessage->mVoiceName.c_str());
                if (length > 0) {
                    mTime = length;
                } else {
                    mTime = 150;
                }
            }
        }
        if (HasVoice()) {
            if (mVoice.GetCore() != 0) {
                mVoice.Stop(10, 0);
                mOpenWaitFrame += 10;
            }
            if (mOpenWaitFrame <= 0) {
                mOpenWaitFrame = 1;
            }
            if (GameVoice::instance_ != 0) {
                GameVoice::instance_->CancelVoices(0, 1);
                GameVoice::instance_->PrepareVoice(mMessage->mVoiceName.c_str(), 0);
            }
        }
        mVoiceWaitFrame = 0;
        SetTexts();
        mWindow->SetTimer(0.0f);
        mWindow->SetStep(0.0f);
        mWindow->MeltTask();
        if (mOpenWaitFrame <= 0) {
            Start();
        }
    }
}

void GameTextMessageWindow::Close(int now) {
    if (now == 0) {
        mState = STATE_CLOSING;
        mWindow->SetStep(-1.0f);
    } else {
        mState = STATE_CLOSED;
        mWindow->SetTimer(0.0f);
        mWindow->SetStep(0.0f);
        mWindow->MeltTask();
        mNextMessages.clear();
        mWindow->FreezeTask();
        mVoice.Stop(15, 0);
        SetEndFlag();
    }
    if (mUsesMessageWindow && GameUI::instance_ != 0) {
        GameMessageWindow* window = GameUI::instance_->GetMessageWindow();
        if (window != 0 && window->IsOpen()) {
            window->Close(now);
        }
    }
}

void GameTextMessageWindow::Reopen(const GameMessage& message, int time, float priority) {
    if (mState != STATE_CLOSED && mPriority < priority) {
        return;
    }
    mMessage = &message;
    mTime = time;
    mOpenWaitFrame = message.mWaitFrame;
    mPriority = priority;
    if (message.mTime > 0) {
        mTime = message.mTime;
    }
    if (mTime <= 0) {
        if (!mMessage->mVoiceName.empty()) {
            int length = db::GetVoiceLength(mMessage->mVoiceName.c_str());
            if (length > 0) {
                mTime = length;
            } else {
                mTime = 150;
            }
        }
    }
    if (HasVoice()) {
        if (mVoice.GetCore() != 0) {
            mVoice.Stop(10, 0);
            mOpenWaitFrame += 10;
        }
        if (mOpenWaitFrame <= 0) {
            mOpenWaitFrame = 1;
        }
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->CancelVoices(0, 0);
            GameVoice::instance_->PrepareVoice(mMessage->mVoiceName.c_str(), 0);
        }
    }
    mVoiceWaitFrame = 0;
    mWindow->SetTimer(0.0f);
    mWindow->SetStep(0.0f);
    mWindow->MeltTask();
    mState = STATE_OPENING;
    SetTexts();
    if (mOpenWaitFrame <= 0) {
        Start();
    }
}

void GameTextMessageWindow::SetTexts() {
    float width = 640.0f;
    float size = 20.0f;
    atn::d2a::VarFloat* var = mWindow->GetVariableFloat("textWidth");
    if (var != 0) {
        width = var->GetValue(0, 0);
    }
    var = mWindow->GetVariableFloat("fontSize_text");
    if (var != 0) {
        size = var->GetValue(0, 0);
    }

    std::wstring text(mMessage->mText);
    ReplaceTextValues(text);
    text = WrapText(text.c_str(), width, size, true, 1, 0.0f, 0, false);

    std::wstring line1;
    std::wstring line2;
    std::wstring line3;
    int end1 = text.find(L'\n');
    line1 = text.substr(0, end1);
    if (end1 != std::wstring::npos) {
        int end2 = text.find(L'\n', end1 + 1);
        line2 = text.substr(end1 + 1, end2 - (end1 + 1));
        if (end2 != std::wstring::npos) {
            int end3 = text.find(L'\n', end2 + 1);
            line3 = text.substr(end2 + 1, end3 - (end2 + 1));
        }
    }

    const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(mMessage->mCharaId);
    if (table != 0 && mMessage->mCharaId != 0) {
        mWindow->SetVariableFloat("talkerOn", 1.0f);
        mWindow->SetVariableString("nameText", table->mName);
        mWindow->SetVariableString("messageText1", line1.c_str());
        mWindow->SetVariableString("messageText2", line2.c_str());
        mWindow->SetVariableString("messageText3", line3.c_str());
    } else {
        mWindow->SetVariableFloat("talkerOn", 0.0f);
        mWindow->SetVariableString("nameText", L"\xFF1F\xFF1F\xFF1F");
        mWindow->SetVariableString("messageText11", line1.c_str());
        mWindow->SetVariableString("messageText12", line2.c_str());
        mWindow->SetVariableString("messageText13", line3.c_str());
    }
}

void GameTextMessageWindow::PushNext(const GameMessage& message) {
    if (!mNextMessages.full()) {
        mNextMessages.push_back(&message);
    }
}

void GameTextMessageWindow::SetEndFlag() {
    if (mHasEndFlag) {
        mHasEndFlag = false;
        if (GameTask::instance_ != 0) {
            if (mIsEndFlagGlobal == 0) {
                GameTask::instance_->SetLocalFlag(mEndFlagNo, 1);
            } else if (mIsEndFlagGlobal == 1) {
                GameTask::instance_->SetGlobalFlag(mEndFlagNo, 1, 0);
            }
        }
    }
}
