#pragma once
#ifndef GS_EVENTSCRIPT_H
#define GS_EVENTSCRIPT_H

namespace gs {

// One command of an event script. Every command starts with these two words, its own arguments follow. The size of a
// command depends only on its number (table at 0x8074ED24). The names of the commands are in the table at 0x8074EB18.
// The name of the type is in LastWorld_tools.rso (std::vector<gs::Command*>), assigned by its use.
struct Command {
    // Values of mId. The names translate those of sCommandNames in GameEventScript.cpp.
    enum {
        COMMAND_SET_VARIABLE = 0, COMMAND_WAIT = 1, COMMAND_FADE = 2, COMMAND_WARP = 3, COMMAND_CHANGE_MAP = 4,
        COMMAND_GAME_OVER = 5, COMMAND_COMMENT = 6, COMMAND_MESSAGE = 7, COMMAND_CHOICE = 8, COMMAND_LABEL = 9,
        COMMAND_JUMP_TO_LABEL = 10, COMMAND_BRANCH = 11, COMMAND_END_SCRIPT = 12, COMMAND_START_VIEW_CONTROL = 13,
        COMMAND_END_VIEW_CONTROL = 14, COMMAND_BRANCH_GATE = 15, COMMAND_MOVE_TO_POINT = 16, COMMAND_CHANGE_AI = 17,
        COMMAND_CHANGE_CHAPTER = 18, COMMAND_GET_CHARA_INFO = 19, COMMAND_SET_BATTLE = 20, COMMAND_CONTROL_GIMMICK = 21,
        COMMAND_SET_BATTLE_AREA = 22, COMMAND_GET_GIMMICK_INFO = 23, COMMAND_REPLACE_POINT = 24,
        COMMAND_SET_CHARA_INFO = 25, COMMAND_AIM_GIMMICK = 26, COMMAND_AIM_CHARA = 27, COMMAND_MOVE_TEAM = 28,
        COMMAND_HIDE_TEAM = 29, COMMAND_JOIN_TEAM = 30, COMMAND_INIT_TEAM_ACTION = 31, COMMAND_COMPLETE_TEAM = 32,
        COMMAND_AIM_GIMMICK_TEAM = 33, COMMAND_AIM_CHARA_TEAM = 34, COMMAND_GET_TEAM_INFO = 35,
        COMMAND_SET_TEAM_INFO = 36, COMMAND_START_STOP_EVENT = 37, COMMAND_CHANGE_BGM = 38, COMMAND_SET_MOTION = 39,
        COMMAND_GAME_CLEAR = 40, COMMAND_CONTROL_CHARA = 41, COMMAND_SET_MOTION_SET = 42, COMMAND_SHAKE_GROUND = 43,
        COMMAND_SET_BATTLE_STATE = 44, COMMAND_TERRAIN_INTERACTION = 45, COMMAND_BIRD_VIEW = 46,
        COMMAND_CHANGE_CAMERA = 47, COMMAND_CHECK_POINT = 48, COMMAND_GET_CHARA_ACTION = 49, COMMAND_CONTROL_ITEM = 50,
        COMMAND_FRIEND_TACTICS = 51, COMMAND_GET_ITEM_INFO = 52, COMMAND_SHAKE_CAMERA = 53, COMMAND_OPTION_PARTS = 54,
        COMMAND_PLAY_STOP_SE = 55, COMMAND_CALL_TEAM = 56, COMMAND_INVOKE_SKILL = 57, COMMAND_KNOCK_OUT = 58,
        COMMAND_SET_BATTLE_FORCE = 59, COMMAND_CHANGE_PLAYER = 60, COMMAND_FOLLOW_TEAM = 61, COMMAND_SUBTITLE = 62,
        COMMAND_SHOW_LOG = 63, COMMAND_GET_CHASE_INFO = 64, COMMAND_SET_CHASE_INFO = 65, COMMAND_SET_DRAWING = 66,
        COMMAND_CONTROL_PAD = 67, COMMAND_START_IF = 68, COMMAND_END_IF = 69, COMMAND_CONTROL_CAMERA = 70,
        COMMAND_GET_EVENT_INFO = 71, COMMAND_GET_ARENA_INFO = 72, COMMAND_SET_ARENA_INFO = 73, COMMAND_SET_CROWD = 74,
        COMMAND_SET_RADAR = 75, COMMAND_SET_MAP_PARTS = 76, COMMAND_GET_TREASURE_ITEM = 77, COMMAND_SET_TIMER = 78,
        COMMAND_OPERATE_GIMMICK = 79, COMMAND_CONTROL_EQUIPMENT = 80, COMMAND_GET_CHARA_CONDITION = 81,
        COMMAND_LOOK_AT_TARGET = 82, COMMAND_PAIR_ACTION = 83, COMMAND_RESET_CAMERA = 84, COMMAND_SWIM_IN_SEA = 85,
        COMMAND_SHOP = 86, COMMAND_GET_SONG_CONTROL = 87, COMMAND_SET_SONG_CONTROL = 88,
        COMMAND_GET_INVENTORY_INFO = 89, COMMAND_SET_INVENTORY_INFO = 90, COMMAND_REPLAY = 91, COMMAND_DOOR_ACTION = 92,
        COMMAND_RETURN_TO_TITLE = 93, COMMAND_START_ELEVATOR = 94, COMMAND_END_ELEVATOR = 95,
        COMMAND_PREPARE_MAP_CHANGE = 96, COMMAND_TREASURE_ACTION = 97, COMMAND_CONSTRAIN_MODEL = 98,
        COMMAND_LOAD_CHARA = 99, COMMAND_RELEASE_CHARA = 100, COMMAND_OPEN_MAP_LINK = 101, COMMAND_EXP = 102,
        COMMAND_SET_MAP_AREA = 103, COMMAND_SHOW_MAP_NAME = 104, COMMAND_START_CHAPTER_IF = 105,
        COMMAND_SET_PICK_INFO = 106, COMMAND_SHOW_2D = 107, COMMAND_SELECT_CHARA = 108, COMMAND_OPEN_SAVE = 109,
        COMMAND_RETURN_TO_TOWN = 110
    };
    enum { FLAG_SKIP = 1 };  // the command is not executed (0x8039D0B4)

