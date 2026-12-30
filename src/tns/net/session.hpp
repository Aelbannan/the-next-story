#pragma once

// Rooms on the local network or at a known address: finds them, opens one, enters one, and carries the messages between
// their members. Knows nothing of the game; tns/net_dwc.hpp connects the two.
//
// The host relays the messages between its guests. A thread of its own answers the network, so that a guest that
// loads for some seconds does not get lost. It never calls anybody: poll() gives what has happened, one after another.
// All functions are for any thread, and none waits for the network.

#include "protocol.hpp"
#include "reliable_channel.hpp"
#include "udp_socket.hpp"

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace tns {
namespace net {

enum class Discovery {
    Broadcast, // all computers of the local networks, and this one
    Address,   // only that of the options
};

enum class FailReason : uint8_t { Refused, Full, Closed, NoRoom, Timeout, Disconnected };

struct Event {
    enum class Type {
        JoinRequest,   // to a host: `request` wants to enter, with `userData`. See Session::answer.
        Connected,     // to a guest: it is in, as `aid`. `members` are there already.
        ConnectFailed, // to a guest: `reason`
        PeerJoined,    // `aid` is there
        PeerLeft,      // `aid` is gone
        HostLost,      // to a guest: the connection has ended, and with it that to everybody
        Message,       // `data` from `aid`
        Pong,          // `aid` has answered a ping after `milliseconds`
    };

    Type type = Type::Message;
    uint8_t aid = NO_AID;
    uint8_t hostAid = NO_AID;
    uint8_t members = 0; // a bit for each
    uint32_t request = 0;
    uint8_t userData[USER_DATA_SIZE] = {};
    FailReason reason = FailReason::Refused;
    int milliseconds = 0;
    std::vector<uint8_t> data;
};

class Session {
public:
    struct Options {
        Discovery discovery = Discovery::Broadcast;
        std::string host; // for Discovery::Address. Empty: nothing to look for, only to be a host.
        uint16_t port = 0; // of the hosts
        int timeout = 15000; // milliseconds without a sign of life after which a connection has ended
    };

    struct Stats {
        bool isHosting = false;
        bool isConnected = false; // as a guest
        uint8_t aid = NO_AID;
        uint8_t members = 0; // as in Event
        size_t rooms = 0;
        int roundTrip = 0; // to the host, or the longest to a guest
        uint64_t sent = 0; // packets
        uint64_t received = 0;
        uint64_t rejected = 0; // that made no sense, or belonged to no connection
        uint64_t resent = 0;
    };

    Session() = default;
    ~Session() { close(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // Opens a socket and starts the thread. False if there is no network.
    bool open(const Options& options);
    // Leaves the room and closes everything.
    void close();
    bool isOpen() const { return mThread.joinable(); }

    // Whether to look for rooms. getRooms() has those that answered in the last seconds.
    void setSearching(bool searching);
    std::vector<RoomInfo> getRooms() const;

    // Opens a room on the port of the options. False if another program uses that. The id and the number of members
    // of `room` do not count.
    bool host(const RoomInfo& room);
    void updateRoom(const RoomInfo& room);
    // Whether others can enter
    void setRoomOpen(bool open);
    // Of the own room, 0 without one
    uint64_t getRoomId() const;
    // Without guests, also without some that are on their way in
    bool isRoomEmpty() const;
    void answer(uint32_t request, bool accept);
    void kick(uint8_t aid);

    // Enters a room of getRooms(). False if it is not there any more, or if there is one already. Else Connected or
    // ConnectFailed follows.
    bool join(uint64_t roomId, const uint8_t (&userData)[USER_DATA_SIZE]);

    // Leaves or closes the room, and forgets the events that wait. Goes on searching.
    void leave();

    // False if the target is not there, or if the size is wrong.
    bool send(uint8_t aid, const void* data, size_t size, bool reliable);
    // False if too much waits for the target already.
    bool canSendReliable(uint8_t aid) const;
    bool ping(uint8_t aid);

    bool poll(Event& event);
    Stats getStats() const;
    void setTimeout(int milliseconds);

    // For tests: packets for which it returns false get lost. Before open().
    void setSendFilter(std::function<bool(const Packet&)> filter) { mSendFilter = std::move(filter); }

private:
    // The other end of a connection: a guest, or for a guest the host
    struct Peer {
        Address address;
        uint64_t token = 0;
        uint64_t nonce = 0;
        uint8_t aid = NO_AID;
        uint8_t acceptMask = 0;
        bool isConnected = false; // it has shown that it knows the token
        bool mustAnswer = false;
        int64_t lastReceived = 0;
        int64_t lastSent = 0;
        ReliableChannel channel;
    };
    struct Request {
        uint32_t id = 0;
        Address address;
        uint64_t nonce = 0;
        int64_t time = 0;
        bool isRefused = false;
    };
    struct FoundRoom {
        RoomInfo info;
        Address address;
        int64_t time = 0;
    };
    struct Invitation {
        Address address;
        int64_t time = 0;
    };

    void run();
    void tick(int64_t now);
    void search(int64_t now);
    void sendQuery(const Address& target);
    void sendJoin(int64_t now);
    void handle(UdpSocket& socket, const Address& from, const Packet& packet, int64_t now);
    void handleJoin(const Address& from, const Packet& packet, int64_t now);
    void handleAccept(const Address& from, const Packet& packet, int64_t now);
    void handleConnected(const Address& from, const Packet& packet, int64_t now);
    void handleFrame(Peer& peer, Frame&& frame, bool reliable);
    void deliver(Frame&& frame);

    bool isRoomEmptyLocked() const;
    RoomInfo getOwnRoom() const;
    uint8_t getMembers() const;
    uint8_t findFreeAid(int64_t now) const;
    Peer* findPeer(uint8_t aid);
    const Peer* findPeer(uint8_t aid) const;
    void removePeer(size_t index, bool tellIt);
    void removeOverflown();
    void loseHost();
    void queueForPeer(Peer& peer, Frame frame);
    bool sendFrame(Frame frame, bool reliable);
    void flush(Peer& peer, int64_t now);
    void sendToPeer(Peer& peer, Packet& packet, int64_t now);
    void sendAccept(const Peer& peer);
    void sendDisconnect(Peer& peer);
    void send(UdpSocket& socket, const Address& to, const Packet& packet);
    UdpSocket& getPeerSocket() { return mIsGuest ? mSocket : mHostSocket; }
    void fail(FailReason reason);
    void leaveLocked();
    uint64_t getCookie(const Address& address, uint64_t nonce) const;

    mutable std::mutex mMutex; // for all below but mThread, mStop and mSendFilter
    std::thread mThread;
    std::atomic<bool> mStop{false};
    std::function<bool(const Packet&)> mSendFilter;

    Options mOptions;
    UdpSocket mSocket;     // to search and to be a guest
    UdpSocket mHostSocket; // on the port of the options. Only the thread closes it while it runs.

    bool mIsSearching = false;
    uint64_t mSearchNonce = 0;
    int64_t mNextSearch = 0;
    int64_t mNextNetworkCheck = 0;
    std::vector<uint32_t> mBroadcastIps;
    Resolver mResolver;
    std::vector<FoundRoom> mRooms;
    std::vector<Invitation> mInvitations;

    uint8_t mAid = NO_AID;
    bool mIsHosting = false;
    RoomInfo mRoom;
    uint64_t mSecrets[2] = {};
    std::vector<Request> mRequests;
    uint32_t mNextRequest = 1;
    int64_t mAidFreeSince[MAX_MEMBERS] = {};

    bool mIsJoining = false;
    Address mJoinAddress;
    Packet mJoin;
    int64_t mJoinStart = 0;
    int64_t mNextJoin = 0;

    bool mIsGuest = false;
    uint8_t mOthers = 0; // of a guest: the members but itself
    std::vector<std::unique_ptr<Peer>> mPeers; // the guests, or the host

    std::deque<Event> mEvents;
    Stats mStats;
};

} // namespace net
} // namespace tns
