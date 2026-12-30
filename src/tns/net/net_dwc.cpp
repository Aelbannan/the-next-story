// See tns/net_dwc.hpp.
//
// The room is run by net::Session, on its own thread. What it reports only counts from processFriendsMatch() on, so
// the consoles of the room never change while the game works with them. The game calls these functions from two threads
// (atn::net::SessionThread), but callbacks run without the lock.

#include "host_socket.hpp"
#include "secure_random.hpp"
#include "session.hpp"

#include <tns/config.hpp>
#include <tns/net_dwc.hpp>
#include <tns/net_status.hpp>
#include <tns/wfc.h>

#include "dwc/dwc_nastime.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <mutex>
#include <vector>

namespace tns {
namespace dwc {
namespace {

using net::Event;
using net::makeRandom;
using net::NO_AID;
using net::RoomInfo;
using net::Session;

static_assert(MAX_MEMBERS == net::MAX_MEMBERS, "the game and the rooms have to agree");

// Milliseconds
constexpr int64_t SEARCH_TIME = 1500;       // before opening an own room for anybody
constexpr int64_t MAX_EXTRA_SEARCH = 1000;  // random, so that two consoles do not open one at the same time
constexpr int64_t HOST_RETRY_INTERVAL = 2000;
constexpr int64_t REFUSED_ROOM_PAUSE = 5000;

// Of messages in one call. The rest waits for the next one.
constexpr int MAX_EVENTS_PER_CALL = 1024;
constexpr size_t MAX_STATUS_SIZE = 256; // of the buffers of the game

int64_t getTime() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

enum class Task {
    None,
    Host,    // for friends
    Join,    // the room of a friend
    Anybody, // looks for a room, opens one, or waits in it
    Member,  // of the room of somebody else
};

struct Callbacks {
    DWCMatchedSCCallback matched = nullptr;
    void* matchedParam = nullptr;
    DWCNewClientCallback newClient = nullptr;
    void* newClientParam = nullptr;
    DWCEvalPlayerCallback eval = nullptr;
    void* evalParam = nullptr;
    DWCReservationCallback attempt = nullptr;
    void* attemptParam = nullptr;
    DWCConnectionClosedCallback closed = nullptr;
    void* closedParam = nullptr;
    DWCUserSendCallback send = nullptr;
    void* sendParam = nullptr;
    DWCUserRecvCallback receive = nullptr;
    void* receiveParam = nullptr;
    DWCUserPingCallback ping = nullptr;
    void* pingParam = nullptr;
};

struct RefusedRoom {
    uint64_t id;
    int64_t time;
};

struct State {
    std::mutex mutex; // for all but the atomics and `session`, which has its own
    Session session;

    Task task = Task::None;
    Callbacks callbacks;
    std::vector<std::function<void()>> pending; // callbacks for the next processFriendsMatch()
    RoomInfo ownRoom;
    char status[MAX_STATUS_SIZE] = {};
    bool isSuspended = false;
    std::string error;

    int64_t hostTime = 0; // Task::Anybody: when to open an own room
    bool isJoining = false;
    uint64_t joinedRoom = 0;
    std::vector<RefusedRoom> refusedRooms;
    std::vector<RoomInfo> candidates; // the argument of the DWCEvalPlayerCallback is a number in it

    RoomInfo rooms[MAX_ROOMS]; // id 0: none