    bool IsSkipped() const { return (mFlags & FLAG_SKIP) == FLAG_SKIP; }

    unsigned int mId;     // +0x00
    unsigned int mFlags;  // +0x04
};

// Test of a flag that starts a page, sizeof 0x14 (0x80398648). The name is in LastWorld_tools.rso, assigned by
// elimination.
struct EventBootCondition {
    int mType;       // +0x00, 0 local flag, 1 global flag, below 0: the page was not run yet
    int mIndex;      // +0x04
    int mValueType;  // +0x08, 1 local flag, 2 global flag, 3 random number, else mValue itself
    int mValue;      // +0x0C
    int mOperator;   // +0x10, index in the table at 0x8074ECF4
};

// Page of an event script, sizeof 0xD0; its commands follow behind it. The class name is in LastWorld_tools.rso,
// whose debug symbols have EventBootCondition as a type of its members.
// The names of the members are descriptive, unless a comment says something else.
struct EventScript {
    // Values of mKeyHelpKind. Names from the GameUI::IconInfo::ICON_SUB_ that they select.
    enum {
        KEY_HELP_OPEN = 1, KEY_HELP_UP = 2, KEY_HELP_DOWN = 3, KEY_HELP_CHECK = 4, KEY_HELP_OPERATE = 5,
        KEY_HELP_TALK = 6, KEY_HELP_SHOP = 7, KEY_HELP_MAP = 8, KEY_HELP_WATCH = 9, KEY_HELP_UPGRADE = 10,
        KEY_HELP_COVERSLIP = 11
    };
    // Bits of mFlags. Names descriptive.
    enum {
        FLAG_COLLISION = 1,  // the box is a collision object
        FLAG_BIRD_VIEW = 4,  // atn::ColliBase::FLAG_BIRD_VIEW of the box
        FLAG_OTHER_SIDE = 8  // CharaTask::CHARA_FLAG_OTHER_SIDE of the character
    };
    // What starts a page.
    enum {
        TRIGGER_KEY = 0,    // the key of the action (0x80399358)
        TRIGGER_ENTER = 1,  // a character enters the area
        TRIGGER_AUTO = 2,
        TRIGGER_LOOK = 3,       // the camera points at it (0x803AFEFC)
        TRIGGER_LOOK_MARK = 4,  // the same, with a mark on the screen
        TRIGGER_OUTSIDE = 6,
        TRIGGER_LOOK_LONG = 7,  // the camera points at it for some time
        TRIGGER_LEAVE = 8
    };

    // The names of the three functions are descriptive.
    bool IsForAllChapters() const { return mChapterMin == 0 && mChapterMax == 0; }
    bool IsInChapters(int no) const { return no >= mChapterMin && no <= mChapterMax; }
    bool IsForChapter(int no) const { return IsForAllChapters() || IsInChapters(no); }

    // The number of the commands; the name is descriptive.
    unsigned int GetCommandCount() const { return mCommandCount; }
    const Command* GetCommands() const { return (const Command*)((const char*)this + sizeof(EventScript)); }

    int mId;                         // +0x00
    int mChapterMin;                 // +0x04, first and last number of the chapter the page is for, 0 and 0 for all
    int mChapterMax;                 // +0x08
    int mTrigger;                    // +0x0C
    EventBootCondition mConditions[8];  // +0x10
    int mConditionCount;             // +0xB0
    int mUnkB4;                      // +0xB4, never used
    int mFlags;                      // +0xB8
    int mUnkBC;                      // +0xBC, never used
    int mWarpPointId;                // +0xC0, id of the WarpPoint at which the character starts
    int mKeyHelpKind;                // +0xC4, kind of the button help (0x80399388)
    int mMarkType;                   // +0xC8, kind of the mark over the place or the character
    unsigned int mCommandCount;      // +0xCC
};

}  // namespace gs

#endif  // GS_EVENTSCRIPT_H
