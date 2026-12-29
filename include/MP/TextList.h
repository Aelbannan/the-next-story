#pragma once
#ifndef MP_TEXTLIST_H
#define MP_TEXTLIST_H

namespace MP {

// Numbers of the texts in message_table_xx.u16 for Text::GetText, only those that the code uses. The names are the
// first column of the file, which the game does not read; the numbers are the order of its lines. The name of this
// file is descriptive, after GameTextList.h.
enum {
    ID_TITLE_01_S = 21,                      // the 21 ranks without their numbers
    ID_STAGE_RANDOM = 42,                    // the lobby shows it for a random character as well
    ID_STAGE_PVP_01 = 43,                    // the nine stages of a battle
    ID_STAGE_RAID_01 = 56,                   // the five stages of a raid
    ID_MESSAGE_TYPE_HYPHEN = 68,
    ID_MESSAGE_CATEGORY_01 = 69,             // names of the groups of messages
    ID_RANDOM_NAME_01 = 89,                  // 50 names for the player
    ID_ERROR_MESSAGE_01 = 139,               // the name of the player cannot be used
    ID_ERROR_MESSAGE_03 = 141,               // parental control
    ID_ERROR_MESSAGE_06 = 144,               // no connection to the service
    ID_ERROR_MESSAGE_07 = 145,               // the service is busy or stopped
    ID_ERROR_MESSAGE_08 = 146,               // the service has ended
    ID_ERROR_MESSAGE_09 = 147,               // the memory of the console is full
    ID_ERROR_MESSAGE_10 = 148,               // the memory of the console is damaged
    ID_ERROR_MESSAGE_11 = 149,               // no connection to the internet
    ID_ERROR_MESSAGE_12 = 150,               // no answer, the player is perhaps not connected
    ID_ERROR_MESSAGE_13 = 151,               // the player has stopped to answer
    ID_ERROR_MESSAGE_14 = 152,               // no answer
    ID_ERROR_MESSAGE_15 = 153,               // disconnected by an error
    ID_ERROR_MESSAGE_16 = 154,               // error of the communication
    ID_ERROR_MESSAGE_18 = 156,               // the service cannot be used after an error
    ID_ERROR_MESSAGE_19 = 157,               // disconnected because nothing was pressed
    ID_ERROR_MESSAGE_20 = 158,               // the other player was disconnected
    ID_ERROR_MESSAGE_21 = 159,               // the own console was disconnected
    ID_ERROR_MESSAGE_10000 = 160,            // the group was left: broken up or already playing
    ID_ERROR_MESSAGE_10001 = 161,            // the group could not be joined
    ID_ERROR_MESSAGE_10002 = 162,            // the group was full
    ID_MENU_INFO_MESSAGE_01 = 163,           // help of the menus, see D2AMpMenu::GetHelpText
    ID_RANK_INFO_MESSAGE_01 = 173,           // help of the three rankings
    ID_CHARA_INFO_MESSAGE_01 = 179,          // the characters
    ID_CHARA_INFO_MESSAGE_23 = 201,          // a random character
    ID_LOBBY_INFO_MESSAGE_01 = 202,          // waits for other players
    ID_LOBBY_INFO_MESSAGE_02 = 203,          // all are ready
    ID_LOBBY_INFO_MESSAGE_03 = 204,          // waits for the host
    ID_LOBBY_INFO_MESSAGE_04 = 205,          // communicating
    ID_LOBBY_INFO_MESSAGE_05 = 206,          // start of the match
    ID_LOBBY_INFO_MESSAGE_06 = 207,          // change to the mode?
    ID_LOBBY_INFO_MESSAGE_07 = 208,          // everyone alone
    ID_LOBBY_INFO_MESSAGE_08 = 209,          // battle of teams
    ID_LOBBY_INFO_MESSAGE_09 = 210,          // a new player is being connected
    ID_RULE_INFO_MESSAGE_01 = 211,           // help of the rules of a battle
    ID_RULE_INFO_MESSAGE_04 = 214,           // help of the rules of a raid
    ID_RULE_INFO_MESSAGE_06 = 216,           // on
    ID_RULE_INFO_MESSAGE_07 = 217,           // off
    ID_RULE_INFO_MESSAGE_08 = 218,           // minutes
    ID_RULE_INFO_MESSAGE_09 = 219,           // number of the computer players
    ID_RULE_INFO_MESSAGE_10 = 220,           // healer
    ID_RULE_INFO_MESSAGE_11 = 221,           // battle of teams
    ID_RULE_INFO_MESSAGE_12 = 222,           // time limit
    ID_LOBBY_REQUEST_RULE_MESSAGE_01 = 223,  // a player wants to fight alone
    ID_LOBBY_REQUEST_RULE_MESSAGE_02 = 224,  // a player wants teams
    ID_LOBBY_REQUEST_RULE_MESSAGE_03 = 225,  // the buttons for these two
    ID_LOBBY_REQUEST_RULE_MESSAGE_07 = 229,  // not used, the last of the group
    ID_CHECK_MESSAGE_01 = 230,               // disconnected
    ID_CHECK_MESSAGE_02 = 231,               // back to the title?
    ID_CHECK_MESSAGE_03 = 232,               // disconnect?
    ID_CHECK_MESSAGE_04 = 233,               // connected
    ID_CHECK_MESSAGE_05 = 234,               // the friend list is full
    ID_CHECK_MESSAGE_06 = 235,               // friend added
    ID_CHECK_MESSAGE_07 = 236,               // wrong friend code
    ID_CHECK_MESSAGE_08 = 237,               // the own friend code
    ID_CHECK_MESSAGE_09 = 238,               // delete the friend?
    ID_CHECK_MESSAGE_10 = 239,               // friend deleted
    ID_CHECK_MESSAGE_11 = 240,               // friend not deleted
    ID_CHECK_MESSAGE_12 = 241,               // leave the group?
    ID_CHECK_MESSAGE_13 = 242,               // all are in the same team
    ID_CHECK_MESSAGE_14 = 243,               // changed to teams, which are chosen
    ID_CHECK_MESSAGE_15 = 244,               // changed to teams, which are given
    ID_CHECK_MESSAGE_16 = 245,               // the friend code is known already
    ID_CHECK_MESSAGE_17 = 246,               // the friend list needs a closed connection
    ID_CHECK_MESSAGE_18 = 247,               // the friend code is made at the first connection
    ID_CHECK_MESSAGE_19 = 248,               // back to the defaults?
    ID_CHECK_MESSAGE_20 = 249,               // changed to a battle of everyone alone
    ID_CONNECT_MESSAGE_01 = 250,             // connects
    ID_CONNECT_MESSAGE_02 = 251,             // searches players
    ID_CONNECT_MESSAGE_03 = 252,             // waits for other players
    ID_CONNECT_MESSAGE_04 = 253,             // saves
    ID_CONNECT_MESSAGE_05 = 254,             // saved
    ID_CONNECT_MESSAGE_07 = 256,             // opens a group
    ID_CONNECT_MESSAGE_08 = 257,             // joins a group
    ID_CONNECT_MESSAGE_09 = 258,             // starts the match
    ID_SET_MESS_CHARA_MESSAGE_01 = 259,      // help of the characters of the messages
    ID_SET_MESS_CATEGORY_MESSAGE_01 = 263,   // help of the groups of messages
    ID_FRIEND_LIST_MESSAGE_01 = 283,         // not connected
    ID_FRIEND_LIST_MESSAGE_02 = 284,         // waits for players
    ID_FRIEND_LIST_MESSAGE_05 = 287,         // stands by
    ID_FRIEND_LIST_MESSAGE_06 = 288,         // has not accepted yet
    ID_FRIEND_LIST_MESSAGE_07 = 289,         // connected
    ID_FRIEND_LIST_MESSAGE_08 = 290,         // for a friend whose name is not received yet
    ID_FRIEND_LIST_MESSAGE_09 = 291,         // takes nobody more
    ID_INFO_BOSS_APPEAR = 292,
    ID_INFO_BOSS_DISAPPEAR = 293,
    ID_INFO_BOSS_TRANSFORM = 294,
    ID_INFO_BOSS_ELEMENT_CHANGE = 295,
    ID_INFO_BOSS_WEAK = 296,
    ID_INFO_BOSS_WARNING = 297,
    ID_INFO_PVP_POINTUP = 298,               // the points count twice
    ID_RESULT_MESSAGE_01 = 299,              // confirm
    ID_RESULT_MESSAGE_02 = 300,              // end
    ID_RESULT_MESSAGE_03 = 301,              // team Mitra
    ID_RESULT_MESSAGE_04 = 302,              // team Atar
    ID_RESULT_MESSAGE_05 = 303,              // promoted
    ID_RESULT_MESSAGE_06 = 304,              // computer player
    ID_RESULT_MESSAGE_08 = 306,              // win
    ID_RESULT_MESSAGE_09 = 307,              // lose
    ID_RESULT_MESSAGE_10 = 308,              // draw
    ID_RESULT_ITEM_NOTHING = 309,
    ID_MESSAGELIST_01 = 310,                 // on a kill
    ID_MESSAGELIST_02 = 311,                 // when down
    ID_MESSAGELIST_03 = 312,                 // automatic message
};

}  // namespace MP

#endif  // MP_TEXTLIST_H
