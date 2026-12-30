#include "atn/net/Manager.h"

#include <revolution/os/OSTime.h>
#include <revolution/SC.h>
#include <revolution/SO.h>
#include <stdio.h>

#include "MP/ManagerMP.h"
#include "MP/PacketPackMP.h"
#include "atn/net/DwcAllocator.h"
#include "atn/net/Packet.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_init.h"
#include "dwc/dwc_nastime.h"
#include "dwc/dwc_prof.h"
#include "dwc/dwc_ranking.h"
#include "dwc/dwc_report.h"

namespace atn {
namespace net {

// Arguments of net::Manager::OnLogin, kept for the thread. The names are descriptive.
struct LoginResult : SessionArgument {
    int mError;
    int mProfile;
};

// Contents of message 16. The names are descriptive.
struct ClientTimeout : FuncMessagePayload {
    unsigned char mId;
};

static LoginResult sLoginResult;
static unsigned char sIds[16];

Manager::Manager()
    : mJoiningTimeout(0), mJoiningNum(0), mState(STATE_INVALID), mProfile(-1) {
    CreateDwcHeap();
}

Manager::~Manager() {
    DeleteDwcHeap();
}

int Manager::StartSDK(const Callbacks* callbacks) {
    if (callbacks != 0) {
        mCallbacks.mWithoutFriends = callbacks->mWithoutFriends;
        mCallbacks.mUnk04 = callbacks->mUnk04;
        mCallbacks.mReceive = callbacks->mReceive;
        mCallbacks.mSetting = callbacks->mSetting;
        mCallbacks.mEvaluate = callbacks->mEvaluate;
        mCallbacks.mAccept = callbacks->mAccept;
        mCallbacks.mLoadFriends = callbacks->mLoadFriends;
        mCallbacks.mSaveFriends = callbacks->mSaveFriends;
        mCallbacks.mIsSaveBusy = callbacks->mIsSaveBusy;
        mCallbacks.mGetSaveError = callbacks->mGetSaveError;
    }
    mState = STATE_LOAD_DATA;
    OSInitMutex(&mMutex);
    DWC_Init(DWC_SVR_RELEASE, "laststorywii", 'SLSE', AllocDwc, FreeDwc);
    if (mIsLan == 1 && mLanPlayerNum != 1) {
        LanMatchStart(0);
    }
    DWC_SetReportLevel(0);
    if (mCallbacks.mLoadFriends != 0) {
        mCallbacks.mLoadFriends(&mUserData, UserData::SAVE_SIZE);
    }
    mJoiningNum = 0;
    mJoiningTimeout = 0;
    mFrame = 0;
    mConnectType = CONNECT_TYPE_ANYBODY;
    mIsProcessing = 0;
    mPlayerMax = 8;
    mFlags = 0;
    mSuspendMatchReady = 1;
    mUnk0268 = 0;
    mMatchType = 2;
    mHostUpdateTimer = 30;
    mHostPingTimer = 300;
    mProfilerTimer = 1000;
    mLastError = 0;
    mLastErrorCode = 0;
    mLastErrorType = 0;
    mSendIndex = 0;
    mJoinLocked = 0;
    mPlayers.resize(8);
    return 1;
}

int Manager::Shutdown() {
    gNetManager->mThread.StartCommand(SessionThread::COMMAND_DISCONNECT, 0);
    if (mIsLan == 1 && mLanPlayerNum != 1) {
        LanMatchEnd();
    }
    DWC_Shutdown();
    mState = STATE_INVALID;
    return 1;
}

int Manager::StartNetwork() {
    if (mIsLan == 0 && tns::dwc::start()) {
        return 1;  // the native multiplayer has its own sockets
    }
    SOLibraryConfig config;
    memset(&config, 0, sizeof(config));
    config.alloc = AllocSocket;
    config.free = FreeSocket;
    int error = SOInit(&config);
    if (error != 0) {
        switch (error) {
            case -7:
                AddError(1, -7);
                break;
            case -28:
                AddError(2, 0);
                break;
            case -49:
                AddError(3, 0);
                break;
            default:
                AddError(4, error);
                break;
        }
        return 0;
    }
    if (mIsLan != 1 || mLanPlayerNum != 1) {
        error = SOStartup();
        if (error != 0) {
            AddError(5, error);
            return 0;
        }
    }
    return 1;
}

int Manager::Update() {
    int idle = mThread.mIdle;
    if (idle == 0) {
        return 1;
    }

    switch (mState) {
        case STATE_INVALID:
        case STATE_ERROR:
            return 0;
        case STATE_LOAD_DATA:
            if (idle == 1 && mCallbacks.mIsSaveBusy() == 0) {
                if (mCallbacks.mGetSaveError() != 0 || mCallbacks.mWithoutFriends != 0 ||
                    (mCallbacks.mSetting != 0 && mCallbacks.mSetting(mUserData.GetSetting(), 0) == 0)) {
                    mUserData.Create();
                    if (mCallbacks.mSetting != 0) {
                        mCallbacks.mSetting(mUserData.GetSetting(), 1);
                    }
                }
                mUserData.CreateFriendKey();
                mState = STATE_INITIALIZE;
            }
            return 0;
        case STATE_INITIALIZE:
            return 1;
        case STATE_REGISTER:
            gNetManager->mLanStarted = 0;
            mState = STATE_REGISTER2;
            gNetManager->mThread.StartCommand(SessionThread::COMMAND_START_LOGIN, 0);
            break;
        case STATE_REGISTER2:
            if (gNetManager->mThread.mIdle == 1) {
                if (gNetManager->mThread.mResult != 0) {
                    if (mState == STATE_REGISTER2) {  // always true
                        mState = STATE_REGISTERING;
                    }
                } else {
                    AddError(16, 0);
                    mState = STATE_ERROR;
                }
            }
            break;
        case STATE_SAVE_DATA:
            if (idle == 1 && mCallbacks.mIsSaveBusy() == 0) {
                if (mCallbacks.mGetSaveError() != 0) {
                    AddError(19, 0);
                    mState = STATE_ERROR;
                } else {
                    mState = STATE_REGISTERED;
                }
            }
            break;
        case STATE_UNREGISTER:
            gNetManager->mThread.StartCommand(SessionThread::COMMAND_DISCONNECT, 0);
            mState = STATE_INITIALIZE;
            return 1;
        default:
            break;
    }

    if (mIsLan == 0) {
        if (gNetManager->mThread.mIdle == 1) {
            tns::dwc::ProcessFriendsMatch();
        }
    } else if (mLanPlayerNum > 1 && gNetManager->mLanStarted == 1) {
        LanMatchProcess();
    }

    int code;
    u32 type;
    int error = tns::dwc::GetLastErrorEx(&code, &type);
    if (error != 0) {
        AddError(17, error);
        mState = STATE_ERROR;
    }

    switch (mState) {
        case STATE_JOIN:
            if (mIsLan == 0) {
                // Before the thread starts, which goes on with STATE_JOINED.
                mState = STATE_JOINING;
                if (!SearchSession()) {
                    AddError(18, 0);
                    mState = STATE_ERROR;
                }
            } else {
                OnConnect(0, 0, 0, 0, 0, 0);
                gNetManager->mFriendsMatchStarted = 1;
                gNetManager->mLoginDone = 1;
                gNetManager->mJoinStarted = 1;
                gNetManager->mJoined = 1;
                gNetManager->mUnk01F8_2 = 1;
                gNetManager->mUnk01F8_3 = 1;
            }
            break;
        case STATE_JOINING:
            if (gNetManager->mConnectStarted == 0) {
                AddError(18, 0);
                mState = STATE_ERROR;
            }
            break;
        case STATE_JOINED:
            if (mFrame % mHostUpdateTimer == 0) {
                SendPlayerInfo();
            }
            UpdatePlayers();
            break;
        case STATE_PLAY:
            mState = STATE_PLAYING;
            break;
        case STATE_PLAYING:
            if (mFrame % mHostUpdateTimer == 0) {
                SendPlayerInfo();
            }
            UpdatePlayers();
            break;
    }

    mProfiler.SetInterval(mProfilerTimer);
    mProfiler.Update();
    mProfiler.GetRate(mProfiler.mSent.mLast, 3);
    mProfiler.GetRate(mProfiler.mSent.mMax, 3);
    mProfiler.GetRate(mProfiler.mReceived.mLast, 3);
    mProfiler.GetRate(mProfiler.mReceived.mMax, 3);
    mFrame++;
    if (mJoiningTimeout > 0 && --mJoiningTimeout == 0) {
        mJoiningNum = 0;
    }
    return 1;
}

void Manager::Lock() {
    OSLockMutex(&mMutex);
}

void Manager::Unlock() {
    OSUnlockMutex(&mMutex);
}

int Manager::Login() {
    if (mState != STATE_INITIALIZE) {
        return 0;
    }
    if (SCCheckPCMessageRestriction()) {
        mState = STATE_ERROR;
    } else {
        mState = STATE_REGISTER;
    }
    return 1;
}

int Manager::Logout() {
    if (mState != STATE_INITIALIZE) {
        mState = STATE_UNREGISTER;
    } else {
        return 0;
    }
    return 1;
}

int Manager::RequestJoin(s64 value) {
    if (mState != STATE_REGISTERED) {
        return 0;
    }
    mUnk00D0 = value;
    mState = STATE_JOIN;
    return 1;
}

inline int Manager::Open(int send) {
    if (mJoined == 1) {
        if (send) {
            gPacketPack->AddMessage(-1, MESSAGE_GAME_OPEN, 0, 1);
            gPacketPack->Flush(-1, 1);
        }
        if (mSuspendMatchReady == 0) {
            return 0;
        }
        if (tns::dwc::GetSuspendMatch() == 0 && mSuspendMatch == 0) {
            return 0;
        }
        mSuspendMatch = 0;
        mSuspendMatchReady = 0;
        if (mIsLan == 0) {
            int result = tns::dwc::RequestSuspendMatchAsync(0, OnSuspendMatch, 0);
            gNetManager->mSuspendMatchReady = 1;
            gNetManager->mMatchSuspended = 0;
            if (result == 0) {
                mSuspendMatchReady = 1;
            }
            return result;
        }
        return 1;
    }
    return 0;
}

inline int Manager::Close(int send) {
    if (mMatchSuspended == 1) {
        return 1;
    }
    if (mJoined == 1) {
        if (send) {
            gPacketPack->AddMessage(-1, MESSAGE_GAME_CLOSE, 0, 1);
            gPacketPack->Flush(-1, 1);
        }
        if (mSuspendMatchReady == 0) {
            return 0;
        }
        if (tns::dwc::GetSuspendMatch() == 1 && mSuspendMatch == 1) {
            return 0;
        }
        mSuspendMatch = 1;
        mSuspendMatchReady = 0;
        if (mIsLan == 0) {
            int result = tns::dwc::RequestSuspendMatchAsync(1, OnSuspendMatch, 0);
            if (result == 0) {
                mSuspendMatchReady = 1;
            }
            return result;
        }
        return 1;
    }
    return 0;
}

int Manager::StartGame(s64 value) {
    if (mState != STATE_JOINED) {
        return 0;
    }
    mUnk00D0 = value;
    Close(1);
    if (mJoined == 1) {
        gPacketPack->AddMessage(-1, MESSAGE_GAME_START, 0, 1);
        gPacketPack->Flush(-1, 1);
        mState = STATE_PLAY;
    }
    return 1;
}

int Manager::EndGame() {
    if (mState != STATE_PLAYING) {
        return 0;
    }
    mState = STATE_JOINED;
    return 1;
}

int Manager::LeaveSession() {
    if (mJoinStarted == 1) {
        Open(0);
        if (mIsLan == 0) {
            tns::dwc::CloseAllConnectionsHard();
        }
        mJoinStarted = 0;
        mState = STATE_REGISTERED;
    }
    return 1;
}

int Manager::CloseConnection() {
    if (mFriendsMatchStarted == 1) {
        Open(0);
        mJoinStarted = 0;
        Disconnect();
        mState = STATE_INITIALIZE;
    }
    return 1;
}

void Manager::ClearError() {
    tns::dwc::ClearError();
    mLastError = 0;
    mLastErrorCode = 0;
    mLastErrorType = 0;
}

inline void Manager::Disconnect() {
    if (mJoinStarted == 1) {
        if (mIsLan == 0) {
            tns::dwc::CloseAllConnectionsHard();
        }
        mJoinStarted = 0;
    }
    if (mUnk01F8_2 == 1) {
        mUnk01F8_2 = 0;
    }
    // Before anything below can end it: then the sockets of the console were never started.
    const bool wasNative = tns::dwc::isActive();
    if (mFriendsMatchStarted == 1) {
        tns::dwc::ShutdownFriendsMatch();
        mFriendsMatchStarted = 0;
    }
    ClearError();
    mErrors.clear();
    if (wasNative) {
        tns::dwc::stop();
        return;
    }
    SOCleanup();
    SOFinish();
}

int Manager::StartLogin() {
    if (!StartNetwork()) {
        mState = STATE_ERROR;
        return 0;
    }
    if (mIsLan == 0) {
        tns::dwc::InitFriendsMatch(&mUserData.mUserData, 0x32B9, "2sapf3", 0, 0, mUserData.mFriends, 32);
        wchar_t name[16];
        wcscpy(name, mUserData.GetName());
        if (!tns::dwc::LoginAsync(name, 0, OnLogin, 0)) {
            return 0;
        }
        gNetManager->mFriendsMatchStarted = 1;
        gNetManager->mLoginDone = 0;
    } else {
        if (mLanPlayerNum != 1) {
            LanMatchSetRecvCallback(OnLanRecv);
            LanMatchSetSendCallback(OnLanSend);
        }
        if (mLanPlayerNum == 1) {
            gNetManager->mOffline = 1;
            OnConnect(0, 0, 0, 0, 0, 0);
        } else {
            LanMatchSetPlayerNum(mLanPlayerNum, OnLanConnect);
        }
        gNetManager->mFriendsMatchStarted = 1;
        gNetManager->mLoginDone = 1;
        gNetManager->mJoinStarted = 1;
        gNetManager->mJoined = 1;
        gNetManager->mUnk01F8_2 = 1;
        gNetManager->mUnk01F8_3 = 1;
        gNetManager->mLanStarted = 1;
    }
    return 1;
}

// The two formats end with a second 0 in the pool.
int Manager::SearchSession() {
    memset(mFilter, 0, sizeof(mFilter));
    mMatchingType = 0;
    mAcceptNum = 0;
    tns::dwc::AddMatchKeyInt(0, MP::ManagerMP::GetVersionKey(), &gMatchVersion);
    ResetFilter();
    for (int i = 0; i < 8; i++) {
        SessionKey& condition = mSearchKeys[i];
        char text[0x80];
        text[0] = '\0';
        if (condition.mType == SessionKey::TYPE_STRING) {
            tns::dwc::AddMatchKeyString(0, condition.mKey.c_str(), condition.mString.c_str());
            if ((condition.mFlags & SessionKey::FLAG_NO_SEARCH) != SessionKey::FLAG_NO_SEARCH) {
                sprintf(text, "%s = %s\0", condition.mKey.c_str(), condition.mString.c_str());
            }
        } else if (condition.mType == SessionKey::TYPE_NUMBER) {
            tns::dwc::AddMatchKeyInt(0, condition.mKey.c_str(), &condition.mNumber);
            if ((condition.mFlags & SessionKey::FLAG_NO_SEARCH) != SessionKey::FLAG_NO_SEARCH) {
                sprintf(text, "%s = %d\0", condition.mKey.c_str(), condition.mNumber);
            }
        } else {
            break;
        }
        if ((condition.mFlags & SessionKey::FLAG_NO_SEARCH) != SessionKey::FLAG_NO_SEARCH) {
            strcat(mFilter, " and ");
            strcat(mFilter, text);
        }
    }

    // Before the thread starts: it changes them as well.
    gNetManager->mConnectStarted = 1;
    gNetManager->mJoinStarted = 1;
    gNetManager->mOffline = 0;
    int started = 0;
    if (mConnectType == CONNECT_TYPE_ANYBODY) {
        if (gNetManager->mIsLan == 0) {
            gNetManager->mJoined = 0;
            started = gNetManager->mThread.StartCommand(SessionThread::COMMAND_CONNECT_ANYBODY, 0);
        }
    } else {
        gNetManager->mJoined = 0;
        started = gNetManager->mThread.StartCommand(SessionThread::COMMAND_GAME_SERVER, 0);
    }
    return started != 0;
}

int Manager::OpenSession(int send) {
    return Open(send);
}

int Manager::CloseSession(int send) {
    return Close(send);
}

void Manager::ResetSuspendMatch() {
    if (tns::dwc::GetSuspendMatch() == 0) {
        mSuspendMatch = 0;
        mMatchSuspended = 0;
        mSuspendMatchReady = 1;
    }
}

int Manager::RequestSuspendMatch(int closed) {
    if (mSuspendMatchReady == 0) {
        return 0;
    }
    if (closed == tns::dwc::GetSuspendMatch() && mSuspendMatch == (closed != 0)) {
        return 0;
    }
    mSuspendMatch = closed != 0;
    mSuspendMatchReady = 0;
    if (mIsLan == 0) {
        int result = tns::dwc::RequestSuspendMatchAsync(closed, OnSuspendMatch, 0);
        if (closed == 0) {
            gNetManager->mSuspendMatchReady = 1;
            gNetManager->mMatchSuspended = 0;
        }
        if (result == 0) {
            mSuspendMatchReady = 1;
        }
        return result;
    }
    return 1;
}

void Manager::OnPlayerInfo(unsigned int index, const Player* player) {
    if (index >= gNetManager->mPlayers.size()) {
        return;
    }
    if (player->mId != index) {
        return;
    }
    if (gNetManager->mPlayers[index].mConnected == 0 && player->mConnected != 0 && gNetManager->mJoinLocked == 1) {
        return;
    }
    int old = gNetManager->mPlayers[index].mLatency;
    gNetManager->mPlayers[index] = *player;
    gNetManager->mPlayers[index].mName[15] = 0;
    gNetManager->mPlayers[index].mLatency = old;
}

void Manager::OnClose(unsigned int index, const unsigned char* data) {
    gNetManager->Close(0);
}

void Manager::OnOpen(unsigned int index, const unsigned char* data) {
    gNetManager->Open(0);
}

void Manager::OnPlay(unsigned int index, const unsigned char* data) {
    if (gNetManager->mJoined == 1) {
        gNetManager->mState = STATE_PLAY;
    }
}

void Manager::OnJoined(unsigned int index, const unsigned char* data) {
    gNetManager->mState = STATE_JOINED;
}

void Manager::OnCloseConnection(unsigned int index, const unsigned char* data) {
    unsigned char id = *data;
    if (index < gNetManager->mPlayers.size() && gNetManager->GetMyId() == gNetManager->GetHostId()) {
        tns::dwc::CloseConnectionHard(id);
    }
}

void Manager::OnSend(int size, u8 id, void* param) {
    gNetManager->mProfiler.AddSent(size);
}

void Manager::OnLanSend(int size, int id) {
    MP::ManagerMP::Instance()->OnSend(size, id, 0);
}

void Manager::OnRecv(u8 id, u8* data, int size, void* param) {
    gNetManager->mProfiler.AddReceived(size);
    if (gNetManager->mCallbacks.mReceive != 0) {
        gNetManager->mCallbacks.mReceive(id, data, size);
    }
}

void Manager::OnLanRecv(int id, u8* data, int size) {
    MP::ManagerMP::Instance()->OnRecv(id, data, size, 0);
}

void Manager::OnConnectionClosed(int error, BOOL isLocal, BOOL isServer, u8 id, int index, void* param) {}

void Manager::OnLogin(int error, int profile, void* param) {
    sLoginResult.mError = error;
    sLoginResult.mProfile = profile;
    gNetManager->mThread.StartCommand(SessionThread::COMMAND_FINISH_LOGIN, &sLoginResult);
}

void Manager::FinishLogin(int error, int profile) {
    if (gNetManager->mState != STATE_REGISTERING) {
        return;
    }
    if (error == 0) {
        if (!tns::dwc::isNameAccepted()) {
            gNetManager->AddError(7, 0);
            gNetManager->mState = STATE_ERROR;
            return;
        }
        gNetManager->mLoginDone = 1;
        tns::dwc::SetBuddyFriendCallback(OnSetFriend, 0);
        if (gNetManager->mState == STATE_REGISTERING) {
            gNetManager->mUnk01F8_3 = 1;
            if (!tns::dwc::UpdateServersAsync(0, OnUpdateServers, 0, OnFriendStatus, 0, OnDeleteFriend, 0)) {
                gNetManager->AddError(10, 0);
                gNetManager->mState = STATE_ERROR;
            } else {
                gNetManager->mUserData.SendName();
                gNetManager->mUpdateServersStarted = 1;
                gNetManager->mUpdateServersDone = 0;
            }
        }
        gNetManager->mProfile = profile;
        gNetManager->mUnk01F8_2 = 1;
        gNetManager->mUnk01F8_3 = 0;
    } else {
        gNetManager->mState = STATE_ERROR;
    }
}

inline void Manager::SaveFriends() {
    if (gNetManager->mCallbacks.mSaveFriends != 0) {
        gNetManager->mUserData.UpdateCheckSum();
        gNetManager->mCallbacks.mSaveFriends(&gNetManager->mUserData, UserData::SAVE_SIZE);
    }
}

void Manager::OnSetFriend(int index, void* param) {
    SaveFriends();
}

void Manager::OnDeleteFriend(int deletedIndex, int sourceIndex, void* param) {
    SaveFriends();
}

void Manager::OnUpdateServers(int error, BOOL changed, void* param) {
    if (error == 0) {
        if (changed != 0) {
            SaveFriends();
        }
        if (gNetManager->mState == STATE_REGISTERING) {
            gNetManager->mUpdateServersDone = 1;
            gNetManager->mUserData.CreateFriendKey();
            if (gNetManager->mUserData.IsDirty()) {
                if (DWC_CheckDirtyFlag(&gNetManager->mUserData.mUserData)) {
                    DWC_ClearDirtyFlag(&gNetManager->mUserData.mUserData);
                }
                SaveFriends();
                gNetManager->mState = STATE_SAVE_DATA;
            } else {
                gNetManager->mState = STATE_REGISTERED;
            }
            gNetManager->SetTimeoutDisabled(gNetManager->mTimeoutDisabled);
        }
    } else {
        gNetManager->AddError(12, 0);
        gNetManager->mState = STATE_ERROR;
    }
}

void Manager::OnRecvTimeout(u8 id, void* param) {
    if (gNetManager->GetMyId() != gNetManager->GetHostId() && id != gNetManager->GetHostId()) {
        Packet<ClientTimeout> packet;
        packet.mId = MESSAGE_CLIENT_TIMEOUT;
        packet.GetData()->mId = id;
        gPacketPack->AddMessage(-1, MESSAGE_CLIENT_TIMEOUT, packet.GetData(), 1);
        gPacketPack->Flush(-1, 1);
    }
}

// Removes the status text that the friends see.
// Removed by the linker. Reconstructed from the empty text 0x8075B0C4, which the string pool has between the texts of
// 0x8050A104 and 0x8050B96C; the name and body are not proven.
BOOL ClearOwnStatus() {
    return tns::dwc::SetOwnStatusString("");
}

void Manager::OnFriendStatus(int index, u8 status, const char* statusString, void* param) {}

void Manager::OnSuspendMatch(int error, int closed, void* param) {
    if (error == 0) {
        gNetManager->mSuspendMatchReady = 1;
        gNetManager->mMatchSuspended = closed != 0;
    }
}

void Manager::OnPing(int latency, u8 id, void* param) {
    Player* player = gNetManager->GetPlayer(id);
    if (player != 0) {
        player->mLatency = latency;
    }
}

void Manager::OnConnect(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void* param) {
    if (error == 0) {
        if (cancel == 0) {
            gNetManager->mPlayers.resize(gNetManager->mPlayerMax);
            for (unsigned int i = 0; i < gNetManager->mPlayers.size(); i++) {
                Player& player = gNetManager->mPlayers[i];
                memset(player.mName, 0, sizeof(player.mName));
                player.mExp = 0;
            }
            if (gNetManager->GetMyId() >= gNetManager->mPlayers.size()) {
                gNetManager->AddError(13, 0);
                gNetManager->mState = STATE_ERROR;
                return;
            }
            gNetManager->SendPlayerInfo();
            gNetManager->SetReceiveBuffers();
            if (gNetManager->mIsLan == 0) {
                tns::dwc::SetUserSendCallback(OnSend, 0);
                tns::dwc::SetUserRecvCallback(OnRecv, 0);
                tns::dwc::SetUserRecvTimeoutCallback(OnRecvTimeout, 0);
                tns::dwc::SetConnectionClosedCallback(OnConnectionClosed, 0);
                tns::dwc::SetUserPingCallback(OnPing, 0);
            }
            gNetManager->UpdateMatchingType();
            gNetManager->mJoined = 1;
            gNetManager->mState = STATE_JOINED;
        } else if (self != 0 || isServer != 0) {
            gNetManager->AddError(14, 0);
            gNetManager->mState = STATE_ERROR;
        }
    } else {
        gNetManager->AddError(15, 0);
        gNetManager->mState = STATE_ERROR;
    }
    if (gNetManager->mJoiningNum > 0 && --gNetManager->mJoiningNum == 0) {
        gNetManager->mJoiningTimeout = 0;
    }
}

void Manager::OnLanConnect(int error) {
    OnConnect(error, 0, 0, 0, 0, 0);
}

inline void Manager::SetReceiveBuffers() {
    if (mIsLan == 0) {
        unsigned char* ids;
        int num = tns::dwc::GetAIDList(&ids);
        for (int i = 0, skipped = 0; i < num; i++) {
            if (ids[i] == GetMyId()) {
                skipped++;
            } else {
                tns::dwc::SetRecvBuffer(ids[i], mReceive[i - skipped], sizeof(mReceive[0]));
                tns::dwc::SetSendSplitMax(ids[i], 15000);
            }
        }
    }
}

void Manager::OnNewClient(int index, void* param) {
    gNetManager->SetReceiveBuffers();
}

int Manager::OnEvalPlayer(int index, void* param) {
    if (gNetManager->mCallbacks.mEvaluate != 0) {
        return gNetManager->mCallbacks.mEvaluate(index, param);
    }
    return 1;
}

int Manager::OnReservation(u8* data, void* param) {
    if (gNetManager->mSuspendMatch != 0) {
        return 0;
    }
    int result = 1;
    if (gNetManager->mCallbacks.mAccept != 0) {
        result = gNetManager->mCallbacks.mAccept(data, param);
    }
    if (result == 1) {
        gNetManager->mAcceptNum++;
    }
    return result;
}

int Manager::Send(const unsigned char* data, int size, unsigned char id, int reliable) {
    if (mOffline) {
        return -4;
    }
    if (size <= 0 || size > (int)sizeof(mSend[0].mData)) {
        return -3;
    }
    if (mIsLan == 0 && !tns::dwc::IsValidAID(id)) {
        return -1;
    }
    int result;
    if (reliable == 0) {
        if (mIsLan == 0) {
            result = tns::dwc::SendUnreliable(id, data, size);
        } else {
            result = LanMatchSend(id, data, size, 0);
        }
    } else {
        if (mIsLan == 0 && !tns::dwc::IsSendableReliable(id)) {
            return -2;
        }
        memcpy(mSend[mSendIndex].mData, data, size);
        if (mIsLan == 0) {
            result = tns::dwc::SendReliable(id, mSend[mSendIndex].mData, size);
        } else {
            result = LanMatchSend(id, mSend[mSendIndex].mData, size, 1);
        }
        if (++mSendIndex >= 12) {
            mSendIndex = 0;
        }
    }
    return result != 0 ? 0 : -3;
}

const char* Manager::GetStateName(int state) const {
    switch (state) {
        case STATE_INVALID:
            return "INVALID";
        case STATE_INITIALIZE:
            return "INITIALIZE";
        case STATE_ERROR:
            return "ERROR";
        case STATE_REGISTER:
            return "REGISTER";
        case STATE_REGISTER2:
            return "REGISTER2";
        case STATE_REGISTERING:
            return "REGISTERING";
        case STATE_REGISTERED:
            return "REGISTERED";
        case STATE_JOIN:
            return "JOIN";
        case STATE_JOINING:
            return "JOINING";
        case STATE_JOINED:
            return "JOINED";
        case STATE_PLAY:
            return "PLAY";
        case STATE_PLAYING:
            return "PLAYING";
        case STATE_UNREGISTER:
            return "UNREGISTER";
        default:
            return "UNKNOW";
    }
}

int Manager::GetIdList(unsigned char** ids) {
    if (gNetManager->mIsLan == 0) {
        return tns::dwc::GetAIDList(ids);
    }
    *ids = sIds;
    for (int i = 0; i < gNetManager->mLanPlayerNum; i++) {
        sIds[i] = i;
    }
    return gNetManager->mLanPlayerNum;
}

int Manager::UpdatePlayers() {
    int result = 1;
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        Player& player = mPlayers[i];
        if (player.mId != i) {
            player.mId = i;
            result = 0;
        }
        if ((unsigned char)i != GetMyId()) {
            int connected = IsConnected(i);
            if ((player.mConnected == 1 && connected == 0) || (player.mConnected == 0 && connected != 0)) {
                player.mConnected = connected != 0;
                result = 0;
            }
            int isHost = (unsigned char)i == GetHostId();
            if ((player.mIsHost == 1 && isHost == 0) || (player.mIsHost == 0 && isHost != 0)) {
                player.mIsHost = isHost != 0;
                result = 0;
            }
            int isMe = (unsigned char)i == GetMyId();
            if ((player.mIsMe == 1 && isMe == 0) || (player.mIsMe == 0 && isMe != 0)) {
                player.mIsMe = isMe != 0;
                result = 0;
            }
        }
    }
    if (mFrame % mHostPingTimer == 0) {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            if (mPlayers[i].mConnected) {
                SendPing(i);
            }
        }
    }
    return result;
}

