// The multiplayer over a server for Nintendo WFC (tns/wfc.h): names of the server, the identity of the console, and the
// sockets of the console over the loopback address of this computer.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include "test.hpp"

#include "../src/tns/net/host_socket.hpp"

#include "ncdsystem.h"
#include "revoex/NWC24UserId.h"

#include <revolution/OS.h>
#include <revolution/SC.h>
#include <revolution/SO.h>

#include <tns/config.hpp>
#include <tns/net_dwc.hpp>
#include <tns/net_status.hpp>
#include <tns/wfc.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

using namespace tns;

namespace {

namespace stdfs = std::filesystem;

void setVariable(const char* name, const std::string& value) {
#ifdef _WIN32
    _putenv_s(name, value.c_str());
#else
    if (value.empty()) {
        unsetenv(name);
    } else {
        setenv(name, value.c_str(), 1);
    }
#endif
}

void writeFile(const stdfs::path& path, const std::string& data) {
    stdfs::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary);
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
}

void* allocate(u32, s32 size) { return std::malloc(static_cast<size_t>(size)); }
void release(u32, void* data, s32) { std::free(data); }

void setMode(config::MultiplayerMode mode, const std::string& server = "", const std::string& nand = "") {
    config::Config config;
    config.multiplayer.mode = mode;
    config.multiplayer.wfcServer = server;
    config.multiplayer.wfcNandDir = nand;
    config::set(config);
}

void testDomains() {
    CHECK(wfc::replaceDomain("naswii.nintendowifi.net", "example.org") == "naswii.example.org");
    CHECK(wfc::replaceDomain("laststorywii.ms5.gs.NintendoWiFi.net", "wiimmfi.de") == "laststorywii.ms5.gs.wiimmfi.de");
    CHECK(wfc::replaceDomain("nintendowifi.net", "a.b") == "a.b");
    CHECK(wfc::replaceDomain("notnintendowifi.net", "a.b").empty());
    CHECK(wfc::replaceDomain("nintendowifi.net.example.org", "a.b").empty());
    CHECK(wfc::replaceDomain("example.org", "a.b").empty());
    CHECK(wfc::replaceDomain("", "a.b").empty());
}

void testIdentity() {
    for (uint64_t random : {0ull, 1ull, 0x123456789ABCDEF0ull, ~0ull, 0x00000000FFFFFFFFull, 0xDEADBEEFull}) {
        const wfc::Identity made = wfc::makeIdentity(random, random ^ 0x5555);
        CHECK(made.hasMac && made.mac[0] == 0x00 && made.mac[1] == 0x17 && made.mac[2] == 0xAB);
        CHECK(made.serial <= 999999999);
        CHECK(made.friendCode <= 9999999999999999ull);
        CHECK(NWC24iCheckUserIdCRC(made.friendCode) == NWC24_OK);
        CHECK(NWC24iCheckUserIdCRC(made.friendCode ^ 0x10) != NWC24_OK);

        wfc::Identity read;
        CHECK(wfc::parseIdentity(wfc::writeIdentity(made), read));
        CHECK(std::memcmp(read.mac, made.mac, sizeof(read.mac)) == 0);
        CHECK(read.productCode == "LU" && read.serial == made.serial && read.friendCode == made.friendCode);
    }
    wfc::Identity identity;
    CHECK(!wfc::parseIdentity("", identity));
    CHECK(!wfc::parseIdentity("mac = 00:17:ab:01:02:03\n", identity));
    CHECK(!wfc::parseIdentity("mac = zz\nproduct_code = LU\nserial = 1\nfriend_code = 1\n", identity));
    CHECK(!wfc::parseIdentity("mac = 01:17:ab:01:02:03\nproduct_code = LU\nserial = 1\nfriend_code = 1\n", identity));
    CHECK(!wfc::parseIdentity("mac = 00:17:ab:01:02:03\nproduct_code = L&U\nserial = 1\nfriend_code = 1\n", identity));
}

