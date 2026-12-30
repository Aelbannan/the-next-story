// The native multiplayer (src/tns/net/): packets, the reliable channel, and rooms with several members, which talk over
// the loopback address of this computer. The last part goes through the functions that the game calls
// (tns/net_dwc.hpp).

#include "test.hpp"

#include "../src/tns/net/protocol.hpp"
#include "../src/tns/net/reliable_channel.hpp"
#include "../src/tns/net/secure_random.hpp"
#include "../src/tns/net/session.hpp"
#include "../src/tns/net/udp_socket.hpp"

#include "MP/func_client_update.h"

#include <tns/config.hpp>
#include <tns/net_dwc.hpp>
#include <tns/net_status.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace tns::net;

namespace {

Frame makeFrame(Kind kind, uint8_t source, uint8_t target, std::initializer_list<uint8_t> data = {}) {
    Frame frame;
    frame.kind = kind;
    frame.source = source;
    frame.target = target;
    frame.data = data;
    return frame;
}

RoomInfo makeRoom(const std::u16string& name = u"Zael") {
    RoomInfo room;
    room.id = 0x1122334455667788;
    room.isOpen = true;
    room.status = 1;
    room.mode = 2;
    room.members = 3;
    room.name = name;
    room.keys = {{hashKey("mode"), -5}, {hashKey("level"), 7}};
    return room;
}

bool canDecode(const std::vector<uint8_t>& data) {
    Packet packet;
    return decode(data.data(), data.size(), packet);
}

// --- protocol.hpp ---

// One valid packet of each type
std::vector<Packet> makePackets() {
    std::vector<Packet> packets(10);
    for (size_t i = 0; i < packets.size(); i++) {
        Packet& packet = packets[i];
        packet.type = static_cast<Type>(i + 1);
        packet.nonce = 0xF1F2F3F4F5F6F7F8;
        packet.sender = 5;
        packet.room = makeRoom();
        packet.roomId = 6;
        packet.cookie = 7;
        packet.userData[0] = 1;
        packet.userData[3] = 9;
        packet.aid = 2;
        packet.hostAid = 0;
        packet.memberMask = 0b1011;
        packet.reason = RejectReason::Closed;
        packet.token = 0x8877665544332211;
        packet.ack = 0xFFFFFFF0;
        packet.ackBits = 0x80000001;
        packet.sequence = 0xFFFFFFFF;
        packet.frame = makeFrame(Kind::User, 1, 0, {1, 2, 3});
    }
    return packets;
}

void testPackets() {
    for (const Packet& packet : makePackets()) {
        const std::vector<uint8_t> data = encode(packet);
        CHECK(!data.empty() && data.size() <= MAX_PACKET_SIZE);
        Packet result;
        CHECK(decode(data.data(), data.size(), result));
        CHECK(result.type == packet.type);
        CHECK(encode(result) == data);
    }

    const std::vector<Packet> packets = makePackets();
    Packet result;
    std::vector<uint8_t> data = encode(packets[1]);
    CHECK(decode(data.data(), data.size(), result));
    CHECK(result.nonce == packets[1].nonce && result.room.id == packets[1].room.id && result.room.name == u"Zael");
    CHECK(result.room.isOpen && !result.room.isForAnybody && result.room.members == 3 && result.room.mode == 2);
    CHECK(result.room.keys.size() == 2 && result.room.keys[0].value == -5);
    data = encode(packets[6]);
    CHECK(decode(data.data(), data.size(), result));
    CHECK(result.token == packets[6].token && result.sequence == 0xFFFFFFFF && result.ack == 0xFFFFFFF0);
    CHECK(result.frame.source == 1 && result.frame.data == packets[6].frame.data);

    // The bytes are the same on all hosts
    CHECK(data[0] == 'T' && data[1] == 'N' && data[2] == 'M' && data[3] == 'P');
    CHECK(data[4] == VERSION && data[6] == 0x88);
}

void testMalformedPackets() {
    for (const Packet& packet : makePackets()) {
        std::vector<uint8_t> data = encode(packet);
        // Every other length, also those that cut a field. A message may end anywhere but at its first byte.
        const size_t shortest = packet.type == Type::Reliable     ? 6 + 8 + 4 + 4 + 4 + 3 + 1
                                : packet.type == Type::Unreliable ? 6 + 8 + 4 + 4 + 3 + 1
                                                                  : data.size();
        for (size_t size = 0; size < shortest; size++) {
            CHECK(!canDecode({data.begin(), data.begin() + static_cast<ptrdiff_t>(size)}));
        }
        std::vector<uint8_t> wrong = data;
        wrong[0] ^= 1;
        CHECK(!canDecode(wrong));
        wrong = data;
        wrong[4]++; // another version
        CHECK(!canDecode(wrong));
        for (const int type : {0, 11, 255}) {
            wrong = data;
            wrong[5] = static_cast<uint8_t>(type);
            CHECK(!canDecode(wrong));
        }
        wrong = data;
        wrong.resize(MAX_PACKET_SIZE + 1);
        CHECK(!canDecode(wrong));
        if (packet.type != Type::Reliable && packet.type != Type::Unreliable) {
            data.push_back(0);
            CHECK(!canDecode(data));
        }
    }

    // Values that make no sense. encode() refuses them as well, so they are written into the bytes.
    const std::vector<Packet> packets = makePackets();
    const auto change = [&](Type type, size_t place, uint8_t value) {
        std::vector<uint8_t> data = encode(packets[static_cast<size_t>(type) - 1]);
        data.at(place) = value;
        return canDecode(data);
    };
    const size_t room = 6 + 8;
    CHECK(change(Type::Advert, room + 8, 3));
    CHECK(!change(Type::Advert, room + 8, 4));                // flags
    CHECK(!change(Type::Advert, room + 9, 10));               // status
    CHECK(!change(Type::Advert, room + 11, 0));               // members
    CHECK(!change(Type::Advert, room + 12, MAX_MEMBERS + 1)); // the most members
    CHECK(!change(Type::Advert, room + 12, 2));               // less than there are
    CHECK(!change(Type::Advert, room + 13, 255));             // length of the name
    CHECK(!change(Type::Advert, room + 13, 5));
    CHECK(!change(Type::Advert, room + 15, '\n'));
    CHECK(!change(Type::Advert, room + 14 + 8, 255)); // number of keys
    const size_t accept = 6 + 8 + 8;
    CHECK(!change(Type::Accept, accept, MAX_MEMBERS));      // aid
    CHECK(!change(Type::Accept, accept, 0));                // that of the host
    CHECK(!change(Type::Accept, accept, 1));                // that of a member
    CHECK(!change(Type::Accept, accept + 1, MAX_MEMBERS));  // aid of the host
    CHECK(!change(Type::Accept, accept + 2, 0));            // members without the host
    CHECK(!change(Type::Accept, accept + 2, 0b1000001));    // a seventh member
    CHECK(!change(Type::Reject, 6 + 8, 0) && !change(Type::Reject, 6 + 8, 5));
    const size_t frame = 6 + 8 + 4 + 4;
    CHECK(!change(Type::Unreliable, frame, 0) && !change(Type::Unreliable, frame, 6)); // kind
    CHECK(!change(Type::Unreliable, frame, static_cast<uint8_t>(Kind::MemberLeft)));
    CHECK(!change(Type::Unreliable, frame, static_cast<uint8_t>(Kind::Ping))); // has 4 bytes
    CHECK(!change(Type::Unreliable, frame + 1, MAX_MEMBERS));                  // source
    CHECK(!change(Type::Unreliable, frame + 1, 0));                            // to itself
    CHECK(!change(Type::Unreliable, frame + 2, NO_AID));                       // target

    Packet large = packets[6];
    large.frame.data.assign(MAX_MESSAGE_SIZE, 1);
    CHECK(canDecode(encode(large)));
    large.frame.data.push_back(1);
    CHECK(encode(large).empty());
    large.frame.data.clear();
    CHECK(encode(large).empty());

    // Noise, and valid packets with some wrong bytes. What decode() takes, encode() takes too.
    std::mt19937 random(1);
    for (int i = 0; i < 200000; i++) {
        std::vector<uint8_t> data;
        if (i % 4 == 0) {
            data.resize(random() % 64);
            for (uint8_t& byte : data) {
                byte = static_cast<uint8_t>(random());
            }
        } else {
            data = encode(packets[random() % packets.size()]);
            for (int j = random() % 4; j >= 0; j--) {
                data[4 + random() % (data.size() - 4)] = static_cast<uint8_t>(random());
            }
            if (random() % 4 == 0) {
                data.resize(random() % (data.size() + 8));
            }
        }
        Packet packet;
        if (decode(data.data(), data.size(), packet)) {
            CHECK(!encode(packet).empty());
        }
    }
}

// --- reliable_channel.hpp ---

uint32_t getNumber(const Frame& frame) {
    uint32_t number = 0;
    std::memcpy(&number, frame.data.data(), sizeof(number));
    return number;
}

Frame makeNumber(uint32_t number) {
    Frame frame = makeFrame(Kind::User, 0, 1);
    frame.data.resize(sizeof(number));
    std::memcpy(frame.data.data(), &number, sizeof(number));
    return frame;
}

// Sends through a network that loses, repeats and reorders packets. Its time is not that of the computer.
void testReliableChannel() {
    ReliableChannel sender;
    ReliableChannel receiver;
    struct OnTheWay {
        uint32_t sequence;
        Frame frame;
    };
    std::multimap<int64_t, OnTheWay> there;
    std::multimap<int64_t, std::pair<uint32_t, uint32_t>> back;
    std::mt19937 random(2);
    constexpr uint32_t COUNT = 1000;
    uint32_t queued = 0;
    uint32_t arrived = 0;
    int resent = 0;
    int64_t now = 0;
    for (; now < 600000 && (arrived < COUNT || sender.getWaiting() > 0); now += 10) {
        for (int i = 0; i < 3 && queued < COUNT; i++) {
            CHECK(sender.queue(makeNumber(queued++)));
        }
        for (const ReliableChannel::Outgoing& outgoing : sender.collect(now)) {
            resent += outgoing.tries > 1 ? 1 : 0;
            for (int copies = random() % 10 < 3 ? 0 : 1 + random() % 2; copies > 0; copies--) {
                there.insert({now + 20 + static_cast<int64_t>(random() % 100), {outgoing.sequence, *outgoing.frame}});
            }
        }
        while (!there.empty() && there.begin()->first <= now) {
            receiver.receive(there.begin()->second.sequence, there.begin()->second.frame);
            there.erase(there.begin());
            Frame frame;
            while (receiver.pop(frame)) {
                CHECK(getNumber(frame) == arrived);
                arrived++;
            }
            if (random() % 10 >= 3) {
                back.insert({now + 20 + static_cast<int64_t>(random() % 100), {receiver.getAck(), receiver.getAckBits()}});
            }
        }
        while (!back.empty() && back.begin()->first <= now) {
            sender.handleAck(back.begin()->second.first, back.begin()->second.second, now);
            back.erase(back.begin());
        }
    }
    CHECK(arrived == COUNT && sender.getWaiting() == 0);
    CHECK(resent > 0);
    CHECK(sender.getRoundTrip() >= 40 && sender.getRoundTrip() < 1000);

    // Numbers out of any order
    ReliableChannel channel;
    CHECK(channel.receive(1, makeNumber(1)) == ReliableChannel::Received::New);
    CHECK(channel.receive(1, makeNumber(1)) == ReliableChannel::Received::Again);
    CHECK(channel.receive(ReliableChannel::WINDOW, makeNumber(0)) == ReliableChannel::Received::OutOfWindow);
    CHECK(channel.receive(0x7FFFFFFF, makeNumber(0)) == ReliableChannel::Received::OutOfWindow);
    // From half of all numbers on it is an old one, which is not delivered either
    CHECK(channel.receive(0x80000000, makeNumber(0)) == ReliableChannel::Received::Again);
    Frame frame;
    CHECK(!channel.pop(frame));
    CHECK(channel.receive(0, makeNumber(0)) == ReliableChannel::Received::New);
    CHECK(channel.pop(frame) && getNumber(frame) == 0);
    CHECK(channel.pop(frame) && getNumber(frame) == 1);
    CHECK(!channel.pop(frame));
    CHECK(channel.receive(0, makeNumber(0)) == ReliableChannel::Received::Again);
    CHECK(channel.getAck() == 2 && channel.getAckBits() == 0);

    // An answer to what was never sent
    CHECK(channel.queue(makeNumber(5)));
    channel.collect(0);
    channel.handleAck(100, 0xFFFFFFFF, 10);
    channel.handleAck(0xFFFFFFFF, 0xFFFFFFFF, 10);
    CHECK(channel.getWaiting() == 1);
    channel.handleAck(1, 0, 10);
    CHECK(channel.getWaiting() == 0);

    // Nobody answers: only the window is on the way, and the queue has an end
    size_t count = 0;
    while (channel.queue(makeNumber(0))) {
        count++;
    }
    CHECK(count == ReliableChannel::MAX_WAITING);
    CHECK(channel.collect(1000).size() == ReliableChannel::WINDOW);
    CHECK(channel.collect(1000).empty());
}

// --- session.hpp ---

void sleep(int milliseconds) { std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds)); }

