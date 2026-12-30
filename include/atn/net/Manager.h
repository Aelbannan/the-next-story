#pragma once
#ifndef ATN_NET_MANAGER_H
#define ATN_NET_MANAGER_H

#include <revolution/os/OSMutex.h>
#include <revolution/os/OSThread.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/MemoryManager.h"
#include "atn/SingletonNoStatic.h"
#include "atn/net/FuncMessage.h"
#include "atn/static_vector.h"
#include "dwc/dwc.h"
#include "dwc/dwc_account.h"
#include "tns/net_dwc.hpp"
#include "std/basic_string.h"

namespace atn {
namespace net {
class Manager;
class PacketPack;
}  // namespace net
}  // namespace atn

// The session and its messages, set by the constructor of MP::Manager2. They have the types of the base classes: the
// slots 1 and 3 of MP::ManagerMP come with its vtable (0x804FC26C, 0x804FC294), so no caller names them.
extern atn::net::Manager* gNetManager;
extern atn::net::PacketPack* gPacketPack;

namespace atn {
namespace net {

// Base of what a command of the thread can get.
struct SessionArgument {};

// Thread that runs the blocking calls of the session. sizeof 0x340. The name is descriptive.
class SessionThread {
public:
    // Values of mCommand. Names descriptive, from the functions that Manager::ThreadMain calls.
    enum {
        COMMAND_NONE = 0, COMMAND_START_SDK = 1, COMMAND_START_LOGIN = 2, COMMAND_FINISH_LOGIN = 3,
        COMMAND_CONNECT_ANYBODY = 5, COMMAND_GAME_SERVER = 6, COMMAND_DISCONNECT = 7, COMMAND_PROCESS_MATCH = 8,
        COMMAND_IDLE = 11, COMMAND_END = 12
    };
    enum { STACK_SIZE = 0xFFFF };

    SessionThread() : mIdle(1), mCancel(0) { memset(&mThread, 0, sizeof(mThread)); }
    ~SessionThread() {
        if (mStack != 0) {
            atn::MemoryManager::Instance()->Free(mStack);
            mStack = 0;
        }
    }

    bool Create(OSThreadFunc function, int priority);       // 0x8050CDD4, name descriptive: creates the thread
    int Terminate();                                        // 0x8050CEA0, name descriptive: ends it
    int IsTerminated();                                     // 0x8050CF18, name descriptive
    int StartCommand(int command, SessionArgument* arg);    // 0x8050CF20, name descriptive
    void CancelCommand();                                   // 0x8050CF94, name descriptive: cancels the current one

    int GetIdle() const { return mIdle; }        // 0x804D24AC
    int GetCommand() const { return mCommand; }  // 0x804D621C

    unsigned char* mStack;  // +0x000: owned
    int mUnk004;            // +0x004, never used
    OSThread mThread;       // +0x008
    SessionArgument* mArg;  // +0x320
    int mIdle;              // +0x324: 0 while a command waits or runs
    int mCommand;           // +0x328: COMMAND_, see net::Manager::ThreadMain
    int mResult;            // +0x32C
    int mCancel;            // +0x330
    OSThreadQueue mQueue;   // +0x334
};

// Counts the bytes of the network at +0x200 of the manager, sizeof 0x50. The debug text of MP::Manager2::DrawDebugInfo
// calls it "Profiler"; the names are descriptive.
class Profiler {
public:
    Profiler();  // 0x8050E680

    void SetInterval(int interval);  // 0x8050E6D0, name descriptive: sets the length of a measurement in milliseconds
    void Update();                   // 0x8050E6F8, name descriptive: starts the next measurement when it is time
    // 0x8050E7E0, name descriptive: value for the text "up=%.2f Kb/s". The unit is 0 for the value itself, 1 for ticks,
    // 2 for milliseconds and 3 for seconds.
    float GetRate(float value, int unit) const;

    // Inlined in net::Manager::OnSend and OnRecv, the names are descriptive.
    void AddSent(int size) {
        mSent.mNow += size;
        mSentNum.mNow++;
    }
    void AddReceived(int size) {
        mReceived.mNow += size;
        mReceivedNum.mNow++;
    }

    // One value that is counted. The names are descriptive.
    struct Counter {
        Counter() : mNow(0), mMax(0), mLast(0) {}

        void Update() {
            mLast = mNow;
            if (mLast > mMax) {
                mMax = mLast;
            }
            mNow = 0;
        }

        int mNow;    // +0x00
        int mMax;    // +0x04
        int mLast;   // +0x08
        int mUnk0C;  // +0x0C, never used
    };

    int mInterval;         // +0x00: in ticks
    s64 mTime;             // +0x08: start of the measurement
    Counter mSent;         // +0x10, text "up=%.2f Kb/s (max=%.2f), down=%.2f Kb/s (max=%.2f)"
    Counter mSentNum;      // +0x20
    Counter mReceived;     // +0x30
    Counter mReceivedNum;  // +0x40
};

// One of the ten messages of a page of the message list: category and number in MP::PlayMessageTable, -1 for none.
struct MessageSlot {
    short mCategory;  // +0x00
    short mIndex;     // +0x02
};

// Data of the game in UserData, sizeof 0x1E0. It is copied as one block in MP::Manager2::GetFriendFields.
struct UserSetting {
    enum {
        PAGE_COUNT = 4,
        PAGE_SIZE = 10
    };