int Manager::SendPlayerInfo() {
    Player* player = GetPlayer(GetMyId());
    if (player == 0) {
        return 0;
    }
    player->mId = GetMyId();
    player->mProfile = mProfile;
    player->mConnected = 1;
    player->mIsHost = GetMyId() == GetHostId();
    player->mIsMe = 1;
    player->mIsOpen = mMatchSuspended == 0;
    player->mUnk0C_4 = mUnk01F8_11;
    wcscpy(player->mName, mUserData.GetName());
    player->mExp = mUserData.mExp;

    Packet<Player> packet;
    packet.mId = MESSAGE_CLIENT_UPDATE;
    packet.mData = *player;
    packet.GetData()->mIsMe = 0;
    gPacketPack->AddMessage(-1, MESSAGE_CLIENT_UPDATE, packet.GetData(), 0);
    return 1;
}

int Manager::GetErrorKind() const {
    switch (mLastErrorType) {
        case 0:
            return 0;
        case 1:
            return 1;
        case 2:
            return 1;
        case 3:
        case 4:
        case 5:
            return 2;
        case 6:
            return 3;
        case 7:
        case 8:
            return 4;
        default:
            return 0;
    }
}

int Manager::PopError(int* value) {
    if (mErrors.empty()) {
        return 0;
    }
    Error error = mErrors.back();
    mErrors.clear();
    *value = error.mValue;
    return error.mKind;
}