bool waitFor(const std::function<bool()>& condition, int milliseconds = 10000) {
    for (int i = 0; i < milliseconds / 5; i++) {
        if (condition()) {
            return true;
        }
        sleep(5);
    }
    return condition();
}

uint16_t findFreePort() {
    UdpSocket socket;
    return socket.open(0) ? socket.getPort() : 0;
}

struct Member {
    Session session;
    std::vector<Event> events;
    bool accepts = true;

    void poll() {
        Event event;
        while (session.poll(event)) {
            if (event.type == Event::Type::JoinRequest) {
                session.answer(event.request, accepts);
            }
            events.push_back(event);
        }
    }
    int count(Event::Type type) const {
        int result = 0;
        for (const Event& event : events) {
            result += event.type == type ? 1 : 0;
        }
        return result;
    }
    const Event* find(Event::Type type) const {
        for (const Event& event : events) {
            if (event.type == type) {
                return &event;
            }
        }
        return nullptr;
    }
};

// The timeout is long, as a busy computer may stop the threads for seconds
bool open(Member& member, uint16_t port, int timeout = 15000) {
    Session::Options options;
    options.discovery = Discovery::Address;
    options.host = "127.0.0.1";
    options.port = port;
    options.timeout = timeout;
    return member.session.open(options);
}

