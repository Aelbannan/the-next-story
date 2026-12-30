// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

const char NHTTPi_strMultipartBound[] = "--t9Sf4yfjf1RtvDu3AA";

// 0x8069B278
void NHTTPi_InitRequestInfo(NHTTPReqInfo* info) {
    info->reqQueue = NULL;
}

// 0x8069B284
NHTTPRequestInfo* NHTTP_CreateRequest(NHTTPBgnEndInfo* info, const char* url, int method, char* buffer, u32 bufferSize,
                          void* userParam, NHTTPResponseCallback bufferFullCallback,
                          NHTTPResponseCleanup freeBufferCallback) {
    char localUrl[LEN_URLBUF];
    int source;
    int escapeState;
    int schemeLength;
    int restLength;
    int escapes;
    int written;
    int i;
    BOOL isInPath;
    int size;
    char* path;
    int length;
    int hostEscapeState;
    char* text = localUrl;
    char* rest;
    NHTTPRequestInfo* request = NULL;

    if (method >= 3 || method < 0) {
        NHTTPi_SetError(info, NHTTP_ERROR_UNKNOWN);
        goto fail;
    }
    request = (NHTTPRequestInfo*)NHTTPi_alloc(sizeof(NHTTPRequestInfo), 4);
    if (request == NULL) {
        NHTTPi_SetError(info, NHTTP_ERROR_ALLOC);
        goto fail;
    }
    NHTTPi_memclr((char*)request, sizeof(NHTTPRequestInfo));
    request->response = (NHTTPResponseInfo*)NHTTPi_alloc(sizeof(NHTTPResponseInfo), 4);
    if (request->response == NULL) {
        NHTTPi_SetError(info, NHTTP_ERROR_ALLOC);
        goto fail;
    }
    NHTTPi_memclr((char*)request->response, sizeof(NHTTPResponseInfo));
    request->response->recvBuf_p = buffer;
    request->response->recvBufLen = bufferSize;
    request->response->bufFull = bufferFullCallback;
    request->response->freeBuf = freeBufferCallback;

    length = NHTTPi_strlen(url);
    if (length <= 7) {
        NHTTPi_SetError(info, NHTTP_ERROR_DNS);
        goto fail;
    }
    if (length + 1 > LEN_URLBUF) {
        text = (char*)NHTTPi_alloc(length + 1, 4);
        if (text == NULL) {
            NHTTPi_SetError(info, NHTTP_ERROR_DNS);
            goto fail;
        }
    }
    NHTTPi_memclr(text, length);
    NHTTPi_memcpy(text, url, length);

    request->port = 80;
    schemeLength = 7;
    if (NHTTPi_strnicmp(text, "http://", 7) != 0) {
        if (NHTTPi_strnicmp(text, "https://", 8) != 0) {
            NHTTPi_SetError(info, NHTTP_ERROR_DNS);
            goto fail;
        }
        request->secure = TRUE;
        request->port = 443;
        schemeLength = 8;
    }
    restLength = length - schemeLength;
    rest = text + schemeLength;
    if (restLength <= 0) {
        NHTTPi_SetError(info, NHTTP_ERROR_DNS);
        goto fail;
    }

    // Count the escaped characters of the host name.
    source = 0;
    escapes = 0;
    hostEscapeState = 0;
    for (; source < restLength && rest[source] != '/'; source++) {
        if (hostEscapeState == 2) {
            hostEscapeState--;
        } else if (hostEscapeState == 1) {
            char c = NHTTPi_strToHex(&rest[source - 1], 2);

            hostEscapeState--;
            if (c < 0) {
                NHTTPi_SetError(info, NHTTP_ERROR_DNS);
                goto fail;
            }
            if (c == '/') {
                escapes--;
                break;
            }
        } else if (rest[source] == '%') {
            hostEscapeState = 2;
            escapes++;
        }
    }
    if (hostEscapeState != 0) {
        NHTTPi_SetError(info, NHTTP_ERROR_DNS);
        goto fail;
    }

    size = schemeLength + restLength - escapes * 2 + 1;
    request->url = (char*)NHTTPi_alloc(size, 4);
    if (request->url == NULL) {
        NHTTPi_SetError(info, NHTTP_ERROR_ALLOC);
        goto fail;
    }
    NHTTPi_memclr(request->url, size);
    NHTTPi_memcpy(request->url, text, schemeLength);
    source = 0;
    written = 0;
    escapeState = 0;
    isInPath = FALSE;
    for (; source < restLength; source++) {
        if (escapeState == 2) {
            escapeState--;
        } else if (escapeState == 1) {
            char c = NHTTPi_strToHex(&rest[source - 1], 2);

            escapeState--;
            request->url[schemeLength + written - 1] = c;
            if (c == '/') {
                isInPath = TRUE;
            }
        } else {
            if (rest[source] == '/') {
                isInPath = TRUE;
            }
            if (!isInPath & (rest[source] == '%')) {
                escapeState = 2;
            } else {
                request->url[schemeLength + written] = rest[source];
            }
            written++;
        }
    }
    request->url[schemeLength + written] = 0;

    // Find the end of the host name and of the port.
    path = request->url + schemeLength;
    for (i = 0; i < written; i++) {
        if (path[i] == '/' || path[i] == ':') {
            request->hostEnd = i + schemeLength;
            break;
        }
    }
    if (i == written) {
        request->hostEnd = i + schemeLength;
        request->pathStart = i + schemeLength;
    } else if (path[i] == '/') {
        request->pathStart = request->hostEnd;
    } else if (path[i] == ':') {
        for (; i < written; i++) {
            if (path[i] == '/') {
                request->pathStart = i + schemeLength;
                break;
            }
        }
        if (i == written) {
            request->pathStart = i + schemeLength;
        } else {
            int port = NHTTPi_strtonum(&request->url[request->hostEnd + 1],
                                       request->pathStart - (request->hostEnd + 1));

            if (port < 0) {
                port = request->port;
            } else if (port > 0xFFFF) {
                NHTTPi_SetError(info, NHTTP_ERROR_DNS);
                goto fail;
            }
            request->port = (u16)port;
        }
    }

    size = request->hostEnd - (request->secure ? 8 : 7);
    request->host = (char*)NHTTPi_alloc(size + 1, 4);
    if (request->host == NULL) {
        NHTTPi_SetError(info, NHTTP_ERROR_ALLOC);
        goto fail;
    }
    NHTTPi_memclr(request->host, size + 1);
    NHTTPi_memcpy(request->host, request->url + (request->secure ? 8 : 7), size);
    NHTTPi_memcpy(request->multipartBoundary, NHTTPi_strMultipartBound, sizeof(request->multipartBoundary));
    request->method = method;
    request->sslId = 0;
    request->clientCertData = NULL;
    request->clientCertSize = 0;
    request->privateKeyData = NULL;
    request->privateKeySize = 0;
    request->rootCAData = NULL;
    request->rootCASize = 0;
    request->clientCertDefault = FALSE;
    request->verifyOption = 0;
    request->sslCallbackParam = 0;
    request->response->param_p = userParam;
    request->proxyEnabled = FALSE;
    request->recvBufferSize = 0;
    request->sendBufferSize = 0;
    if (text != NULL && text != localUrl) {
        NHTTPi_free(text);
    }
    return request;

fail:
    if (request != NULL) {
        if (request->url != NULL) {
            NHTTPi_free(request->url);
        }
        if (request->host != NULL) {
            NHTTPi_free(request->host);
        }
        if (request->response != NULL) {
            NHTTPi_free(request->response);
        }
        NHTTPi_free(request);
    }
    if (text != NULL && text != localUrl) {
        NHTTPi_free(text);
    }
    return NULL;
}

