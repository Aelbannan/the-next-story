#ifndef REVOEX_NHTTP_PRIVATE_H
#define REVOEX_NHTTP_PRIVATE_H

#include "ncdsystem.h"
#include "revoex/NHTTP.h"

#include <revolution/OS.h>
#include <revolution/SO.h>

// Private parts of the NHTTP library of RevoEX. The names of types and members follow the public decompilation
// yannicksuter/mscharged-decomp (CC0); NHTTPStep and what it does not have are descriptive.

// Null is a pointer in this library, as in DWC: only that gives the compares of d_nhttp_common.c.
#undef NULL
#define NULL ((void*)0)

int printf(const char* format, ...);

typedef void (*NHTTPSslCallback)(int ssl, int param);

// How far a connection is, descriptive names.
typedef enum NHTTPStep {
    NHTTP_STEP_NONE = 0,
    NHTTP_STEP_WAITING = 1,
    NHTTP_STEP_SEND = 2,
    NHTTP_STEP_HEADER = 3,
    NHTTP_STEP_BODY = 4,
    NHTTP_STEP_DONE = 5
} NHTTPStep;

#define NHTTP_SEND_BUFFER_SIZE 0x100
#define LEN_POSTBOUND 18
#define LEN_URLBUF 0x100

#define TO_LOWER(c) (((c) >= 'A') & ((c) <= 'Z') ? (c) + ('a' - 'A') : (c))

// How the values of a POST are sent.
enum {
    ENCODING_NONE = 0,
    ENCODING_BINARY = 1,
    ENCODING_URL = 2
};

enum {
    SEND_OK = 0,
    SEND_ERROR = 1,
    SEND_RECONNECT = 2,
    SEND_CALLBACK_ERROR = 3
};

// State of the library. Returned by NHTTPi_GetBgnEndInfoP, the first member of the context.
typedef struct NHTTPBgnEndInfo {
    NCDIpConfig ipConfig;          // +0x000, filled by NCDGetCurrentIpConfig
    NHTTPAlloc alloc;              // +0x7C4
    NHTTPFree free;                // +0x7C8
    BOOL started;                  // +0x7CC
    int socket;                    // +0x7D0
    int sslError;                  // +0x7D4
    int error;                     // +0x7D8, NHTTPErr
    BOOL isQuitting;               // +0x7DC
    u8* threadStack;               // +0x7E0
    NHTTPSslCallback sslCallback;  // +0x7E4
} NHTTPBgnEndInfo;

// One entry of a ring of header fields or POST values.
typedef struct NHTTPHeader {
    struct NHTTPHeader* prev;  // +0x00
    struct NHTTPHeader* next;  // +0x04
    const char* name;          // +0x08
    const char* value;         // +0x0C
    int length;                // +0x10
    BOOL isBinary;             // +0x14
} NHTTPHeader;

// The rest of a long header.
typedef struct NHTTPi_HDRBUFLIST {
    struct NHTTPi_HDRBUFLIST* next_p;       // +0x000
    char block[NHTTP_HDRRECVBUF_BLOCKLEN];  // +0x004
} NHTTPi_HDRBUFLIST;

typedef int (*NHTTPPostSend)(const char* name, const char** data, int* size, int offset, void* userParam);
typedef char* (*NHTTPResponseCallback)(char** buffer, int* bufferSize, int length, NHTTPAlloc alloc,
                                         NHTTPFree free, void* userParam);
typedef void (*NHTTPResponseCleanup)(char* buffer, NHTTPFree free, void* userParam);

// The volatile of the two lengths shows in 0x8069BD80 (headerLen) and 0x8069B23C (recvBufLen).
typedef struct NHTTPResponseInfo {
    volatile int headerLen;                   // +0x000
    int bodyLen;                              // +0x004
    int totalBodyLen;                         // +0x008
    int contentLength;                        // +0x00C, -1 if it is not known
    BOOL isSuccess;                           // +0x010
    BOOL isHeaderParse;                       // +0x014
    int httpStatus;                           // +0x018
    volatile u32 recvBufLen;                  // +0x01C
    char* allHeader_p;                        // +0x020
    char* foundHeader_p;                      // +0x024
    char* recvBuf_p;                          // +0x028
    NHTTPResponseCallback bufFull;            // +0x02C
    NHTTPResponseCleanup freeBuf;             // +0x030
    NHTTPi_HDRBUFLIST* hdrBufBlock_p;         // +0x034
    u8 hdrBufFirst[NHTTP_HDRRECVBUF_INILEN];  // +0x038
    void* param_p;                            // +0x438
} NHTTPResponseInfo;