bool enter(Member& guest, Member& host) {
    guest.session.setSearching(true);
    if (!waitFor([&] { return !guest.session.getRooms().empty(); })) {
        return false;
    }
    const uint8_t data[USER_DATA_SIZE] = {1, 2, 3, 4};
    guest.events.clear();
    if (!guest.session.join(guest.session.getRooms()[0].id, data)) {
        return false;
    }
    return waitFor([&] {
        host.poll();
        guest.poll();
        return guest.find(Event::Type::Connected) != nullptr || guest.find(Event::Type::ConnectFailed) != nullptr;
    });
}

// Numbers of the messages from `aid`
std::vector<uint32_t> getMessages(const Member& member, uint8_t aid) {
    std::vector<uint32_t> numbers;
    for (const Event& event : member.events) {
        if (event.type == Event::Type::Message && event.aid == aid && event.data.size() == 4) {
            uint32_t number;
            std::memcpy(&number, event.data.data(), 4);
            numbers.push_back(number);
        }
    }
    return numbers;
}

void testRoom() {
    const uint16_t port = findFreePort();
    Member host;
    Member guests[2];
    // Every fifth packet gets lost, in all directions
    for (Member* member : {&host, &guests[0], &guests[1]}) {
        auto number = std::make_shared<std::atomic<int>>(0);
        member->session.setSendFilter([number](const Packet&) { return ++*number % 5 != 0; });
        CHECK(open(*member, port));
    }
    CHECK(!host.session.send(1, "abcd", 4, true)); // nobody is there
    CHECK(host.session.host(makeRoom()));
    CHECK(!host.session.host(makeRoom())); // one is enough
    CHECK(host.session.isRoomEmpty());

    CHECK(enter(guests[0], host));
    const std::vector<RoomInfo> rooms = guests[0].session.getRooms();
    CHECK(rooms.size() == 1 && rooms[0].name == u"Zael" && rooms[0].mode == 2 && rooms[0].id != makeRoom().id);
    const Event* request = host.find(Event::Type::JoinRequest);
    CHECK(request != nullptr && request->userData[0] == 1 && request->userData[3] == 4);
    const Event* connected = guests[0].find(Event::Type::Connected);
    CHECK(connected != nullptr && connected->aid == 1 && connected->hostAid == 0 && connected->members == 0b11);
    CHECK(waitFor([&] {
        host.poll();
        return host.count(Event::Type::PeerJoined) == 1;
    }));

    CHECK(enter(guests[1], host));
    connected = guests[1].find(Event::Type::Connected);
    CHECK(connected != nullptr && connected->aid == 2 && connected->members == 0b111);
    CHECK(waitFor([&] {
        host.poll();
        guests[0].poll();
        return host.count(Event::Type::PeerJoined) == 2 && guests[0].count(Event::Type::PeerJoined) == 1;
    }));

    // Everybody to everybody, the guests through the host
    Member* members[] = {&host, &guests[0], &guests[1]};
    constexpr uint32_t COUNT = 200;
    for (uint32_t i = 0; i < COUNT; i++) {
        for (uint8_t from = 0; from < 3; from++) {
            for (uint8_t to = 0; to < 3; to++) {
                CHECK(members[from]->session.send(to, &i, sizeof(i), true) == (from != to));
            }
        }
        if (i % 10 == 0) {
            sleep(1);
        }
    }
    CHECK(waitFor([&] {
        bool isDone = true;
        for (uint8_t to = 0; to < 3; to++) {
            members[to]->poll();
            for (uint8_t from = 0; from < 3; from++) {
                isDone = isDone && (from == to || getMessages(*members[to], from).size() >= COUNT);
            }
        }
        return isDone;
    }, 30000));
    std::vector<uint32_t> expected;
    for (uint32_t i = 0; i < COUNT; i++) {
        expected.push_back(i);
    }
    for (uint8_t to = 0; to < 3; to++) {
        for (uint8_t from = 0; from < 3; from++) {
            CHECK(from == to || getMessages(*members[to], from) == expected);
        }
    }
    CHECK(host.session.getStats().resent > 0);

    // Unreliable ones: most arrive, none twice
    for (Member* member : members) {
        member->events.clear();
    }
    for (uint32_t i = 0; i < 100; i++) {
        CHECK(guests[0].session.send(2, &i, sizeof(i), false));
        sleep(1);
    }
    CHECK(waitFor([&] {
        guests[1].poll();
        return getMessages(guests[1], 1).size() >= 40;
    }));
    sleep(100);
    guests[1].poll();
    const std::vector<uint32_t> unreliable = getMessages(guests[1], 1);
    CHECK(unreliable.size() < 100);
    for (size_t i = 1; i < unreliable.size(); i++) {
        CHECK(unreliable[i] > unreliable[i - 1]);
    }

    // Wrong targets and sizes
    const std::vector<uint8_t> large(MAX_MESSAGE_SIZE + 1);
    CHECK(!host.session.send(5, "a", 1, true));
    CHECK(!host.session.send(200, "a", 1, true));
    CHECK(!host.session.send(1, "a", 0, true));
    CHECK(!host.session.send(1, large.data(), large.size(), true));
    CHECK(host.session.send(1, large.data(), MAX_MESSAGE_SIZE, true));
    CHECK(host.session.canSendReliable(1) && !host.session.canSendReliable(5) && !host.session.canSendReliable(255));

    CHECK(waitFor([&] {
        guests[1].session.ping(1);
        sleep(5);
        guests[1].poll();
        return guests[1].find(Event::Type::Pong) != nullptr;
    }));
    CHECK(guests[1].find(Event::Type::Pong)->aid == 1 && guests[1].find(Event::Type::Pong)->milliseconds < 10000);

    // A guest leaves, the others notice
    const auto leaveTime = std::chrono::steady_clock::now();
    guests[0].session.leave();
    CHECK(guests[0].session.getStats().members == 0);
    CHECK(waitFor([&] {
        host.poll();
        guests[1].poll();
        return host.count(Event::Type::PeerLeft) == 1 && guests[1].count(Event::Type::PeerLeft) == 1;
    }));
    CHECK(host.session.getStats().members == 0b101 && guests[1].session.getStats().members == 0b101);
    CHECK(!host.session.send(1, "a", 1, true));

    // It comes back with another number, as the old one has just been used
    CHECK(enter(guests[0], host));
    connected = guests[0].find(Event::Type::Connected);
    // That pause lasts three seconds, which may have passed on a busy computer
    const bool isPauseOver = std::chrono::steady_clock::now() - leaveTime >= std::chrono::milliseconds(2900);
    CHECK(connected != nullptr && (connected->aid == 3 || (isPauseOver && connected->aid == 1)));

    // The host is gone, and with it the room
    host.session.leave();
    CHECK(waitFor([&] {
        guests[0].poll();
        guests[1].poll();
        return guests[0].count(Event::Type::HostLost) == 1 && guests[1].count(Event::Type::HostLost) == 1;
    }));
    CHECK(guests[0].session.getStats().members == 0);
}