// 0x8069B8AC: deletes a request that was not sent
void NHTTP_DestroyRequest(NHTTPSysInfo* context, NHTTPRequestInfo* request) {
    NHTTPConnectionInfo* connection;
    NHTTPHeader* header;
    NHTTPHeader* prev;
    NHTTPHeader* post;
    NHTTPHeader* prevPost;
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);

    connection = NHTTPi_Request2Connection(mutexInfo, request);
    if (connection != NULL) {
        connection->response = NULL;
    }
    NHTTPi_free(request->response);

    connection = NHTTPi_Request2Connection(mutexInfo, request);
    if (connection != NULL) {
        connection->request = NULL;
    }

    header = request->headers;
    while (header != NULL) {
        if (header != header->prev) {
            prev = header->prev->prev;
            NHTTPi_free(header->prev);
            header->prev = prev;
        } else {
            NHTTPi_free(header);
            header = NULL;
        }
    }
    post = request->postData;
    while (post != NULL) {
        if (post != post->prev) {
            prevPost = post->prev->prev;
            NHTTPi_free(post->prev);
            post->prev = prevPost;
        } else {
            NHTTPi_free(post);
            post = NULL;
        }
    }
    NHTTPi_free(request->url);
    NHTTPi_free(request->host);
    NHTTPi_free(request);
}

