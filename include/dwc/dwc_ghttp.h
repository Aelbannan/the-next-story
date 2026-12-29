// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// HTTP transfers of the DWC library.
#ifndef DWC_GHTTP_H
#define DWC_GHTTP_H

// The library reports each of these errors on its own.
#define GHTTP_EXTENDEDERROR
#include "ghttp.h"

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// The same values as in ghttp.h
#define DWC_GHTTP_FALSE -1
#define DWC_GHTTP_IN_ERROR -1

#define DWC_GHTTP_SOCKET_INIT 0
#define DWC_GHTTP_HOST_LOOKUP 1
#define DWC_GHTTP_LOOKUP_PENDING 2
#define DWC_GHTTP_CONNECTING 3
#define DWC_GHTTP_SECURING_SESSION 4
#define DWC_GHTTP_SENDING_REQUEST 5
#define DWC_GHTTP_POSTING 6
#define DWC_GHTTP_WAITING 7
#define DWC_GHTTP_RECEIVING_STATUS 8
#define DWC_GHTTP_RECEIVING_HEADERS 9
#define DWC_GHTTP_RECEIVING_FILE 10

#define DWC_GHTTP_FAILED_TO_OPEN_FILE -7
#define DWC_GHTTP_INVALID_POST -6
#define DWC_GHTTP_INSUFFICIENT_MEMORY -5
#define DWC_GHTTP_INVALID_FILE_NAME -4
#define DWC_GHTTP_INVALID_BUFFER_SIZE -3
#define DWC_GHTTP_INVALID_URL -2
#define DWC_GHTTP_UNSPECIFIED_ERROR -1

#define DWC_GHTTP_SUCCESS 0
#define DWC_GHTTP_OUT_OF_MEMORY 1
#define DWC_GHTTP_BUFFER_OVERFLOW 2
#define DWC_GHTTP_PARSE_URL_FAILED 3
#define DWC_GHTTP_HOST_LOOKUP_FAILED 4
#define DWC_GHTTP_SOCKET_FAILED 5
#define DWC_GHTTP_CONNECT_FAILED 6
#define DWC_GHTTP_BAD_RESPONSE 7
#define DWC_GHTTP_REQUEST_REJECTED 8
#define DWC_GHTTP_UNAUTHORIZED 9
#define DWC_GHTTP_FORBIDDEN 10
#define DWC_GHTTP_FILE_NOT_FOUND 11
#define DWC_GHTTP_SERVER_ERROR 12
#define DWC_GHTTP_FILE_WRITE_FAILED 13
#define DWC_GHTTP_FILE_READ_FAILED 14
#define DWC_GHTTP_FILE_INCOMPLETE 15
#define DWC_GHTTP_FILE_TOO_BIG 16
#define DWC_GHTTP_ENCRYPTION_ERROR 17
#define DWC_GHTTP_REQUEST_CANCELLED 18

typedef int DWCGHTTPState;
typedef int DWCGHTTPResult;
typedef GHTTPPost DWCGHTTPPost;

typedef void (*DWCGHTTPProgressCallback)(DWCGHTTPState state, const char* buf, int len, int bytesReceived,
                                         int totalSize,
                                         void* param);
typedef void (*DWCGHTTPCompletedCallback)(char* buf, int len, DWCGHTTPResult result, void* param);

typedef struct DWCGHTTPParam {
    /* 0x00 */ void* param;
    /* 0x04 */ DWCGHTTPCompletedCallback completedCallback;
    /* 0x08 */ DWCGHTTPProgressCallback progressCallback;
    /* 0x0C */ int _0C;
    /* 0x10 */ BOOL buffer_clear;
} DWCGHTTPParam;

BOOL DWC_InitGHTTP(const char* gamename);
BOOL DWC_ShutdownGHTTP(void);
BOOL DWC_ProcessGHTTP(void); // process

// Gets a file and returns the number of the request or an error below 0. The buffer has the given size and is freed
// after the call of completedCallback if buffer_clear is set. Without a size the GameSpy SDK allocates the buffer.
int DWC_GetGHTTPDataEx(const char* url, int bufferlen, BOOL buffer_clear, DWCGHTTPProgressCallback progressCallback,
                       DWCGHTTPCompletedCallback completedCallback, void* param);
int DWC_GetGHTTPDataEx2(const char* url, int bufferlen, BOOL buffer_clear, const DWCGHTTPPost* post,
                        DWCGHTTPProgressCallback progressCallback, DWCGHTTPCompletedCallback completedCallback,
                            void* param);
void DWC_CancelGHTTPRequest(int req); // cancels the request

#ifdef __cplusplus
}
#endif

#endif