bool Manager::HasServiceError() const {
    int code;
    u32 type;
    int error = tns::dwc::GetLastErrorEx(&code, &type);
    gNetManager->mLastErrorCode = code - code * 2;
    gNetManager->mLastError = error;
    gNetManager->mLastErrorType = type;
    return type > 1;
}

// Results of the ranking functions of the SDK: false for an error that is known. The name is descriptive.
static bool CheckRankingResult(unsigned int result) {
    switch (result) {
        case DWC_RNK_IN_ERROR:
            return false;
        case DWC_RNK_ERROR_INIT_ALREADYINITIALIZED:
            return false;
        case DWC_RNK_ERROR_INIT_INVALID_INITDATASIZE:
            return false;
        case DWC_RNK_ERROR_INIT_INVALID_INITDATA:
            return false;
        case DWC_RNK_ERROR_INIT_INVALID_USERDATA:
            return false;
        case DWC_RNK_ERROR_PUT_NOTREADY:
        case DWC_RNK_ERROR_GET_NOTREADY:
            return false;
        case DWC_RNK_ERROR_INVALID_MODE:
            return false;
        case DWC_RNK_ERROR_INVALID_PARAMETER:
            return false;
        case DWC_RNK_ERROR_PUT_INVALID_KEY:
            return false;
        case DWC_RNK_ERROR_NOTCOMPLETED:
            return false;
        case DWC_RNK_ERROR_PUT_NOMEMORY:
        case DWC_RNK_ERROR_GET_NOMEMORY:
            return false;
        case DWC_RNK_ERROR_EMPTY_RESPONSE:
            return false;
        case DWC_RNK_PROCESS_TIMEOUT:
            return false;
        default:
            return true;
    }
}