typedef struct NHTTPRequestInfo {
    BOOL cancel;                                // +0x000
    BOOL isStarted;                             // +0x004
    BOOL secure;                                // +0x008
    BOOL proxyEnabled;                          // +0x00C
    BOOL isRawData;                             // +0x010
    int hostEnd;                                // +0x014, index in the URL
    int pathStart;                              // +0x018, index in the URL
    int method;                                 // +0x01C
    int port;                                   // +0x020
    char* url;                                  // +0x024
    char* host;                                 // +0x028
    NHTTPResponseInfo* response;                // +0x02C
    NHTTPHeader* headers;                       // +0x030
    NHTTPHeader* postData;                      // +0x034
    char multipartBoundary[LEN_POSTBOUND + 2];  // +0x038
    char authorization[0x5C];                   // +0x04C
    int authorizationLength;                    // +0x0A8
    int sslId;                                  // +0x0AC
    const char* clientCertData;                 // +0x0B0
    int clientCertSize;                         // +0x0B4
    const char* privateKeyData;                 // +0x0B8
    int privateKeySize;                         // +0x0BC
    const char* rootCAData;                     // +0x0C0
    int rootCASize;                             // +0x0C4
    BOOL clientCertDefault;                     // +0x0C8
    u32 verifyOption;                           // +0x0CC
    int encodingType;                           // +0x0D0
    int sslCallbackParam;                       // +0x0D4
    int builtinRootCA;                          // +0x0D8
    int builtinClientCert;                      // +0x0DC
    char proxyServer[0x100];                    // +0x0E0
    int proxyPort;                              // +0x1E0
    char proxyAuthorization[0x5C];              // +0x1E4
    int proxyAuthorizationLength;               // +0x240
    int recvBufferSize;                         // +0x244
    int sendBufferSize;                         // +0x248
    const char* postBuffer;                     // +0x24C
    int postBufferSize;                         // +0x250
    NHTTPPostSend sendCallback;                 // +0x254
} NHTTPRequestInfo;

// One waiting request. The volatile of request shows in 0x8069BB48 and 0x8069BC0C.
typedef struct NHTTPReqQueue {
    struct NHTTPReqQueue* prev;          // +0x00
    struct NHTTPReqQueue* next;          // +0x04
    int requestId;                       // +0x08
    NHTTPRequestInfo* volatile request;  // +0x0C
    int socket;                          // +0x10
} NHTTPReqQueue;

typedef struct NHTTPListInfo {
    NHTTPReqQueue* reqQueue;  // +0x00
    int nextRequestId;        // +0x04
} NHTTPListInfo;

// The request that the thread works on.
typedef struct NHTTPReqInfo {
    NHTTPReqQueue* reqQueue;  // +0x00
} NHTTPReqInfo;

typedef struct NHTTPMutexInfo {
    OSMutex mutex;     // +0x00
    BOOL initialized;  // +0x18
} NHTTPMutexInfo;

typedef struct NHTTPThreadInfo {
    OSMessageQueue messageQueue;                     // +0x000
    OSMessage messages[3];                           // +0x020
    OSThread thread;                                 // +0x030
    BOOL isCreateCommThreadMessageQueue;             // +0x348
    char commBuf[NHTTP_SEND_BUFFER_SIZE] ALIGN(32);  // +0x360
} NHTTPThreadInfo;

// The one object of the library, see NHTTPi_GetSystemInfoP.
typedef struct NHTTPSysInfo {
    NHTTPBgnEndInfo bgnEndInfo;            // +0x000
    NHTTPListInfo listInfo ALIGN(32);      // +0x800
    NHTTPReqInfo reqInfo;                  // +0x808
    NHTTPMutexInfo mutexInfo;              // +0x80C
    NHTTPThreadInfo threadInfo;            // +0x840
} NHTTPSysInfo;

struct NHTTPConnectionInfo;

typedef enum NHTTPConnectionEvent {
    NHTTP_EVENT_NONE = 0,
    NHTTP_EVENT_POST_SEND = 1,
    NHTTP_EVENT_BODY_RECV_FULL = 2,
    NHTTP_EVENT_BODY_RECV_DONE = 3,
    NHTTP_EVENT_COMPLETE = 4,
    NHTTP_CALLBACK_EVENT_MAX = 5
} NHTTPConnectionEvent;

// Arguments of the events NHTTP_EVENT_POST_SEND and NHTTP_EVENT_BODY_RECV_FULL
typedef struct NHTTPPostSendArg {
    const char* label;  // +0x00
    const char* buf;    // +0x04
    int size;           // +0x08
    int offset;         // +0x0C
} NHTTPPostSendArg;