// 0x8069B9B0
BOOL NHTTPi_destroyRequestObject(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request) {
    NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);
    NHTTPHeader* header;
    NHTTPHeader* prev;
    NHTTPHeader* post;
    NHTTPHeader* prevPost;

    if (connection != NULL) {
        connection->request = NULL;
    }

    header = request->headers;
    while (header != NULL) {
        if (header != header->prev) {
            prev = header->prev->prev;
            NHTTPi_free(header->prev);
            header->prev = prev;
        } else {
            NHTTPi_free(header);
            header = NULL;
        }
    }
    post = request->postData;
    while (post != NULL) {
        if (post != post->prev) {
            prevPost = post->prev->prev;
            NHTTPi_free(post->prev);
            post->prev = prevPost;
        } else {
            NHTTPi_free(post);
            post = NULL;
        }
    }
    NHTTPi_free(request->url);
    NHTTPi_free(request->host);
    NHTTPi_free(request);
    return TRUE;
}

// 0x8069BA88: adds a request to the queue
int NHTTP_SendRequestAsync(NHTTPSysInfo* context, NHTTPRequestInfo* request) {
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPThreadInfo* threadInfo = NHTTPi_GetThreadInfoP(context);
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    int id;

    if (request->isStarted) {
        NHTTPi_SetError(info, NHTTP_ERROR_UNKNOWN);
        return -1;
    }
    NHTTPi_lockReqList(mutexInfo);
    id = NHTTPi_setReqQueue(NHTTPi_GetListInfoP(context), request);
    if (id >= 0) {
        request->isStarted = TRUE;
        NHTTPi_kickCommThread(threadInfo);
    } else {
        NHTTPi_SetError(info, NHTTP_ERROR_ALLOC);
    }
    NHTTPi_unlockReqList(mutexInfo);
    return id;
}

// 0x8069BB48: cancels the request with the id
BOOL NHTTP_CancelRequestAsync(NHTTPSysInfo* context, int id) {
    BOOL result = FALSE;
    NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPReqQueue* item;

    NHTTPi_lockReqList(mutexInfo);
    item = currentInfo->reqQueue;  // only with the lock, as the thread deletes it
    if (item != NULL && item->requestId == id && !item->request->cancel) {
        item->request->cancel = TRUE;
        NHTTPi_SocCancel(mutexInfo, item->request, item->socket);
        result = TRUE;
    }
    if (!result) {
        result = NHTTPi_freeReqQueue(NHTTPi_GetListInfoP(context), mutexInfo, id);
    }
    NHTTPi_unlockReqList(mutexInfo);
    return result;
}

// 0x8069BC0C: cancels all requests
void NHTTPi_cancelAllRequests(NHTTPSysInfo* context) {
    NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);
    NHTTPListInfo* listInfo = NHTTPi_GetListInfoP(context);
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPReqQueue* item;

    NHTTPi_lockReqList(mutexInfo);
    item = currentInfo->reqQueue;  // only with the lock, as the thread deletes it
    if (item != NULL && !item->request->cancel) {
        item->request->cancel = TRUE;
        NHTTPi_SocCancel(mutexInfo, item->request, item->socket);
    }
    NHTTPi_allFreeReqQueue(listInfo, mutexInfo);
    NHTTPi_unlockReqList(mutexInfo);
}
