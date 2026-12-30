// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_encsession.h"

#include "dwc/dwc_common.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_ghttp.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_report.h"
#include "dwc/dwci_memfunc.h"
#include "dwc/dwci_np_math.h"

#include "common/gsPlatformUtil.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TOKEN_LENGTH 32
#define DIGEST_SIZE 20

static struct {
    /* 0x00 */ DWCiRankingSessionState state;
    /* 0x04 */ BOOL initialized;
    /* 0x08 */ int reqid;
    /* 0x0C */ BOOL validated;
    /* 0x10 */ char gamename[32];
    /* 0x30 */ char secretkey[20];
    // generator that scrambles the data
    /* 0x44 */ u32 key1;
    /* 0x48 */ u32 key2;
    /* 0x4C */ u32 key3;
    /* 0x50 */ u32 key4;
    // the url and two places in it
    /* 0x54 */ char* request;
    /* 0x58 */ char* hash;
    /* 0x5C */ char* data;
    /* 0x60 */ void* resbuf;
    /* 0x64 */ u32 resbuflen;
    /* 0x68 */ void* decodedbuf;
    /* 0x6C */ u32 decodedbuflen;
    /* 0x70 */ BOOL (*callback)(u32* data, int size);
    /* 0x74 */ char cachedHash[DIGEST_SIZE * 2 + 1];
} g_session = { DWCi_ENC_SESSION_STATE_INITIAL };

static const char* DWCi_ENC_URL_BASE = NULL;
static int s_local_seed;

#define DWCi_ENC_HASH_LENGTH (sizeof(g_session.cachedHash) - 1)

static void DWCi_EncSessionSetError(void) {
    if (!DWCi_IsError()) {
        DWCi_SetError(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_ETC + DWC_ECODE_TYPE_DATA);
    }
    g_session.state = DWCi_ENC_SESSION_STATE_ERROR;
}

// Length of a text with the data in base 64, and the size of the buffer for it with the closing zero.
static u32 b64size(u32 len) {
    u32 i;

    i = (len % 3 != 0) ? 1 : 0;
    return ((len / 3) + i) * 4;
}

static u32 b64bufsize(u32 len) {
    return b64size(len) + 1;
}

static void my_randinit(u32 seed) {
    s_local_seed = seed | (seed << 16);
}

static u8 my_rand(void) {
    s_local_seed = (g_session.key1 * s_local_seed + g_session.key2) % g_session.key3;
    return (s_local_seed >> 16) & 0xFF;
}

static BOOL DWCi_EncValidateKey(const char* gamename, const char* secretkey, u32 key1, u32 key2, u32 key3, u32 key4) {
    int i;
    int bitcount;

    g_session.validated = FALSE;

    if (strlen(gamename) >= sizeof(g_session.gamename)) {
        return FALSE;
    }
    if (strlen(secretkey) != sizeof(g_session.secretkey)) {
        return FALSE;
    }

    // the generator only has its full period with such values
    if ((key1 - 5) % 8 != 0) {
        return FALSE;
    }
    if ((key2 & 1) == 0) {
        return FALSE;
    }
    bitcount = 0;
    for (i = 0; i < 32; i++) {
        if (((key3 >> i) & 1) == 1) {
            bitcount++;
        }
    }
    if (bitcount != 1) {
        return FALSE;
    }

    strncpy(g_session.gamename, gamename, sizeof(g_session.gamename));
    memcpy(g_session.secretkey, secretkey, sizeof(g_session.secretkey));
    g_session.key1 = key1;
    g_session.key2 = key2;
    g_session.key3 = key3;
    g_session.key4 = key4;
    g_session.validated = TRUE;
    return TRUE;
}