// Two that have nothing to say stay together, though only every eighth packet arrives
void testIdle() {
    const uint16_t port = findFreePort();
    Member host;
    Member guest;
    auto isBad = std::make_shared<std::atomic<bool>>(false);
    for (Member* member : {&host, &guest}) {
        auto number = std::make_shared<std::atomic<int>>(0);
        member->session.setSendFilter([number, isBad](const Packet&) { return !*isBad || ++*number % 8 == 0; });
        CHECK(open(*member, port, 6000)); // one arrives every two seconds, the rest is for a busy computer
    }
    CHECK(host.session.host(makeRoom()));
    CHECK(enter(guest, host));
    CHECK(waitFor([&] {
        host.poll();
        return host.count(Event::Type::PeerJoined) == 1;
    }));
    *isBad = true;
    CHECK(!waitFor([&] {
        host.poll();
        guest.poll();
        return guest.count(Event::Type::HostLost) > 0 || host.count(Event::Type::PeerLeft) > 0;
    }, 8000));
    CHECK(host.session.getStats().members == 0b11 && guest.session.getStats().members == 0b11);
}

void testRefusal() {
    const uint16_t port = findFreePort();
    Member host;
    Member guest;
    Member other;
    CHECK(open(host, port) && open(guest, port) && open(other, port));
    RoomInfo room = makeRoom();
    room.maxMembers = 2;
    CHECK(host.session.host(room));

    // The port is taken
    CHECK(!other.session.host(room));

    const auto getReason = [&](Member& member) {
        CHECK(enter(member, host));
        const Event* failed = member.find(Event::Type::ConnectFailed);
        CHECK(failed != nullptr);
        return failed != nullptr ? failed->reason : FailReason::Disconnected;
    };
    host.accepts = false;
    CHECK(getReason(guest) == FailReason::Refused);
    host.accepts = true;
    host.session.setRoomOpen(false);
    CHECK(getReason(guest) == FailReason::Closed);
    host.session.setRoomOpen(true);
    CHECK(enter(guest, host) && guest.find(Event::Type::Connected) != nullptr);
    CHECK(getReason(other) == FailReason::Full);

    // The host sends somebody away
    host.session.kick(1);
    CHECK(waitFor([&] {
        host.poll();
        guest.poll();
        return guest.count(Event::Type::HostLost) == 1 && host.count(Event::Type::PeerLeft) == 1;
    }));

    // The room that the guest has found is not there any more
    CHECK(waitFor([&] { return !guest.session.getRooms().empty(); }));
    const uint64_t old = guest.session.getRooms()[0].id;
    host.session.leave();
    CHECK(host.session.host(room));
    const uint8_t data[USER_DATA_SIZE] = {};
    guest.events.clear();
    if (guest.session.join(old, data)) {
        CHECK(waitFor([&] {
            guest.poll();
            return guest.find(Event::Type::ConnectFailed) != nullptr;
        }));
        CHECK(guest.find(Event::Type::ConnectFailed)->reason == FailReason::NoRoom);
    }
    CHECK(!guest.session.join(12345, data));
}