typedef struct NHTTPBodyBufArg {
    char* buf;   // +0x00
    int size;    // +0x04
    int offset;  // +0x08
} NHTTPBodyBufArg;

typedef int (*NHTTPConnectionCallback)(struct NHTTPConnectionInfo* connection, NHTTPConnectionEvent event, void* arg);

typedef struct NHTTPConnectionInfo {
    int step;                           // +0x00, NHTTPStep
    int error;                          // +0x04, NHTTPErr
    int sslError;                       // +0x08
    int inProgress;                     // +0x0C
    NHTTPRequestInfo* request;          // +0x10
    NHTTPResponseInfo* response;        // +0x14
    int requestId;                      // +0x18
    NHTTPConnectionCallback callback;   // +0x1C
    struct NHTTPConnectionInfo* next;   // +0x20
    const char* postSendBuf;            // +0x24
    int postSendSize;                   // +0x28
    int virtualContentLength;           // +0x2C
    NHTTPReqCallback requestCallback;   // +0x30
    char recvBuffer[0x8000] ALIGN(32);  // +0x40
    int recvBufferOffset;               // +0x8040
    u32 recvBufferRemaining;            // +0x8044
} NHTTPConnectionInfo;

// What the thread works on.
typedef struct NHTTPThreadData {
    int id;                   // +0x000
    char preHostname[0x100];  // +0x004
    char tmpBodyBuf[0x200];   // +0x104
    char tmpHeaderBuf[14];    // +0x304
    u32 hostaddr;             // +0x314
    u32 preHostaddr;          // +0x318
    int port;                 // +0x31C
    int prePort;              // +0x320
    int sendBufwp;            // +0x324
    int recvBufwp;            // +0x328
    int contentLength;        // +0x32C
    int result;               // +0x330, NHTTPErr
    BOOL restartConnect;      // +0x334
    BOOL isKeepAlive;         // +0x338
    BOOL isChunked;           // +0x33C
} NHTTPThreadData;

// NHTTP_bgnend.c
void NHTTPi_InitBgnEndInfo(NHTTPBgnEndInfo* info);
void* NHTTPi_alloc(u32 size, int align);
void NHTTPi_free(void* block);
void NHTTPi_SetError(NHTTPBgnEndInfo* info, int error);
void NHTTPi_SetSSLError(NHTTPBgnEndInfo* info, int value);
int NHTTPi_GetSSLError(NHTTPBgnEndInfo* info);
BOOL NHTTPi_Startup(NHTTPSysInfo* context, NHTTPAlloc alloc, NHTTPFree free, int priority);
void NHTTPi_CleanupAsync(NHTTPSysInfo* context, NHTTPCleanupCallback callback);

// Header fields and POST values
BOOL addHdrList(NHTTPHeader** list, NHTTPBgnEndInfo* info, const char* name, const char* value);
NHTTPHeader* NHTTPi_getHdrFromList(NHTTPHeader** list);
BOOL NHTTP_AddHeaderField(NHTTPRequestInfo* request, NHTTPBgnEndInfo* info, const char* name, const char* value);
BOOL NHTTP_AddPostDataAscii(NHTTPRequestInfo* request, NHTTPBgnEndInfo* info, const char* name, const char* value);
BOOL NHTTPi_AddPostDataBinary(NHTTPRequestInfo* request, NHTTPBgnEndInfo* info, const char* name, const char* value,
                              int length);

// Waiting requests
void NHTTPi_InitListInfo(NHTTPListInfo* info);
int NHTTPi_setReqQueue(NHTTPListInfo* info, NHTTPRequestInfo* request);
BOOL NHTTPi_freeReqQueue(NHTTPListInfo* info, NHTTPMutexInfo* mutexInfo, int id);
void NHTTPi_allFreeReqQueue(NHTTPListInfo* info, NHTTPMutexInfo* mutexInfo);
NHTTPReqQueue* NHTTPi_getReqFromReqQueue(NHTTPListInfo* info);

// NHTTP_os_RVL.c
void NHTTPi_InitMutexInfo(NHTTPMutexInfo* info);
void NHTTPi_initLockReqList(NHTTPMutexInfo* info);
void NHTTPi_exitLockReqList(void);
void NHTTPi_lockReqList(NHTTPMutexInfo* info);
void NHTTPi_unlockReqList(NHTTPMutexInfo* info);
BOOL NHTTPi_createCommThread(NHTTPThreadInfo* info, int priority, u8* stack);
void NHTTPi_destroyCommThread(NHTTPThreadInfo* info, NHTTPBgnEndInfo* bgnEndInfo);
void NHTTPi_idleCommThread(NHTTPThreadInfo* info);
void NHTTPi_kickCommThread(NHTTPThreadInfo* info);
void NHTTPi_CheckCurrentThread(NHTTPThreadInfo* info, BOOL isOtherThread);
void* NHTTPi_CommThreadProc(void* arg);

