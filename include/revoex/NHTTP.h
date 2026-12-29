// The interface of the NHTTP library of RevoEX. The names of types and constants follow the public decompilation
// yannicksuter/mscharged-decomp (CC0).
#ifndef REVOEX_NHTTP_H
#define REVOEX_NHTTP_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NHTTP_HDRRECVBUF_INILEN 1024
#define NHTTP_HDRRECVBUF_BLOCKSHIFT 9
#define NHTTP_HDRRECVBUF_BLOCKLEN (1 << NHTTP_HDRRECVBUF_BLOCKSHIFT)
#define NHTTP_HDRRECVBUF_BLOCKMASK (NHTTP_HDRRECVBUF_BLOCKLEN - 1)

typedef struct NHTTPRequestInfo NHTTPRequest;
typedef struct NHTTPResponseInfo NHTTPResponse;
typedef s32 NHTTPConnection;  // the number of a sent request

typedef enum NHTTPErr {
    NHTTP_ERROR_SYSTEM = -1,
    NHTTP_ERROR_NONE = 0,
    NHTTP_ERROR_ALLOC = 1,
    NHTTP_ERROR_TOOMANYREQ = 2,
    NHTTP_ERROR_SOCKET = 3,
    NHTTP_ERROR_DNS = 4,
    NHTTP_ERROR_CONNECT = 5,
    NHTTP_ERROR_BUFFULL = 6,
    NHTTP_ERROR_HTTPPARSE = 7,
    NHTTP_ERROR_CANCELED = 8,
    NHTTP_ERROR_REVOLUTIONSDK = 9,
    NHTTP_ERROR_REVOLUTIONWIFI = 10,
    NHTTP_ERROR_UNKNOWN = 11,
    NHTTP_ERROR_DNS_PROXY = 12,
    NHTTP_ERROR_CONNECT_PROXY = 13,
    NHTTP_ERROR_SSL = 14,
    NHTTP_ERROR_BUSY = 15,
    NHTTP_ERROR_SSL_ROOTCA = 16,
    NHTTP_ERROR_SSL_CLIENTCERT = 17,
    NHTTP_ERROR_MAX = 18
} NHTTPErr;

typedef enum NHTTPReqMethod {
    NHTTP_REQMETHOD_GET = 0,
    NHTTP_REQMETHOD_POST = 1,
    NHTTP_REQMETHOD_HEAD = 2
} NHTTPReqMethod;

// How the values of a POST are sent
typedef enum NHTTPEncodingType {
    NHTTP_ENCODING_TYPE_AUTO = 0,
    NHTTP_ENCODING_TYPE_URL = 1,
    NHTTP_ENCODING_TYPE_MULTIPART = 2,
    NHTTP_ENCODING_TYPE_MAX = 3
} NHTTPEncodingType;

typedef void* (*NHTTPAlloc)(u32 size, int align);
typedef void (*NHTTPFree)(void* block);
typedef void (*NHTTPCleanupCallback)(void);
typedef void (*NHTTPReqCallback)(NHTTPErr error, NHTTPResponse* response, void* userParam);

int NHTTPStartup(NHTTPAlloc alloc, NHTTPFree free, int priority);
void NHTTPCleanupAsync(NHTTPCleanupCallback callback);
int NHTTPSSLGetError(void);

NHTTPRequest* NHTTPCreateRequest(const char* url, NHTTPReqMethod method, char* buffer, u32 bufferSize,
                                 NHTTPReqCallback callback,
                                 void* userParam);
int NHTTPAddHeaderField(NHTTPRequest* request, const char* name, const char* value);
int NHTTPAddPostDataAscii(NHTTPRequest* request, const char* name, const char* value);
int NHTTPAddPostDataBinary(NHTTPRequest* request, const char* name, const char* value, int length);
int NHTTPAddPostDataRaw(NHTTPRequest* request, const char* data, int size);
int NHTTPSetPostDataEncoding(NHTTPRequest* request, int encoding);
NHTTPConnection NHTTPSendRequestAsync(NHTTPRequest* request);
int NHTTPCancelRequestAsync(NHTTPConnection connection);
void NHTTPDestroyResponse(NHTTPResponse* response);
int NHTTPGetBodyAll(NHTTPResponse* response, char** buffer);
int NHTTPGetResultCode(NHTTPResponse* response);
int NHTTPSetVerifyOption(NHTTPRequest* request, u32 verifyOption);
int NHTTPSetProxy(NHTTPRequest* request, const char* host, int port, const char* user, const char* password);
int NHTTPSetProxyDefault(NHTTPRequest* request);
int NHTTPDisableVerifyOptionForDebug(NHTTPRequest* request, u32 verifyOption);
int NHTTPSetRootCADefault(NHTTPRequest* request);
int NHTTPSetClientCertDefault(NHTTPRequest* request);

#ifdef __cplusplus
}
#endif

#endif
