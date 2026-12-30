// See session.hpp.

#include "session.hpp"
#include "secure_random.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <system_error>
#include <utility>

namespace tns {
namespace net {
namespace {

// Milliseconds
constexpr int64_t SEARCH_INTERVAL = 500;
constexpr int64_t ROOM_LIFETIME = 4000;
// Two of them fit into the lifetime of a room, as one may get lost
constexpr int64_t INVITATION_LIFETIME = 1900;
constexpr int64_t NETWORK_CHECK_INTERVAL = 5000;
constexpr int64_t JOIN_INTERVAL = 250;
constexpr int64_t JOIN_TIMEOUT = 10000;
constexpr int64_t REQUEST_LIFETIME = 12000;
// Several of these fit into the shortest timeout, as some get lost
constexpr int64_t KEEP_ALIVE_INTERVAL = 250;
// The game tells a new member from the old one by a moment without any.
constexpr int64_t AID_PAUSE = 3000;
constexpr int MIN_TIMEOUT = 2000;

constexpr int TICK = 10;
constexpr int IDLE_TICK = 50;

constexpr size_t MAX_ROOMS = 32;
constexpr size_t MAX_INVITATIONS = 4;
constexpr size_t MAX_REQUESTS = 8; // that wait for an answer of the game
constexpr size_t MAX_REFUSED_REQUESTS = 8;
// Of events that the game has not taken yet. Unreliable messages get lost first.
constexpr size_t MAX_EVENTS = 8192;
constexpr size_t MAX_EVENTS_UNRELIABLE = 2048;
constexpr int PACKETS_PER_TICK = 512;

int64_t getTime() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

uint64_t rotate(uint64_t value, int count) { return value << count | value >> (64 - count); }

// SipHash-2-4 of numbers: nobody without the keys can tell what it gives.
uint64_t hash(const uint64_t (&keys)[2], const uint64_t* values, size_t count) {
    uint64_t v0 = keys[0] ^ 0x736F6D6570736575;
    uint64_t v1 = keys[1] ^ 0x646F72616E646F6D;
    uint64_t v2 = keys[0] ^ 0x6C7967656E657261;
    uint64_t v3 = keys[1] ^ 0x7465646279746573;
    const auto mix = [&](int rounds) {
        for (int i = 0; i < rounds; i++) {
            v0 += v1;
            v1 = rotate(v1, 13) ^ v0;
            v0 = rotate(v0, 32);
            v2 += v3;
            v3 = rotate(v3, 16) ^ v2;
            v0 += v3;
            v3 = rotate(v3, 21) ^ v0;
            v2 += v1;
            v1 = rotate(v1, 17) ^ v2;
            v2 = rotate(v2, 32);
        }
    };
    for (size_t i = 0; i <= count; i++) {
        const uint64_t value = i < count ? values[i] : static_cast<uint64_t>(count * 8) << 56;
        v3 ^= value;
        mix(2);
        v0 ^= value;
    }
    v2 ^= 0xFF;
    mix(4);
    return v0 ^ v1 ^ v2 ^ v3;
}

uint8_t getBit(uint8_t aid) { return static_cast<uint8_t>(1 << aid); }

} // namespace

// ---------------------------------------------------------------------------
// Start and end
// ---------------------------------------------------------------------------

bool Session::open(const Options& options) {
    close();
    std::lock_guard<std::mutex> lock(mMutex);
    mOptions = options;
    mOptions.timeout = std::max(mOptions.timeout, MIN_TIMEOUT);
    if (!mSocket.open(0)) {
        return false;
    }
    mSearchNonce = makeRandom();
    mSecrets[0] = makeRandom();
    mSecrets[1] = makeRandom();
    mNextSearch = 0;
    mNextNetworkCheck = 0;
    mResolver = Resolver();
    mRooms.clear();
    mInvitations.clear();
    mEvents.clear();
    mStats = Stats();
    for (int64_t& time : mAidFreeSince) {
        time = -AID_PAUSE;
    }
    mStop = false;
    try {
        mThread = std::thread(&Session::run, this);
    } catch (const std::system_error&) {
        mSocket.close();
        return false;
    }
    return true;
}

void Session::close() {
    if (!mThread.joinable()) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mMutex);
        leaveLocked();
        mIsSearching = false;
        mRooms.clear();
    }
    mStop = true;
    mThread.join();
    std::lock_guard<std::mutex> lock(mMutex);
    mSocket.close();
    mHostSocket.close();
}

