#pragma once

// Remote control for tests and agents: newline-delimited JSON over TCP on the loopback interface.
//
// Only with --test-rpc <port> or TNS_TEST_RPC=<port>; otherwise nothing is opened. Port 0 lets the
// system choose. The line "[test_rpc] listening on 127.0.0.1:<port>" on stdout tells which it is.
//
// While a client is connected the game stands still between frames, and only its commands advance it.
// It goes on by itself once the client is gone. One client at a time; others wait for their turn.
//
//   {"cmd": "state"}
//   {"cmd": "step", "frames": 8, "buttons": ["a"], "lstick": [0, 1], "rstick": [0, 0]}
//   {"cmd": "step", "player2": {"buttons": ["a"], "lstick": [0, 1]}}   the second player of the setting "coop"
//   {"cmd": "wait_until", "until": {"game.title_menu": true, "frame": {"ge": 100}}, "timeout_frames": 3600}
//   {"cmd": "screenshot", "path": "/tmp/out.png", "timeout_frames": 600}
//   {"cmd": "get_config"}
//   {"cmd": "set_config", "key": "aspect", "value": "auto"}
//   {"cmd": "net_status"}
//   {"cmd": "jump", "map": "dg008_01", "position": [0, 0, 0], "yaw": 90, "chapter": 102000, "timeout_frames": 3600}
//   {"cmd": "set_chapter", "value": 102000}
//   {"cmd": "play_event", "event": 405, "point": 0, "timeout_frames": 3600}
//   {"cmd": "record_start", "path": "/tmp/out.mp4", "height": 720, "quality": "high", "sound": false}
//   {"cmd": "record_stop"}
//   {"cmd": "quit"}
//
// Every reply has "ok", and "error" if that is false. An "id" in a request comes back in its reply.
// See tests/scenarios/README.md.
//
// Everything here is for the thread that runs the window. There is no other: the socket is polled once
// a frame. In plain types: Aurora's headers and the game's SDK headers must not meet, and neither gets
// along with those of Winsock.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tns {
namespace test_rpc {

// What needs Aurora's headers
struct Host {
    void (*getWindowSize)(uint32_t& width, uint32_t& height); // in pixels

    // One picture at a time. Before the copy to the display; false if it cannot be captured.
    bool (*beginCapture)();
    // Once a frame after beginCapture, until it returns something else than Pending.
    enum class Capture { Pending, Written, Failed };
    Capture (*finishCapture)(const std::string& path);
    void (*cancelCapture)();
};

// What needs the game's headers
struct MemberState {
    int id = 0;
    bool active = false; // others are on the map, but wait for the story
    float position[3] = {};
    float yaw = 0.0f; // in degrees
    float hp = 0.0f;
    float hpRatio = 0.0f;
};

struct GameState {
    bool running = false; // the game's root task exists
    uint32_t bootFrames = 0;
    std::string sequence;     // what the game is at, e.g. its title or the play; empty before the first
    bool titleScreen = false; // the title has finished loading and fading in
    // Which part of the title waits for a button: "logo" (the white one), "push" (with the scene behind it) or
    // "menu". Empty in between.
    std::string titleState;
    bool titleMenu = false; // "menu"
    int titleChoice = -1;   // the entry of the menu with the cursor
    // What a button would act on now, in the title or in a menu of saves, like "title_load" or "load_yes". See
    // addTitleMenu and addSaveMenu in game_commands.cpp. Empty if none of them waits.
    std::string menu;
    int saveSlot = -1;         // with the cursor, in a menu of saves. 0 is the automatic save
    bool saveSlotUsed = false; // there is a save in it
    std::string busy;          // why the party cannot be moved or sent elsewhere, empty if it can
    // Of the play. Empty or 0 outside.
    std::string task; // the state of the main task, e.g. "play"
    bool loading = false;
    std::string map; // named as its files, e.g. "dg042_01"
    uint32_t chapter = 0; // act * 100000 + chapter * 1000 + step; the progress of the story, there is no other
    std::string event; // the number of the scene of the story that plays
    std::string eventName; // of its file
    bool movie = false;
    bool inBattle = false;
    std::vector<MemberState> members; // of the party on the map, the leader first
    std::vector<float> cameras;       // of the picture: position and target, 6 numbers. Empty while loading
    // The setting "coop": is the screen split, whom the two control (chara ids, 0 for nobody) and the second camera
    bool coopActive = false;
    int coopMembers[2] = {0, 0};
    int coopSkills[2] = {0, 0}; // number of the selected one
    std::vector<float> coopCameras;
    uint32_t enemies = 0;             // that are alive and active
    std::vector<float> nearestEnemy;  // position of the one that is nearest to the leader, or empty
    std::array<uint32_t, 2> freeMemory{}; // the largest free piece of MEM1 and MEM2, in KB
};

struct Jump {
    std::string map;           // named as its files. Empty for the one that is there
    bool hasPosition = false;  // otherwise the place where the map starts
    float position[3] = {};
    bool hasYaw = false;
    float yaw = 0.0f;          // in degrees
    int chapter = 0;           // 0 leaves it
};

// Of the jump or event that was started last
enum class Progress { Waiting, Done, Failed };

// The functions that return a string return an error, which is empty if they succeeded.
struct Game {
    void (*update)(); // once a frame
    GameState (*getState)();
    std::string (*setChapter)(int chapter);
    std::string (*startJump)(const Jump& jump);
    std::string (*startEvent)(int id, const std::string& name, int point); // the name counts if it is not empty
    Progress (*getProgress)(std::string& reason); // what it waits for, or why it failed
    void (*cancel)();                             // stops waiting; what the game already does goes on
};

// Starts to listen on "<port>" or "<host>:<port>", where the host has to be this computer. False with
// `error` if that fails.
bool start(const std::string& endpoint, const Host& host, std::string& error);
void setGame(const Game& game);

// Between two frames; does not return while a client keeps the game waiting. False if the process
// should end.
bool onFrame(uint32_t frame, uint32_t copyCount);
// GXCopyDisp is about to copy the picture.
void beforeDisplayCopy();

// Closes the connection. Harmless without start().
void shutdown();

} // namespace test_rpc
} // namespace tns