    std::atomic<bool> isActive{false};
    std::atomic<bool> isProcessing{false};
    // Whose consoles the game knows of. Without a room there are none, not even this one, as with DWC.
    std::atomic<uint8_t> aid{NO_AID};
    std::atomic<uint8_t> serverAid{NO_AID};
    std::atomic<uint8_t> members{0};
};

State& getState() {
    static State state;
    return state;
}

using Lock = std::lock_guard<std::mutex>;

void setMembers(State& state, uint8_t aid, uint8_t serverAid, uint8_t members) {
    state.aid = aid;
    state.serverAid = serverAid;
    state.members = members;
}

void setError(State& state, const std::string& text) {
    if (state.error != text) {
        state.error = text;
        std::fprintf(stderr, "multiplayer: %s\n", text.c_str());
    }
}

// Rooms are only of use to who is in none, or waits alone for anybody.
void updateSearch(State& state) {
    const bool isAlone = (state.members & (state.members - 1)) == 0;
    state.session.setSearching(state.task == Task::None || state.task == Task::Join ||
                               (state.task == Task::Anybody && isAlone));
}

bool openRoom(State& state, bool isForAnybody) {
    state.ownRoom.isForAnybody = isForAnybody;
    state.ownRoom.isOpen = true;
    if (!state.session.host(state.ownRoom)) {
        setError(state, "Port " + std::to_string(config::getMultiplayer().port) +
                            " cannot be opened. Another program uses it, perhaps another copy of the game.");
        return false;
    }
    state.error.clear();
    state.session.setRoomOpen(!state.isSuspended);
    setMembers(state, 0, 0, 1);
    return true;
}

void leaveRoom(State& state) {
    state.session.leave();
    state.task = Task::None;
    state.isJoining = false;
    state.isSuspended = false;
    state.pending.clear();
    setMembers(state, NO_AID, NO_AID, 0);
}

bool isRefused(State& state, uint64_t id, int64_t now) {
    state.refusedRooms.erase(std::remove_if(state.refusedRooms.begin(), state.refusedRooms.end(),
                                            [&](const RefusedRoom& it) { return now - it.time >= REFUSED_ROOM_PAUSE; }),
                             state.refusedRooms.end());
    return std::any_of(state.refusedRooms.begin(), state.refusedRooms.end(),
                       [&](const RefusedRoom& it) { return it.id == id; });
}

// Looks for a room for anybody. As every console that finds none opens one, two that are alone may meet: then the one
// with the larger id gives up its own.
void matchWithAnybody(State& state) {
    static const uint8_t NO_DATA[net::USER_DATA_SIZE] = {}; // CONNECT_TYPE_ANYBODY
    const int64_t now = getTime();
    DWCEvalPlayerCallback eval;
    void* evalParam;
    uint64_t ownId;
    size_t count;
    {
        Lock lock(state.mutex);
        if (state.task != Task::Anybody || state.isJoining) {
            return;
        }
        ownId = state.session.getRoomId();
        if (ownId != 0 && ((state.members & ~1) != 0 || !state.session.isRoomEmpty())) {
            return;
        }
        state.candidates = state.session.getRooms();
        state.candidates.erase(
            std::remove_if(state.candidates.begin(), state.candidates.end(),
                           [&](const RoomInfo& it) {
                               return !it.isForAnybody || !it.isOpen || it.members >= it.maxMembers ||
                                      isRefused(state, it.id, now) ||
                                      (ownId != 0 && it.members == 1 && it.id > ownId);
                           }),
            state.candidates.end());
        eval = state.callbacks.eval;
        evalParam = state.callbacks.evalParam;
        count = state.candidates.size();
    }

    int best = -1;
    int bestValue = -1;
    for (size_t i = 0; i < count; i++) {
        const int value = eval != nullptr ? eval(static_cast<int>(i), evalParam) : 0;
        if (value >= 0 && value > bestValue) {
            best = static_cast<int>(i);
            bestValue = value;
        }
    }

    Lock lock(state.mutex);
    if (state.task != Task::Anybody) {
        return;
    }
    if (best >= 0 && static_cast<size_t>(best) < state.candidates.size()) {
        const uint64_t id = state.candidates[static_cast<size_t>(best)].id;
        if (state.session.join(id, NO_DATA)) {
            state.isJoining = true;
            state.joinedRoom = id;
            setMembers(state, NO_AID, NO_AID, 0);
        }
    } else if (ownId == 0 && now >= state.hostTime && !openRoom(state, true)) {
        state.hostTime = now + HOST_RETRY_INTERVAL;
    }
}

const char* getReason(net::FailReason reason) {
    switch (reason) {
    case net::FailReason::Refused:
        return "The host has not let us into its room.";
    case net::FailReason::Full:
        return "The room is full.";
    case net::FailReason::Closed:
        return "The host has closed its room.";
    case net::FailReason::NoRoom:
        return "The room is not there any more.";
    default:
        return "The host does not answer.";
    }
}

// False if the game has to return to its loop first: with a new connection it changes a lot.
bool handleEvent(State& state, Event& event) {
    Callbacks callbacks;
    {
        Lock lock(state.mutex);
        callbacks = state.callbacks;
    }
    switch (event.type) {
    case Event::Type::JoinRequest: {
        const bool isAccepted =
            callbacks.attempt == nullptr || callbacks.attempt(event.userData, callbacks.attemptParam) != FALSE;
        state.session.answer(event.request, isAccepted);
        return true;
    }
    case Event::Type::Connected:
        {
            Lock lock(state.mutex);
            state.isJoining = false;
            state.task = Task::Member;
            state.error.clear();
            setMembers(state, event.aid, event.hostAid, event.members);
            updateSearch(state);
        }
        if (callbacks.newClient != nullptr) {
            callbacks.newClient(0, callbacks.newClientParam);
        }
        if (callbacks.matched != nullptr) {
            callbacks.matched(DWC_ERROR_NONE, FALSE, TRUE, FALSE, 0, callbacks.matchedParam);
        }
        return false;
    case Event::Type::ConnectFailed:
        {
            Lock lock(state.mutex);
            state.isJoining = false;
            if (state.task == Task::Anybody) {
                state.refusedRooms.push_back({state.joinedRoom, getTime()});
                return true;
            }
            state.task = Task::None;
            setError(state, getReason(event.reason));
        }
        if (callbacks.matched != nullptr) {
            callbacks.matched(event.reason == net::FailReason::Full ? DWC_ERROR_SERVER_FULL
                                                                    : DWC_ERROR_NOT_FRIEND_SERVER,
                              FALSE, TRUE, FALSE, 0, callbacks.matchedParam);
        }
        return false;
    case Event::Type::PeerJoined:
        {
            Lock lock(state.mutex);
            state.members = static_cast<uint8_t>(state.members | 1 << event.aid);
            updateSearch(state);
        }
        if (callbacks.newClient != nullptr) {
            callbacks.newClient(event.aid, callbacks.newClientParam);
        }
        if (callbacks.matched != nullptr) {
            callbacks.matched(DWC_ERROR_NONE, FALSE, FALSE, FALSE, event.aid, callbacks.matchedParam);
        }
        return false;
    case Event::Type::PeerLeft:
        state.members = static_cast<uint8_t>(state.members & ~(1 << event.aid));
        if (callbacks.closed != nullptr) {
            callbacks.closed(DWC_ERROR_NONE, FALSE, FALSE, event.aid, event.aid, callbacks.closedParam);
        }
        return true;
    case Event::Type::HostLost: {
        // As when the server of a match of DWC is gone: every console goes on, but here without the others
        const uint8_t hostAid = state.serverAid;
        const uint8_t aid = state.aid;
        if (aid >= MAX_MEMBERS) {
            return true; // the game has left the room already
        }
        {
            Lock lock(state.mutex);
            setError(state, "The connection to the host has ended.");
            setMembers(state, aid, aid, static_cast<uint8_t>(1 << aid));
        }
        if (callbacks.closed != nullptr) {
            callbacks.closed(DWC_ERROR_NONE, FALSE, TRUE, hostAid, 0, callbacks.closedParam);
        }
        return true;
    }
    case Event::Type::Message:
        if ((state.members & 1 << event.aid) != 0 && callbacks.receive != nullptr) {
            // The game decrypts it where it is
            callbacks.receive(event.aid, event.data.data(), static_cast<int>(event.data.size()),
                              callbacks.receiveParam);
        }
        return true;
    case Event::Type::Pong:
        if (callbacks.ping != nullptr) {
            callbacks.ping(event.milliseconds, event.aid, callbacks.pingParam);
        }
        return true;
    }
    return true;
}

void process(State& state) {
    std::vector<std::function<void()>> pending;
    {
        Lock lock(state.mutex);
        pending.swap(state.pending);
        updateSearch(state);
    }
    for (const auto& callback : pending) {
        callback();
    }
    matchWithAnybody(state);
    Event event;
    for (int i = 0; i < MAX_EVENTS_PER_CALL && state.isActive && state.session.poll(event); i++) {
        if (!handleEvent(state, event)) {
            break;
        }
    }
}

bool send(u8 aid, const void* buffer, int size, bool isReliable) {
    State& state = getState();
    if (size <= 0 || !state.session.send(aid, buffer, static_cast<size_t>(size), isReliable)) {
        return false;
    }
    DWCUserSendCallback callback;
    void* param;
    {
        Lock lock(state.mutex);
        callback = state.callbacks.send;
        param = state.callbacks.sendParam;
    }
    if (callback != nullptr) {
        callback(size, aid, param);
    }
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
// Login
// ---------------------------------------------------------------------------

bool start() {
    stop();
    // The other modes run the code of the console, see tns/wfc.h
    const config::MultiplayerMode mode = config::getMultiplayer().mode;
    getState().isActive = mode == config::MultiplayerMode::Lan || mode == config::MultiplayerMode::Direct;
    return isActive();
}

void stop() {
    State& state = getState();
    if (!state.isActive.exchange(false)) {
        return;
    }
    {
        Lock lock(state.mutex);
        leaveRoom(state);
        state.callbacks = Callbacks();
        state.refusedRooms.clear();
        state.candidates.clear();
        std::fill(std::begin(state.rooms), std::end(state.rooms), RoomInfo());
    }
    state.session.close();
}

bool isActive() { return getState().isActive; }

void InitFriendsMatch(DWCUserData* userData, int productId, const char* secretKey, int sendSize, int recvSize,
                      DWCAccount* list, int listLength) {
    if (!isActive()) {
        DWC_InitFriendsMatch(userData, productId, secretKey, sendSize, recvSize, list, listLength);
    }
}

void ShutdownFriendsMatch() {
    if (!isActive()) {
        DWC_ShutdownFriendsMatch();
        return;
    }
    stop();
}

void ProcessFriendsMatch() {
    if (!isActive()) {
        DWC_ProcessFriendsMatch();
        return;
    }
    State& state = getState();
    if (!state.isProcessing.exchange(true)) {
        process(state);
        state.isProcessing = false;
    }
}

BOOL LoginAsync(const wchar_t* playerName, const char* reserved, DWCLoginCallback callback, void* param) {
    if (!isActive()) {
        return DWC_LoginAsync(playerName, reserved, callback, param);
    }
    State& state = getState();
    const config::Multiplayer setting = config::getMultiplayer();
    Session::Options options;
    options.discovery =
        setting.mode == config::MultiplayerMode::Lan ? net::Discovery::Broadcast : net::Discovery::Address;
    options.host = setting.host;
    options.port = static_cast<uint16_t>(setting.port);
    Lock lock(state.mutex);
    if (!state.session.open(options)) {
        setError(state, "There is no network.");
        return FALSE;
    }
    state.error.clear();
    state.ownRoom = RoomInfo();
    for (const wchar_t* it = playerName;
         it != nullptr && *it != L'\0' && state.ownRoom.name.size() < net::MAX_NAME_LENGTH; it++) {
        // Only what fits into one unit of UTF-16. wchar_t has 32 bits on some hosts, and may have a sign.
        const uint32_t code = static_cast<uint32_t>(*it);
        if (code >= 0x20 && code != 0x7F && code <= 0xFFFF && (code < 0xD800 || code > 0xDFFF)) {
            state.ownRoom.name.push_back(static_cast<char16_t>(code));
        }
    }
    updateSearch(state);
    const int profile = static_cast<int>(makeRandom() & 0x3FFFFFFF) + 1;
    state.pending.push_back([=] { callback(DWC_ERROR_NONE, profile, param); });
    return TRUE;
}

bool isNameAccepted() { return isActive() || DWC_GetIngamesnCheckResult() != DWC_INGAMESN_INVALID; }

BOOL UpdateServersAsync(const wchar_t* reserved, DWCUpdateServersCallback updateCallback, void* updateParam,
                        DWCFriendStatusCallback statusCallback, void* statusParam,
                        DWCDeleteFriendListCallback deleteCallback, void* deleteParam) {
    if (!isActive()) {
        return DWC_UpdateServersAsync(reserved, updateCallback, updateParam, statusCallback, statusParam,
                                      deleteCallback, deleteParam);
    }
    State& state = getState();
    Lock lock(state.mutex);
    state.pending.push_back([=] { updateCallback(DWC_ERROR_NONE, FALSE, updateParam); });
    return TRUE;
}

BOOL SetBuddyFriendCallback(DWCBuddyFriendCallback callback, void* param) {
    return isActive() ? TRUE : DWC_SetBuddyFriendCallback(callback, param);
}

BOOL SavePublicDataAsync(char* data, void* param) { return isActive() ? TRUE : DWC_SavePublicDataAsync(data, param); }

int GetLastErrorEx(int* code, u32* type) {
    if (!isActive()) {
        return DWC_GetLastErrorEx(code, type);
    }
    *code = 0;
    *type = 0;
    return DWC_ERROR_NONE;
}

void ClearError() {
    if (!isActive()) {
        DWC_ClearError();
    }
}

// ---------------------------------------------------------------------------
// Rooms
// ---------------------------------------------------------------------------

// "status,mode,..." of MP::Manager2::SendStatus
BOOL SetOwnStatusString(const char* statusString) {
    if (!isActive()) {
        return DWC_SetOwnStatusString(statusString);
    }
    State& state = getState();
    Lock lock(state.mutex);
    std::snprintf(state.status, sizeof(state.status), "%s", statusString);
    const char* text = state.status;
    const auto readDigit = [&](uint8_t& value) {
        value = *text >= '0' && *text <= '9' ? static_cast<uint8_t>(*text - '0') : 9;
        text = std::strchr(text, ',');
        text = text != nullptr ? text + 1 : "";
    };
    readDigit(state.ownRoom.status);
    readDigit(state.ownRoom.mode);
    state.session.updateRoom(state.ownRoom);
    return TRUE;
}

BOOL GetOwnStatusString(char* statusString) {
    if (!isActive()) {
        return DWC_GetOwnStatusString(statusString);
    }
    State& state = getState();
    Lock lock(state.mutex);
    std::memcpy(statusString, state.status, sizeof(state.status));
    return TRUE;
}

u8 AddMatchKeyInt(u8 id, const char* name, const int* value) {
    if (!isActive()) {
        return DWC_AddMatchKeyInt(id, name, value);
    }
    State& state = getState();
    Lock lock(state.mutex);
    std::vector<net::MatchKey>& keys = state.ownRoom.keys;
    const uint32_t hash = net::hashKey(name);
    const auto key = std::find_if(keys.begin(), keys.end(), [&](const net::MatchKey& it) { return it.name == hash; });
    if (key != keys.end()) {
        key->value = *value;
    } else if (keys.size() < net::MAX_MATCH_KEYS) {
        keys.push_back({hash, *value});
    } else {
        return 0;
    }
    state.session.updateRoom(state.ownRoom);
    return 1;
}

// The game has none.
u8 AddMatchKeyString(u8 id, const char* name, const char* value) {
    return isActive() ? 0 : DWC_AddMatchKeyString(id, name, value);
}

int GetMatchIntValue(int index, const char* key, int defaultValue) {
    if (!isActive()) {
        return DWC_GetMatchIntValue(index, key, defaultValue);
    }
    State& state = getState();
    Lock lock(state.mutex);
    if (index >= 0 && static_cast<size_t>(index) < state.candidates.size()) {
        const uint32_t hash = net::hashKey(key);
        for (const net::MatchKey& it : state.candidates[static_cast<size_t>(index)].keys) {
            if (it.name == hash) {
                return it.value;
            }
        }
    }
    return defaultValue;
}

const char* GetMatchStringValue(int index, const char* key, const char* defaultValue) {
    return isActive() ? defaultValue : DWC_GetMatchStringValue(index, key, defaultValue);
}

// Part of the key of the messages, so it has to be the same on all consoles
u32 GetLastMatchingType() { return isActive() ? 0 : DWC_GetLastMatchingType(); }

BOOL ConnectToAnybodyAsync(int type, u8 playerNum, const char* filter, DWCMatchedSCCallback callback, void* param,
                           DWCNewClientCallback newClientCallback, void* newClientParam,
                           DWCEvalPlayerCallback evalCallback, void* evalParam, DWCReservationCallback attemptCallback,
                           const u8* userData, void* attemptParam) {
    if (!isActive()) {
        return DWC_ConnectToAnybodyAsync(type, playerNum, filter, callback, param, newClientCallback, newClientParam,
                                         evalCallback, evalParam, attemptCallback, userData, attemptParam);
    }
    State& state = getState();
    Lock lock(state.mutex);
    leaveRoom(state);
    Callbacks& callbacks = state.callbacks;
    callbacks.matched = callback;
    callbacks.matchedParam = param;
    callbacks.newClient = newClientCallback;
    callbacks.newClientParam = newClientParam;
    callbacks.eval = evalCallback;
    callbacks.evalParam = evalParam;
    callbacks.attempt = attemptCallback;
    callbacks.attemptParam = attemptParam;
    state.ownRoom.maxMembers = std::min(playerNum, MAX_MEMBERS);
    state.refusedRooms.clear();
    state.hostTime = getTime() + SEARCH_TIME + static_cast<int64_t>(makeRandom() % MAX_EXTRA_SEARCH);
    state.task = Task::Anybody;
    updateSearch(state);
    return TRUE;
}

BOOL SetupGameServer(int type, u8 playerNum, DWCMatchedSCCallback callback, void* param,
                     DWCNewClientCallback newClientCallback, void* newClientParam,
                     DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    if (!isActive()) {
        return DWC_SetupGameServer(type, playerNum, callback, param, newClientCallback, newClientParam,
                                   attemptCallback, userData, attemptParam);
    }
    State& state = getState();
    Lock lock(state.mutex);
    leaveRoom(state);
    Callbacks& callbacks = state.callbacks;
    callbacks.matched = callback;
    callbacks.matchedParam = param;
    callbacks.newClient = newClientCallback;
    callbacks.newClientParam = newClientParam;
    callbacks.attempt = attemptCallback;
    callbacks.attemptParam = attemptParam;
    state.ownRoom.maxMembers = std::min(playerNum, MAX_MEMBERS);
    if (openRoom(state, false)) {
        state.task = Task::Host;
    } else {
        state.pending.push_back([=] { callback(DWC_ERROR_NETWORK, FALSE, TRUE, TRUE, 0, param); });
    }
    updateSearch(state);
    return TRUE;
}

BOOL ConnectToGameServerAsync(int type, int serverIndex, DWCMatchedSCCallback callback, void* param,
                              DWCNewClientCallback newClientCallback, void* newClientParam,
                              DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    if (!isActive()) {
        return DWC_ConnectToGameServerAsync(type, serverIndex, callback, param, newClientCallback, newClientParam,
                                            attemptCallback, userData, attemptParam);
    }
    State& state = getState();
    Lock lock(state.mutex);
    leaveRoom(state);
    Callbacks& callbacks = state.callbacks;
    callbacks.matched = callback;
    callbacks.matchedParam = param;
    callbacks.newClient = newClientCallback;
    callbacks.newClientParam = newClientParam;
    callbacks.attempt = attemptCallback;
    callbacks.attemptParam = attemptParam;
    uint8_t data[net::USER_DATA_SIZE] = {};
    if (userData != nullptr) {
        std::memcpy(data, userData, sizeof(data));
    }
    const uint64_t id = serverIndex >= 0 && serverIndex < MAX_ROOMS ? state.rooms[serverIndex].id : 0;
    if (id != 0 && state.session.join(id, data)) {
        state.task = Task::Join;
        state.isJoining = true;
        state.joinedRoom = id;
    } else {
        setError(state, getReason(net::FailReason::NoRoom));
        state.pending.push_back([=] { callback(DWC_ERROR_NOT_FRIEND_SERVER, FALSE, TRUE, FALSE, 0, param); });
    }
    updateSearch(state);
    return TRUE;
}

BOOL RequestSuspendMatchAsync(BOOL suspend, DWCSuspendCallback callback, void* param) {
    if (!isActive()) {
        return DWC_RequestSuspendMatchAsync(suspend, callback, param);
    }
    State& state = getState();
    Lock lock(state.mutex);
    if (state.members == 0) {
        return FALSE;
    }
    state.isSuspended = suspend != FALSE;
    state.session.setRoomOpen(!state.isSuspended);
    state.pending.push_back([=] { callback(DWC_ERROR_NONE, suspend, param); });
    return TRUE;
}

BOOL GetSuspendMatch() {
    if (!isActive()) {
        return DWC_GetSuspendMatch();
    }
    State& state = getState();
    Lock lock(state.mutex);
    return state.isSuspended ? TRUE : FALSE;
}

BOOL SetConnectionClosedCallback(DWCConnectionClosedCallback callback, void* param) {
    if (!isActive()) {
        return DWC_SetConnectionClosedCallback(callback, param);
    }
    State& state = getState();
    Lock lock(state.mutex);
    state.callbacks.closed = callback;
    state.callbacks.closedParam = param;
    return TRUE;
}

int CloseAllConnectionsHard() {
    if (!isActive()) {
        return DWC_CloseAllConnectionsHard();
    }
    State& state = getState();
    Lock lock(state.mutex);
    leaveRoom(state);
    updateSearch(state);
    return 0;
}

int CloseConnectionHard(u8 aid) {
    if (!isActive()) {
        return DWC_CloseConnectionHard(aid);
    }
    getState().session.kick(aid);
    return 0;
}

// ---------------------------------------------------------------------------
// The consoles of the room
// ---------------------------------------------------------------------------

int GetNumConnectionHost() {
    if (!isActive()) {
        return DWC_GetNumConnectionHost();
    }
    u8* aids = nullptr;
    return GetAIDList(&aids);
}

u8 GetMyAID() { return isActive() ? getState().aid.load() : DWC_GetMyAID(); }

// With this console. 0 without a room, and then `aids` stays as it is, as with DWC.
int GetAIDList(u8** aids) {
    if (!isActive()) {
        return DWC_GetAIDList(aids);
    }
    static thread_local u8 list[MAX_MEMBERS];
    const uint8_t members = getState().members;
    if (members == 0) {
        return 0;
    }
    int count = 0;
    for (u8 aid = 0; aid < MAX_MEMBERS; aid++) {
        if ((members & 1 << aid) != 0) {
            list[count++] = aid;
        }
    }
    *aids = list;
    return count;
}

// Of the others only
BOOL IsValidAID(u8 aid) {
    if (!isActive()) {
        return DWC_IsValidAID(aid);
    }
    State& state = getState();
    return aid < MAX_MEMBERS && aid != state.aid && (state.members & 1 << aid) != 0;
}

u8 GetServerAID() { return isActive() ? getState().serverAid.load() : DWC_GetServerAID(); }

// ---------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------

BOOL IsSendableReliable(u8 aid) {
    return isActive() ? getState().session.canSendReliable(aid) : DWC_IsSendableReliable(aid);
}

BOOL SendReliable(u8 aid, const void* buffer, int size) {
    return isActive() ? send(aid, buffer, size, true) : DWC_SendReliable(aid, buffer, size);
}

BOOL SendUnreliable(u8 aid, const void* buffer, int size) {
    return isActive() ? send(aid, buffer, size, false) : DWC_SendUnreliable(aid, buffer, size);
}

// Every message has its own buffer
BOOL SetRecvBuffer(u8 aid, void* buffer, int size) { return isActive() ? TRUE : DWC_SetRecvBuffer(aid, buffer, size); }

BOOL Ping(u8 aid) { return isActive() ? getState().session.ping(aid) : DWC_Ping(aid); }

BOOL SetUserSendCallback(DWCUserSendCallback callback, void* param) {
    if (!isActive()) {
        return DWC_SetUserSendCallback(callback, param);
    }
    State& state = getState();
    Lock lock(state.mutex);
    state.callbacks.send = callback;
    state.callbacks.sendParam = param;
    return TRUE;
}

BOOL SetUserRecvCallback(DWCUserRecvCallback callback, void* param) {
    if (!isActive()) {
        return DWC_SetUserRecvCallback(callback, param);
    }
    State& state = getState();
    Lock lock(state.mutex);
    state.callbacks.receive = callback;
    state.callbacks.receiveParam = param;
    return TRUE;
}

// A console that does not answer any more has left the room, so there is nothing to report.
BOOL SetUserRecvTimeoutCallback(DWCUserRecvTimeoutCallback callback, void* param) {
    return isActive() ? TRUE : DWC_SetUserRecvTimeoutCallback(callback, param);
}

BOOL SetUserPingCallback(DWCUserPingCallback callback, void* param) {
    if (!isActive()) {
        return DWC_SetUserPingCallback(callback, param);
    }
    State& state = getState();
    Lock lock(state.mutex);
    state.callbacks.ping = callback;
    state.callbacks.pingParam = param;
    return TRUE;
}

BOOL SetSendSplitMax(u8 aid, u32 time) { return isActive() ? TRUE : DWC_SetSendSplitMax(aid, time); }

BOOL SetConnectionKeepAliveTime(u32 time) {
    if (!isActive()) {
        return DWC_SetConnectionKeepAliveTime(time);
    }
    getState().session.setTimeout(static_cast<int>(std::min<u32>(time, 0x7FFFFFFF)));
    return TRUE;
}

// ---------------------------------------------------------------------------
// Only for the native multiplayer
// ---------------------------------------------------------------------------

void updateRooms() {
    State& state = getState();
    std::vector<RoomInfo> found = state.session.getRooms();
    Lock lock(state.mutex);
    for (RoomInfo& room : state.rooms) {
        const auto it = std::find_if(found.begin(), found.end(), [&](const RoomInfo& other) {
            return other.id == room.id && !other.isForAnybody;
        });
        if (it != found.end()) {
            room = *it;
            found.erase(it);
        } else {
            room = RoomInfo();
        }
    }
    RoomInfo* next = state.rooms;
    for (const RoomInfo& room : found) {
        if (room.isForAnybody) {
            continue;
        }
        while (next != std::end(state.rooms) && next->id != 0) {
            next++;
        }
        if (next == std::end(state.rooms)) {
            break;
        }
        *next = room;
    }
}

bool getRoom(int no, Room& room) {
    if (!isActive() || no < 0 || no >= MAX_ROOMS) {
        return false;
    }
    State& state = getState();
    Lock lock(state.mutex);
    const RoomInfo& info = state.rooms[no];
    if (info.id == 0) {
        return false;
    }
    room = Room();
    room.status = info.status;
    room.mode = info.mode;
    room.members = info.members;
    room.maxMembers = info.maxMembers;
    for (size_t i = 0; i < info.name.size() && i + 1 < std::size(room.name); i++) {
        room.name[i] = static_cast<wchar_t>(info.name[i]);
    }
    return true;
}

} // namespace dwc

namespace net {

NetStatus getStatus() {
    dwc::State& state = dwc::getState();
    NetStatus status;
    const config::MultiplayerMode mode = config::getMultiplayer().mode;
    if (tnsWfcIsActive()) {
        const host_socket::Counters counters = host_socket::getCounters();
        status.state = NetStatus::State::Online;
        status.sockets = counters.open;
        status.sent = counters.sentPackets;
        status.received = counters.receivedPackets;
        status.error = wfc::getError();
        return status;
    }
    if (mode == config::MultiplayerMode::Wfc || mode == config::MultiplayerMode::Wiimmfi) {
        status.error = wfc::getError();
        return status;
    }
    const Session::Stats stats = state.session.getStats();
    std::lock_guard<std::mutex> lock(state.mutex);
    status.error = state.error;
    if (!state.isActive) {
        return status;
    }
    status.state = stats.isConnected                   ? NetStatus::State::Connected
                   : stats.isHosting                   ? NetStatus::State::Hosting
                   : state.isJoining                   ? NetStatus::State::Joining
                   : state.task == dwc::Task::Anybody  ? NetStatus::State::Searching
                                                       : NetStatus::State::LoggedIn;
    for (int aid = 0; aid < MAX_MEMBERS; aid++) {
        status.members += stats.members >> aid & 1;
    }
    status.rooms = static_cast<int>(stats.rooms);
    status.roundTrip = stats.roundTrip;
    status.sent = stats.sent;
    status.received = stats.received;
    status.rejected = stats.rejected;
    status.resent = stats.resent;
    return status;
}

const char* getStateName(NetStatus::State state) {
    switch (state) {
    case NetStatus::State::Off:
        return "off";
    case NetStatus::State::LoggedIn:
        return "logged_in";
    case NetStatus::State::Searching:
        return "searching";
    case NetStatus::State::Joining:
        return "joining";
    case NetStatus::State::Hosting:
        return "hosting";
    case NetStatus::State::Connected:
        return "connected";
    case NetStatus::State::Online:
        return "online";
    }
    return "";
}

void shutdown() {
    dwc::stop();
    tnsWfcStop();
}

} // namespace net
} // namespace tns