void Session::run() {
    std::vector<uint8_t> buffer(MAX_PACKET_SIZE + 1);
    Packet packet;
    while (!mStop) {
        int wait = IDLE_TICK;
        bool hasHostSocket;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            const int64_t now = getTime();
            for (UdpSocket* socket : {&mSocket, &mHostSocket}) {
                Address from;
                for (int i = 0; i < PACKETS_PER_TICK; i++) {
                    const size_t size = socket->receive(from, buffer.data(), buffer.size());
                    if (size == 0) {
                        break;
                    }
                    if (decode(buffer.data(), size, packet)) {
                        mStats.received++;
                        handle(*socket, from, packet, now);
                    } else {
                        mStats.rejected++;
                    }
                }
            }
            tick(now);
            if (!mIsHosting && mHostSocket.isOpen()) {
                mHostSocket.close();
            }
            if (!mPeers.empty() || mIsJoining) {
                wait = TICK;
            }
            hasHostSocket = mHostSocket.isOpen();
        }
        // The other functions send with these meanwhile, but only this thread closes them. host() may open the second
        // one now, so it must not be looked at unless it was open already.
        UdpSocket* const sockets[] = {&mSocket, hasHostSocket ? &mHostSocket : nullptr};
        UdpSocket::wait(sockets, 2, wait);
    }
}

void Session::tick(int64_t now) {
    search(now);
    if (mIsJoining) {
        if (now - mJoinStart >= JOIN_TIMEOUT) {
            fail(FailReason::Timeout);
        } else if (now >= mNextJoin) {
            sendJoin(now);
        }
    }
    mRequests.erase(std::remove_if(mRequests.begin(), mRequests.end(),
                                   [&](const Request& it) { return now - it.time >= REQUEST_LIFETIME; }),
                    mRequests.end());

    for (size_t i = mPeers.size(); i-- > 0;) {
        Peer& peer = *mPeers[i];
        if (now - peer.lastReceived >= (peer.isConnected ? mOptions.timeout : JOIN_TIMEOUT)) {
            if (mIsGuest) {
                sendDisconnect(peer);
                loseHost();
                break;
            }
            removePeer(i, true);
            continue;
        }
        flush(peer, now);
        if (peer.mustAnswer || now - peer.lastSent >= KEEP_ALIVE_INTERVAL) {
            Packet packet;
            packet.type = Type::Ack;
            sendToPeer(peer, packet, now);
        }
    }
    removeOverflown();
}

// ---------------------------------------------------------------------------
// Search
// ---------------------------------------------------------------------------

void Session::setSearching(bool searching) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (searching && !mIsSearching) {
        mNextSearch = 0;
    }
    mIsSearching = searching;
    if (!searching) {
        mRooms.clear();
        mInvitations.clear();
    }
}

std::vector<RoomInfo> Session::getRooms() const {
    std::lock_guard<std::mutex> lock(mMutex);
    std::vector<RoomInfo> rooms;
    for (const FoundRoom& room : mRooms) {
        rooms.push_back(room.info);
    }
    return rooms;
}

void Session::search(int64_t now) {
    mRooms.erase(std::remove_if(mRooms.begin(), mRooms.end(),
                                [&](const FoundRoom& it) { return now - it.time >= ROOM_LIFETIME; }),
                 mRooms.end());
    mInvitations.erase(std::remove_if(mInvitations.begin(), mInvitations.end(),
                                      [&](const Invitation& it) { return now - it.time >= INVITATION_LIFETIME; }),
                       mInvitations.end());
    if (!mIsSearching || now < mNextSearch) {
        return;
    }
    mNextSearch = now + SEARCH_INTERVAL;

    std::vector<Address> targets;
    if (mOptions.discovery == Discovery::Broadcast) {
        if (now >= mNextNetworkCheck) {
            mNextNetworkCheck = now + NETWORK_CHECK_INTERVAL;
            mBroadcastIps = getBroadcastIps();
        }
        targets.push_back({LOOPBACK_IP, mOptions.port});
        for (const uint32_t ip : mBroadcastIps) {
            targets.push_back({ip, mOptions.port});
        }
    } else if (!mOptions.host.empty()) {
        // The name may get an address later, or another one
        if (!mResolver.isStarted() ||
            (mResolver.isDone() && mResolver.getIp() == 0 && now >= mNextNetworkCheck)) {
            mNextNetworkCheck = now + NETWORK_CHECK_INTERVAL;
            mResolver.start(mOptions.host);
        }
        targets.push_back({mResolver.getIp(), mOptions.port});
    }
    for (const Address& target : targets) {
        if (target.isValid()) {
            sendQuery(target);
        }
    }
}

