#ifndef TNS_WFC_H
#define TNS_WFC_H

/* The multiplayer of the game over a server for Nintendo WFC, with the settings `multiplayer_mode` = wfc or wiimmfi: the
 * original DWC and GameSpy code runs over sockets of this computer (src/tns/net/wfc.cpp). Without these settings nothing
 * here does anything, and the sockets of the console fail as they do without a network.
 *
 * For the C sources of the game, too. */

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Called by SOStartup and SOCleanup. FALSE if the settings are others, or if something is wrong with them. */
BOOL tnsWfcStart(void);
void tnsWfcStop(void);

/* TRUE between the two. */
BOOL tnsWfcIsActive(void);

/* The address of a server of Nintendo's as the server of the settings has it, always with http: Nintendo's certificates
 * are not there, so no server could answer https. `url` itself if it is none of them or without the settings. May look the
 * name up. */
const char* tnsWfcGetUrl(const char* url, char* buffer, u32 size);

/* What the server knows this console by: from the NAND folder of the settings, or made once at random. */
void tnsWfcGetMacAddress(u8* address);
u64 tnsWfcGetFriendCode(void);
/* 0 if the NAND folder has none, so that the server gives one. */
u64 tnsWfcGetUserId(void);
/* FALSE if there is none. The code has at most 3 letters. */
BOOL tnsWfcGetSerial(char* productCode, u32 size, u32* serial);

/* For error messages: any text, which is only kept for the settings window and the log. */
void tnsWfcSetError(const char* text);

#ifdef __cplusplus
}

#include <cstdint>
#include <string>

namespace tns {
namespace wfc {

/* Finds the IPv4 addresses (numbers of the host) of a name that the game asks for. Returns how many. */
int resolve(const char* name, uint32_t* ips, int max);
/* Of this computer, in the network that leads to the server. */
uint32_t getLocalIp();

std::string getError();

/* --- For the tests --- */

struct Identity {
    u8 mac[6] = {};
    bool hasMac = false;
    std::string productCode;
    u32 serial = 0;
    bool hasSerial = false;
    u64 friendCode = 0;
    u64 userId = 0;
};

/* The folder "Wii" of the user's data of Dolphin, or another copy of a NAND. False if it is none. */
bool readNand(const std::string& path, Identity& identity);
/* The file of the identity that was made at random. */
std::string writeIdentity(const Identity& identity);
bool parseIdentity(const std::string& text, Identity& identity);
Identity makeIdentity(uint64_t random1, uint64_t random2);
/* "gpcm.gs.nintendowifi.net" with "example.org" gives "gpcm.gs.example.org". Empty for a name that is not Nintendo's. */
std::string replaceDomain(const std::string& name, const std::string& domain);

} // namespace wfc
} // namespace tns
#endif

#endif