    // The messages of a new player: two pages of the last category (0x804C97F0).
    void ResetMessages() {
        int firstPage[PAGE_SIZE] = {0, 14, 15, 12, 17, 24, 29, 27, 16, 23};
        for (int i = 0; i < PAGE_SIZE; i++) {
            mMessages[i].mCategory = 20;
            mMessages[i].mIndex = firstPage[i];
        }
        int secondPage[PAGE_SIZE] = {24, 25, 26, 27, 28, 30, 41, 42, 16, 23};
        for (int i = 0; i < PAGE_SIZE; i++) {
            mMessages[PAGE_SIZE + i].mCategory = 20;
            mMessages[PAGE_SIZE + i].mIndex = secondPage[i];
        }
        for (int i = PAGE_SIZE * 2; i < PAGE_COUNT * PAGE_SIZE; i++) {
            mMessages[i].mCategory = -1;
            mMessages[i].mIndex = 0;
        }
        mVoiceNos[0] = 0;
        mVoiceNos[2] = 1;
        mVoiceNos[1] = 2;
        mVoiceNos[3] = 8;
        mVoiceNos[4] = 9;
    }

    int mId;                                         // +0x00, CRC-32 of "CustomData"
    int mVersion;                                    // +0x04, 5
    int mExp;                                        // +0x08
    unsigned int mHelpFlags;                         // +0x0C, which explanations the player has seen (0x804E55B8)
    int mUnk10[2];                                   // +0x10, never used
    MessageSlot mMessages[PAGE_COUNT * PAGE_SIZE];   // +0x18: four pages of ten messages (0x804C9828)
    signed char mVoiceNos[8];                        // +0xB8: sentences on the cross pad and at events;
                                                     // reset together with them
    unsigned char mUnkC0[0x120];                     // +0xC0, never used
};

// Own user data and friends of the matchmaking service, sizeof 0xA08, constructor 0x8050E8CC. The first SAVE_SIZE
// bytes are written to the file. The names are descriptive.
struct UserData {
    enum { FRIEND_NUM = 32 };
    enum { SAVE_SIZE = 0x9F0 };  // what is written to the file, all before mKey; name descriptive
    // Results of GetFriendState. Names descriptive, after the DWC_STATUS_ values that they stand for.
    enum {
        FRIEND_STATE_OFFLINE = 0,
        FRIEND_STATE_ONLINE = 1,
        FRIEND_STATE_PLAYING = 2,  // plays or searches
        FRIEND_STATE_SERVER = 3    // has a room open
    };

    struct Key {
        u64 mKey;
        int mUnk08[2];  // never used
    };
    UserData();
    int Create();             // 0x8050E998, name descriptive: creates new data, returns 1
    int IsDirty();            // 0x8050EAE8, name descriptive: has the account changed
    int UpdateCheckSum();     // 0x8050EAEC, name descriptive: sets mVersion and the checksum, returns 1
    int IsBroken() const;     // 0x8050EB30, name descriptive: 1 if the checksum is wrong
    int CreateFriendKey();    // 0x8050EB8C, name descriptive: asks for the own friend key, 0 if there is none
    // 0x8050EBCC, name descriptive: adds a friend, the reason of a failure is in mError
    int AddFriend(u64 key, int save);
    // 0x8050EF18, name descriptive: deletes a friend, 0 if it is not possible
    int DeleteFriend(int no, int save);
    void SetName(const wchar_t* name, int save);  // 0x8050EFD0, name descriptive: changes the own name
    void SendName();  // 0x8050F19C, name descriptive: sends the own name to the server
    // 0x8050F2F4, name descriptive: name of the state of a friend
    const wchar_t* GetFriendStatusName(const DWCAccount* account, char* status, int* state) const;
    int FindFreeFriend() const;  // 0x8050F408, name descriptive: first unused number, -1 if all are used
    bool IsFriendListFull() { return FindFreeFriend() == -1; }  // inlined in 0x804B79F4, the name is descriptive
    std::wstring GetFriendKeyText() const;          // 0x8050F468, name descriptive: own friend key as text
    static std::wstring MakeFriendKeyText(u64 key);  // 0x8050F474, name descriptive: friend key as text
    // All friends for the kind 0, only those that have accepted for the kind 1.
    int GetFirstFriend(unsigned int kind);          // 0x8050F5AC, name descriptive: first friend, -1 if there is none
    int GetNextFriend(unsigned int kind);           // 0x8050F668, name descriptive
    const wchar_t* GetFriendName(int no) const;     // 0x8050F728, name descriptive
    void SetFriendName(int no, const wchar_t* name);  // 0x8050F738, name descriptive
    int GetFriendProfileId(int no) const;           // 0x8050F758, name descriptive: profile of a friend on the server
    u64 GetFriendKey(int no) const;                 // 0x8050F768, name descriptive
    // 0x8050F7DC, name descriptive: state of a friend, FRIEND_STATE_ or -1
    int GetFriendState(int no) const;
    // 0x8050F85C, name descriptive: see net::UserData::GetFriendStatusName
    const wchar_t* GetFriendStatus(int no, char* status, int* state) const;
    bool IsFriendAccepted(int no) const;            // 0x8050F86C, name descriptive: whether the friend has accepted
    // 0x8050F8A4, name descriptive: the friend had accepted, but does not have this console now
    int IsRemovedByFriend(int no) const;
    const char* GetKeyName(int no) const;           // 0x8050F8B4, name descriptive: name of a key for the search
    // 0x8050F8C8, name descriptive: more when a match starts (1), less when it has been played to the end (0)
    void UpdatePenalty(unsigned int start);