void Session::sendQuery(const Address& target) {
    Packet query;
    query.type = Type::Query;
    query.nonce = mSearchNonce;
    query.sender = mIsHosting ? mRoom.id : 0;
    // From the port of the room if there is one, so that the other side can find it: see mInvitations
    send(mIsHosting ? mHostSocket : mSocket, target, query);
}

// ---------------------------------------------------------------------------
// Rooms
// ---------------------------------------------------------------------------

bool Session::host(const RoomInfo& room) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (!mThread.joinable() || mIsHosting || mIsJoining || mIsGuest) {
        return false;
    }
    if (!mHostSocket.isOpen() && !mHostSocket.open(mOptions.port)) {
        return false;
    }
    mRoom = room;
    mRoom.id = makeRandom();
    mIsHosting = true;
    mAid = 0;
    mNextSearch = 0;
    return true;
}

void Session::updateRoom(const RoomInfo& room) {
    std::lock_guard<std::mutex> lock(mMutex);
    const uint64_t id = mRoom.id;
    const bool isOpen = mRoom.isOpen;
    mRoom = room;
    mRoom.id = id;
    mRoom.isOpen = isOpen;
}

void Session::setRoomOpen(bool open) {
    std::lock_guard<std::mutex> lock(mMutex);
    mRoom.isOpen = open;
}

uint64_t Session::getRoomId() const {
    std::lock_guard<std::mutex> lock(mMutex);
    return mIsHosting ? mRoom.id : 0;
}

bool Session::isRoomEmpty() const {
    std::lock_guard<std::mutex> lock(mMutex);
    return isRoomEmptyLocked();
}

bool Session::isRoomEmptyLocked() const {
    return mPeers.empty() &&
           std::all_of(mRequests.begin(), mRequests.end(), [](const Request& it) { return it.isRefused; });
}

RoomInfo Session::getOwnRoom() const {
    RoomInfo room = mRoom;
    room.members = 1;
    for (const auto& peer : mPeers) {
        room.members += peer->isConnected ? 1 : 0;
    }
    room.maxMembers = std::max(room.maxMembers, room.members);
    return room;
}

uint8_t Session::getMembers() const {
    if (mAid == NO_AID) {
        return 0;
    }
    uint8_t members = getBit(mAid);
    if (mIsGuest) {
        return members | mOthers;
    }
    for (const auto& peer : mPeers) {
        if (peer->isConnected) {
            members |= getBit(peer->aid);
        }
    }
    return members;
}

uint8_t Session::findFreeAid(int64_t now) const {
    for (uint8_t aid = 0; aid < MAX_MEMBERS; aid++) {
        if (aid != mAid && findPeer(aid) == nullptr && now - mAidFreeSince[aid] >= AID_PAUSE) {
            return aid;
        }
    }
    return NO_AID;
}

const Session::Peer* Session::findPeer(uint8_t aid) const {
    for (const auto& peer : mPeers) {
        if (peer->aid == aid) {
            return peer.get();
        }
    }
    return nullptr;
}

Session::Peer* Session::findPeer(uint8_t aid) {
    return const_cast<Peer*>(static_cast<const Session*>(this)->findPeer(aid));
}

uint64_t Session::getCookie(const Address& address, uint64_t nonce) const {
    const uint64_t values[] = {static_cast<uint64_t>(address.ip) << 16 | address.port, nonce, mRoom.id};
    return hash(mSecrets, values, 3) | 1; // never 0
}