inline void Ranking::Abort() {
    if (!tns::dwc::isActive()) {
        DWC_RnkCancelProcess();
        DWC_RnkShutdown();
    }
    if (mKind != -1) {
        mTimes[mKind] = -1;
    }
    mState = STATE_ERROR;
}

// Ends a request with an empty list, for the native multiplayer.
inline int Ranking::ReceiveNothing() {
    mEntries.clear();
    mTimes[mKind] = gNetManager->GetFrame();
    mState = STATE_RECEIVED;
    return 1;
}

int Ranking::Start(const UserData* userData) {
    mState = STATE_READY;
    // The native multiplayer has no server for rankings: the lists are empty and nothing is sent.
    if (!tns::dwc::isActive() &&
        !CheckRankingResult(DWC_RnkInitialize("ObYnBUEJZyZjEVrjqxjJ00005695000079650000004030025acblaststorywii",
                                              &userData->mUserData))) {
        Abort();
        return 0;
    }
    mEntries.clear();
    mKind = -1;
    return 1;
}

int Ranking::Update() {
    switch (mState) {
        case STATE_NONE:
            return 0;
        case STATE_ERROR:
            return 0;
        case STATE_READY:
            return 1;
        case STATE_CHECK_NAME: {
            switch (DWC_CheckProfanityProcess()) {
                case DWC_PROF_STATE_SUCCESS:
                    if (mBadWordNum != 0) {
                        Abort();
                        return 0;
                    }
                    if (!CheckRankingResult(DWC_RnkPutScoreAsync(mCategory, DWC_RNK_REGION_US, mScore, mName,
                                                                 mNameSize))) {
                        Abort();
                        return 0;
                    }
                    mState = STATE_SEND;
                    break;
                case DWC_PROF_STATE_IDLE:
                case DWC_PROF_STATE_ERROR:
                    Abort();
                    return 0;
            }
            return 1;
        }
        case STATE_SEND:
            if (DWC_RnkProcess()) {
                if (DWC_RnkGetState() == DWC_RNK_STATE_ERROR) {
                    Abort();
                    return 0;
                }
                mState = STATE_SENT;
            }
            return 1;
        case STATE_RECEIVE:
            if (DWC_RnkProcess()) {
                if (DWC_RnkGetState() == DWC_RNK_STATE_ERROR) {
                    Abort();
                    return 0;
                }
                u32 num;
                if (!CheckRankingResult(DWC_RnkResGetRowCount(&num))) {
                    Abort();
                    return 0;
                }
                for (unsigned int i = 0; i < num; i++) {
                    Entry entry;
                    if (!CheckRankingResult(DWC_RnkResGetRow((DWCRnkData*)&entry, i))) {
                        Abort();
                        return 0;
                    }
                    mEntries.push_back(entry);
                }
                if (mCallback != 0 && !mEntries.empty()) {
                    mCallback(0, mEntries.begin());
                }
                mState = STATE_RECEIVED;
            }
            return 1;
        case STATE_SENT:
        case STATE_RECEIVED:
            return 1;
        default:
            break;
    }
    return 1;
}