// Made up here: the layout of Dolphin's folder without anything of a real console
void testNand(const stdfs::path& root) {
    const stdfs::path nand = root / "User" / "Wii";
    wfc::Identity identity;
    CHECK(!wfc::readNand(nand.u8string(), identity));

    std::string setting = "AREA=USA\r\nMODEL=RVL-001(USA)\r\nCODE=LU\r\nSERNO=123456789\r\nGAME=US\r\n";
    setting.resize(0x100, '\0');
    u32 key = 0x73B5DBFA;
    for (char& c : setting) {
        c = static_cast<char>(c ^ static_cast<char>(key & 0xFF));
        key = key << 1 | key >> 31;
    }
    writeFile(nand / "title" / "00000001" / "00000002" / "data" / "setting.txt", setting);
    CHECK(wfc::readNand(nand.u8string(), identity));
    CHECK(identity.productCode == "LU" && identity.serial == 123456789 && identity.hasSerial);
    CHECK(!identity.hasMac && identity.friendCode == 0 && identity.userId == 0);

    writeFile(root / "User" / "Config" / "Dolphin.ini", "[Core]\nWirelessMac = 00:00:00:00:00:01\n[General]\r\n"
                                                         "WirelessMac = 00:17:ab:99:88:77\r\n");
    std::string message("WcCf\0\0\0\x08\0\x03\xDC\x8A\x5B\x11\x22\x33", 16);
    message.resize(0x400, '\0');
    writeFile(nand / "shared2" / "wc24" / "nwc24msg.cfg", message);
    std::string user("\0\0\x01\x02\x03\x04\x05\x06", 8);
    user.resize(32, '\0');
    writeFile(nand / "shared2" / "DWC_AUTHDATA", user);
    CHECK(wfc::readNand(nand.u8string(), identity));
    CHECK(identity.hasMac && identity.mac[1] == 0x17 && identity.mac[5] == 0x77);
    CHECK(identity.friendCode == 0x0003DC8A5B112233ull);
    CHECK(identity.userId == 0x010203040506ull);

    // Files of wrong sizes are not used
    writeFile(nand / "shared2" / "DWC_AUTHDATA", "short");
    writeFile(nand / "title" / "00000001" / "00000002" / "data" / "setting.txt", std::string(0x101, 'x'));
    CHECK(wfc::readNand(nand.u8string(), identity));
    CHECK(identity.userId == 0 && !identity.hasSerial);
}

bool startSockets() {
    SOLibraryConfig library;
    library.alloc = &allocate;
    library.free = &release;
    CHECK(SOInit(&library) == SO_SUCCESS);
    return SOStartup() == SO_SUCCESS;
}

// Without a server everything is as on a console without a network, and nothing opens a socket.
void testOffline() {
    for (config::MultiplayerMode mode :
         {config::MultiplayerMode::Off, config::MultiplayerMode::Lan, config::MultiplayerMode::Direct,
          config::MultiplayerMode::Wfc}) { // without wfc_server
        setMode(mode);
        CHECK(!startSockets());
        CHECK(!tnsWfcIsActive() && !net::host_socket::isStarted());
        CHECK(SOSocket(SO_PF_INET, SO_SOCK_DGRAM, 0) == SO_ENETDOWN);
        CHECK(SOGetHostByName("127.0.0.1") == nullptr && SOGetHostID() == 0);
        CHECK(SOCleanup() == SO_EALREADY);
        CHECK(net::host_socket::getCounters().open == 0);
        u8 mac[6];
        CHECK(NCDiGetWirelessMacAddress(mac) != NCD_RESULT_SUCCESS);
        CHECK(SCGetProductCode() == nullptr);
        char buffer[128];
        const char* const url = "https://naswii.nintendowifi.net/ac";
        CHECK(tnsWfcGetUrl(url, buffer, sizeof(buffer)) == url);
        CHECK(SOFinish() == SO_SUCCESS);
    }
    CHECK(!net::getStatus().error.empty()); // of the last one
    // The native multiplayer is for the other modes only
    setMode(config::MultiplayerMode::Wiimmfi, "127.0.0.1");
    CHECK(!dwc::start());
    setMode(config::MultiplayerMode::Wfc, "127.0.0.1");
    CHECK(!dwc::start());
}