    // Inlined in the functions above.
    unsigned int CalcCheckSum() const;
    void Save();
    int HasFriend(const DWCAccount* account) const;
    static bool IsAccepted(const DWCAccount* account);
    void ReportFriends() const;
    void ClearFriends();

    UserData* GetSaveData() { return this; }          // 0x804D6024, name descriptive: what the friend list saves
    UserSetting* GetSetting() { return &mSetting; }   // 0x804D604C
    void SetExp(int exp) { mExp = exp; }              // 0x804D6054
    int GetPenalty() const { return mPenalty; }       // inlined in MP::Manager2::StartMatching
    const wchar_t* GetName() const { return mName; }  // 0x804D60E8
    // Inlined in MP::D2AMpMenuFriend::UpdateKey and SetRows; the names are descriptive.
    u64 GetKey() const { return mKey; }
    int GetError() const { return mError; }

    static int sFriendIndex;  // 0x8087F880: next number for net::UserData::GetNextFriend

    DWCUserData mUserData;         // +0x000
    DWCAccount mFriends[FRIEND_NUM];  // +0x040
    wchar_t mName[16];             // +0x1C0
    int mVersion;                  // +0x1E0: 1
    int mUnk1E4;                   // +0x1E4, only set by the constructor
    int mPenalty;                  // +0x1E8: 0 to 128, grows with every match that is not played to the end
    unsigned int mEndCount;        // +0x1EC: matches played to the end
    wchar_t mFriendNames[32][16];  // +0x1F0
    Key mKeys[32];                 // +0x5F0
    UserSetting mSetting;          // +0x7F0
    unsigned int mCheckSum;        // +0x9D0, of the 0x9D0 bytes before (net::UserData::UpdateCheckSum)
    int mUnk9D4[8];                // +0x9D4, never used
    u64 mKey;                      // +0x9F8, the own friend key
    int mExp;                      // +0xA00
    int mError;                    // +0xA04
};

// Owner of the network session and of its thread; MP::ManagerMP derives from it. sizeof 0xC21C (the offset
// of the second base of MP::ManagerMP), constructor 0x80508B78, primary vtable 0x807930F0.
// Member names without a source in their comment are descriptive.
class Manager {
public:
    // Values of mConnectType. Names from the debug text of MP::Manager2 ("ANYBODY", "FRIEND").
    enum { CONNECT_TYPE_ANYBODY = 0, CONNECT_TYPE_FRIEND = 1 };

    // The names come from the strings of 0x8050B96C, only LOAD_DATA and SAVE_DATA are descriptive.
    enum State {
        STATE_INVALID = 0,
        STATE_LOAD_DATA = 1,  // waits for UserData
        STATE_INITIALIZE = 2,
        STATE_ERROR = 3,
        STATE_REGISTER = 4,
        STATE_REGISTER2 = 5,
        STATE_REGISTERING = 6,
        STATE_SAVE_DATA = 7,  // the same after the login, before STATE_REGISTERED
        STATE_REGISTERED = 8,
        STATE_JOIN = 9,
        STATE_JOINING = 10,
        STATE_JOINED = 11,
        STATE_PLAY = 12,
        STATE_PLAYING = 13,
        STATE_UNREGISTER = 14
    };

    // One console of the session, sizeof 0x34. It is also the contents of message 6. The names of the nested types are
    // descriptive.
    struct Player : FuncMessagePayload {
        // inlined at 0x804D0428
        Player() : mId(0xFF), mProfile(0), mLatency(0), mFlags(0), mExp(0) { wcscpy(mName, L"<none>"); }

        unsigned char mId;  // +0x00: 0xFF if there is none
        int mProfile;       // +0x04
        int mLatency;       // +0x08
        union {
            unsigned int mFlags;  // +0x0C
            struct {
                unsigned int mConnected : 1;
                unsigned int mIsHost : 1;
                unsigned int mIsMe : 1;
                unsigned int mIsOpen : 1;
                unsigned int mUnk0C_4 : 1;  // "G" of the debug text, copy of Manager::mUnk01F8_11
                unsigned int mUnk0C_5 : 27;  // never used
            };
        };
        wchar_t mName[16];  // +0x10
        int mExp;           // +0x30
    };