int Ranking::End() {
    if (mState == STATE_NONE) {
        return 0;
    }
    if (!tns::dwc::isActive()) {
        DWC_RnkShutdown();
    }
    mEntries.clear();
    mState = STATE_NONE;
    return 1;
}

int Ranking::CanRequest(unsigned int kind) {
    if (gNetManager == 0 || kind > 3) {
        return 0;
    }
    if (mTimes[kind] == -1) {
        return 1;
    }
    return gNetManager->GetFrame() - mTimes[kind] >= 4500;
}

int Ranking::RequestTop(int category, int num, int since, Callback callback) {
    mKind = KIND_TOPLIST;
    mCallback = callback;
    if (tns::dwc::isActive()) {
        return ReceiveNothing();
    }
    DWCRnkGetParam request;
    request.size = sizeof(request.toplist);
    request.toplist.sort = DWC_RNK_ORDER_DES;
    request.toplist.limit = num;
    request.toplist.since = since;
    bool result = CheckRankingResult(DWC_RnkGetScoreAsync(DWC_RNK_GET_MODE_TOPLIST, category, DWC_RNK_REGION_US,
                                                          &request));
    if (result) {
        mState = STATE_RECEIVE;
        mTimes[KIND_TOPLIST] = gNetManager->GetFrame();
    } else {
        Abort();
    }
    return result;
}