void Session::handleJoin(const Address& from, const Packet& packet, int64_t now) {
    Packet answer;
    answer.nonce = packet.nonce;
    if (!mIsHosting || packet.roomId != mRoom.id) {
        answer.type = Type::Reject;
        answer.reason = RejectReason::NoRoom;
        send(mHostSocket, from, answer);
        return;
    }
    if (packet.cookie != getCookie(from, packet.nonce)) {
        answer.type = Type::Challenge;
        answer.cookie = getCookie(from, packet.nonce);
        send(mHostSocket, from, answer);
        return;
    }
    for (size_t i = 0; i < mPeers.size(); i++) {
        if (mPeers[i]->address == from) {
            if (mPeers[i]->nonce == packet.nonce) {
                sendAccept(*mPeers[i]); // the last one got lost
                return;
            }
            removePeer(i, false); // it has started again
            break;
        }
    }
    for (const Request& request : mRequests) {
        if (request.address == from && request.nonce == packet.nonce) {
            if (request.isRefused) {
                answer.type = Type::Reject;
                answer.reason = RejectReason::Refused;
                send(mHostSocket, from, answer);
            }
            return;
        }
    }
    // One place for each address: a new request replaces the one that still waits
    const auto old = std::find_if(mRequests.begin(), mRequests.end(),
                                  [&](const Request& it) { return it.address == from && !it.isRefused; });
    if (old != mRequests.end()) {
        const uint32_t id = old->id;
        mEvents.erase(std::remove_if(mEvents.begin(), mEvents.end(),
                                     [&](const Event& it) {
                                         return it.type == Event::Type::JoinRequest && it.request == id;
                                     }),
                      mEvents.end());
        mRequests.erase(old);
    }
    answer.type = Type::Reject;
    const size_t waiting = std::count_if(mRequests.begin(), mRequests.end(),
                                         [](const Request& it) { return !it.isRefused; });
    if (!mRoom.isOpen) {
        answer.reason = RejectReason::Closed;
        send(mHostSocket, from, answer);
        return;
    }
    if (1 + mPeers.size() + waiting >= mRoom.maxMembers || waiting >= MAX_REQUESTS || findFreeAid(now) == NO_AID) {
        answer.reason = RejectReason::Full;
        send(mHostSocket, from, answer);
        return;
    }
    Request request;
    request.id = mNextRequest++;
    request.address = from;
    request.nonce = packet.nonce;
    request.time = now;
    mRequests.push_back(request);

    Event event;
    event.type = Event::Type::JoinRequest;
    event.request = request.id;
    std::copy(std::begin(packet.userData), std::end(packet.userData), std::begin(event.userData));
    mEvents.push_back(std::move(event));
}

void Session::answer(uint32_t id, bool accept) {
    std::lock_guard<std::mutex> lock(mMutex);
    const auto request =
        std::find_if(mRequests.begin(), mRequests.end(), [&](const Request& it) { return it.id == id; });
    if (request == mRequests.end() || request->isRefused || !mIsHosting) {
        return;
    }
    const int64_t now = getTime();
    // The room may have changed since the request
    for (size_t i = 0; accept && i < mPeers.size(); i++) {
        if (mPeers[i]->address == request->address) {
            removePeer(i, false);
            break;
        }
    }
    const bool hasPlace = 1 + mPeers.size() < mRoom.maxMembers;
    const uint8_t aid = accept && mRoom.isOpen && hasPlace ? findFreeAid(now) : NO_AID;
    if (aid == NO_AID) {
        Packet packet;
        packet.type = Type::Reject;
        packet.nonce = request->nonce;
        packet.reason = !accept          ? RejectReason::Refused
                        : !mRoom.isOpen ? RejectReason::Closed
                                        : RejectReason::Full;
        send(mHostSocket, request->address, packet);
        request->isRefused = true;
        // They are only kept to repeat the answer, and must not take the place of others
        const auto isRefused = [](const Request& it) { return it.isRefused; };
        if (static_cast<size_t>(std::count_if(mRequests.begin(), mRequests.end(), isRefused)) >
            MAX_REFUSED_REQUESTS) {
            mRequests.erase(std::find_if(mRequests.begin(), mRequests.end(), isRefused));
        }
        return;
    }
    auto peer = std::make_unique<Peer>();
    peer->address = request->address;
    peer->nonce = request->nonce;
    peer->token = makeRandom();
    peer->aid = aid;
    peer->acceptMask = getMembers();
    peer->lastReceived = now;
    peer->lastSent = now;
    mRequests.erase(request);
    sendAccept(*peer);
    mPeers.push_back(std::move(peer));
}