SOSockAddrIn makeAddress(u32 ip, u16 port) {
    SOSockAddrIn address;
    address.len = sizeof(address);
    address.family = SO_PF_INET;
    address.port = SOHtoNs(port);
    address.addr.addr = SOHtoNl(ip);
    return address;
}

// Waits up to 5 seconds for an event
int waitFor(int fd, int events) {
    SOPollFD entry = {fd, events, 0};
    CHECK(SOPoll(&entry, 1, OS_MSEC_TO_TICKS(5000)) == 1);
    return entry.revents;
}

void testPackets() {
    const int a = SOSocket(SO_PF_INET, SO_SOCK_DGRAM, 0);
    const int b = SOSocket(SO_PF_INET, SO_SOCK_DGRAM, 0);
    CHECK(a > 0 && b > 0 && a != b);
    // Has a port without bind()
    SOSockAddrIn address = makeAddress(0, 0);
    CHECK(SOGetSockName(a, &address) == SO_SUCCESS);
    CHECK(address.len == 8 && address.family == SO_PF_INET && address.port != 0);
    const u16 port = SONtoHs(address.port);
    // In memory the address is that of the network
    const SOSockAddrIn loopback = makeAddress(0x7F000001, port);
    const u8 expected[8] = {8, 2, static_cast<u8>(port >> 8), static_cast<u8>(port), 127, 0, 0, 1};
    CHECK(std::memcmp(&loopback, expected, sizeof(expected)) == 0);

    char data[16] = {};
    CHECK(SORecv(a, data, sizeof(data), 4) == SO_EAGAIN);
    SOPollFD none = {a, SO_POLLRDNORM, 0};
    CHECK(SOPoll(&none, 1, 0) == 0 && none.revents == 0);
    CHECK(SOSendTo(b, "hello", 5, 0, &loopback) == 5);
    CHECK((waitFor(a, SO_POLLRDNORM) & SO_POLLRDNORM) != 0);
    SOSockAddrIn from = makeAddress(0, 0);
    CHECK(SORecvFrom(a, data, sizeof(data), 2, &from) == 5); // stays there
    CHECK(SORecvFrom(a, data, 3, 0, &from) == 3 && std::memcmp(data, "hel", 3) == 0); // is cut
    CHECK(SONtoHl(from.addr.addr) == 0x7F000001);
    CHECK(SORecv(a, data, sizeof(data), 4) == SO_EAGAIN);

    CHECK(SOFcntl(a, SO_F_GETFL, 0) == 0 && SOFcntl(9999, SO_F_GETFL, 0) == SO_EBADF);
    CHECK(SOFcntl(a, SO_F_SETFL, SO_O_NONBLOCK) == 0 && SOFcntl(a, SO_F_GETFL, 0) == SO_O_NONBLOCK);
    CHECK(SORecv(a, data, sizeof(data), 0) == SO_EAGAIN);
    int size = 32768;
    CHECK(SOSetSockOpt(a, SO_SOL_SOCKET, SO_SO_RCVBUF, &size, sizeof(size)) == SO_SUCCESS);
    CHECK(SOSetSockOpt(a, SO_SOL_SOCKET, 0x4242, &size, sizeof(size)) == SO_ENOPROTOOPT);

    // A bad address, and a buffer that is none
    SOSockAddrIn bad = loopback;
    bad.family = 23;
    CHECK(SOSendTo(b, "x", 1, 0, &bad) == SO_EINVAL);
    CHECK(SORecv(a, nullptr, 4, 4) == SO_EINVAL);
    CHECK(SOClose(a) == SO_SUCCESS && SOClose(b) == SO_SUCCESS);
    CHECK(SOClose(a) == SO_EBADF && SOSend(a, "x", 1, 0) == SO_EBADF && SOClose(-1) == SO_EBADF && SOClose(9999) == SO_EBADF);
}