    // Condition for the search of a session, sizeof 0x24. The name is descriptive.
    struct SessionKey {
        // Values of mType. Names descriptive.
        enum {
            TYPE_NONE = 0,    // the end of the list
            TYPE_STRING = 1,
            TYPE_NUMBER = 2
        };
        // Bit of mFlags. The name is descriptive.
        enum {
            FLAG_NO_SEARCH = 1  // not part of the search
        };
        SessionKey() : mType(TYPE_NONE), mFlags(0) {}  // 0x80508CC8, destructor 0x804DBC84
        SessionKey(const char* key, int number, int flags)  // inlined in MP::Manager2::StartMatching
            : mKey(key), mType(TYPE_NUMBER), mNumber(number), mFlags(flags) {}

        std::basic_string<char> mKey;     // +0x00
        unsigned int mType;               // +0x0C: TYPE_
        std::basic_string<char> mString;  // +0x10
        int mNumber;                      // +0x1C
        unsigned int mFlags;              // +0x20: bit 0, not part of the search
    };

    // sizeof 8.
    struct Error {
        Error() : mKind(0) {}
        Error(int kind, int value) : mKind(kind), mValue(value) {}

        int mKind;   // +0x00: 1 to 19
        int mValue;  // +0x04
    };

    struct SendBuffer {
        int mUnk00;                 // +0x00, never used
        unsigned char mData[0x400];  // +0x04
    };

    // Functions of the game that the manager calls, sizeof 0x28.
    struct Callbacks : SessionArgument {
        Callbacks()
            : mWithoutFriends(0), mUnk04(0), mReceive(0), mSetting(0), mEvaluate(0), mAccept(0), mLoadFriends(0),
              mSaveFriends(0), mIsSaveBusy(0), mGetSaveError(0) {}

        typedef int (*ReceiveFunc)(unsigned int id, const unsigned char* data, unsigned int size);
        typedef int (*SettingFunc)(UserSetting* setting, int write);
        typedef int (*EvaluateFunc)(int server, void* param);
        typedef int (*AcceptFunc)(const unsigned char* data, void* param);
        typedef int (*SaveFunc)(UserData* data, int size);
        typedef int (*StateFunc)();

        int mWithoutFriends;    // +0x00, without the service for the friends
        int mUnk04;             // +0x04: 0, copied and never read
        ReceiveFunc mReceive;   // +0x08, 0x804EE044: data has arrived
        SettingFunc mSetting;   // +0x0C, 0x804ED76C: checks or writes the data of the game
        EvaluateFunc mEvaluate;  // +0x10, 0x804EDB10
        AcceptFunc mAccept;     // +0x14, 0x804EDCD0
        SaveFunc mLoadFriends;  // +0x18, 0x804F7ECC
        SaveFunc mSaveFriends;  // +0x1C, 0x804F7EF4
        StateFunc mIsSaveBusy;  // +0x20, 0x804F7F1C
        StateFunc mGetSaveError;  // +0x24, 0x804F7F38: error of the save data, 0 for none
    };

    static Manager* Instance() { return gNetManager; }   // 0x804D1698
    // 0x804AE3BC. Called through Instance(), that is why it is never inlined: where a caller is over the limit of the
    // compiler both calls are left (0x804D27A8, 0x804D4228).
    static PacketPack* GetPacketPack() { return gPacketPack; }

    Manager();
    virtual ~Manager();     // slot 0, 0x80508CF0
    virtual int Shutdown();  // slot 1, 0x80508F0C: disconnects and ends the SDK, returns 1, name descriptive

    // Two slots with the same code, 0 if the index is too large. The names are descriptive. net::Manager::OnPing writes
    // to the result of slot 3, so that is the one that is not const.
    virtual const Player* GetPlayer(unsigned int index) const {  // slot 2, 0x8050D3C8
        if (index >= mPlayers.size()) {
            return 0;
        }
        return &mPlayers[index];
    }
    virtual Player* GetPlayer(unsigned int index) {  // slot 3, 0x804C134C
        if (index >= mPlayers.size()) {
            return 0;
        }
        return &mPlayers[index];
    }

    // Number of this console in the session.
    unsigned char GetMyId() const {
        if (mIsLan == 0) {
            return mOffline ? 0 : tns::dwc::GetMyAID();
        }
        return mOffline ? 0 : LanMatchGetMyPlayer();
    }

    // Number of the console that runs the shared objects.
    unsigned char GetHostId() const {
        if (mIsLan == 0) {
            return mOffline ? 0 : tns::dwc::GetServerAID();
        }
        return 0;
    }