int Ranking::RequestNear(int category, int num, int since, Callback callback) {
    mKind = KIND_NEAR;
    mCallback = callback;
    if (tns::dwc::isActive()) {
        return ReceiveNothing();
    }
    DWCRnkGetParam request;
    request.size = sizeof(request.near);
    request.near.sort = DWC_RNK_ORDER_DES;
    request.near.limit = num > 2 ? num : 2;
    request.near.since = since;
    bool result = CheckRankingResult(DWC_RnkGetScoreAsync(DWC_RNK_GET_MODE_NEAR, category, DWC_RNK_REGION_US,
                                                          &request));
    if (result) {
        mState = STATE_RECEIVE;
        mTimes[KIND_NEAR] = gNetManager->GetFrame();
    } else {
        Abort();
    }
    return result;
}

int Ranking::RequestFriends(int category, int num, int since, Callback callback) {
    mKind = KIND_FRIENDS;
    mCallback = callback;
    if (tns::dwc::isActive()) {
        return ReceiveNothing();
    }
    DWCRnkGetParam request;
    memset(&request, 0, sizeof(request));
    request.size = sizeof(request.friends);
    request.friends.sort = DWC_RNK_ORDER_DES;
    request.friends.limit = num > 2 ? num : 2;
    request.friends.since = since;
    int i = gNetManager->GetUserData()->GetFirstFriend(1);
    for (int friendNum = 0; i != -1; friendNum++) {
        request.friends.friends[friendNum] = gNetManager->GetUserData()->GetFriendProfileId(i);
        i = gNetManager->GetUserData()->GetNextFriend(1);
    }
    bool result = CheckRankingResult(DWC_RnkGetScoreAsync(DWC_RNK_GET_MODE_FRIENDS, category, DWC_RNK_REGION_US,
                                                          &request));
    if (result) {
        mState = STATE_RECEIVE;
        mTimes[KIND_FRIENDS] = gNetManager->GetFrame();
    } else {
        Abort();
    }
    return result;
}

