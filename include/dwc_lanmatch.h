// Match of consoles in the same local network.
#ifndef DWC_LANMATCH_H
#define DWC_LANMATCH_H

#include "dwc/dwc.h"
#include "gt2.h"
#include "qr2.h"
#include "sb_serverbrowsing.h"
#include <revolution/os/OSError.h>
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Error callback of the socket
void cn_sockerror(GT2Socket socket);

// Callback of the server browser
void OnServerBrowse(ServerBrowser browser, SBCallbackReason reason, SBServer server, void* userData);  // 0x806A8F40, name descriptive

// Callbacks of the query and reporting library; nothing is reported.
void OnServerKey(int keyId, qr2_buffer_t buffer, void* userData);  // 0x806A8FA0, name descriptive
void OnPlayerKey(int keyId, int index, qr2_buffer_t buffer, void* userData);  // 0x806A8FB0, name descriptive
void OnTeamKey(int keyId, int index, qr2_buffer_t buffer, void* userData);    // 0x806A8FC0, name descriptive
void OnKeyList(qr2_key_type keyType, qr2_keybuffer_t keyBuffer, void* userData);  // 0x806A8FD0, name descriptive
int OnPlayerCount(qr2_key_type keyType, void* userData);  // 0x806A8FE0, name descriptive
void OnAddError(qr2_error_t error, char* message, void* userData);  // 0x806A8FF0, name descriptive

// Opens the socket for the connections between the consoles.
void OpenSocket(u32 ip);  // 0x806A9000, name descriptive

// Sorts addresses in ascending order.
void SortIps(u32* list, s32 left, s32 right);  // 0x806A97B0, name descriptive

#ifdef __cplusplus
}
#endif

#endif