// Requests, the received header and the sockets
int NHTTPi_findNextLineHdrRecvBuf(const NHTTPResponseInfo* response, int pos, int end, int* colon, int* newlineLength);
int NHTTPi_skipSpaceHdrRecvBuf(const NHTTPResponseInfo* response, int pos, int end);
int NHTTPi_compareTokenN_HdrRecvBuf(const NHTTPResponseInfo* response, int pos, int end, const char* text,
                                    char delimiter);
BOOL NHTTPi_loadFromHdrRecvBuf(NHTTPResponseInfo* response, char* dst, int pos, int size);
BOOL NHTTPi_isRecvBufFull(NHTTPResponseInfo* response, u32 length);
int NHTTPi_RecvBuf(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket, int offset, int flags);
int NHTTPi_RecvBufN(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket, u32 offset, int size, int flags);
void NHTTPi_InitRequestInfo(NHTTPReqInfo* info);
NHTTPRequestInfo* NHTTP_CreateRequest(NHTTPBgnEndInfo* info, const char* url, int method, char* buffer, u32 bufferSize,
                          void* userParam, NHTTPResponseCallback bufferFullCallback,
                          NHTTPResponseCleanup freeBufferCallback);
void NHTTP_DestroyRequest(NHTTPSysInfo* context, NHTTPRequestInfo* request);
int NHTTP_SendRequestAsync(NHTTPSysInfo* context, NHTTPRequestInfo* request);
BOOL NHTTP_CancelRequestAsync(NHTTPSysInfo* context, int id);
void NHTTP_DestroyResponse(NHTTPMutexInfo* mutexInfo, NHTTPResponseInfo* response);
int NHTTPi_getHeaderValue(const NHTTPResponseInfo* response, const char* name, int* start);
int NHTTPi_SocCheckKeepAlive(int socket);
int NHTTPi_SocOpen(NHTTPRequestInfo* request);
int NHTTPi_SocClose(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket);
int NHTTPi_SocConnect(NHTTPBgnEndInfo* info, NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket,
                      u32 address,
                int port);
int NHTTPi_SocSSLConnect(NHTTPBgnEndInfo* info, NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket);
int NHTTPi_SocRecv_sub(NHTTPConnectionInfo* connection, int socket, char* dst, int size, int flags);
int NHTTPi_SocRecv(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket, char* buffer, int size, int flags);
int NHTTPi_SocSend_sub(int socket, const char* data, u32 size, int flags);
int NHTTPi_SocSend(const NHTTPRequestInfo* request, int socket, const char* data, int size, int flags);
void NHTTPi_SocCancel(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket);
u32 NHTTPi_resolveHostname(NHTTPRequestInfo* request, const char* host);
BOOL NHTTPi_destroyRequestObject(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request);
void NHTTPi_cancelAllRequests(NHTTPSysInfo* context);
void NHTTPi_memcpy(char* dst, const char* src, u32 size);
int NHTTPi_strlen(const char* text);
int NHTTPi_strcmp(const char* a, const char* b);
void NHTTPi_memclr(char* dst, u32 size);
int NHTTPi_strnicmp(const char* a, const char* b, int length);
int NHTTPi_getUrlEncodedSize(const char* text);
int NHTTPi_getUrlEncodedSize2(const char* data, int size);
int NHTTPi_encodeUrlChar(char* dst, char c);
int NHTTPi_strToHex(const char* text, int length);
int NHTTPi_strToInt(const char* text, int length);
int NHTTPi_intToStr(char* dst, u32 value);
int NHTTPi_compareToken(const char* a, const char* b);
int NHTTPi_strtonum(const char* text, u32 length);
int NHTTPi_memfind(const char* data, int length, const char* pattern, int patternLength);
int NHTTPi_Base64Encode(char* dst, const char* src);
void NHTTPi_InitThreadInfo(NHTTPThreadInfo* info);
void NHTTPi_IsCreateCommThreadMessageQueueOn(NHTTPThreadInfo* info);
BOOL NHTTPi_IsCreateCommThreadMessageQueue(NHTTPThreadInfo* info);
BOOL NHTTPi_CheckHeaderEnd(const char* last, int pos);
int NHTTPi_SaveBuf(NHTTPRequestInfo* request, char* buffer, int socket, int* pos, const char* data, int size);
BOOL NHTTPi_GetPostContentlength(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, const char* name, int* size,
                                 int encoding);