void Session::sendAccept(const Peer& peer) {
    Packet packet;
    packet.type = Type::Accept;
    packet.nonce = peer.nonce;
    packet.token = peer.token;
    packet.aid = peer.aid;
    packet.hostAid = mAid;
    packet.memberMask = peer.acceptMask;
    send(mHostSocket, peer.address, packet);
}

void Session::kick(uint8_t aid) {
    std::lock_guard<std::mutex> lock(mMutex);
    for (size_t i = 0; mIsHosting && i < mPeers.size(); i++) {
        if (mPeers[i]->aid == aid) {
            removePeer(i, true);
            return;
        }
    }
}

void Session::removePeer(size_t index, bool tellIt) {
    const std::unique_ptr<Peer> peer = std::move(mPeers[index]);
    mPeers.erase(mPeers.begin() + static_cast<ptrdiff_t>(index));
    mAidFreeSince[peer->aid] = getTime();
    if (tellIt) {
        sendDisconnect(*peer);
    }
    if (!peer->isConnected) {
        return;
    }
    for (const auto& other : mPeers) {
        Frame frame;
        frame.kind = Kind::MemberLeft;
        frame.source = peer->aid;
        frame.target = other->aid;
        queueForPeer(*other, std::move(frame));
    }
    Event event;
    event.type = Event::Type::PeerLeft;
    event.aid = peer->aid;
    mEvents.push_back(std::move(event));
}

// ---------------------------------------------------------------------------
// Guests
// ---------------------------------------------------------------------------

bool Session::join(uint64_t roomId, const uint8_t (&userData)[USER_DATA_SIZE]) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (!mThread.joinable() || mIsJoining || mIsGuest) {
        return false;
    }
    const auto room =
        std::find_if(mRooms.begin(), mRooms.end(), [&](const FoundRoom& it) { return it.info.id == roomId; });
    if (room == mRooms.end() || (mIsHosting && !isRoomEmptyLocked())) {
        return false;
    }
    // Nobody has come to the own room, so it is given up for this one
    mIsHosting = false;
    mRequests.clear();
    mAid = NO_AID;

    mIsJoining = true;
    mJoinAddress = room->address;
    mJoin = Packet();
    mJoin.type = Type::Join;
    mJoin.nonce = makeRandom();
    mJoin.roomId = roomId;
    std::copy(std::begin(userData), std::end(userData), std::begin(mJoin.userData));
    mJoinStart = getTime();
    sendJoin(mJoinStart);
    return true;
}

void Session::sendJoin(int64_t now) {
    mNextJoin = now + JOIN_INTERVAL;
    send(mSocket, mJoinAddress, mJoin);
}

void Session::fail(FailReason reason) {
    mIsJoining = false;
    Event event;
    event.type = Event::Type::ConnectFailed;
    event.reason = reason;
    mEvents.push_back(std::move(event));
}

void Session::handleAccept(const Address& from, const Packet& packet, int64_t now) {
    if (mIsGuest) {
        // Our answer got lost
        if (mPeers[0]->address == from && mPeers[0]->token == packet.token) {
            mPeers[0]->mustAnswer = true;
        }
        return;
    }
    if (!mIsJoining || from != mJoinAddress || packet.nonce != mJoin.nonce) {
        mStats.rejected++;
        return;
    }
    mIsJoining = false;
    mIsGuest = true;
    mAid = packet.aid;
    mOthers = packet.memberMask;
    auto peer = std::make_unique<Peer>();
    peer->address = from;
    peer->token = packet.token;
    peer->aid = packet.hostAid;
    peer->isConnected = true;
    peer->mustAnswer = true;
    peer->lastReceived = now;
    peer->lastSent = now;
    mPeers.push_back(std::move(peer));

    Event event;
    event.type = Event::Type::Connected;
    event.aid = mAid;
    event.hostAid = packet.hostAid;
    event.members = getMembers();
    mEvents.push_back(std::move(event));
}