// The network is gone without a word
void testTimeout() {
    const uint16_t port = findFreePort();
    Member host;
    Member guest;
    auto isCut = std::make_shared<std::atomic<bool>>(false);
    for (Member* member : {&host, &guest}) {
        member->session.setSendFilter([isCut](const Packet&) { return !*isCut; });
        CHECK(open(*member, port));
    }
    CHECK(host.session.host(makeRoom()));
    CHECK(enter(guest, host));
    CHECK(waitFor([&] {
        host.poll();
        return host.count(Event::Type::PeerJoined) == 1;
    }));

    *isCut = true;
    host.session.setTimeout(2000);
    guest.session.setTimeout(2000);
    CHECK(waitFor([&] {
        host.poll();
        guest.poll();
        return host.count(Event::Type::PeerLeft) == 1 && guest.count(Event::Type::HostLost) == 1;
    }));
}

// Somebody who is in no room sends all kinds of packets to the host
void testStranger() {
    const uint16_t port = findFreePort();
    Member host;
    Member guest;
    CHECK(open(host, port) && open(guest, port));
    CHECK(host.session.host(makeRoom()));
    CHECK(enter(guest, host));

    UdpSocket stranger;
    CHECK(stranger.open(0));
    const Address address = {LOOPBACK_IP, port};
    std::mt19937 random(3);
    std::vector<Packet> packets = makePackets();
    for (int i = 0; i < 2000; i++) {
        std::vector<uint8_t> data;
        if (i % 2 == 0) {
            data.resize(1 + random() % (MAX_PACKET_SIZE + 100));
            for (uint8_t& byte : data) {
                byte = static_cast<uint8_t>(random());
            }
        } else {
            data = encode(packets[random() % packets.size()]);
        }
        stranger.send(address, data.data(), data.size());
        if (i % 50 == 0) {
            sleep(1);
        }
    }
    // An answer is never larger than the question, and only a Join with the right cookie counts
    uint8_t buffer[MAX_PACKET_SIZE];
    Address from;
    sleep(100);
    while (stranger.receive(from, buffer, sizeof(buffer)) != 0) {
    }
    const uint64_t roomId = host.session.getRoomId();
    Packet join;
    join.type = Type::Join;
    join.nonce = 1;
    join.roomId = roomId;
    join.cookie = 12345;
    const std::vector<uint8_t> data = encode(join);
    CHECK(data.size() == REQUEST_SIZE);
    stranger.send(address, data.data(), data.size());
    size_t size = 0;
    CHECK(waitFor([&] { return (size = stranger.receive(from, buffer, sizeof(buffer))) != 0; }));
    Packet answer;
    CHECK(size <= data.size() && decode(buffer, size, answer) && answer.type == Type::Challenge);

    host.poll();
    guest.poll();
    CHECK(host.count(Event::Type::JoinRequest) == 1 && host.count(Event::Type::Message) == 0);
    CHECK(host.session.getStats().members == 0b11 && host.session.getStats().rejected > 100);
    const uint32_t number = 7;
    CHECK(guest.session.send(0, &number, sizeof(number), true));
    CHECK(waitFor([&] {
        host.poll();
        return getMessages(host, 1) == std::vector<uint32_t>{7};
    }));
}