// Compares the hash at the end of an answer.
static BOOL DWCi_EncSessionValidateResponse(const char* buf, int len) {
    int i;
    u8* tmpbuf;
    char hashhex[41];
    u8 hash[DIGEST_SIZE];
    char hextbl[] = "0123456789abcdef";

    if (len <= 40) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "response too short\n");
        return FALSE;
    }

    tmpbuf = DWC_Alloc(DWC_ALLOCTYPE_ENC, b64bufsize(len - DWCi_ENC_HASH_LENGTH) + sizeof(g_session.secretkey) * 2);
    if (tmpbuf == NULL) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "no enough memory\n");
        return FALSE;
    }

    memcpy(tmpbuf, g_session.secretkey, sizeof(g_session.secretkey));
    B64Encode(buf, (char*)&tmpbuf[sizeof(g_session.secretkey)], len - DWCi_ENC_HASH_LENGTH, 2);
    memcpy(tmpbuf + sizeof(g_session.secretkey) + b64size(len - DWCi_ENC_HASH_LENGTH), g_session.secretkey,
           sizeof(g_session.secretkey));
    MATH_CalcSHA1((u32*)hash, tmpbuf, b64size(len - DWCi_ENC_HASH_LENGTH) + sizeof(g_session.secretkey) * 2);
    DWC_Free(DWC_ALLOCTYPE_ENC, tmpbuf, 0);

    for (i = 0; i < DIGEST_SIZE; i++) {
        hashhex[i * 2] = hextbl[hash[i] >> 4];
        hashhex[i * 2 + 1] = hextbl[hash[i] & 0xF];
    }
    hashhex[40] = '\0';

    if (strncmp(&buf[len - 40], hashhex, 40) != 0) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "invalid HMAC\n");
        return FALSE;
    }

    g_session.decodedbuf = (void*)buf;
    g_session.decodedbuflen = len - DWCi_ENC_HASH_LENGTH;
    return TRUE;
}

static void DWCi_EncSessionProgressCallback(int state, const char* buf, int len, int bytesReceived, int totalSize,
                                            void* param) {
}

static void DWCi_EncSessionCompleteCallback(char* buf, int len, int result, void* param) {
    g_session.reqid = -1;

    if (g_session.state == DWCi_ENC_SESSION_STATE_ERROR) {
        return;
    }

    if (result == DWC_GHTTP_SUCCESS) {
        switch (g_session.state) {
            case DWCi_ENC_SESSION_STATE_GETTING_TOKEN:
                if (len == TOKEN_LENGTH) {
                    char hextbl[] = "0123456789abcdef";
                    char tmpbuf[sizeof(g_session.secretkey) + TOKEN_LENGTH];
                    // the digest is written behind the place of its text
                    u8* hash = (u8*)g_session.hash + DIGEST_SIZE;
                    int i;

                    memcpy(tmpbuf, g_session.secretkey, sizeof(g_session.secretkey));
                    memcpy(tmpbuf + sizeof(g_session.secretkey), buf, TOKEN_LENGTH);
                    MATH_CalcSHA1((u32*)hash, (const u8*)tmpbuf, sizeof(tmpbuf));
                    for (i = 0; i < DIGEST_SIZE; i++) {
                        g_session.hash[i * 2] = hextbl[hash[i] >> 4];
                        g_session.hash[i * 2 + 1] = hextbl[hash[i] & 0xF];
                    }
                    *(g_session.hash - strlen("&hash=")) = '&';
                    strncpy(g_session.cachedHash, g_session.hash, sizeof(g_session.cachedHash));
                    g_session.state = DWCi_ENC_SESSION_STATE_GOT_TOKEN;
                } else {
                    DWC_Printf(DWC_REPORTFLAG_WARNING, "invalid response length : %d\n", len);
                    DWCi_EncSessionSetError();
                }
                DWCi_GsFree(buf);
                break;
            case DWCi_ENC_SESSION_STATE_SENDING_DATA:
                if (strncmp(buf, "error:", strlen("error:")) == 0) {
                    DWC_Printf(DWC_REPORTFLAG_WARNING, "invalid response : (%s)\n", buf);
                    DWCi_GsFree(buf);
                    DWCi_EncSessionSetError();
                    return;
                }
                if (g_session.resbuf != NULL) {
                    DWCi_GsFree(g_session.resbuf);
                    g_session.resbuf = NULL;
                }
                if (!DWCi_EncSessionValidateResponse(buf, len)) {
                    DWCi_GsFree(buf);
                    DWCi_EncSessionSetError();
                    return;
                }
                if (g_session.callback != NULL && !g_session.callback((u32*)buf, len - (int)DWCi_ENC_HASH_LENGTH)) {
                    DWCi_GsFree(buf);
                    DWCi_EncSessionSetError();
                    return;
                }
                g_session.resbuf = buf;
                g_session.resbuflen = len;
                g_session.state = DWCi_ENC_SESSION_STATE_COMPLETED;
                break;
        }
    } else {
        DWCi_EncSessionSetError();
    }
}