void testStreams() {
    const int server = SOSocket(SO_PF_INET, SO_SOCK_STREAM, 0);
    SOSockAddrIn address = makeAddress(0x7F000001, 0);
    CHECK(SOBind(server, &address) == SO_SUCCESS && SOListen(server, 2) == SO_SUCCESS);
    CHECK(SOGetSockName(server, &address) == SO_SUCCESS);

    // As GameSpy connects: without waiting
    const int client = SOSocket(SO_PF_INET, SO_SOCK_STREAM, 0);
    CHECK(SOFcntl(client, SO_F_SETFL, SO_O_NONBLOCK) == SO_SUCCESS);
    const int result = SOConnect(client, &address);
    CHECK(result == SO_SUCCESS || result == SO_EINPROGRESS);
    SOSockAddrIn from = makeAddress(0, 0);
    const int accepted = SOAccept(server, &from);
    CHECK(accepted > 0 && SONtoHl(from.addr.addr) == 0x7F000001);
    CHECK((waitFor(client, SO_POLLWRNORM) & (SO_POLLWRNORM | SO_POLLERR)) == SO_POLLWRNORM);

    CHECK(SOSend(client, "abc", 3, 0) == 3);
    char data[8] = {};
    CHECK(SORecv(accepted, data, sizeof(data), 0) == 3 && std::memcmp(data, "abc", 3) == 0);

    // Another thread ends a call that waits
    int waited = 1;
    std::thread waiting([&] { waited = SORecv(accepted, data, sizeof(data), 0); });
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(SOShutdown(accepted, 2) == SO_SUCCESS);
    waiting.join();
    CHECK(waited <= 0);
    CHECK(SOClose(accepted) == SO_SUCCESS);
    waitFor(client, SO_POLLRDNORM);
    CHECK(SORecv(client, data, sizeof(data), 0) == 0);
    CHECK(SOClose(client) == SO_SUCCESS && SOClose(server) == SO_SUCCESS);

    // Nobody listens there any more
    const int refused = SOSocket(SO_PF_INET, SO_SOCK_STREAM, 0);
    CHECK(SOFcntl(refused, SO_F_SETFL, SO_O_NONBLOCK) == SO_SUCCESS);
    if (SOConnect(refused, &address) == SO_EINPROGRESS) {
        SOPollFD entry = {refused, SO_POLLWRNORM, 0};
        CHECK(SOPoll(&entry, 1, OS_MSEC_TO_TICKS(10000)) == 1);
        CHECK((entry.revents & SO_POLLERR) != 0 && (entry.revents & SO_POLLWRNORM) == 0);
        // It stays an error, and the reason is still there
        entry.revents = 0;
        CHECK(SOPoll(&entry, 1, 0) == 1);
        CHECK((entry.revents & SO_POLLERR) != 0 && (entry.revents & SO_POLLWRNORM) == 0);
        int reason = 0;
        int size = sizeof(reason);
        CHECK(SOGetSockOpt(refused, SO_SOL_SOCKET, 0x1009, &reason, &size) == SO_SUCCESS && reason == SO_ECONNREFUSED);
        CHECK(SOConnect(refused, &address) == SO_ECONNREFUSED);
    }
    CHECK(SOClose(refused) == SO_SUCCESS);
}