int NHTTPi_SendPostData(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, char* buffer, const char* name,
                        int socket, int* pos, int encoding);
BOOL NHTTPi_BufFull(NHTTPMutexInfo* mutexInfo, NHTTPResponseInfo* response);
int NHTTPi_SendData(NHTTPThreadData* state, const char* data, int size);
int NHTTPi_SendProxyConnectMethod(NHTTPThreadData* state);
BOOL NHTTPi_RecvProxyConnectHeader(NHTTPThreadData* state);
int NHTTPi_SendHeaderList(NHTTPThreadData* state);
int NHTTPi_SendProcPostDataRaw(NHTTPThreadData* state);
int NHTTPi_SendProcPostDataBinary(NHTTPThreadData* state);
int NHTTPi_SendProcPostDataAscii(NHTTPThreadData* state);
void NHTTPi_ThreadReqEnd(NHTTPThreadData* state);
BOOL NHTTPi_ThreadExecReqQueue(NHTTPThreadData* state);
BOOL NHTTPi_ThreadHostAddrProc(NHTTPThreadData* state);
BOOL NHTTPi_ThreadConnectProc(NHTTPThreadData* state);
int NHTTPi_ThreadProxyProc(NHTTPThreadData* state);
int NHTTPi_ThreadSendProc(NHTTPThreadData* state);
BOOL NHTTPi_ThreadRecvHeaderProc(NHTTPThreadData* state);
BOOL NHTTPi_ThreadParseHeaderProc(NHTTPThreadData* state);
BOOL NHTTPi_ThreadRecvBodyProc(NHTTPThreadData* state);
void NHTTPi_CommThreadProcMain(void);
NHTTPConnectionInfo* NHTTPCreateConnection(const char* url, int method, char* buffer, u32 bufferSize,
                             NHTTPConnectionCallback callback, void* userParam);
int NHTTPStartConnection(NHTTPConnectionInfo* handle);
int NHTTPGetBodyBuffer(NHTTPConnectionInfo* handle, char** buffer, int* bufferSize);
void* NHTTPGetUserParam(NHTTPConnectionInfo* handle);
int NHTTPGetConnectionError(NHTTPConnectionInfo* handle);

// Connections
NHTTPConnectionInfo* NHTTPi_Response2Connection(NHTTPMutexInfo* mutexInfo, NHTTPResponseInfo* response);
NHTTPConnectionInfo* NHTTPi_Request2Connection(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request);
NHTTPConnectionInfo* NHTTPi_GetConnection(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection);
NHTTPResponseInfo* NHTTPi_Connection2Response(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection);
void NHTTPi_NotifyCompletion(NHTTPConnectionInfo* connection);
NHTTPConnectionInfo* NHTTPi_ControlConnectionList(NHTTPMutexInfo* mutexInfo, void* handle, u32 mode);
int NHTTPi_CommitConnectionList(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection);
int NHTTPi_OmitConnectionList(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection);
NHTTPRequestInfo* NHTTPi_Connection2Request(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection);
NHTTPRequestInfo* NHTTPi_GetRequest(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* handle);
NHTTPResponseInfo* NHTTPi_GetResponse(NHTTPMutexInfo* mutexInfo, NHTTPResponseInfo* handle);
int NHTTPi_GetVirtualContentLength(NHTTPConnectionInfo* connection);
int NHTTPi_PostSendCallback(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection, const char* name, int offset);
void NHTTPi_BufferFullCallback(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection);
void NHTTPi_ReceivedCallback(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection);
void NHTTPi_SetVirtualContentLength(NHTTPConnectionInfo* connection, int length);
int NHTTPi_GetConnectionListLength(void);
void NHTTPi_CompleteCallback(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection);

// Context
NHTTPSysInfo* NHTTPi_GetSystemInfoP(void);
NHTTPBgnEndInfo* NHTTPi_GetBgnEndInfoP(NHTTPSysInfo* context);
NHTTPListInfo* NHTTPi_GetListInfoP(NHTTPSysInfo* context);
NHTTPReqInfo* NHTTPi_GetReqInfoP(NHTTPSysInfo* context);
NHTTPThreadInfo* NHTTPi_GetThreadInfoP(NHTTPSysInfo* context);
NHTTPMutexInfo* NHTTPi_GetMutexInfoP(NHTTPSysInfo* context);
void NHTTPi_InitConnectionList(void);

extern const char NHTTPi_strMultipartBound[];

#endif