void Session::loseHost() {
    mPeers.clear();
    mIsGuest = false;
    mAid = NO_AID;
    mOthers = 0;
    Event event;
    event.type = Event::Type::HostLost;
    event.reason = FailReason::Disconnected;
    mEvents.push_back(std::move(event));
}

void Session::leave() {
    std::lock_guard<std::mutex> lock(mMutex);
    leaveLocked();
}

void Session::leaveLocked() {
    for (const auto& peer : mPeers) {
        sendDisconnect(*peer);
        mAidFreeSince[peer->aid] = getTime();
    }
    mPeers.clear();
    mRequests.clear();
    mIsHosting = false;
    mIsJoining = false;
    mIsGuest = false;
    mAid = NO_AID;
    mOthers = 0;
    mEvents.clear();
}

// ---------------------------------------------------------------------------
// Packets
// ---------------------------------------------------------------------------

void Session::handle(UdpSocket& socket, const Address& from, const Packet& packet, int64_t now) {
    switch (packet.type) {
    case Type::Query:
        if (mIsHosting && &socket == &mHostSocket && packet.sender != mRoom.id) {
            // We may not be able to find the room of the sender, but the other way round works: it just did. So it is
            // asked back now and then, instead of an answer: it asks again soon. Whoever sends queries in the name of
            // somebody else gets one packet for each this way, which is not larger.
            const bool isKnown = std::any_of(mInvitations.begin(), mInvitations.end(),
                                             [&](const Invitation& it) { return it.address == from; });
            if (packet.sender != 0 && mIsSearching && !isKnown && mInvitations.size() < MAX_INVITATIONS) {
                mInvitations.push_back({from, now});
                sendQuery(from);
                break;
            }
            Packet answer;
            answer.type = Type::Advert;
            answer.nonce = packet.nonce;
            answer.room = getOwnRoom();
            send(socket, from, answer);
        }
        break;
    case Type::Advert: {
        if (!mIsSearching || packet.nonce != mSearchNonce || (mIsHosting && packet.room.id == mRoom.id)) {
            break;
        }
        const auto room = std::find_if(mRooms.begin(), mRooms.end(),
                                       [&](const FoundRoom& it) { return it.info.id == packet.room.id; });
        if (room == mRooms.end()) {
            if (mRooms.size() < MAX_ROOMS) {
                mRooms.push_back({packet.room, from, now});
            }
        } else if (room->address == from) { // one address is enough for a computer that has several
            room->info = packet.room;
            room->time = now;
        }
        break;
    }
    case Type::Join:
        if (&socket == &mHostSocket) {
            handleJoin(from, packet, now);
        }
        break;
    case Type::Challenge:
        if (mIsJoining && from == mJoinAddress && packet.nonce == mJoin.nonce && mJoin.cookie != packet.cookie) {
            mJoin.cookie = packet.cookie;
            sendJoin(now);
        }
        break;
    case Type::Accept:
        handleAccept(from, packet, now);
        break;
    case Type::Reject:
        if (mIsJoining && from == mJoinAddress && packet.nonce == mJoin.nonce) {
            fail(packet.reason == RejectReason::Full     ? FailReason::Full
                 : packet.reason == RejectReason::Closed ? FailReason::Closed
                 : packet.reason == RejectReason::NoRoom ? FailReason::NoRoom
                                                         : FailReason::Refused);
        }
        break;
    case Type::Reliable:
    case Type::Unreliable:
    case Type::Ack:
    case Type::Disconnect:
        handleConnected(from, packet, now);
        break;
    }
}