// --- Rooms again, with requests that no Session would send ---

struct Stranger {
    UdpSocket socket;
    Address host;
    uint64_t cookie = 0;

    explicit Stranger(uint16_t port) : host{LOOPBACK_IP, port} { CHECK(socket.open(0)); }

    void send(const Packet& packet) {
        const std::vector<uint8_t> data = encode(packet);
        CHECK(!data.empty() && socket.send(host, data.data(), data.size()));
    }
    bool receive(Packet& packet, int milliseconds = 10000) {
        std::vector<uint8_t> buffer(MAX_PACKET_SIZE);
        Address from;
        size_t size = 0;
        return waitFor([&] { return (size = socket.receive(from, buffer.data(), buffer.size())) != 0; },
                       milliseconds) &&
               decode(buffer.data(), size, packet);
    }
    // Proves its address, as a guest does. The answer comes later.
    void join(uint64_t roomId, uint64_t nonce) {
        Packet packet;
        packet.type = Type::Join;
        packet.nonce = nonce;
        packet.roomId = roomId;
        send(packet);
        Packet answer;
        CHECK(receive(answer) && answer.type == Type::Challenge && answer.nonce == nonce);
        packet.cookie = answer.cookie;
        send(packet);
    }
};

// The next request that waits for an answer, 0 if there is none
uint32_t getRequest(Session& session, int milliseconds = 10000) {
    uint32_t request = 0;
    waitFor([&] {
        Event event;
        while (request == 0 && session.poll(event)) {
            request = event.type == Event::Type::JoinRequest ? event.request : 0;
        }
        return request != 0;
    }, milliseconds);
    return request;
}

void testRequests() {
    const uint16_t port = findFreePort();
    Member host;
    CHECK(open(host, port));
    CHECK(host.session.host(makeRoom()));
    const uint64_t roomId = host.session.getRoomId();
    Packet answer;

    // Those that were refused do not keep others out
    for (uint64_t i = 0; i < 20; i++) {
        Stranger stranger(port);
        stranger.join(roomId, i + 1);
        const uint32_t request = getRequest(host.session);
        CHECK(request != 0);
        host.session.answer(request, false);
        CHECK(stranger.receive(answer) && answer.type == Type::Reject && answer.reason == RejectReason::Refused);
    }
    CHECK(host.session.isRoomEmpty());

    // Only the last request of an address counts, and it takes one place
    Stranger stranger(port);
    for (uint64_t nonce = 1; nonce <= 20; nonce++) {
        stranger.join(roomId, nonce);
    }
    Packet join;
    join.type = Type::Join;
    join.nonce = 21;
    join.roomId = roomId;
    stranger.send(join); // the answer shows that the host has seen all those before
    CHECK(stranger.receive(answer) && answer.type == Type::Challenge);
    const uint32_t request = getRequest(host.session);
    CHECK(request != 0 && getRequest(host.session, 50) == 0);
    host.session.answer(request, true);
    CHECK(stranger.receive(answer) && answer.type == Type::Accept && answer.nonce == 20);

    // The room is closed between a request and its answer, or gets full
    Stranger second(port);
    second.join(roomId, 1);
    const uint32_t late = getRequest(host.session);
    host.session.setRoomOpen(false);
    host.session.answer(late, true);
    CHECK(second.receive(answer) && answer.type == Type::Reject && answer.reason == RejectReason::Closed);
    host.session.setRoomOpen(true);
    second.join(roomId, 2);
    const uint32_t surplus = getRequest(host.session);
    RoomInfo room = makeRoom();
    room.maxMembers = 2;
    host.session.updateRoom(room);
    host.session.answer(surplus, true);
    CHECK(second.receive(answer) && answer.type == Type::Reject && answer.reason == RejectReason::Full);
}