    int StartSDK(const Callbacks* callbacks);     // 0x80508DA0, name descriptive
    int StartNetwork();                           // 0x80508FB0, name descriptive
    int Update();                                 // 0x80509300, name descriptive: update of every frame
    void Lock();                                  // 0x80509A8C, name descriptive
    void Unlock();                                // 0x80509A94, name descriptive
    int Login();                                  // 0x80509A9C, name descriptive: logs in
    int Logout();                                 // 0x80509AFC, name descriptive: logs out
    int RequestJoin(s64 value);  // 0x80509B24, name descriptive: asks to join a session
    int StartGame(s64 value);  // 0x80509B50, name descriptive
    int EndGame();                                  // 0x80509C8C, name descriptive
    int LeaveSession();                             // 0x80509CB0, name descriptive: leaves the session
    int CloseConnection();                          // 0x80509DA4, name descriptive: closes the connection
    void ClearError();                              // 0x80509F0C, name descriptive: forgets the last error
    int StartLogin();  // 0x80509F4C, name descriptive: starts the login of the network
    int SearchSession();        // 0x8050A104, name descriptive
    int OpenSession(int send);  // 0x8050A3D4, name descriptive: opens the session for others
    int CloseSession(int send);  // 0x8050A4E4, name descriptive: closes it
    void ResetSuspendMatch();  // 0x8050A5F0, name descriptive: forgets a request to suspend the matching
    int RequestSuspendMatch(int closed);  // 0x8050A638, name descriptive: DWC_RequestSuspendMatchAsync
    void FinishLogin(int error, int profile);  // 0x8050AB5C, name descriptive: shared end of the login callbacks
    // 0x8050B7F0, name descriptive: sends
    int Send(const unsigned char* data, int size, unsigned char id, int reliable);
    const char* GetStateName(int state) const;  // 0x8050B96C, name descriptive
    int UpdatePlayers();                        // 0x8050BAC8, name descriptive: 0 if a player has changed
    int SendPlayerInfo();                       // 0x8050BDC8, name descriptive: tells the others who this is
    int GetErrorKind() const;  // 0x8050C0B8, name descriptive: kind of the last error
    int PopError(int* value);  // 0x8050C12C, name descriptive: takes the last error, forgets the others

    // Handlers of messages.
    static void OnPlayerInfo(unsigned int index, const Player* player);  // 0x8050A730, name descriptive
    static void OnClose(unsigned int index, const unsigned char* data);  // 0x8050A7F8, name descriptive
    static void OnOpen(unsigned int index, const unsigned char* data);  // 0x8050A8A8, name descriptive
    static void OnPlay(unsigned int index, const unsigned char* data);  // 0x8050A964, name descriptive
    static void OnJoined(unsigned int index, const unsigned char* data);  // 0x8050A984, name descriptive
    static void OnCloseConnection(unsigned int index, const unsigned char* data);  // 0x8050A994, name descriptive
    static void OnSend(int size, u8 id, void* param);  // 0x8050AA70, name descriptive: callback, data are sent
    static void OnLanSend(int size, int id);  // 0x8050AA90, name descriptive: the same in the local network
    static void OnRecv(u8 id, u8* data, int size, void* param);  // 0x8050AA9C, name descriptive
    static void OnLanRecv(int id, u8* data, int size);  // 0x8050AAD4, name descriptive: the same in the local network
    // 0x8050AAE0, name descriptive
    static void OnConnectionClosed(int error, BOOL isLocal, BOOL isServer, u8 id, int index, void* param);
    static void OnLogin(int error, int profile, void* param);  // 0x8050AAE4, name descriptive: callback of the login
    static void OnSetFriend(int index, void* param);  // 0x8050ADA8, name descriptive
    static void OnDeleteFriend(int deletedIndex, int sourceIndex, void* param);  // 0x8050ADF4, name descriptive
    static void OnUpdateServers(int error, BOOL changed, void* param);  // 0x8050AE40, name descriptive
    static void OnRecvTimeout(u8 id, void* param);  // 0x8050B01C, name descriptive
    // 0x8050B1A8, name descriptive
    static void OnFriendStatus(int index, u8 status, const char* statusString, void* param);
    static void OnSuspendMatch(int error, int closed, void* param);  // 0x8050B1AC, name descriptive
    static void OnPing(int latency, u8 id, void* param);  // 0x8050B1E0, name descriptive
    // 0x8050B228, name descriptive
    static void OnConnect(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void* param);
    static void OnLanConnect(int error);  // 0x8050B65C, name descriptive: connection in the local network
    static void OnNewClient(int index, void* param);  // 0x8050B674, name descriptive
    static int OnEvalPlayer(int index, void* param);  // 0x8050B760, name descriptive
    static int OnReservation(u8* data, void* param);  // 0x8050B780, name descriptive
    static int GetIdList(unsigned char** ids);  // 0x8050BA6C, name descriptive
    bool HasServiceError() const;  // 0x8050C16C, name descriptive
    // 0x8050CFCC, name descriptive: main function of the thread, an OSThreadFunc that ignores its argument
    static int ThreadMain();

    // The names are descriptive.
    int GetFrame() const { return mFrame; }
    UserData* GetUserData() { return &mUserData; }

    // Most of these are weak in MP/Manager2.cpp, the others are inlined.
    int IsHost(unsigned char id) const { return id == GetHostId(); }  // 0x804D627C