void Session::handleConnected(const Address& from, const Packet& packet, int64_t now) {
    size_t index = 0;
    while (index < mPeers.size() && (mPeers[index]->token != packet.token || mPeers[index]->address != from)) {
        index++;
    }
    if (index == mPeers.size()) {
        mStats.rejected++;
        return;
    }
    Peer& peer = *mPeers[index];
    if (packet.type == Type::Disconnect) {
        if (mIsGuest) {
            loseHost();
        } else {
            removePeer(index, false);
        }
        return;
    }
    peer.lastReceived = now;
    if (!peer.isConnected) {
        peer.isConnected = true;
        // Also to those that have not answered our Accept yet: this member is missing in it
        for (const auto& other : mPeers) {
            if (other.get() != &peer) {
                Frame frame;
                frame.kind = Kind::MemberJoined;
                frame.source = peer.aid;
                frame.target = other->aid;
                queueForPeer(*other, std::move(frame));
            }
        }
        Event event;
        event.type = Event::Type::PeerJoined;
        event.aid = peer.aid;
        mEvents.push_back(std::move(event));
    }
    peer.channel.handleAck(packet.ack, packet.ackBits, now);

    if (packet.type == Type::Reliable) {
        if (mEvents.size() >= MAX_EVENTS) {
            return; // without an answer it comes again
        }
        peer.mustAnswer = true;
        if (peer.channel.receive(packet.sequence, packet.frame) == ReliableChannel::Received::New) {
            Frame frame;
            while (peer.channel.pop(frame)) {
                handleFrame(peer, std::move(frame), true);
            }
        }
    } else if (packet.type == Type::Unreliable) {
        handleFrame(peer, Frame(packet.frame), false);
    }
}

void Session::handleFrame(Peer& peer, Frame&& frame, bool reliable) {
    if (mIsGuest) {
        if (frame.target != mAid || frame.source == mAid) {
            mStats.rejected++;
            return;
        }
        const uint8_t bit = getBit(frame.source);
        if (frame.kind == Kind::MemberJoined || frame.kind == Kind::MemberLeft) {
            const bool isJoining = frame.kind == Kind::MemberJoined;
            if (frame.source == peer.aid || ((mOthers & bit) != 0) == isJoining) {
                mStats.rejected++;
                return;
            }
            mOthers ^= bit;
            Event event;
            event.type = isJoining ? Event::Type::PeerJoined : Event::Type::PeerLeft;
            event.aid = frame.source;
            mEvents.push_back(std::move(event));
        } else if ((mOthers & bit) != 0) {
            if (reliable || mEvents.size() < MAX_EVENTS_UNRELIABLE) {
                deliver(std::move(frame));
            }
        }
        return;
    }

    // A guest only speaks for itself, and does not say who is there
    if (frame.source != peer.aid || frame.kind == Kind::MemberJoined || frame.kind == Kind::MemberLeft) {
        mStats.rejected++;
        return;
    }
    if (frame.target == mAid) {
        if (reliable || mEvents.size() < MAX_EVENTS_UNRELIABLE) {
            deliver(std::move(frame));
        }
    } else {
        sendFrame(std::move(frame), reliable);
    }
}

void Session::deliver(Frame&& frame) {
    if (frame.kind == Kind::Ping) {
        frame.kind = Kind::Pong;
        std::swap(frame.source, frame.target);
        sendFrame(std::move(frame), false);
        return;
    }
    Event event;
    event.aid = frame.source;
    if (frame.kind == Kind::Pong) {
        uint32_t time = 0;
        for (int i = 0; i < 4; i++) {
            time |= static_cast<uint32_t>(frame.data[static_cast<size_t>(i)]) << (8 * i);
        }
        event.type = Event::Type::Pong;
        // A number that makes no sense comes from nobody of ours
        event.milliseconds = static_cast<int>(std::min<uint32_t>(static_cast<uint32_t>(getTime()) - time, 60000));
    } else {
        event.type = Event::Type::Message;
        event.data = std::move(frame.data);
    }
    mEvents.push_back(std::move(event));
}

// ---------------------------------------------------------------------------
// Sending
// ---------------------------------------------------------------------------

bool Session::send(uint8_t aid, const void* data, size_t size, bool reliable) {
    if (data == nullptr || size == 0 || size > MAX_MESSAGE_SIZE) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mMutex);
    if (mAid == NO_AID || aid == mAid || aid >= MAX_MEMBERS || (getMembers() & getBit(aid)) == 0) {
        return false;
    }
    Frame frame;
    frame.kind = Kind::User;
    frame.source = mAid;
    frame.target = aid;
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    frame.data.assign(bytes, bytes + size);
    return sendFrame(std::move(frame), reliable);
}

bool Session::canSendReliable(uint8_t aid) const {
    std::lock_guard<std::mutex> lock(mMutex);
    if (mAid == NO_AID || aid == mAid || aid >= MAX_MEMBERS || (getMembers() & getBit(aid)) == 0) {
        return false;
    }
    const Peer* peer = mIsGuest ? mPeers[0].get() : findPeer(aid);
    return peer != nullptr && peer->channel.getWaiting() < ReliableChannel::MAX_WAITING / 2;
}