// Two guests are let in before either has answered: each hears of the other once
void testJoinTogether() {
    const uint16_t port = findFreePort();
    Member host;
    Member guests[2];
    auto isHeld = std::make_shared<std::atomic<bool>>(true);
    CHECK(open(host, port));
    for (Member& guest : guests) {
        guest.session.setSendFilter([isHeld](const Packet& packet) { return !*isHeld || packet.type != Type::Ack; });
        CHECK(open(guest, port));
    }
    CHECK(host.session.host(makeRoom()));
    CHECK(enter(guests[0], host) && enter(guests[1], host));
    CHECK(host.count(Event::Type::PeerJoined) == 0);
    *isHeld = false;
    CHECK(waitFor([&] {
        host.poll();
        guests[0].poll();
        guests[1].poll();
        return host.count(Event::Type::PeerJoined) == 2 && guests[0].count(Event::Type::PeerJoined) == 1 &&
               guests[1].count(Event::Type::PeerJoined) == 1;
    }));
    // The messages come in order, so a second notice would be here before this one
    const uint32_t number = 1;
    CHECK(host.session.send(1, &number, 4, true) && host.session.send(2, &number, 4, true));
    for (Member& guest : guests) {
        CHECK(waitFor([&] {
            guest.poll();
            return !getMessages(guest, 0).empty();
        }));
        CHECK(guest.session.getStats().members == 0b111 && guest.session.getStats().rejected == 0);
    }
}

// Whoever asks in the name of somebody else does not make the host send more than that
void testQueries() {
    const uint16_t port = findFreePort();
    Member host;
    CHECK(open(host, port));
    host.session.setSearching(true);
    CHECK(host.session.host(makeRoom()));
    Stranger stranger(port);
    Packet query;
    query.type = Type::Query;
    query.nonce = 1;
    query.sender = 2; // it has a room, too
    Packet answer;
    stranger.send(query);
    CHECK(stranger.receive(answer) && answer.type == Type::Query && answer.sender == host.session.getRoomId());
    stranger.send(query);
    CHECK(stranger.receive(answer) && answer.type == Type::Advert && answer.nonce == 1);
    CHECK(!stranger.receive(answer, 1500));
}

// --- MP/func_client_update.h ---

void testClientUpdate() {
    using Player = atn::net::Manager::Player;
    MP::func_client_update message;
    Player player = Player();
    player.mId = 3;
    player.mProfile = 12345;
    player.mExp = 678;
    wcscpy(player.mName, L"Zael");
    char data[52];
    message.Serialize(reinterpret_cast<atn::net::FuncMessagePayload*>(data), &player);

    Player copy = Player();
    char* cursor = data;
    CHECK(message.Deserialize(&copy, 51, &cursor, 1) == 52 && cursor == data + 52 && copy.mId == 0xFF);
    cursor = data;
    CHECK(message.Deserialize(&copy, 52, &cursor, 1) == 52 && cursor == data + 52);
    CHECK(copy.mId == 3 && copy.mProfile == 12345 && copy.mExp == 678 && std::wstring(copy.mName) == L"Zael");
    cursor = nullptr;
    CHECK(message.Deserialize(&copy, 52, &cursor, 1) == 52 && cursor == nullptr);
    CHECK(message.Deserialize(&copy, 52, nullptr, 1) == 52);
}

void testSockets() {
    CHECK(makeRandom() != makeRandom());
    UdpSocket first;
    UdpSocket second;
    CHECK(first.open(0) && first.isOpen());
    CHECK(!second.open(first.getPort()) && !second.isOpen() && second.getPort() == 0 && second.getError() != 0);
    uint32_t ip = 0;
    CHECK(parseIp("192.168.0.1", ip) && ip == 0xC0A80001);
    for (const char* text : {"", "1.2.3", "1.2.3.4.5", "256.1.1.1", "a.b.c.d", "localhost", "1.2.3.4 "}) {
        CHECK(!parseIp(text, ip));
    }
    CHECK(toString({0x7F000001, 45200}) == "127.0.0.1:45200");
    Resolver resolver;
    CHECK(!resolver.isStarted());
    resolver.start("localhost");
    CHECK(waitFor([&] { return resolver.isDone(); }, 10000));
    CHECK(resolver.getIp() == LOOPBACK_IP);
}

// --- tns/net_dwc.hpp ---

struct Game {
    int logins = 0;
    int connections = 0;
    int errors = 0;
    int closed = 0;
    std::vector<std::vector<u8>> messages;
};

void onLogin(int error, int, void* param) { static_cast<Game*>(param)->logins += error == 0 ? 1 : 0; }

void onMatched(int error, BOOL, BOOL, BOOL, int, void* param) {
    Game* game = static_cast<Game*>(param);
    (error == 0 ? game->connections : game->errors)++;
}

void onClosed(int, BOOL, BOOL, u8, int, void* param) { static_cast<Game*>(param)->closed++; }

void onReceive(u8, u8* data, int size, void* param) {
    static_cast<Game*>(param)->messages.emplace_back(data, data + size);
}