    // Number of connected consoles, 0x804D6304.
    int GetMemberNum() const {
        if (mIsLan == 0) {
            return mOffline ? 1 : tns::dwc::GetNumConnectionHost();
        }
        return mOffline ? 1 : LanMatchGetPlayerNum();
    }

    int IsConnected() const { return mState >= STATE_REGISTERED; }  // 0x804D5F80
    int GetLastErrorCode() const { return mLastErrorCode; }      // the last error
    int GetErrorNum() const { return mErrors.size(); }           // number of errors
    int GetLastErrorType() const { return mLastErrorType; }      // 0x804D5FE4
    // Bytes in a second for the debug text, inlined in MP::Manager2::DrawDebugInfo.
    float GetUpRate() const { return mProfiler.GetRate(mProfiler.mSent.mLast, 3); }
    float GetUpRateMax() const { return mProfiler.GetRate(mProfiler.mSent.mMax, 3); }
    float GetDownRate() const { return mProfiler.GetRate(mProfiler.mReceived.mLast, 3); }
    float GetDownRateMax() const { return mProfiler.GetRate(mProfiler.mReceived.mMax, 3); }
    int IsDebugConnection() const { return mTimeoutDisabled; }   // inlined in MP::Manager2::Draw
    void ClearErrors() { mErrors.clear(); }                      // 0x804D5FF0
    void SetJoinLocked(int locked) { mJoinLocked = locked; }     // 0x804D6164
    int GetIsProcessing() const { return mIsProcessing; }  // 0x804D6224
    int GetPlayerMax() const { return mPlayerMax; }              // 0x804D6204
    int GetMatchType() const { return mMatchType; }              // inlined in net::Manager::ThreadMain
    // like GetIsProcessing, inlined as a byte in MP::D2AMpMenu::Draw; name descriptive
    unsigned char GetIsProcessingByte() const { return mIsProcessing; }
    // Mode of the session, sent with it. Inlined in MP::D2AMpMenu::UpdateGame; the names are descriptive.
    unsigned char* GetSessionMode() { return mSessionMode; }
    void SetSessionMode(const unsigned char* mode) { memcpy(mSessionMode, mode, 4); }
    int GetProfile() const { return mProfile; }                  // inlined in MP::D2AMpMenu::SetRankingRows
    // 0x804D6360, always false; if it were true, the lobby would not count down. What it tested is unknown.
    bool fn_804D6360() const { return false; }
    bool HasJoined() const { return mJoinStarted == 1 && mJoined == 1; }  // 0x804D616C, name descriptive
    int GetConnectionState() const { return mState; }  // 0x804D5F9C
    int GetConnectType() const { return mConnectType; }  // 0x804D6214
    // Conditions of the search for other players, inlined in MP::Manager2::StartMatching.
    void ClearKeys() {
        for (int i = 0; i < 8; i++) {
            mSearchKeys[i].mType = SessionKey::TYPE_NONE;
        }
    }
    void SetKey(int index, const char* name, int value, int flags) {
        mSearchKeys[index] = SessionKey(name, value, flags);
    }
    void SetConnectType(int value) { mConnectType = value; }
    void SetPlayerMax(int value) { mPlayerMax = value; }
    void SetInternet(int internet) { mIsLan = internet == 0; }
    void SetLanPlayerNum(int value) { mLanPlayerNum = value; }
    const SessionKey& GetKey(int index) const { return mSearchKeys[index]; }  // inlined in MP::EvaluateMatch
    void BeginJoining(int timeout) {  // inlined in MP::AcceptMember
        mJoiningNum++;
        mJoiningTimeout = timeout;
    }
    int* GetProfilerTimer() { return &mProfilerTimer; }
    unsigned int* GetHostUpdateTimer() { return &mHostUpdateTimer; }
    unsigned int* GetHostPingTimer() { return &mHostPingTimer; }
    SessionThread* GetNetThread() { return &mThread; }  // 0x804D16E8
    // Inlined in net::Manager::SearchSession. Its text is at the end of .data, where only the strings of inline
    // functions stand; the name is descriptive.
    void ResetFilter() { strcpy(mFilter, "lw_debug = 1"); }
    const Player& GetPlayerData(int index) const { return mPlayers[index]; }
    bool GetIsLan() const { return mIsLan; }
    int GetIsLanSecond() const { return mIsLan; }  // 0x804D634C, like GetIsLan with an int result; name descriptive
    int GetLanPlayerNum() const { return mLanPlayerNum; }
    bool IsGameServer() const { return mIsGameServer; }
    // inlined in MP::D2AMpMenuFriendRoom::UpdateList, name descriptive: opens a room instead of entering one
    void SetGameServer(bool server) { mIsGameServer = server; }
    // inlined in MP::D2AMpMenuFriendRoom::UpdateList: the friend whose room is entered
    void SetServerIndex(int friendNo) { mServerIndex = friendNo; }

    // Number of a connected console, 0xFF if there is none.
    unsigned char GetMemberId(int index) const {
        if (mOffline) {
            return 0;
        }
        unsigned char* ids;
        if (GetIdList(&ids) > index) {
            return ids[index];
        }
        return 0xFF;
    }