inline int Ranking::CheckName(int category, int score, const wchar_t* name, int size) {
    mBadWordNum = 0;
    memset(mProfanityResult, 0, sizeof(mProfanityResult));
    mCategory = category;
    mScore = score;
    mName = name;
    mNameSize = size;
    return DWC_CheckProfanityAsync(&name, 1, 0, 0, mProfanityResult, &mBadWordNum);
}

int Ranking::SendScore(int category, int score, const wchar_t* name, int size) {
    mKind = KIND_SEND;
    if (tns::dwc::isActive()) {
        mState = STATE_SENT;
        return 1;
    }
    int result = CheckName(category, score, name, size);
    if (result) {
        mState = STATE_CHECK_NAME;
        mTimes[KIND_SEND] = gNetManager->GetFrame();
    } else {
        Abort();
    }
    return result;
}

int Ranking::Cancel() {
    if (!tns::dwc::isActive()) {
        DWC_RnkCancelProcess();
        DWC_RnkShutdown();
    }
    return 1;
}

bool SessionThread::Create(OSThreadFunc function, int priority) {
    mStack = atn::MemoryManager::Instance()->Alloc(STACK_SIZE, 4, MEMORY_TAG_5, "", "", 0);
    if (mStack == 0) {
        return false;
    }
    mCommand = COMMAND_NONE;
    OSInitThreadQueue(&mQueue);
    return OSCreateThread(&mThread, function, 0, mStack + STACK_SIZE, STACK_SIZE, priority, OS_THREAD_DETACHED) != 0;
}