// Scrambles the data of a request and writes it as text. The first word of the buffer is the checksum.
static DWCiRankingSessionResult DWCi_EncSessionEncrypt(u8* outbuf, const u8* header, u32 headerlen, const u8* srcbuf,
                                                       u32 srclen) {
    u8* tmpbuf;
    u32 sum = 0;
    int i;

    tmpbuf = DWC_Alloc(DWC_ALLOCTYPE_ENC, srclen + headerlen + 4);
    if (tmpbuf == NULL) {
        return DWCi_ENC_SESSION_ERROR_NOMEMORY;
    }

    for (i = 0; i < (int)headerlen; i++) {
        tmpbuf[i + 4] = header[i];
    }
    for (i = 0; i < (int)srclen; i++) {
        tmpbuf[i + headerlen + 4] = srcbuf[i];
    }
    for (i = 0; i < (int)(srclen + headerlen); i++) {
        sum += tmpbuf[i + 4];
    }

    my_randinit(sum);
    for (i = 0; i < (int)(srclen + headerlen); i++) {
        tmpbuf[i + 4] ^= my_rand();
    }

    sum ^= g_session.key4;
    tmpbuf[0] = sum >> 24;
    tmpbuf[1] = sum >> 16;
    tmpbuf[2] = sum >> 8;
    tmpbuf[3] = sum;
    B64Encode((const char*)tmpbuf, (char*)outbuf, srclen + headerlen + 4, 2);
    DWC_Free(DWC_ALLOCTYPE_ENC, tmpbuf, 0);
    outbuf[b64bufsize(srclen + headerlen + 4) - 1] = '\0';
    return DWCi_ENC_SESSION_SUCCESS;
}

// The data: 20 characters of the secret key, four hexadecimal numbers and the name of the game.
void DWCi_EncSessionInitialize(int server, const char* initdata) {
    char keybuf[9] = { 0 };
    char secretkey[21];
    u32 key1;
    u32 key2;
    u32 key3;
    u32 key4;

    g_session.reqid = -1;
    g_session.request = NULL;
    g_session.hash = NULL;
    g_session.data = NULL;
    g_session.resbuf = NULL;
    g_session.resbuflen = 0;

    switch (server) {
        case DWCi_ENC_SERVER_RELEASE:
            DWCi_ENC_URL_BASE = "http://gamestats2.gs.nintendowifi.net/";
            break;
        case DWCi_ENC_SERVER_DEBUG:
            DWCi_ENC_URL_BASE = "http://sdkdev.gamespy.com/games/";
            break;
        case DWCi_ENC_SERVER_TEST:
            DWCi_ENC_URL_BASE = "http://ishikawa.servebeer.com/games/";
            break;
    }

    strncpy(secretkey, initdata, 20);
    secretkey[20] = '\0';
    key1 = strtoul(strncpy(keybuf, initdata + 20, 8), NULL, 16);
    key2 = strtoul(strncpy(keybuf, initdata + 28, 8), NULL, 16);
    key3 = strtoul(strncpy(keybuf, initdata + 36, 8), NULL, 16);
    key4 = strtoul(strncpy(keybuf, initdata + 44, 8), NULL, 16);
    DWCi_EncValidateKey(initdata + 52, secretkey, key1, key2, key3, key4);

    DWC_InitGHTTP(NULL);
    g_session.state = DWCi_ENC_SESSION_STATE_INITIALIZED;
    g_session.initialized = TRUE;
}

DWCiRankingSessionState DWCi_EncSessionProcess(void) {
    switch (g_session.state) {
        case DWCi_ENC_SESSION_STATE_ERROR:
            DWCi_EncSessionSetError();
            break;
        case DWCi_ENC_SESSION_STATE_REQUEST:
            g_session.reqid = DWC_GetGHTTPDataEx(g_session.request, 0, FALSE, DWCi_EncSessionProgressCallback,
                                                 DWCi_EncSessionCompleteCallback, NULL);
            if (g_session.reqid >= 0) {
                g_session.state = DWCi_ENC_SESSION_STATE_GETTING_TOKEN;
            } else {
                DWCi_EncSessionSetError();
            }
            break;
        case DWCi_ENC_SESSION_STATE_GETTING_TOKEN:
            if (!DWC_ProcessGHTTP()) {
                DWCi_EncSessionSetError();
            }
            break;
        case DWCi_ENC_SESSION_STATE_GOT_TOKEN:
            g_session.reqid = DWC_GetGHTTPDataEx(g_session.request, 0, FALSE, DWCi_EncSessionProgressCallback,
                                                 DWCi_EncSessionCompleteCallback, NULL);
            if (g_session.reqid >= 0) {
                g_session.state = DWCi_ENC_SESSION_STATE_SENDING_DATA;
            } else {
                DWCi_EncSessionSetError();
            }
            break;
        case DWCi_ENC_SESSION_STATE_SENDING_DATA:
            if (!DWC_ProcessGHTTP()) {
                DWCi_EncSessionSetError();
            }
            break;
    }

    return g_session.state;
}