    // Position of a console among the connected ones, -1 if it is not connected.
    int GetMemberIndex(unsigned char id) const {
        if (mOffline) {
            return 0;
        }
        unsigned char* ids;
        int count = GetIdList(&ids);
        for (int i = 0; i < count; i++) {
            if (id == ids[i]) {
                return i;
            }
        }
        return -1;
    }

    bool IsOffline() const { return mOffline; }

protected:
    // Inlined, the names are descriptive.
    void AddError(int kind, int value) {
        if (mErrors.full()) {
            mErrors.erase(mErrors.begin());
        }
        mErrors.push_back(Error(kind, value));
    }
    int IsConnected(unsigned char id) const { return mIsLan == 0 ? tns::dwc::IsValidAID(id) : 1; }
    // Measures the latency, see OnPing.
    void SendPing(unsigned char id) const {
        if (id != GetMyId() && mIsLan == 0) {
            tns::dwc::Ping(id);
        }
    }
    void SetTimeoutDisabled(int disabled) {
        if (mState >= STATE_REGISTERED) {
            mTimeoutDisabled = disabled;
            if (disabled) {
                tns::dwc::SetConnectionKeepAliveTime(0x19999999);
            } else {
                tns::dwc::SetConnectionKeepAliveTime(15000);
            }
        }
    }
    void UpdateMatchingType() { mMatchingType = tns::dwc::GetLastMatchingType(); }
    // Like HasJoined, but inlined with an int result in net::Manager::ThreadMain: the code differs.
    int IsJoined() const { return mJoinStarted == 1 && mJoined == 1; }
    int Open(int send);
    int Close(int send);
    static void SaveFriends();
    void Disconnect();
    void SetReceiveBuffers();

    int mJoiningTimeout;               // +0x0004
    int mJoiningNum;                   // +0x0008
    int mJoinLocked;                   // +0x000C, new players are not taken
    char mFilter[0x80];                // +0x0010: conditions for the search of a session
    bool mIsGameServer;                // +0x0090
    unsigned char mUnk0091[7];         // +0x0091, never used
    Callbacks mCallbacks;              // +0x0098
    unsigned char mIsProcessing;       // +0x00C0: 1 during DWC_ProcessFriendsMatch in the thread
    unsigned char mSessionMode[7];     // +0x00C1
    int mState;                        // +0x00C8: State
    int mFrame;                        // +0x00CC: number of calls of net::Manager::Update
    s64 mUnk00D0;                      // +0x00D0, never read
    SessionKey mSearchKeys[8];         // +0x00D8
    union {
        unsigned int mFlags;  // +0x01F8
        struct {
            unsigned int mFriendsMatchStarted : 1;  // logged in
            unsigned int mLoginDone : 1;
            unsigned int mUnk01F8_2 : 1;  // set after the login, cleared by Disconnect, no effect
            unsigned int mUnk01F8_3 : 1;  // never read
            unsigned int mUpdateServersStarted : 1;
            unsigned int mUpdateServersDone : 1;
            unsigned int mJoinStarted : 1;  // searches a session or has one
            unsigned int mJoined : 1;      // has one
            unsigned int mSuspendMatch : 1;  // it shall be closed for others
            unsigned int mSuspendMatchReady : 1;  // no such request is on the way
            unsigned int mMatchSuspended : 1;  // the server has closed it
            unsigned int mUnk01F8_11 : 1;  // copied to Player::mUnk0C_4; nothing sets it
            unsigned int mOffline : 1;     // all numbers of consoles are 0; the name is descriptive
            unsigned int mTimeoutDisabled : 1;
            unsigned int mLanStarted : 1;
            unsigned int mConnectStarted : 1;  // the search has started
            unsigned int mUnk01F8_16 : 16;  // never used
        };
    };
    int mUnk01FC;                      // +0x01FC, never used
    Profiler mProfiler;                // +0x0200
    int mProfilerTimer;                // +0x0250: 1000 ms, "Profiler timer"
    unsigned int mHostUpdateTimer;     // +0x0254: 30 frames, "Host update timer"
    unsigned int mHostPingTimer;       // +0x0258: 300 frames, "Host ping timer"
    int mConnectType;                  // +0x025C: 0: anybody, else the room of a friend
    int mMatchType;                    // +0x0260: 2
    unsigned int mPlayerMax;           // +0x0264: 8, largest number of players
    int mUnk0268;                      // +0x0268, only cleared
    int mMatchingType;                 // +0x026C
    static_vector<Player, 8> mPlayers;  // +0x0270
    OSMutex mMutex;                     // +0x0414
    int mUnk042C;                       // +0x042C, never used
    UserData mUserData;                 // +0x0430
    int mProfile;                       // +0x0E38: -1
    SendBuffer mSend[12];               // +0x0E3C: data on the way
    int mSendIndex;                     // +0x3E6C: the next one
    unsigned char mUnk3E70[0x10];       // +0x3E70, never used
    unsigned char mReceive[8][0x1000];  // +0x3E80: one for each of the other consoles
    static_vector<Error, 8> mErrors;    // +0xBE80
    int mLastErrorCode;                 // +0xBEC4: the last error of the SDK
    int mLastError;                     // +0xBEC8
    int mLastErrorType;                 // +0xBECC
    SessionThread mThread;              // +0xBED0
    int mAcceptNum;                     // +0xC210: number of calls of mAccept of the callbacks with the result 1
    unsigned char mServerIndex;         // +0xC214
    bool mIsLan;                        // +0xC215: 0 for a session on the internet
    unsigned char mUnkC216[2];          // +0xC216, never used
    int mLanPlayerNum;                  // +0xC218: number of consoles without the internet
};

// Rankings of the server, sizeof 0x754. The name is descriptive.
class Ranking : public SingletonNoStatic<Ranking> {
public:
    // Values of mKind and indexes of mTimes. Names after the DWC_RNK_GET_MODE_ of each request.
    enum { KIND_NEAR = 0, KIND_TOPLIST = 1, KIND_FRIENDS = 2, KIND_SEND = 3 };
    // Values of mState. Names descriptive.
    enum {
        STATE_NONE = 0, STATE_READY = 1, STATE_ERROR = 2, STATE_CHECK_NAME = 3, STATE_SEND = 4, STATE_SENT = 5,
        STATE_RECEIVE = 6, STATE_RECEIVED = 8
    };
    static Ranking* instance_;                           // 0x8087F5A4
    // A copy of DWCRnkData.
    struct Entry {
        // The better one comes first, inlined in std::sort (0x804F62DC).
        bool operator<(const Entry& other) const {
            if (mScore != other.mScore) {
                return mScore > other.mScore;
            }
            if (mLastUpdate != other.mLastUpdate) {
                return mLastUpdate < other.mLastUpdate;
            }
            if (mPlayerId != other.mPlayerId) {
                return mPlayerId < other.mPlayerId;
            }
            if (mName != other.mName) {
                return mName < other.mName;
            }
            return this < &other;
        }