void testOnline() {
    setMode(config::MultiplayerMode::Wfc, "127.0.0.1");
    CHECK(startSockets());
    CHECK(tnsWfcIsActive() && net::getStatus().state == net::NetStatus::State::Online);

    // Every name of Nintendo's is the server, which sees the original name
    const SOHostEnt* const host = SOGetHostByName("laststorywii.available.gs.nintendowifi.net");
    CHECK(host != nullptr && host->length == 4 && host->addrList[0] != nullptr && host->addrList[1] == nullptr);
    if (host != nullptr) {
        const u8 loopback[4] = {127, 0, 0, 1};
        CHECK(std::memcmp(host->addrList[0], loopback, sizeof(loopback)) == 0);
    }
    SOAddrInfo* info = nullptr;
    CHECK(SOGetAddrInfo("naswii.nintendowifi.net", nullptr, nullptr, &info) == SO_SUCCESS && info != nullptr);
    if (info != nullptr) {
        CHECK(SONtoHl(static_cast<const SOSockAddrIn*>(info->addr)->addr.addr) == 0x7F000001);
        CHECK(info->next == nullptr);
    }
    SOFreeAddrInfo(info);
    char buffer[128];
    CHECK(std::string(tnsWfcGetUrl("https://naswii.nintendowifi.net/ac", buffer, sizeof(buffer))) ==
          "http://naswii.nintendowifi.net/ac");
    CHECK(std::string(tnsWfcGetUrl("https://example.org/ac", buffer, sizeof(buffer))) == "https://example.org/ac");
    char tiny[8];
    CHECK(std::string(tnsWfcGetUrl("https://naswii.nintendowifi.net/ac", tiny, sizeof(tiny))) ==
          "https://naswii.nintendowifi.net/ac");

    CHECK(tnsWfcGetUrl(nullptr, buffer, sizeof(buffer)) == nullptr);
    const char* const url = "https://naswii.nintendowifi.net/ac";
    CHECK(tnsWfcGetUrl(url, nullptr, 128) == url && tnsWfcGetUrl(url, buffer, 0) == url);
    u32 number = 0;
    CHECK(!tnsWfcGetSerial(nullptr, 8, &number) && !tnsWfcGetSerial(buffer, 8, nullptr) && !tnsWfcGetSerial(buffer, 0, &number));

    const long id = SOGetHostID();
    const u32 ip = static_cast<u32>(id);
    CHECK(SONtoHl(ip) == 0x7F000001); // the way to the server
    u8 mac[6] = {};
    u8 other[6] = {};
    int size = sizeof(other);
    CHECK(NCDiGetWirelessMacAddress(mac) == NCD_RESULT_SUCCESS && mac[1] == 0x17);
    CHECK(SOGetInterfaceOpt(nullptr, SO_SOL_CONFIG, SO_CONFIG_MAC_ADDRESS, other, &size) == SO_SUCCESS && size == 6);
    CHECK(std::memcmp(mac, other, sizeof(mac)) == 0);
    IPAddrEntry entries[5];
    size = sizeof(entries);
    CHECK(SOGetInterfaceOpt(nullptr, SO_SOL_CONFIG, SO_CONFIG_IP_ADDR_TABLE, entries, &size) == SO_SUCCESS && size == 12);
    CHECK(entries[0].addr[0] == 127 && entries[0].addr[3] == 1);
    NCDIfConfig interfaceConfig;
    CHECK(NCDGetCurrentIfConfig(&interfaceConfig) == NCD_RESULT_SUCCESS && interfaceConfig.selectedMedia == NCD_MEDIA_WIRED);
    NCDIpConfig ipConfig;
    CHECK(NCDGetCurrentIpConfig(&ipConfig) == NCD_RESULT_SUCCESS && ipConfig.useDhcp && !ipConfig.useProxy);
    u32 serial = 0;
    CHECK(SCGetProductCode() != nullptr && SCGetProductSN(&serial));

    testPackets();
    testStreams();

    // What is still open ends with the library
    const int open = SOSocket(SO_PF_INET, SO_SOCK_DGRAM, 0);
    CHECK(net::host_socket::getCounters().open == 1);
    int waited = 1;
    std::thread waiting([&] {
        char data[4];
        waited = SORecv(open, data, sizeof(data), 0);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(SOCleanup() == SO_SUCCESS);
    waiting.join();
    CHECK(waited < 0);
    CHECK(SOSend(open, "x", 1, 0) == SO_EBADF && SOSocket(SO_PF_INET, SO_SOCK_DGRAM, 0) == SO_ENETDOWN);
    CHECK(!tnsWfcIsActive() && net::host_socket::getCounters().open == 0);
    CHECK(SOFinish() == SO_SUCCESS);

    // The same console the next time
    u8 again[6] = {};
    CHECK(startSockets());
    CHECK(NCDiGetWirelessMacAddress(again) == NCD_RESULT_SUCCESS && std::memcmp(mac, again, sizeof(mac)) == 0);
    CHECK(SOFinish() == SO_SUCCESS); // also ends the sockets
    CHECK(!tnsWfcIsActive());

    // A folder that is no NAND is not passed over
    setMode(config::MultiplayerMode::Wfc, "127.0.0.1", "does/not/exist");
    CHECK(!startSockets() && !net::getStatus().error.empty());
    CHECK(SOFinish() == SO_SUCCESS);
}

// Threads that start, stop and use the sockets at the same time
void testStopping() {
    // A dot at the end of the name is not doubled, and does not become a part of the names of the server
    setMode(config::MultiplayerMode::Wfc, "localhost.");
    CHECK(startSockets());
    CHECK(SOGetHostByName("naswii.nintendowifi.net") != nullptr);
    CHECK(SOFinish() == SO_SUCCESS);

    CHECK(startSockets());
    std::atomic<bool> isEnd{false};
    std::thread threads[4];
    for (int i = 0; i < 4; i++) {
        threads[i] = std::thread([&isEnd, i] {
            while (!isEnd) {
                if (i == 0) {
                    SOStartup();
                } else if (i == 1) {
                    SOCleanup();
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                } else if (i == 2) {
                    SOGetHostByName("localhost");
                    SOGetHostID();
                } else {
                    const int fd = SOSocket(SO_PF_INET, SO_SOCK_DGRAM, 0);
                    char data[4];
                    SORecv(fd, data, sizeof(data), 4);
                    SOClose(fd);
                }
            }
        });
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    isEnd = true;
    for (std::thread& thread : threads) {
        thread.join();
    }
    // Whatever came last, both parts agree, and it can be stopped and started again
    CHECK((tnsWfcIsActive() != FALSE) == net::host_socket::isStarted());
    tnsWfcStop();
    CHECK(!tnsWfcIsActive() && !net::host_socket::isStarted() && net::host_socket::getCounters().open == 0);
    CHECK(SOStartup() == SO_SUCCESS && SOGetHostID() != 0);
    CHECK(SOFinish() == SO_SUCCESS);

    // A stop while another thread starts wins: the start does not come up behind it. Only when it is really in between.
    setMode(config::MultiplayerMode::Wfc, "127.0.0.1");
    for (int i = 0; i < 50; i++) {
        BOOL hasStarted = FALSE;
        std::thread starting([&] { hasStarted = tnsWfcStart(); });
        std::this_thread::sleep_for(std::chrono::microseconds(i * 20));
        tnsWfcStop();
        starting.join();
        CHECK((tnsWfcIsActive() != FALSE) == net::host_socket::isStarted());
        CHECK(hasStarted || !tnsWfcIsActive());
    }
    tnsWfcStop();
}

} // namespace

void tns_tests::testWfc() {
    const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
    const stdfs::path root = stdfs::temp_directory_path() / ("tns_wfc_test_" + std::to_string(time));
    stdfs::create_directories(root);
    const char* const old = std::getenv("TNS_SAVE_DIR");
    const std::string oldDir = old != nullptr ? old : "";
    setVariable("TNS_SAVE_DIR", (root / "nand").string());

    testDomains();
    testIdentity();
    testNand(root);
    testOffline();
    testOnline();
    testStopping();

    config::set(config::Config());
    setVariable("TNS_SAVE_DIR", oldDir);
    std::error_code error;
    stdfs::remove_all(root, error);
    CHECK(!error);
}