void DWCi_EncSessionCancel(void) {
    if (g_session.reqid >= 0) {
        DWC_CancelGHTTPRequest(g_session.reqid);
    }
    g_session.state = DWCi_ENC_SESSION_STATE_CANCELED;
}

void DWCi_EncSessionShutdown(void) {
    if (!g_session.initialized) {
        return;
    }

    if (g_session.request != NULL) {
        DWC_Free(DWC_ALLOCTYPE_ENC, g_session.request, 0);
        g_session.request = NULL;
    }
    if (g_session.resbuf != NULL) {
        DWCi_GsFree(g_session.resbuf);
        g_session.resbuflen = 0;
        g_session.resbuf = NULL;
    }
    DWC_ShutdownGHTTP();
    g_session.state = DWCi_ENC_SESSION_STATE_INITIAL;
    g_session.initialized = FALSE;
}

void* DWCi_EncSessionGetResponse(u32* size) {
    *size = g_session.decodedbuflen;
    return g_session.decodedbuf;
}

static DWCiRankingSessionResult DWCi_EncSessionGetAsyncEx(const char* url, s32 pid, const void* data, u32 size,
                                                          BOOL (*cb)(u32* data, int size), BOOL reuseHash) {
    struct {
        s32 pid;
        u32 size;
    } putheader; // in little endian order
    char buf[16];
    DWCiRankingSessionResult res;

    if (g_session.validated != TRUE) {
        return DWCi_ENC_SESSION_ERROR_INVALID_KEY;
    }

    if (g_session.request != NULL) {
        DWC_Free(DWC_ALLOCTYPE_ENC, g_session.request, 0);
        g_session.request = NULL;
    }

    // the data gets a checksum and the header
    g_session.request = DWC_Alloc(DWC_ALLOCTYPE_ENC,
                                  strlen(DWCi_ENC_URL_BASE) + strlen(g_session.gamename) + strlen(url) +
                                                         strlen("?pid=") + snprintf(buf, sizeof(buf), "%d", pid) +
                                                         strlen("&hash=") + DWCi_ENC_HASH_LENGTH + strlen("&data=") +
                                                         b64bufsize(size + sizeof(putheader) + 4));
    if (g_session.request == NULL) {
        return DWCi_ENC_SESSION_ERROR_NOMEMORY;
    }

    sprintf(g_session.request, "%s%s%s?pid=%d&hash=%s&data=", DWCi_ENC_URL_BASE, g_session.gamename, url, pid,
            "0000000000000000000000000000000000000000", "");
    g_session.data = g_session.request + strlen(g_session.request);
    g_session.hash = g_session.data - strlen("&data=") - DWCi_ENC_HASH_LENGTH;

    putheader.pid = DWCi_RankingLittleEndian32(pid);
    putheader.size = DWCi_RankingLittleEndian32(size);
    res = DWCi_EncSessionEncrypt((u8*)g_session.data, (const u8*)&putheader, sizeof(putheader), data, size);
    if (res == DWCi_ENC_SESSION_ERROR_NOMEMORY) {
        DWC_Free(DWC_ALLOCTYPE_ENC, g_session.request, 0);
        g_session.request = NULL;
        return DWCi_ENC_SESSION_ERROR_NOMEMORY;
    }

    if (reuseHash) {
        memcpy(g_session.hash, g_session.cachedHash, DWCi_ENC_HASH_LENGTH);
        g_session.state = DWCi_ENC_SESSION_STATE_GOT_TOKEN;
    } else {
        // the first request only has the profile id: the server answers with a token
        *(g_session.hash - strlen("&hash=")) = '\0';
        g_session.state = DWCi_ENC_SESSION_STATE_REQUEST;
    }

    g_session.callback = cb;
    return DWCi_ENC_SESSION_SUCCESS;
}

DWCiRankingSessionResult DWCi_EncSessionGetAsync(const char* url, s32 pid, const void* data, u32 size,
                                                 BOOL (*cb)(u32* data, int size)) {
    return DWCi_EncSessionGetAsyncEx(url, pid, data, size, cb, FALSE);
}