        unsigned int mPlace;  // +0x00
        int mPlayerId;        // +0x04
        int mScore;           // +0x08
        int mRegion;          // +0x0C, never used
        unsigned int mLastUpdate;  // +0x10: the older one comes first
        int mSize;            // +0x14: never used, of the user data
        const wchar_t* mName;  // +0x18, copied to the line of the menu at 0x804B0778
    };
    typedef void (*Callback)(int error, Entry* entries);

    // Inlined in the constructor of MP::Manager2.
    Ranking() : mState(STATE_NONE), mCallback(0) {
        mTimes[KIND_NEAR] = -1;
        mTimes[KIND_TOPLIST] = -1;
        mTimes[KIND_FRIENDS] = -1;
        mTimes[KIND_SEND] = -1;
    }

    ~Ranking() {}

    int GetState() const { return mState; }  // 0x804D5FA4
    void SetState(int state) {               // 0x804D65E0
        if (state == STATE_ERROR) {
            Cancel();
        }
        if (state == STATE_ERROR && mKind != -1) {
            mTimes[mKind] = -1;
        }
        mState = state;
    }

    static_vector<Entry, 65>& GetEntries() { return mEntries; }  // inlined in MP::D2AMpMenu::SetState

    // 0x8050C1DC, name descriptive: starts with the account of the player
    int Start(const UserData* userData);
    // 0x8050C2F8, name descriptive: update, 0 after an error
    int Update();
    int End();                                                              // 0x8050C7F4, name descriptive
    // 0x8050C844, name descriptive: may be asked again
    int CanRequest(unsigned int kind);
    int RequestTop(int category, int num, int since, Callback callback);    // 0x8050C89C, name descriptive
    int RequestNear(int category, int num, int since, Callback callback);   // 0x8050C9D8, name descriptive
    // 0x8050CB28, name descriptive: with the friends
    int RequestFriends(int category, int num, int since, Callback callback);
    // Inlined in 0x8050CCD4, the name is descriptive: keeps the score until the name of the player has been checked for
    // forbidden words.
    int CheckName(int category, int score, const wchar_t* name, int size);
    // 0x8050CCD4, name descriptive: sends a score
    int SendScore(int category, int score, const wchar_t* name, int size);
    int Cancel();                                                      // 0x8050CDAC, name descriptive

    void Abort();
    int ReceiveNothing();  // only of the port

    int mState;                         // +0x000: STATE_
    int mTimes[4];                      // +0x004: frame of the last call of each kind, -1 after an error
    static_vector<Entry, 65> mEntries;  // +0x014
    Callback mCallback;                 // +0x734
    u8 mProfanityResult[4];             // +0x738: is the name a forbidden word; only the first is used
    int mBadWordNum;                    // +0x73C: number of forbidden words
    int mCategory;                      // +0x740
    int mScore;                         // +0x744
    const wchar_t* mName;               // +0x748
    int mNameSize;                      // +0x74C
    int mKind;                          // +0x750: KIND_, -1 for none
};

}  // namespace net
}  // namespace atn

#endif  // ATN_NET_MANAGER_H