bool Session::ping(uint8_t aid) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (mAid == NO_AID || aid == mAid || aid >= MAX_MEMBERS || (getMembers() & getBit(aid)) == 0) {
        return false;
    }
    Frame frame;
    frame.kind = Kind::Ping;
    frame.source = mAid;
    frame.target = aid;
    const uint32_t time = static_cast<uint32_t>(getTime());
    for (int i = 0; i < 4; i++) {
        frame.data.push_back(static_cast<uint8_t>(time >> (8 * i)));
    }
    return sendFrame(std::move(frame), false);
}

// To the host for a guest, else to the target
bool Session::sendFrame(Frame frame, bool reliable) {
    Peer* peer = mIsGuest ? mPeers[0].get() : findPeer(frame.target);
    if (peer == nullptr || !peer->isConnected) {
        return false;
    }
    const int64_t now = getTime();
    if (reliable) {
        if (!peer->channel.queue(std::move(frame))) {
            return false; // removeOverflown ends the connection
        }
        flush(*peer, now);
    } else {
        Packet packet;
        packet.type = Type::Unreliable;
        packet.frame = std::move(frame);
        sendToPeer(*peer, packet, now);
    }
    return true;
}

void Session::queueForPeer(Peer& peer, Frame frame) { peer.channel.queue(std::move(frame)); }

// Something is missing for whoever has a full queue, so the game cannot go on with it.
void Session::removeOverflown() {
    for (size_t i = mPeers.size(); i-- > 0;) {
        if (mPeers[i]->channel.getWaiting() >= ReliableChannel::MAX_WAITING) {
            if (mIsGuest) {
                sendDisconnect(*mPeers[i]);
                loseHost();
                return;
            }
            removePeer(i, true);
        }
    }
}

void Session::flush(Peer& peer, int64_t now) {
    for (const ReliableChannel::Outgoing& outgoing : peer.channel.collect(now)) {
        Packet packet;
        packet.type = Type::Reliable;
        packet.sequence = outgoing.sequence;
        packet.frame = *outgoing.frame;
        mStats.resent += outgoing.tries > 1 ? 1 : 0;
        sendToPeer(peer, packet, now);
    }
}

void Session::sendToPeer(Peer& peer, Packet& packet, int64_t now) {
    packet.token = peer.token;
    packet.ack = peer.channel.getAck();
    packet.ackBits = peer.channel.getAckBits();
    peer.mustAnswer = false;
    peer.lastSent = now;
    send(getPeerSocket(), peer.address, packet);
}

void Session::sendDisconnect(Peer& peer) {
    Packet packet;
    packet.type = Type::Disconnect;
    for (int i = 0; i < 3; i++) { // nobody answers it
        sendToPeer(peer, packet, getTime());
    }
}

void Session::send(UdpSocket& socket, const Address& to, const Packet& packet) {
    if (mSendFilter && !mSendFilter(packet)) {
        return;
    }
    const std::vector<uint8_t> data = encode(packet);
    if (!data.empty() && socket.send(to, data.data(), data.size())) {
        mStats.sent++;
    }
}

// ---------------------------------------------------------------------------
// For the owner
// ---------------------------------------------------------------------------

bool Session::poll(Event& event) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (mEvents.empty()) {
        return false;
    }
    event = std::move(mEvents.front());
    mEvents.pop_front();
    return true;
}

Session::Stats Session::getStats() const {
    std::lock_guard<std::mutex> lock(mMutex);
    Stats stats = mStats;
    stats.isHosting = mIsHosting;
    stats.isConnected = mIsGuest;
    stats.aid = mAid;
    stats.members = getMembers();
    stats.rooms = mRooms.size();
    for (const auto& peer : mPeers) {
        stats.roundTrip = std::max(stats.roundTrip, peer->channel.getRoundTrip());
    }
    return stats;
}

void Session::setTimeout(int milliseconds) {
    std::lock_guard<std::mutex> lock(mMutex);
    mOptions.timeout = std::max(milliseconds, MIN_TIMEOUT);
}

} // namespace net
} // namespace tns
