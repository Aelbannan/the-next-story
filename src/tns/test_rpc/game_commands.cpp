// The part of the test RPC that knows the game. See test_rpc.hpp.
//
// All of it runs between two frames, on the thread of the window, which is the game's main thread too.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include "game_commands.hpp"

#include "test_rpc.hpp"

#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "GameTask.h"
#include "MapTask.h"
#include "NewTitleTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/D2A_Task.h"
#include "atn/MemoryManager.h"
#include "atn/SequenceControl.h"
#include "atn/VideoTHP.h"
#include "main.h"

#include <cstdio>
#include <string>

namespace tns {
namespace test_rpc {
namespace {

uint32_t s_bootFrames = 0; // since the game made its root task

void update() {
    if (gRootTask != nullptr) {
        s_bootFrames++;
    }
}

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

std::string getMapName(const GameTask::Option& option) {
    const char* format = "dg%03d_%02d";
    if (option.mMapType == MapTask::MAP_TYPE_WORLD) {
        format = "wd%02d_%02d";
    } else if (option.mMapType == MapTask::MAP_TYPE_TOWN) {
        format = "tw%02d_%02d";
    } else if (option.mMapType == MapTask::MAP_TYPE_MP_COOP || option.mMapType == MapTask::MAP_TYPE_MP_PVP) {
        format = "mp%03d_%02d";
    }
    char name[32];
    std::snprintf(name, sizeof(name), format, option.mMapId, option.mMapSubId);
    return name;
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
        const atn::Vector3& position = player->GetPosition();
        member.position[0] = position.x;
        member.position[1] = position.y;
        member.position[2] = position.z;
        member.hp = player->GetStatus()->mHP;
        member.hpRatio = player->GetStatus()->GetHPRate();
        out.members.push_back(member);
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
        }
    }
    if (GameTask* game = GameTask::Order()) {
        out.task = getTaskName(game->GetState());
        out.loading = game->GetNextSceneInfo().HasStep() || game->GetCurrentScene() == nullptr;
        out.map = getMapName(game->GetOption());
        out.chapter = static_cast<uint32_t>(game->GetChapterNo());
        out.inBattle = game->IsBattle();
        addMembers(out);
    }
    if (const Event::Manager* events = Event::Manager::GetInstance()) {
        if (const Event::Sequence* sequence = events->GetCurrentSequence()) {
            out.event = std::to_string(sequence->GetId());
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

void connectGame() { setGame({&update, &getState}); }

} // namespace test_rpc
} // namespace tns