// The game as a host, the other console is only a Session
void testGameHost() {
    using namespace tns::dwc;
    Game game;
    const auto process = [&](const std::function<bool()>& condition) {
        return waitFor([&] {
            ProcessFriendsMatch();
            return condition();
        });
    };
    CHECK(LoginAsync(L"\x07" L"Cali\x7F" L"sta\xD800", nullptr, onLogin, &game));
    CHECK(game.logins == 0); // callbacks only come from ProcessFriendsMatch
    CHECK(process([&] { return game.logins == 1; }));
    // Without a room there are no consoles
    u8 none = 0;
    u8* aids = &none;
    CHECK(GetMyAID() == NO_AID && GetNumConnectionHost() == 0 && GetAIDList(&aids) == 0 && aids == &none);

    CHECK(SetupGameServer(2, 6, onMatched, &game, nullptr, nullptr, nullptr, nullptr, nullptr));
    CHECK(SetOwnStatusString("1,2,Calista,1,6,000"));
    SetConnectionClosedCallback(onClosed, &game);
    SetUserRecvCallback(onReceive, &game);
    CHECK(GetMyAID() == 0 && GetServerAID() == 0 && GetNumConnectionHost() == 1 && !IsValidAID(0) && !IsValidAID(1));
    CHECK(GetAIDList(&aids) == 1 && aids[0] == 0);
    CHECK(!SendReliable(1, "a", 1));

    Member guest;
    CHECK(open(guest, static_cast<uint16_t>(tns::config::getMultiplayer().port)));
    guest.session.setSearching(true);
    CHECK(waitFor([&] { return !guest.session.getRooms().empty(); }));
    const RoomInfo room = guest.session.getRooms().at(0);
    CHECK(room.name == u"Calista" && room.status == 1 && room.mode == 2 && !room.isForAnybody && room.isOpen);
    const uint8_t data[USER_DATA_SIZE] = {};
    CHECK(guest.session.join(room.id, data));
    CHECK(process([&] { return game.connections == 1; }));
    CHECK(IsValidAID(1) && GetNumConnectionHost() == 2);
    CHECK(tns::net::getStatus().members == 2);

    CHECK(SendReliable(1, "hello", 5));
    CHECK(!SendReliable(1, "hello", -1));
    CHECK(waitFor([&] {
        guest.poll();
        return guest.count(Event::Type::Message) == 1;
    }));
    CHECK(guest.session.send(0, "answer", 6, true));
    CHECK(process([&] { return game.messages.size() == 1; }));
    CHECK(game.messages.at(0) == std::vector<u8>({'a', 'n', 's', 'w', 'e', 'r'}));

    guest.session.leave();
    CHECK(process([&] { return game.closed == 1; }));
    CHECK(!IsValidAID(1) && GetNumConnectionHost() == 1);
    CloseAllConnectionsHard();
}

// The game as a guest
void testGameGuest() {
    using namespace tns::dwc;
    Game game;
    Member host;
    CHECK(open(host, static_cast<uint16_t>(tns::config::getMultiplayer().port)));
    CHECK(host.session.host(makeRoom(u"Syrenne")));
    CHECK(LoginAsync(L"Yurick", nullptr, onLogin, &game));
    Room room;
    CHECK(waitFor([&] {
        ProcessFriendsMatch();
        updateRooms();
        return getRoom(0, room);
    }));
    CHECK(std::wstring(room.name) == L"Syrenne" && room.members == 1 && room.maxMembers == 6 && room.mode == 2);
    CHECK(!getRoom(1, room) && !getRoom(-1, room) && !getRoom(MAX_ROOMS, room));

    CHECK(ConnectToGameServerAsync(2, 0, onMatched, &game, nullptr, nullptr, nullptr, nullptr, nullptr));
    CHECK(waitFor([&] {
        host.poll();
        ProcessFriendsMatch();
        return game.connections == 1;
    }));
    CHECK(GetMyAID() == 1 && GetServerAID() == 0 && IsValidAID(0));
    CloseAllConnectionsHard();
    CHECK(GetServerAID() == NO_AID && GetMyAID() == NO_AID && !IsValidAID(0));

    // A room that is not there
    CHECK(ConnectToGameServerAsync(2, 5, onMatched, &game, nullptr, nullptr, nullptr, nullptr, nullptr));
    CHECK(waitFor([&] {
        ProcessFriendsMatch();
        return game.errors == 1;
    }));
}

void testGame() {
    tns::config::Config config;
    tns::config::set(config);
    CHECK(!tns::dwc::start() && !tns::dwc::isActive());
    CHECK(std::string(tns::net::getStateName(tns::net::getStatus().state)) == "off");

    config.multiplayer.mode = tns::config::MultiplayerMode::Direct;
    config.multiplayer.host = "127.0.0.1";
    config.multiplayer.port = findFreePort();
    tns::config::set(config);
    CHECK(tns::dwc::start() && tns::dwc::isActive());
    testGameHost();
    tns::dwc::stop();
    CHECK(!tns::dwc::isActive());

    CHECK(tns::dwc::start());
    testGameGuest();
    tns::net::shutdown();
    CHECK(!tns::dwc::isActive());
    tns::config::set(tns::config::Config());
}

} // namespace

void tns_tests::testNet() {
    testPackets();
    testMalformedPackets();
    testReliableChannel();
    testSockets();
    testRoom();
    testIdle();
    testRefusal();
    testTimeout();
    testStranger();
    testRequests();
    testJoinTogether();
    testQueries();
    testClientUpdate();
    testGame();
}