int SessionThread::Terminate() {
    if (!OSIsThreadTerminated(&mThread)) {
        StartCommand(COMMAND_END, 0);
    }
    return 1;
}

int SessionThread::IsTerminated() {
    return OSIsThreadTerminated(&mThread);
}

int SessionThread::StartCommand(int command, SessionArgument* arg) {
    if (OSIsThreadSuspended(&mThread) == 1) {
        OSResumeThread(&mThread);
    }
    // The thread must not fall asleep between the command and the wakeup, nor say that it is idle after it.
    BOOL enabled = OSDisableInterrupts();
    mArg = arg;
    mCommand = command;
    mIdle = 0;
    OSWakeupThread(&mQueue);
    OSRestoreInterrupts(enabled);
    return 1;
}

void SessionThread::CancelCommand() {
    mCancel = 0;
    if (mCommand == COMMAND_PROCESS_MATCH) {
        mCommand = COMMAND_IDLE;
    } else if (mCommand == COMMAND_CONNECT_ANYBODY || mCommand == COMMAND_GAME_SERVER) {
        mCancel = 1;
    }
}

int Manager::ThreadMain() {
    for (;;) {
        bool next = false;
        switch (gNetManager->GetNetThread()->GetCommand()) {
            case SessionThread::COMMAND_START_SDK:
                gNetManager->mThread.mResult =
                    gNetManager->StartSDK(static_cast<Callbacks*>(gNetManager->GetNetThread()->mArg));
                gNetManager->GetNetThread()->mCommand = SessionThread::COMMAND_IDLE;
                next = true;
                break;
            case SessionThread::COMMAND_START_LOGIN:
                gNetManager->mThread.mResult = gNetManager->StartLogin();
                gNetManager->GetNetThread()->mCommand = SessionThread::COMMAND_IDLE;
                next = true;
                break;
            case SessionThread::COMMAND_FINISH_LOGIN: {
                LoginResult* result = static_cast<LoginResult*>(gNetManager->GetNetThread()->mArg);
                gNetManager->FinishLogin(result->mError, result->mProfile);
                gNetManager->GetNetThread()->mCommand = SessionThread::COMMAND_IDLE;
                break;
            }
            case SessionThread::COMMAND_DISCONNECT:
                gNetManager->Disconnect();
                gNetManager->GetNetThread()->mCommand = SessionThread::COMMAND_IDLE;
                next = true;
                break;
            case SessionThread::COMMAND_CONNECT_ANYBODY: {
                int result = tns::dwc::ConnectToAnybodyAsync(gNetManager->GetMatchType(), 6, gNetManager->mFilter,
                                                             OnConnect, 0, OnNewClient, 0, OnEvalPlayer, 0,
                                                             OnReservation, 0, 0);
                gNetManager->mJoinStarted = 1;
                gNetManager->mJoined = 0;
                gNetManager->mOffline = 0;
                gNetManager->mConnectStarted = result;
                gNetManager->GetNetThread()->mCommand = SessionThread::COMMAND_PROCESS_MATCH;
                next = true;
                break;
            }
            case SessionThread::COMMAND_GAME_SERVER: {
                int result;
                if (gNetManager->mIsGameServer == 1) {
                    result = tns::dwc::SetupGameServer(gNetManager->mMatchType, 6, OnConnect, 0, OnNewClient, 0,
                                                 OnReservation, 0, 0);
                } else {
                    result = tns::dwc::ConnectToGameServerAsync(gNetManager->mMatchType, gNetManager->mServerIndex,
                                                                OnConnect, 0, OnNewClient, 0, 0,
                                                                gNetManager->mSessionMode, 0);
                }
                gNetManager->mJoinStarted = 1;
                gNetManager->mJoined = 0;
                gNetManager->mOffline = 0;
                gNetManager->mConnectStarted = result;
                gNetManager->GetNetThread()->mCommand = SessionThread::COMMAND_PROCESS_MATCH;
                next = true;
                break;
            }
            case SessionThread::COMMAND_PROCESS_MATCH:
                if (gNetManager->GetNetThread()->mCancel == 1) {
                    gNetManager->GetNetThread()->mCancel = 0;
                    gNetManager->GetNetThread()->mCommand = SessionThread::COMMAND_IDLE;
                } else if (gNetManager->IsJoined() == 1) {
                    gNetManager->GetNetThread()->mCommand = SessionThread::COMMAND_IDLE;
                } else {
                    gNetManager->mIsProcessing = 1;
                    tns::dwc::ProcessFriendsMatch();
                    gNetManager->mIsProcessing = 0;
                    OSSleepTicks(OS_USEC_TO_TICKS((s64)16666));
                }
                next = true;
                break;
            case SessionThread::COMMAND_END:
                goto end;
            default: {
                SessionThread* thread = gNetManager->GetNetThread();
                BOOL enabled = OSDisableInterrupts();
                // A command may have come since the switch.
                if (thread->mCommand == SessionThread::COMMAND_NONE || thread->mCommand == SessionThread::COMMAND_IDLE) {
                    thread->mCancel = 0;
                    thread->mIdle = 1;
                    OSSleepThread(&thread->mQueue);
                    thread->mIdle = 0;
                }
                OSRestoreInterrupts(enabled);
                next = true;
                break;
            }
        }
        if (!next) {
            OSSleepTicks(OS_MSEC_TO_TICKS((s64)100));
        }
    }

end:
    gNetManager->GetNetThread()->mIdle = 1;
    return 0;
}

}  // namespace net
}  // namespace atn
