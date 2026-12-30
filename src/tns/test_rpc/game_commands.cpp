// The part of the test RPC that knows the game. See test_rpc.hpp.
//
// All of it runs between two frames, on the thread of the window, which is the game's main thread too.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include "game_commands.hpp"

#include "test_rpc.hpp"

#include "CampSaveLoad.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "GameEventScript.h"
#include "GameMessageWindow.h"
#include "GameScene.h"
#include "CoopPlayers.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GlobalFlag.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "MenuLoadTask.h"
#include "MenuSaveTask.h"
#include "NewTitleTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/D2A_Task.h"
#include "atn/FadeCapture.h"
#include "atn/FadeColor.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/MemoryManager.h"
#include "atn/RenderManager.h"
#include "atn/SequenceControl.h"
#include "atn/VideoTHP.h"
#include "db/EventTable.h"
#include "db/MapTable.h"
#include "gs/EventScript.h"
#include "main.h"

#include <cstdio>
#include <string>

namespace tns {
namespace test_rpc {
namespace {

constexpr float kDegrees = 57.2957795f; // of a radian

uint32_t s_bootFrames = 0; // since the game made its root task

// Of GameTask
const char* getTaskName(int state) {
    switch (state) {
    case GameTask::STATE_PLAY:
        return "play";
    case GameTask::STATE_CAMP_MENU:
        return "camp_menu";
    case GameTask::STATE_SHOP:
        return "shop";
    case GameTask::STATE_SAVE_LOAD:
        return "save_load";
    case GameTask::STATE_SELECT_MEMBER:
        return "select_member";
    case GameTask::STATE_GAME_OVER:
        return "game_over";
    case GameTask::STATE_REPLAY:
        return "replay";
    case GameTask::STATE_EVENT:
        return "event";
    case GameTask::STATE_LEARN_RESULT:
        return "learn_result";
    case GameTask::STATE_MP_RESULT:
    case GameTask::STATE_MP_RESULT_LATE:
        return "mp_result";
    case GameTask::STATE_WARP:
        return "warp";
    case GameTask::STATE_TUTORIAL:
        return "tutorial";
    case GameTask::STATE_BATTLE_VIEW:
        return "battle_view";
    }
    return "unknown";
}

std::string getMapName(int type, int id, int subId) {
    char name[64] = {};
    MapTask::GetMapNameFromId(name, type, id, subId);
    return name;
}

std::string getCurrentMapName(const GameTask& game) {
    const GameTask::Option& option = game.GetOption();
    return getMapName(option.mMapType, option.mMapId, option.mMapSubId);
}

bool isLoading(GameTask& game) {
    return !game.IsQueriedTask() || game.GetNextSceneInfo().HasStep() || game.GetCurrentScene() == nullptr;
}

// Why the party cannot be moved or sent elsewhere, empty if it can. Battles are no reason.
std::string getBusyReason() {
    if (MP::Manager2::instance_ != nullptr) {
        return "multiplayer";
    }
    GameTask* game = GameTask::Order();
    if (game == nullptr) {
        const atn::SequenceControl* control = atn::SequenceControl::m_pSequenceControl;
        const bool isTitle =
            control != nullptr && dynamic_cast<const NewTitleTask*>(control->GetCurrentTask()) != nullptr;
        return isTitle ? "title" : "loading";
    }
    GameScene* scene = game->GetCurrentScene();
    PlayerManager* players = PlayerManager::Order();
    PlayerTask* leader = players != nullptr ? players->GetLeader() : nullptr;
    Event::Manager* events = Event::Manager::GetInstance();
    if (isLoading(*game) || scene->GetEventScript() == nullptr || leader == nullptr || !leader->IsQueriedTask() ||
        events == nullptr) {
        return "loading";
    }
    if (gVideoTHP != nullptr) {
        return "movie";
    }
    if (events->GetCurrentSequence() != nullptr || game->GetState() == GameTask::STATE_EVENT) {
        return "event";
    }
    if (game->GetState() != GameTask::STATE_PLAY) {
        return getTaskName(game->GetState());
    }
    if (game->mTutorialPopup != nullptr) {
        return "tutorial";
    }
    if (game->mGameOverRequest != 0) {
        return "game_over";
    }
    const GameMessageWindow* window =
        GameUI::instance_ != nullptr ? GameUI::instance_->GetMessageWindow() : nullptr;
    if (window != nullptr && window->GetState() != 0) {
        return "message";
    }
    if (scene->GetEventScript()->mIsRunning != 0) {
        return "script";
    }
    if (!game->IsFadeFinished() || game->mFadeCapture->mActive != 0 || events->IsBlackMaskShown()) {
        return "fade";
    }
    if (leader->GetControlLock()) {
        return "locked";
    }
    return "";
}

std::string getBusyError() {
    const std::string reason = getBusyReason();
    return reason.empty() ? "" : "the game is busy: " + reason;
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

enum class Pending { None, Jump, Event };

// The scripts of a map may start an event a few frames after the game is ready, and that moves the party
constexpr int kReadyFrames = 10;
// For the characters to fall and the camera to turn
constexpr int kSettleFrames = 30;

Pending s_pending = Pending::None;
Jump s_jump;
int s_readyFrames = 0;   // that the game was not busy
int s_settleFrames = -1; // since the leader was placed
int s_eventId = 0;
int s_eventPoint = 0;
bool s_eventStarted = false;

// The arguments of gs::Command::COMMAND_START_STOP_EVENT, like Com037 in GameEventScript.cpp
struct StartEventCommand : gs::Command {
    int mEventId;
    int mPointId;
    unsigned int mEventFlags; // 0 plays it
    int mUnk14;
    int mNotifyFlag;
};

// sCommandSizes[COMMAND_START_STOP_EVENT] of GameEventScript.cpp: how far the script goes to the next command. Like
// most commands this one has room behind its arguments that nothing uses.
constexpr int kStartEventSize = 36;

// A page of a script with that one command. The script keeps pointers to it.
struct EventPage {
    gs::EventScript mPage;
    StartEventCommand mCommand;
    unsigned char mUnused[kStartEventSize - sizeof(StartEventCommand)];
};
static_assert(sizeof(StartEventCommand) == 0x1C && sizeof(EventPage) == 0xD0 + kStartEventSize,
              "as in the files of the game");

EventPage s_eventPage;

// As the script does it. Its pages look at the number again.
void applyChapter(int chapter) {
    GameTask* game = GameTask::Order();
    game->SetChapterNo(chapter);
    game->SetGlobalFlag(GLOBAL_FLAG_MAP_LINK_STATE, 0, 0);
    game->SetGlobalFlag(GLOBAL_FLAG_STORY_LOG, 0, 0);
}

std::string setChapter(int chapter) {
    const std::string error = getBusyError();
    if (error.empty()) {
        applyChapter(chapter);
        GameTask::Order()->GetCurrentScene()->GetEventScript()->mFlagChanged = 1;
    }
    return error;
}

// The game itself would stop at a map that is not there.
bool findMap(const std::string& name, int& type, int& id, int& subId) {
    // GetMapIdFromName looks at fixed places of the name. The shortest is like tw01_01, the longest like dg004_01
    if (name.size() < 7 || name.size() > 8 || !db::GetMapIdFromName(name.c_str(), type, id, subId) ||
        getMapName(type, id, subId) != name) {
        return false;
    }
    if (type != MapTask::MAP_TYPE_TOWN && type != MapTask::MAP_TYPE_DUNGEON && type != MapTask::MAP_TYPE_WORLD) {
        return false; // those of the multiplayer need its manager
    }
    const std::string map = "/database/map/" + name + (type == MapTask::MAP_TYPE_TOWN ? ".twn" : ".map");
    const std::string scene = "/game_scene/" + name + ".gs";
    return db::GetMapIdTableFromId(type, id, subId) != nullptr && atn::FileExist(map.c_str()) &&
           atn::FileExist(scene.c_str());
}

std::string startJump(const Jump& jump) {
    const std::string error = getBusyError();
    if (!error.empty()) {
        return error;
    }
    GameTask* game = GameTask::Order();
    const std::string current = getCurrentMapName(*game);
    const std::string name = jump.map.empty() ? current : jump.map;
    int type = 0, id = 0, subId = 0;
    if (!findMap(name, type, id, subId)) {
        return "there is no map '" + name + "' to play on";
    }
    // What is on a map depends on the chapter. Without a place to stand it starts again too.
    const bool hasNewChapter = jump.chapter != 0 && jump.chapter != game->GetChapterNo();
    if (jump.chapter != 0) {
        applyChapter(jump.chapter);
    }
    if (name != current || hasNewChapter || (!jump.hasPosition && !jump.hasYaw)) {
        // Like gs::Command::COMMAND_CHANGE_MAP. Without a point it takes the one where the map starts
        game->ChangeMap(type, id, subId, 0, 1, nullptr, atn::RenderManager::LAYER_2D_OBJECT, 0);
    }
    s_jump = jump;
    s_jump.map = name;
    s_readyFrames = 0;
    s_settleFrames = -1;
    s_pending = Pending::Jump;
    return "";
}

// Like Warp in GameEventScript.cpp and GameTask::STATE_WARP
void placeLeader() {
    PlayerTask* leader = PlayerManager::Order()->GetLeader();
    if (leader->GetHide()) {
        leader->EndHide();
    }
    if (leader->GetModelEfpPlaying()) {
        leader->StopModelEfp(0);
        leader->PlayModelEfp();
    }
    if (s_jump.hasPosition) {
        leader->SetPosition(atn::Vector3(s_jump.position[0], s_jump.position[1], s_jump.position[2]));
    }
    if (s_jump.hasYaw) {
        leader->SetRotation(atn::Vector3(0.0f, s_jump.yaw / kDegrees, 0.0f));
    }
    leader->ResetControl(0, 0, 0);
    GameTask::Order()->GetCamera().StartRollBack(1, 1, -1.0f);
}

// Many maps start with a scene of the story. Skips it as the button does, see GameTask::STATE_EVENT: only what the
// game allows, and not right at the start.
void skipEvent() {
    const GameTask* game = GameTask::Order();
    Event::Manager* events = Event::Manager::GetInstance();
    if (game == nullptr || events == nullptr) {
        return;
    }
    const Event::Sequence* sequence = events->GetCurrentSequence();
    if (sequence != nullptr && sequence->GetState() == Event::Sequence::STATE_PLAYING && events->mSkip == 0 &&
        game->mEventFrame > 90 && game->mEventFrame % 30 == 0) {
        events->AddCommand(Event::Manager::COMMAND_SKIP, 0);
    }
}

Progress getJumpProgress(std::string& reason) {
    if (s_settleFrames < 0) {
        reason = getBusyReason();
        if (!reason.empty()) {
            s_readyFrames = 0;
            if (reason == "event" || reason == "movie") {
                skipEvent();
            }
            return Progress::Waiting;
        }
        const std::string current = getCurrentMapName(*GameTask::Order());
        if (current != s_jump.map) {
            reason = "the story of " + s_jump.map + " went on to " + current;
            return Progress::Failed;
        }
        if (++s_readyFrames < kReadyFrames) {
            reason = "the scripts of the map";
            return Progress::Waiting;
        }
        if (s_jump.hasPosition || s_jump.hasYaw) {
            placeLeader();
        }
        s_settleFrames = 0;
    }
    // Whatever starts at that place, like an event, starts after the jump
    if (++s_settleFrames <= kSettleFrames) {
        reason = "the characters to stand";
        return Progress::Waiting;
    }
    // It fades out over the picture of the map
    const atn::Loader* loader = atn::Loader::Order();
    const atn::D2A_Task* loadingScreen = loader != nullptr ? loader->mLoadingTask : nullptr;
    if (loadingScreen != nullptr && !loadingScreen->IsFreezeTask()) {
        reason = "the loading screen to fade out";
        return Progress::Waiting;
    }
    return Progress::Done;
}

std::string startEvent(int id, const std::string& name, int point) {
    const std::string error = getBusyError();
    if (!error.empty()) {
        return error;
    }
    db::Event::Table* table = db::Event::Table::Instance();
    const db::Event::Table::Entry* entry = nullptr;
    if (name.empty()) {
        entry = table->GetEntryById(id);
    } else {
        // Table::GetIdByFilename also takes a part of a name
        for (int i = 0; i < table->GetEntryNum() && entry == nullptr; i++) {
            if (name == table->GetEntry(i)->mName.c_str()) {
                entry = table->GetEntry(i);
            }
        }
    }
    const std::string label = name.empty() ? std::to_string(id) : "'" + name + "'";
    if (entry == nullptr) {
        return "there is no event " + label;
    }
    const std::string path = std::string("event2/") + entry->mName.c_str() + ".event";
    if (!atn::FileExist(path.c_str())) {
        return "the event " + label + " has no file " + path;
    }
    if (!Event::Manager::GetInstance()->Request(entry->mId)) {
        return "the event " + label + " does not load";
    }
    s_eventId = entry->mId;
    s_eventPoint = point;
    s_eventStarted = false;
    s_pending = Pending::Event;
    return "";
}

// The script of the scene plays the event, as if a page of it had the command. So it also ends as usual.
void runEventPage() {
    s_eventPage = {};
    s_eventPage.mPage.mCommandCount = 1;
    s_eventPage.mCommand.mId = gs::Command::COMMAND_START_STOP_EVENT;
    s_eventPage.mCommand.mEventId = s_eventId;
    s_eventPage.mCommand.mPointId = s_eventPoint;
    GameEventScript* script = GameTask::Order()->GetCurrentScene()->GetEventScript();
    script->mTriggerType = 0; // "NONE" in sTriggerNames of GameEventScript.cpp
    script->mId = 0;
    if (!script->RunPage(&s_eventPage.mPage, s_eventPage.mPage.GetCommands())) {
        script->mIsRunning = 1;
    }
}

Progress getEventProgress(std::string& reason) {
    Event::Manager* events = Event::Manager::GetInstance();
    const Event::Sequence* sequence = events != nullptr ? events->GetSequence(s_eventId) : nullptr;
    if (sequence == nullptr) {
        reason = "the map changed before the event";
        return Progress::Failed;
    }
    if (sequence->GetState() == Event::Sequence::STATE_ERROR) {
        reason = "the event did not load";
        return Progress::Failed;
    }
    if (!s_eventStarted) {
        // Before that Sequence::Play does nothing
        reason = events->IsPrepared(s_eventId) ? getBusyReason() : "the file of the event";
        if (reason.empty()) {
            runEventPage();
            s_eventStarted = true;
            reason = "the event to start";
        }
        return Progress::Waiting;
    }
    reason = "the event to start";
    return events->IsPlaying(s_eventId) || events->IsFinished(s_eventId) ? Progress::Done : Progress::Waiting;
}

Progress getProgress(std::string& reason) {
    Progress progress = Progress::Done;
    if (s_pending == Pending::Jump) {
        progress = getJumpProgress(reason);
    } else if (s_pending == Pending::Event) {
        progress = getEventProgress(reason);
    }
    if (progress != Progress::Waiting) {
        s_pending = Pending::None;
    }
    return progress;
}

void cancel() { s_pending = Pending::None; }

void update() {
    if (gRootTask != nullptr) {
        s_bootFrames++;
    }
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

// A menu of saves, in the title or of the play. The notice about a newer automatic save (437) is no place of its own:
// the menu takes the buttons behind it.
void addSaveMenu(GameState& out, CampSaveLoad& menu) {
    const char* prefix = menu.mIsLoad != 0 ? "load" : "save";
    switch (menu.mState) {
    case CampSaveLoad::STATE_SELECT:
        out.menu = std::string(prefix) + "_slots";
        out.saveSlot = menu.mSlot;
        out.saveSlotUsed = menu.GetHeader(menu.mSlot).IsEnable() != 0;
        break;
    case CampSaveLoad::STATE_CONFIRM:
        out.menu = menu.mAccessType == CampSaveLoad::ACCESS_FILE     ? prefix
                   : menu.mAccessType == CampSaveLoad::ACCESS_DELETE ? "delete"
                                                                     : "close";
        out.menu += menu.mAnswer == 0 ? "_yes" : "_no";
        break;
    case CampSaveLoad::STATE_WARNING:
        out.menu = std::string(prefix) + "_warning";
        break;
    case CampSaveLoad::STATE_SAVED:
        out.menu = "saved";
        break;
    case CampSaveLoad::STATE_DELETED:
        out.menu = "deleted";
        break;
    }
}

// Which part of the title waits, and for what
void addTitleMenu(GameState& out, const NewTitleTask& title) {
    // In the order of the menu, see sMenu in NewTitleTask.cpp
    static const char* const entries[] = {"title_load", "title_new_game", "title_multiplayer"};
    switch (title.mState) {
    case NewTitleTask::STATE_LOGO:
    case NewTitleTask::STATE_PUSH:
        out.menu = out.titleState.empty() ? "" : "title_" + out.titleState;
        break;
    case NewTitleTask::STATE_MENU:
        out.menu = title.mNoSaveData != 0                          ? entries[1]
                   : title.mMenuIndex >= 0 && title.mMenuIndex < 3 ? entries[title.mMenuIndex]
                                                                   : "";
        break;
    case NewTitleTask::STATE_LOAD:
        if (MenuLoadTask::instance_ != nullptr) {
            addSaveMenu(out, *MenuLoadTask::instance_);
        }
        break;
    case NewTitleTask::STATE_FILE_ERROR:
        out.menu = "title_file_error";
        break;
    case NewTitleTask::STATE_SAVE_ERROR:
    case NewTitleTask::STATE_SAVE_ERROR_MENU:
        out.menu = "title_save_error";
        break;
    }
}

void addTitle(GameState& out, const NewTitleTask& title) {
    switch (title.mState) {
    case NewTitleTask::STATE_LOGO:
        out.titleState = title.mLogo->IsFinished() ? "logo" : "";
        break;
    case NewTitleTask::STATE_PUSH:
        out.titleState = "push";
        break;
    case NewTitleTask::STATE_MENU:
        out.titleState = "menu";
        out.titleMenu = true;
        out.titleChoice = title.mMenuIndex;
        break;
    }
    out.titleScreen = !out.titleState.empty() || (title.mState >= NewTitleTask::STATE_MAP &&
                                                  title.mState <= NewTitleTask::STATE_MENU);
}

void addMembers(GameState& out) {
    PlayerManager* players = PlayerManager::Order();
    if (players == nullptr) {
        return;
    }
    for (PlayerTask* player = players->GetLeader(); player != nullptr; player = player->GetNext()) {
        MemberState member;
        member.id = player->GetCharaId();
        member.active = player->IsTaskActive();
        const atn::Vector3& position = player->GetPosition();
        member.position[0] = position.x;
        member.position[1] = position.y;
        member.position[2] = position.z;
        member.yaw = player->GetRotation().y * kDegrees;
        member.hp = player->GetStatus()->mHP;
        member.hpRatio = player->GetStatus()->GetHPRate();
        out.members.push_back(member);
    }
}

void addEnemies(GameState& out) {
    EnemyManager* enemies = EnemyManager::Order();
    PlayerManager* players = PlayerManager::Order();
    const PlayerTask* leader = players != nullptr ? players->GetLeader() : nullptr;
    if (enemies == nullptr) {
        return;
    }
    float nearest = 0.0f;
    for (EnemyTask* enemy = enemies->GetCharaTop(); enemy != nullptr; enemy = enemy->GetNext()) {
        if (!enemy->IsActiveChara()) {
            continue;
        }
        out.enemies++;
        if (leader == nullptr) {
            continue;
        }
        const atn::Vector3& position = enemy->GetPosition();
        const float distance = (position - leader->GetPosition()).GetSquareLength();
        if (out.nearestEnemy.empty() || distance < nearest) {
            nearest = distance;
            out.nearestEnemy = {position.x, position.y, position.z};
        }
    }
}

GameState getState() {
    GameState out;
    if (gRootTask == nullptr) {
        return out;
    }
    out.running = true;
    out.bootFrames = s_bootFrames;

    if (const atn::SequenceControl* control = atn::SequenceControl::m_pSequenceControl) {
        out.sequence = control->GetCurrentName();
        if (const auto* title = dynamic_cast<const NewTitleTask*>(control->GetCurrentTask())) {
            addTitle(out, *title);
            addTitleMenu(out, *title);
        }
    }
    if (GameTask* game = GameTask::Order()) {
        out.task = getTaskName(game->GetState());
        out.loading = isLoading(*game);
        out.map = getCurrentMapName(*game);
        out.chapter = static_cast<uint32_t>(game->GetChapterNo());
        out.inBattle = game->IsBattle();
        addMembers(out);
        addEnemies(out);
        if (MenuSaveTask::instance_ != nullptr) {
            addSaveMenu(out, *MenuSaveTask::instance_);
        } else if (MenuLoadTask::instance_ != nullptr) { // of the camp menu, or after a game over
            addSaveMenu(out, *MenuLoadTask::instance_);
        }
        if (!out.loading && atn::RenderManager::Order() != nullptr) {
            const atn::Camera& camera = atn::RenderManager::Order()->GetCamera();
            const atn::Vector3& position = camera.GetPosition();
            const atn::Vector3& target = camera.GetTarget();
            out.cameras = {position.x, position.y, position.z, target.x, target.y, target.z};
        }
        out.coopActive = CoopPlayers::IsActive();
        for (int i = 0; i < CoopPlayers::PLAYER_NUM; i++) {
            if (const PlayerTask* player = CoopPlayers::GetPlayer(i)) {
                out.coopMembers[i] = player->GetCharaId();
                out.coopSkills[i] = player->GetSkillPackNo();
            }
        }
        if (out.coopActive && atn::RenderManager::Order() != nullptr) {
            const atn::Camera& camera = atn::RenderManager::Order()->GetOtherCamera();
            const atn::Vector3& position = camera.GetPosition();
            const atn::Vector3& target = camera.GetTarget();
            out.coopCameras = {position.x, position.y, position.z, target.x, target.y, target.z};
        }
    }
    out.busy = getBusyReason();
    if (const Event::Manager* events = Event::Manager::GetInstance()) {
        if (const Event::Sequence* sequence = events->GetCurrentSequence()) {
            out.event = std::to_string(sequence->GetId());
            if (const auto* entry = db::Event::Table::Instance()->GetEntryById(sequence->GetId())) {
                out.eventName = entry->mName.c_str();
            }
        }
    }
    out.movie = gVideoTHP != nullptr;

    // Exists since the root task was allocated
    atn::MemoryManager& memory = *atn::MemoryManager::Instance();
    // Other threads allocate too. Only there while the game plays online.
    OSMutex* mutex = memory.GetMutex();
    if (mutex != nullptr) {
        OSLockMutex(mutex);
    }
    out.freeMemory = {static_cast<uint32_t>(memory.mMem1.GetLargestFree() / 1024),
                      static_cast<uint32_t>(memory.mMem2.GetLargestFree() / 1024)};
    if (mutex != nullptr) {
        OSUnlockMutex(mutex);
    }
    return out;
}

} // namespace

void connectGame() { setGame({&update, &getState, &setChapter, &startJump, &startEvent, &getProgress, &cancel}); }

} // namespace test_rpc
} // namespace tns
