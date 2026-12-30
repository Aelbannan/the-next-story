// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

// The thread of the library: its work for one request.

// So that a server cannot fill the memory with an endless header
#define MAX_HEADER_SIZE 0x10000

static const char NHTTPi_strContentDisposition[] = "Content-Disposition: form-data; name=\"";
static const char NHTTPi_strContentTypeBinary[] =
    "Content-Type: application/octet-stream\r\nContent-Transfer-Encoding: binary\r\n";
static const char NHTTPi_strContentTypeAscii[] = "Content-Type: application/x-www-form-urlencoded\r\n";
static const char NHTTPi_strContentTypeMultipart[] = "Content-Type: multipart/form-data; boundary=";

static inline int NHTTPi_SendProxyAuthorization(NHTTPThreadData* state) {
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(NHTTPi_GetSystemInfoP())->reqQueue->request;
    int result;

    if (request->proxyAuthorizationLength == 0) {
        return SEND_OK;
    }
    result = NHTTPi_SendData(state, "Proxy-Authorization: Basic ", 27);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, request->proxyAuthorization, request->proxyAuthorizationLength);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    return SEND_OK;
}

static inline int NHTTPi_SendBasicAuthorization(NHTTPThreadData* state) {
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(NHTTPi_GetSystemInfoP())->reqQueue->request;
    int result;

    if (request->authorizationLength == 0) {
        return SEND_OK;
    }
    result = NHTTPi_SendData(state, "Authorization: Basic ", 21);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, request->authorization, request->authorizationLength);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    return SEND_OK;
}

// 0x8069D124
void NHTTPi_InitThreadInfo(NHTTPThreadInfo* info) {
    info->isCreateCommThreadMessageQueue = FALSE;
}

// 0x8069D130
void NHTTPi_IsCreateCommThreadMessageQueueOn(NHTTPThreadInfo* info) {
    info->isCreateCommThreadMessageQueue = TRUE;
}

// 0x8069D13C
BOOL NHTTPi_IsCreateCommThreadMessageQueue(NHTTPThreadInfo* info) {
    return info->isCreateCommThreadMessageQueue;
}

// 0x8069D144: TRUE if the last characters are an empty line, last is a ring of 4
BOOL NHTTPi_CheckHeaderEnd(const char* last, int pos) {
    if (last[(pos - 2) & 3] == '\r' && last[(pos - 1) & 3] == '\r') {
        return TRUE;
    }
    if (last[(pos - 2) & 3] == '\n' && last[(pos - 1) & 3] == '\n') {
        return TRUE;
    }
    if (last[(pos - 4) & 3] == '\r' && last[(pos - 3) & 3] == '\n' && last[(pos - 2) & 3] == '\r' &&
        last[(pos - 1) & 3] == '\n') {
        return TRUE;
    }
    return FALSE;
}

// 0x8069D20C: adds data to the send buffer, sends it when it is full
int NHTTPi_SaveBuf(NHTTPRequestInfo* request, char* buffer, int socket, int* pos, const char* data, int size) {
    int length;
    int rest = size;

    while (rest > 0) {
        if (request->cancel) {
            return -1;
        }
        length = rest;
        if (length > NHTTP_SEND_BUFFER_SIZE - *pos) {
            length = NHTTP_SEND_BUFFER_SIZE - *pos;
        }
        NHTTPi_memcpy(buffer + *pos, data, length);
        data += length;
        rest -= length;
        *pos += length;
        if (*pos == NHTTP_SEND_BUFFER_SIZE) {
            int result = NHTTPi_SocSend(request, socket, buffer, NHTTP_SEND_BUFFER_SIZE, 0);

            if (result <= 0) {
                return result;
            }
            *pos -= result;
        }
    }
    return size;
}

// 0x8069D2EC: adds the length of the data that the callback gives
BOOL NHTTPi_GetPostContentlength(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, const char* name, int* size,
                                 int encoding) {
    int offset = 0;
    NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);

    if (connection == NULL) {
        return FALSE;
    }
    connection->postSendBuf = NULL;
    while (TRUE) {
        const char* data;
        int length;

        if (request->cancel) {
            return FALSE;
        }
        connection->postSendSize = 0;
        if (NHTTPi_PostSendCallback(mutexInfo, connection, name, offset) < 0) {
            return FALSE;
        }
        length = connection->postSendSize;
        data = connection->postSendBuf;
        if (length == 0) {
            break;
        }
        if (data == NULL) {
            return FALSE;
        }
        offset += length;
        switch (encoding) {
            case ENCODING_NONE:
            case ENCODING_BINARY:
                *size += length;
                break;
            case ENCODING_URL:
                *size += NHTTPi_getUrlEncodedSize2(data, length);
                break;
        }
    }
    return TRUE;
}

// 0x8069D3F0: sends the data that the callback gives
int NHTTPi_SendPostData(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, char* buffer, const char* name,
                        int socket, int* pos, int encoding) {
    int offset = 0;
    u32 length;
    int i;
    NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);

    if (connection == NULL) {
        return SEND_CALLBACK_ERROR;
    }
    connection->postSendBuf = NULL;
    while (TRUE) {
        const char* data;
        int result;

        if (request->cancel) {
            return SEND_CALLBACK_ERROR;
        }
        connection->postSendSize = 0;
        if (NHTTPi_PostSendCallback(mutexInfo, connection, name, offset) < 0) {
            return SEND_CALLBACK_ERROR;
        }
        length = connection->postSendSize;
        data = connection->postSendBuf;
        if (length == 0) {
            break;
        }
        if (data == NULL) {
            return SEND_CALLBACK_ERROR;
        }
        offset += length;
        switch (encoding) {
            case ENCODING_NONE:
            case ENCODING_BINARY:
                result = NHTTPi_SaveBuf(request, buffer, socket, pos, data, length);
                if (result < 0) {
                    return SEND_ERROR;
                }
                if (result == 0) {
                    return SEND_RECONNECT;
                }
                break;
            case ENCODING_URL: {
                for (i = 0; i < length; i++) {
                    char encoded[3];

                    NHTTPi_memclr(encoded, sizeof(encoded));
                    result = NHTTPi_SaveBuf(request, buffer, socket, pos, encoded, NHTTPi_encodeUrlChar(encoded, data[i]));
                    if (result < 0) {
                        return SEND_ERROR;
                    }
                    if (result == 0) {
                        return SEND_RECONNECT;
                    }
                }
                break;
            }
        }
    }
    return SEND_OK;
}

// 0x8069D580: TRUE if the buffer has space, a callback may give a new one
BOOL NHTTPi_BufFull(NHTTPMutexInfo* mutexInfo, NHTTPResponseInfo* response) {
    BOOL result = FALSE;
    BOOL isFull = NHTTPi_isRecvBufFull(response, response->bodyLen);

    if (response->recvBufLen == 0 || response->recvBuf_p == NULL || isFull) {
        NHTTPConnectionInfo* connection = NHTTPi_Response2Connection(mutexInfo, response);

        if (connection != NULL) {
            NHTTPi_BufferFullCallback(mutexInfo, connection);
            if (response->recvBuf_p != NULL && response->recvBufLen != 0 &&
                !NHTTPi_isRecvBufFull(response, response->bodyLen)) {
                result = TRUE;
            }
        }
    } else if (!isFull) {
        result = TRUE;
    }
    return result;
}

// 0x8069D64C: sends data through the send buffer
int NHTTPi_SendData(NHTTPThreadData* state, const char* data, int size) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPThreadInfo* threadInfo = NHTTPi_GetThreadInfoP(context);
    NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);
    char* buffer = threadInfo->commBuf;
    NHTTPRequestInfo* request = currentInfo->reqQueue->request;
    int result;

    if (size == 0) {
        return SEND_OK;
    }
    result = NHTTPi_SaveBuf(request, buffer, info->socket, &state->sendBufwp, data, size);
    if (result < 0) {
        return SEND_ERROR;
    }
    if (result == 0) {
        return SEND_RECONNECT;
    }
    return SEND_OK;
}

// 0x8069D6F8: asks the proxy for a connection to the server
int NHTTPi_SendProxyConnectMethod(NHTTPThreadData* state) {
    char port[12];
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(context)->reqQueue->request;
    NHTTPThreadInfo* threadInfo = NHTTPi_GetThreadInfoP(context);
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    char* buffer = threadInfo->commBuf;
    int portLength = NHTTPi_intToStr(port, request->port);
    int result;

    result = NHTTPi_SendData(state, "CONNECT ", 8);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, request->url + 8, request->hostEnd - 8);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, ":", 1);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, port, portLength);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, " HTTP/1.1\r\n", 11);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "Host: ", 6);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, request->url + 8, request->hostEnd - 8);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, ":", 1);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, port, portLength);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "Content-Length: 0\r\nPragma: no-cache\r\n", 37);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendProxyAuthorization(state);
    if (result != SEND_OK) {
        return result;
    }
    NHTTPi_SendData(state, "\r\n", 2);
    if (state->sendBufwp > 0) {
        result = NHTTPi_SocSend(request, info->socket, buffer, state->sendBufwp, 0);
        if (result < 0) {
            return SEND_ERROR;
        }
        if (result == 0) {
            return SEND_RECONNECT;
        }
    }
    state->sendBufwp = 0;
    NHTTPi_memclr(buffer, NHTTP_SEND_BUFFER_SIZE);
    return SEND_OK;
}

// 0x8069D9A0: TRUE if the proxy made the connection
BOOL NHTTPi_RecvProxyConnectHeader(NHTTPThreadData* state) {
    char header[0x200];
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);
    NHTTPThreadInfo* threadInfo = NHTTPi_GetThreadInfoP(context);
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    char* buffer = threadInfo->commBuf;
    NHTTPRequestInfo* request = currentInfo->reqQueue->request;
    NHTTPResponseInfo* response = request->response;
    BOOL isConnected = FALSE;
    int length = 0;

    while (TRUE) {
        int received = NHTTPi_SocRecv(mutexInfo, request, info->socket, header + length, sizeof(header) - length, 0);
        int i;
        BOOL isEnd;

        length += received;
        response->httpStatus = NHTTPi_strToInt(&header[9], 3);
        if (NHTTPi_strnicmp(header, "HTTP/", 5) == 0 && header[8] == ' ' && response->httpStatus == 200) {
            isConnected = TRUE;
        }
        i = 0;
        isEnd = FALSE;
        for (; i < length; i++) {
            if (i > 1 && header[i - 1] == '\r' && header[i] == '\r') {
                isEnd = TRUE;
            } else if (i > 1 && header[i - 1] == '\n' && header[i] == '\n') {
                isEnd = TRUE;
            } else if (i > 3 && header[i - 3] == '\r' && header[i - 2] == '\n' && header[i - 1] == '\r' &&
                       header[i] == '\n') {
                isEnd = TRUE;
            }
        }
        if (isEnd) {
            return isConnected ? TRUE : FALSE;
        }
        if (received < 0) {
            return FALSE;
        }
        if (length >= (int)sizeof(header)) {
            received = NHTTPi_SocRecv(mutexInfo, request, info->socket, buffer, 1, 0);
            if (received < 0) {
                return FALSE;
            }
            if (received != 0) {
                return FALSE;
            }
        }
    }
}

// 0x8069DB98: sends and deletes the fields that were added to the header
int NHTTPi_SendHeaderList(NHTTPThreadData* state) {
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(NHTTPi_GetSystemInfoP())->reqQueue->request;
    NHTTPHeader* field = NHTTPi_getHdrFromList(&request->headers);
    int result;

    while (field != NULL) {
        result = NHTTPi_SendData(state, field->name, NHTTPi_strlen(field->name));
        if (result != SEND_OK) {
            return result;
        }
        result = NHTTPi_SendData(state, ": ", 2);
        if (result != SEND_OK) {
            return result;
        }
        result = NHTTPi_SendData(state, field->value, NHTTPi_strlen(field->value));
        if (result != SEND_OK) {
            return result;
        }
        result = NHTTPi_SendData(state, "\r\n", 2);
        if (result != SEND_OK) {
            return result;
        }
        NHTTPi_free(field);
        field = NHTTPi_getHdrFromList(&request->headers);
    }
    return SEND_OK;
}

// 0x8069DC90: sends the raw data of a POST
int NHTTPi_SendProcPostDataRaw(NHTTPThreadData* state) {
    char text[12];
    int size;
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(context)->reqQueue->request;
    NHTTPThreadInfo* threadInfo = NHTTPi_GetThreadInfoP(context);
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    char* buffer = threadInfo->commBuf;
    int length;
    int result;

    size = 0;
    if (request->postBuffer == NULL) {
        if (!NHTTPi_GetPostContentlength(mutexInfo, request, NULL, &size, ENCODING_NONE)) {
            return SEND_CALLBACK_ERROR;
        }
    } else {
        size = request->postBufferSize;
    }
    length = NHTTPi_intToStr(text, size);
    result = NHTTPi_SendData(state, "Content-Length: ", 16);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, text, length);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    if (request->postBuffer == NULL) {
        result = NHTTPi_SendPostData(mutexInfo, request, buffer, NULL, info->socket, &state->sendBufwp, ENCODING_NONE);
        if (result != SEND_OK) {
            return result;
        }
    } else {
        result = NHTTPi_SendData(state, request->postBuffer, request->postBufferSize);
        if (result != SEND_OK) {
            return result;
        }
    }
    return SEND_OK;
}

// 0x8069DE18: sends the values of a POST as multipart/form-data
int NHTTPi_SendProcPostDataBinary(NHTTPThreadData* state) {
    char text[12];
    int size;
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(context)->reqQueue->request;
    NHTTPThreadInfo* threadInfo = NHTTPi_GetThreadInfoP(context);
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    char* buffer = threadInfo->commBuf;
    NHTTPHeader* field;
    int length;
    int result;

    size = 0;
    field = request->postData;
    while (field != NULL) {
        size += 22;
        size += NHTTPi_strlen(field->name) + 41;
        if (field->isBinary) {
            size += 75;
        }
        size += 2;
        if (field->value == NULL) {
            if (!NHTTPi_GetPostContentlength(mutexInfo, request, field->name, &size, ENCODING_BINARY)) {
                return SEND_CALLBACK_ERROR;
            }
        } else {
            size += field->length;
        }
        size += 2;
        if (field == request->postData->prev) {
            break;
        }
        field = field->next;
    }
    size += 24;

    length = NHTTPi_intToStr(text, size);
    result = NHTTPi_SendData(state, NHTTPi_strContentTypeMultipart, 44);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, request->multipartBoundary + 2, LEN_POSTBOUND);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "Content-Length: ", 16);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, text, length);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    field = request->postData;
    while (field != NULL) {
        result = NHTTPi_SendData(state, request->multipartBoundary, 20);
        if (result != SEND_OK) {
            return result;
        }
        result = NHTTPi_SendData(state, "\r\n", 2);
        if (result != SEND_OK) {
            return result;
        }
        result = NHTTPi_SendData(state, NHTTPi_strContentDisposition, 38);
        if (result != SEND_OK) {
            return result;
        }
        result = NHTTPi_SendData(state, field->name, NHTTPi_strlen(field->name));
        if (result != SEND_OK) {
            return result;
        }
        result = NHTTPi_SendData(state, "\"\r\n", 3);
        if (result != SEND_OK) {
            return result;
        }
        if (field->isBinary) {
            result = NHTTPi_SendData(state, NHTTPi_strContentTypeBinary, 75);
            if (result != SEND_OK) {
                return result;
            }
        }
        result = NHTTPi_SendData(state, "\r\n", 2);
        if (result != SEND_OK) {
            return result;
        }
        if (field->value == NULL) {
            result = NHTTPi_SendPostData(mutexInfo, request, buffer, field->name, info->socket, &state->sendBufwp,
                                         ENCODING_BINARY);
            if (result != SEND_OK) {
                return result;
            }
        } else {
            result = NHTTPi_SendData(state, field->value, field->length);
            if (result != SEND_OK) {
                return result;
            }
        }
        result = NHTTPi_SendData(state, "\r\n", 2);
        if (result != SEND_OK) {
            return result;
        }
        if (field == request->postData->prev) {
            break;
        }
        field = field->next;
    }
    result = NHTTPi_SendData(state, request->multipartBoundary, 20);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "--\r\n", 4);
    if (result != SEND_OK) {
        return result;
    }
    return SEND_OK;
}

// 0x8069E1BC: sends the values of a POST in the form of a URL
int NHTTPi_SendProcPostDataAscii(NHTTPThreadData* state) {
    char text[12];
    int size;
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(context)->reqQueue->request;
    NHTTPThreadInfo* threadInfo = NHTTPi_GetThreadInfoP(context);
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    char* buffer = threadInfo->commBuf;
    NHTTPHeader* field;
    int length;
    int result;

    size = 0;
    field = request->postData;
    while (field != NULL) {
        size += NHTTPi_getUrlEncodedSize(field->name);
        size++;
        if (field->value == NULL) {
            if (!NHTTPi_GetPostContentlength(mutexInfo, request, field->name, &size, ENCODING_URL)) {
                return SEND_CALLBACK_ERROR;
            }
        } else {
            size += NHTTPi_getUrlEncodedSize(field->value);
        }
        if (field == request->postData->prev) {
            break;
        }
        size++;
        field = field->next;
    }

    length = NHTTPi_intToStr(text, size);
    result = NHTTPi_SendData(state, NHTTPi_strContentTypeAscii, 49);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "Content-Length: ", 16);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, text, length);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    field = request->postData;
    while (field != NULL) {
        int i;

        for (i = 0; field->name[i] != 0; i++) {
            length = NHTTPi_encodeUrlChar(text, field->name[i]);
            result = NHTTPi_SendData(state, text, length);
            if (result != SEND_OK) {
                return result;
            }
        }
        result = NHTTPi_SendData(state, "=", 1);
        if (result != SEND_OK) {
            return result;
        }
        if (field->value == NULL) {
            result = NHTTPi_SendPostData(mutexInfo, request, buffer, field->name, info->socket, &state->sendBufwp,
                                         ENCODING_URL);
            if (result != SEND_OK) {
                return result;
            }
        } else {
            for (i = 0; field->value[i] != 0; i++) {
                length = NHTTPi_encodeUrlChar(text, field->value[i]);
                result = NHTTPi_SendData(state, text, length);
                if (result != SEND_OK) {
                    return result;
                }
            }
        }
        if (field == request->postData->prev) {
            break;
        }
        result = NHTTPi_SendData(state, "&", 1);
        if (result != SEND_OK) {
            return result;
        }
        field = field->next;
    }
    return SEND_OK;
}

// 0x8069E480: ends a request
void NHTTPi_ThreadReqEnd(NHTTPThreadData* state) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPRequestInfo* request = currentInfo->reqQueue->request;
    NHTTPResponseInfo* response = request->response;
    NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);

    if (request->cancel) {
        state->result = NHTTP_ERROR_CANCELED;
        state->isKeepAlive = FALSE;
    }
    if (!state->isKeepAlive && info->socket >= 0) {
        if (NHTTPi_SocClose(mutexInfo, request, info->socket) < 0) {
            state->result = NHTTP_ERROR_REVOLUTIONWIFI;
        }
        info->socket = -1;
    }
    if (state->result == NHTTP_ERROR_NONE) {
        response->isSuccess = TRUE;
    } else {
        response->isSuccess = FALSE;
        NHTTPi_SetError(info, state->result);
        if (response->recvBuf_p == state->tmpBodyBuf) {
            response->recvBuf_p = NULL;
            response->recvBufLen = 0;
        }
    }
    if (connection != NULL) {
        connection->error = state->result;
    }
    NHTTPi_lockReqList(mutexInfo);
    NHTTPi_free(currentInfo->reqQueue);
    currentInfo->reqQueue = NULL;
    NHTTPi_unlockReqList(mutexInfo);
    NHTTPi_destroyRequestObject(mutexInfo, request);
    if (connection != NULL && response->isSuccess) {
        connection->step = NHTTP_STEP_DONE;
    }
    NHTTPi_CompleteCallback(mutexInfo, connection);
    if (connection != NULL) {
        NHTTPi_NotifyCompletion(connection);
    }
}

// 0x8069E600: takes the next request, waits if there is none
BOOL NHTTPi_ThreadExecReqQueue(NHTTPThreadData* state) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPReqQueue* item;

    NHTTPi_lockReqList(mutexInfo);
    item = NHTTPi_getReqFromReqQueue(NHTTPi_GetListInfoP(context));
    if (item != NULL) {
        NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);

        state->id = item->requestId;
        currentInfo->reqQueue = item;
    } else {
        state->id = -1;
    }
    NHTTPi_unlockReqList(mutexInfo);
    if (state->id < 0) {
        NHTTPi_idleCommThread(NHTTPi_GetThreadInfoP(context));
        return FALSE;
    }
    return TRUE;
}

// 0x8069E6B8: finds the address of the server or of the proxy
BOOL NHTTPi_ThreadHostAddrProc(NHTTPThreadData* state) {
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(NHTTPi_GetSystemInfoP())->reqQueue->request;
    const char* host = request->host;

    if (request->proxyEnabled) {
        host = request->proxyServer;
    }
    if (NHTTPi_strlen(host) == 0 || NHTTPi_strcmp(host, state->preHostname) != 0) {
        state->hostaddr = NHTTPi_resolveHostname(request, host);
        if (state->hostaddr == 0) {
            if (request->proxyEnabled) {
                state->result = NHTTP_ERROR_DNS_PROXY;
                return FALSE;
            }
            state->result = NHTTP_ERROR_DNS;
            return FALSE;
        }
    } else {
        state->hostaddr = state->preHostaddr;
    }
    NHTTPi_memclr(state->preHostname, sizeof(state->preHostname));
    NHTTPi_memcpy(state->preHostname, host, NHTTPi_strlen(host));
    state->port = request->port;
    if (request->proxyEnabled) {
        state->port = request->proxyPort;
    }
    if (state->hostaddr != state->preHostaddr || state->port != state->prePort || request->secure == TRUE) {
        state->isKeepAlive = FALSE;
    }
    state->preHostaddr = state->hostaddr;
    state->prePort = state->port;
    return TRUE;
}

// 0x8069E80C: makes the connection if the last one can not be used
BOOL NHTTPi_ThreadConnectProc(NHTTPThreadData* state) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);
    NHTTPRequestInfo* request = currentInfo->reqQueue->request;
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    BOOL isClosed = FALSE;

    if (state->isKeepAlive == TRUE && NHTTPi_SocCheckKeepAlive(info->socket) == -1) {
        isClosed = TRUE;
        state->isKeepAlive = FALSE;
    }
    if (!state->isKeepAlive) {
        if (info->socket >= 0 && NHTTPi_SocClose(mutexInfo, request, info->socket) < 0 && !isClosed) {
            info->socket = -1;
            state->result = NHTTP_ERROR_REVOLUTIONWIFI;
            return FALSE;
        }
        info->socket = NHTTPi_SocOpen(request);
        if (info->socket < 0) {
            state->result = NHTTP_ERROR_SOCKET;
            return FALSE;
        }
        NHTTPi_lockReqList(mutexInfo);
        currentInfo->reqQueue->socket = info->socket;
        NHTTPi_unlockReqList(mutexInfo);
        if (request->cancel) {
            return FALSE;
        }
        if (NHTTPi_SocConnect(info, mutexInfo, request, info->socket, state->hostaddr, state->port) < 0) {
            if (request->proxyEnabled) {
                state->result = NHTTP_ERROR_CONNECT_PROXY;
                return FALSE;
            }
            if (NHTTPi_GetSSLError(info) != 0) {
                state->result = NHTTP_ERROR_SSL;
                return FALSE;
            }
            state->result = NHTTP_ERROR_CONNECT;
            return FALSE;
        }
    } else {
        NHTTPi_lockReqList(mutexInfo);
        currentInfo->reqQueue->socket = info->socket;
        NHTTPi_unlockReqList(mutexInfo);
    }
    return TRUE;
}

// 0x8069E9C8: SSL through a proxy
int NHTTPi_ThreadProxyProc(NHTTPThreadData* state) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPRequestInfo* request = currentInfo->reqQueue->request;
    int result;

    state->result = NHTTP_ERROR_REVOLUTIONWIFI;
    state->sendBufwp = 0;
    if (request->secure && request->proxyEnabled) {
        result = NHTTPi_SendProxyConnectMethod(state);
        if (result != SEND_OK) {
            return result;
        }
        if (!NHTTPi_RecvProxyConnectHeader(state)) {
            return SEND_ERROR;
        }
        result = NHTTPi_SocSSLConnect(info, mutexInfo, request, info->socket);
        if (result != 0) {
            if (result == -1004) {
                if (NHTTPi_GetSSLError(info) != 0) {
                    state->result = NHTTP_ERROR_SSL_ROOTCA;
                }
                return SEND_ERROR;
            }
            if (result == -1005) {
                if (NHTTPi_GetSSLError(info) != 0) {
                    state->result = NHTTP_ERROR_SSL_CLIENTCERT;
                }
                return SEND_ERROR;
            }
            if (NHTTPi_GetSSLError(info) != 0) {
                state->result = NHTTP_ERROR_SSL;
            }
            return SEND_ERROR;
        }
    }
    return SEND_OK;
}

// 0x8069EB1C: sends the request
int NHTTPi_ThreadSendProc(NHTTPThreadData* state) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(context)->reqQueue->request;
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);
    char* buffer = NHTTPi_GetThreadInfoP(context)->commBuf;
    int urlLength = NHTTPi_strlen(request->url);
    int result = SEND_OK;
    BOOL isMultipart = FALSE;
    NHTTPHeader* field;
    int schemeLength;

    state->result = NHTTP_ERROR_REVOLUTIONWIFI;
    if (connection != NULL) {
        connection->step = NHTTP_STEP_SEND;
    }
    state->sendBufwp = 0;
    switch (request->method) {
        case NHTTP_REQMETHOD_GET:
            result = NHTTPi_SendData(state, "GET ", 4);
            break;
        case NHTTP_REQMETHOD_POST:
            result = NHTTPi_SendData(state, "POST ", 5);
            break;
        case NHTTP_REQMETHOD_HEAD:
            result = NHTTPi_SendData(state, "HEAD ", 5);
            break;
    }
    if (result != SEND_OK) {
        return result;
    }
    if (request->proxyEnabled && !request->secure) {
        result = NHTTPi_SendData(state, request->url, urlLength);
        if (result != SEND_OK) {
            return result;
        }
    } else if (urlLength > request->pathStart) {
        result = NHTTPi_SendData(state, request->url + request->pathStart, urlLength - request->pathStart);
        if (result != SEND_OK) {
            return result;
        }
    } else {
        result = NHTTPi_SendData(state, "/", 1);
        if (result != SEND_OK) {
            return result;
        }
    }
    result = NHTTPi_SendData(state, " HTTP/1.1\r\n", 11);
    if (result != SEND_OK) {
        return result;
    }
    schemeLength = request->secure ? 8 : 7;
    result = NHTTPi_SendData(state, "Host: ", 6);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, request->url + schemeLength, request->hostEnd - schemeLength);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendData(state, "\r\n", 2);
    if (result != SEND_OK) {
        return result;
    }
    if (request->proxyEnabled && !request->secure) {
        result = NHTTPi_SendProxyAuthorization(state);
        if (result != SEND_OK) {
            return result;
        }
    }
    result = NHTTPi_SendBasicAuthorization(state);
    if (result != SEND_OK) {
        return result;
    }
    result = NHTTPi_SendHeaderList(state);
    if (result != SEND_OK) {
        return result;
    }
    if (request->method == NHTTP_REQMETHOD_POST) {
        int postResult = SEND_OK;

        if (request->isRawData) {
            postResult = NHTTPi_SendProcPostDataRaw(state);
        } else {
            if (request->encodingType == NHTTP_ENCODING_TYPE_AUTO) {
                for (isMultipart = FALSE, field = request->postData; field != NULL; field = field->next) {
                    if (field->isBinary) {
                        isMultipart = TRUE;
                        break;
                    }
                    if (field == request->postData->prev) {
                        break;
                    }
                }
            } else if (request->encodingType == NHTTP_ENCODING_TYPE_MULTIPART) {
                isMultipart = TRUE;
            } else {
                isMultipart = FALSE;
            }
            if (isMultipart) {
                postResult = NHTTPi_SendProcPostDataBinary(state);
            } else {
                postResult = NHTTPi_SendProcPostDataAscii(state);
            }
        }
        if (postResult != SEND_OK) {
            if (postResult == SEND_CALLBACK_ERROR) {
                state->result = NHTTP_ERROR_SOCKET;
            }
            return postResult;
        }
    } else {
        result = NHTTPi_SendData(state, "\r\n", 2);
        if (result != SEND_OK) {
            return result;
        }
    }
    result = SEND_OK;
    if (state->sendBufwp > 0) {
        int sent = NHTTPi_SocSend(request, info->socket, buffer, state->sendBufwp, 0);

        state->sendBufwp = 0;
        NHTTPi_memclr(buffer, NHTTP_SEND_BUFFER_SIZE);
        if (sent < 0) {
            result = SEND_ERROR;
        }
        if (sent == 0) {
            result = SEND_RECONNECT;
        }
    }
    state->sendBufwp = 0;
    NHTTPi_memclr(buffer, NHTTP_SEND_BUFFER_SIZE);
    return result;
}

// 0x8069EFB8: receives the header
BOOL NHTTPi_ThreadRecvHeaderProc(NHTTPThreadData* state) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(context)->reqQueue->request;
    NHTTPResponseInfo* response = request->response;
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    char last[4] = {0, 0, 0, 0};
    NHTTPi_HDRBUFLIST* block;

    if (connection != NULL) {
        connection->step = NHTTP_STEP_HEADER;
    }
    response->headerLen = 0;
    NHTTPi_memclr(state->tmpHeaderBuf, sizeof(state->tmpHeaderBuf));
    block = response->hdrBufBlock_p;
    state->recvBufwp = 0;
    while (TRUE) {
        int received;

        if (request->cancel) {
            return FALSE;
        }
        if (state->recvBufwp >= MAX_HEADER_SIZE) {
            state->result = NHTTP_ERROR_HTTPPARSE;
            return FALSE;
        }
        if (state->recvBufwp < (int)sizeof(response->hdrBufFirst)) {
            received = NHTTPi_SocRecv(mutexInfo, request, info->socket, (char*)&response->hdrBufFirst[state->recvBufwp],
                                      1, 0);
            last[state->recvBufwp & 3] = response->hdrBufFirst[state->recvBufwp];
        } else {
            int offset = state->recvBufwp & (sizeof(block->block) - 1);

            if (offset == 0) {
                if (block != NULL) {
                    block->next_p = (NHTTPi_HDRBUFLIST*)NHTTPi_alloc(sizeof(NHTTPi_HDRBUFLIST), 4);
                    block = block->next_p;
                } else {
                    block = (NHTTPi_HDRBUFLIST*)NHTTPi_alloc(sizeof(NHTTPi_HDRBUFLIST), 4);
                    response->hdrBufBlock_p = block;
                }
                if (block == NULL) {
                    state->result = NHTTP_ERROR_ALLOC;
                    return FALSE;
                }
                block->next_p = NULL;
            }
            received = NHTTPi_SocRecv(mutexInfo, request, info->socket, &block->block[offset], 1, 0);
            last[state->recvBufwp & 3] = block->block[offset];
        }
        if (received <= 0) {
            state->result = NHTTP_ERROR_REVOLUTIONWIFI;
            return FALSE;
        }
        state->recvBufwp += received;
        if (NHTTPi_CheckHeaderEnd(last, state->recvBufwp)) {
            response->headerLen = state->recvBufwp;
            if (response->headerLen == 0) {
                state->result = NHTTP_ERROR_HTTPPARSE;
                return FALSE;
            }
            return TRUE;
        }
    }
}

// 0x8069F1A4: reads the values of the header
BOOL NHTTPi_ThreadParseHeaderProc(NHTTPThreadData* state) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(context)->reqQueue->request;
    NHTTPResponseInfo* response = request->response;
    char* buffer = NHTTPi_GetThreadInfoP(context)->commBuf;
    int colon;
    int start;
    int length;

    if (!NHTTPi_loadFromHdrRecvBuf(response, state->tmpHeaderBuf, 0, sizeof(state->tmpHeaderBuf))) {
        state->result = NHTTP_ERROR_HTTPPARSE;
        return FALSE;
    }
    if (NHTTPi_strnicmp(state->tmpHeaderBuf, "HTTP/", 5) != 0) {
        state->result = NHTTP_ERROR_HTTPPARSE;
        return FALSE;
    }
    if (state->tmpHeaderBuf[8] != ' ') {
        state->result = NHTTP_ERROR_HTTPPARSE;
        return FALSE;
    }
    response->httpStatus = NHTTPi_strToInt(&state->tmpHeaderBuf[9], 3);
    if (response->httpStatus < 0) {
        state->result = NHTTP_ERROR_HTTPPARSE;
        return FALSE;
    }
    if (NHTTPi_findNextLineHdrRecvBuf(response, 12, response->headerLen, &colon, NULL) < 0) {
        state->result = NHTTP_ERROR_HTTPPARSE;
        return FALSE;
    }
    state->contentLength = NHTTPi_getHeaderValue(response, "Content-Length", &start);
    if (state->contentLength == 0) {
        state->result = NHTTP_ERROR_NONE;
        return FALSE;
    }
    if (state->contentLength > NHTTP_SEND_BUFFER_SIZE) {
        state->result = NHTTP_ERROR_HTTPPARSE;
        return FALSE;
    }
    if (state->contentLength > 0) {
        if (!NHTTPi_loadFromHdrRecvBuf(response, buffer, start, state->contentLength)) {
            state->result = NHTTP_ERROR_HTTPPARSE;
            return FALSE;
        }
        state->contentLength = NHTTPi_strToInt(buffer, state->contentLength);
        if (state->contentLength < 0) {
            state->result = NHTTP_ERROR_HTTPPARSE;
            return FALSE;
        }
        response->contentLength = state->contentLength;
    } else {
        response->contentLength = -1;
    }
    if (request->secure) {
        state->isKeepAlive = FALSE;
    } else {
        length = NHTTPi_getHeaderValue(response, "Connection", &start);
        if (length == 0) {
            state->result = NHTTP_ERROR_HTTPPARSE;
            state->isKeepAlive = FALSE;
            return FALSE;
        }
        if (NHTTPi_strnicmp(state->tmpHeaderBuf, "HTTP/1.1", 8) == 0) {
            state->isKeepAlive = TRUE;
        } else {
            state->isKeepAlive = FALSE;
        }
        if (length <= 0x100 && length > 0) {
            if (NHTTPi_compareTokenN_HdrRecvBuf(response, start, start + length, "Keep-Alive", 0) == 0) {
                state->isKeepAlive = TRUE;
            }
            if (NHTTPi_compareTokenN_HdrRecvBuf(response, start, start + length, "Close", 0) == 0) {
                state->isKeepAlive = FALSE;
            }
        }
    }
    state->isChunked = NHTTPi_getHeaderValue(response, "Transfer-Encoding", &start);
    if (state->isChunked == 0) {
        state->result = NHTTP_ERROR_HTTPPARSE;
        return FALSE;
    }
    if (state->isChunked > 0x100) {
        state->isChunked = FALSE;
    } else {
        state->isChunked = state->isChunked > 0
                               ? NHTTPi_compareTokenN_HdrRecvBuf(response, start, start + state->isChunked, "chunked", ';') == 0
                               : FALSE;
    }
    state->result = NHTTP_ERROR_NONE;
    response->isHeaderParse = TRUE;
    return TRUE;
}

// Receives the rest of a line, returns its length.
static inline int NHTTPi_SkipLineBuf(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket) {
    char last[2];
    int pos;
    int length = 0;

    last[0] = 0;
    last[1] = 0;
    pos = 0;
    while (last[pos & 1] != '\r' || last[(pos - 1) & 1] != '\n') {
        int received = NHTTPi_SocRecv(mutexInfo, request, socket, &last[pos & 1], 1, 0);

        if (received <= 0) {
            return received;
        }
        length += received;
        pos++;
    }
    return length;
}

// 0x8069F4D4: receives the data
BOOL NHTTPi_ThreadRecvBodyProc(NHTTPThreadData* state) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPRequestInfo* request = NHTTPi_GetReqInfoP(context)->reqQueue->request;
    NHTTPResponseInfo* response = request->response;
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);
    NHTTPConnectionInfo* connection = NHTTPi_Request2Connection(mutexInfo, request);
    char* buffer = NHTTPi_GetThreadInfoP(context)->commBuf;
    int received;

    if (request->method == NHTTP_REQMETHOD_HEAD || response->httpStatus == 204 || response->httpStatus == 304 ||
        (response->httpStatus >= 100 && response->httpStatus < 200)) {
        return TRUE;
    }
    NHTTPi_SetVirtualContentLength(connection, 0);
    if (connection != NULL) {
        connection->step = NHTTP_STEP_BODY;
    }
    if (state->contentLength >= 0) {
        NHTTPi_SetVirtualContentLength(connection, state->contentLength);
        while (state->contentLength > 0) {
            if (state->result != NHTTP_ERROR_BUFFULL && !NHTTPi_BufFull(mutexInfo, response)) {
                state->result = NHTTP_ERROR_BUFFULL;
                response->recvBuf_p = state->tmpBodyBuf;
                response->recvBufLen = sizeof(state->tmpBodyBuf);
            }
            if (state->result == NHTTP_ERROR_BUFFULL) {
                received = NHTTPi_RecvBufN(mutexInfo, request, info->socket, 0, state->contentLength, 0);
            } else {
                received =
                    NHTTPi_RecvBufN(mutexInfo, request, info->socket, response->bodyLen, state->contentLength, 0);
            }
            if (received < 0) {
                return FALSE;
            }
            if (received == 0) {
                break;
            }
            if (state->result != NHTTP_ERROR_BUFFULL) {
                response->bodyLen += received;
                response->totalBodyLen += received;
            }
            state->contentLength -= received;
        }
        if (state->result != NHTTP_ERROR_BUFFULL) {
            if (state->contentLength != 0) {
                state->result =
                    NHTTPi_isRecvBufFull(response, response->bodyLen) ? NHTTP_ERROR_BUFFULL
                                                                      : NHTTP_ERROR_REVOLUTIONWIFI;
            } else {
                state->result = NHTTP_ERROR_NONE;
            }
        }
    } else {
        state->result = NHTTP_ERROR_REVOLUTIONWIFI;
        if (state->isChunked) {
            char last[2];
            int chunkSize = -1;

            while (TRUE) {
                last[0] = 0;
                last[1] = 0;
                for (state->recvBufwp = 0; state->recvBufwp < NHTTP_SEND_BUFFER_SIZE; state->recvBufwp++) {
                    int pos;
                    char c;

                    if (NHTTPi_SocRecv(mutexInfo, request, info->socket, buffer + state->recvBufwp, 1, 0) < 0) {
                        return FALSE;
                    }
                    pos = state->recvBufwp;
                    last[pos & 1] = buffer[pos];
                    c = last[pos & 1];
                    if (c == ';' || (c == '\n' && last[(pos - 1) & 1] == '\r')) {
                        if (c == '\n') {
                            pos--;
                        } else if (NHTTPi_SkipLineBuf(mutexInfo, request, info->socket) <= 0) {
                            return FALSE;
                        }
                        if (pos == 0) {
                            return FALSE;
                        }
                        chunkSize = NHTTPi_strToHex(buffer, pos);
                        if (chunkSize < 0) {
                            return FALSE;
                        }
                        break;
                    }
                }
                if (state->recvBufwp == NHTTP_SEND_BUFFER_SIZE) {
                    state->result = NHTTP_ERROR_HTTPPARSE;
                    return FALSE;
                }
                if (chunkSize <= 0) {
                    break;
                }
                NHTTPi_SetVirtualContentLength(connection, chunkSize);
                while (chunkSize > 0) {
                    if (state->result != NHTTP_ERROR_BUFFULL && !NHTTPi_BufFull(mutexInfo, response)) {
                        state->result = NHTTP_ERROR_BUFFULL;
                        response->recvBuf_p = state->tmpBodyBuf;
                        response->recvBufLen = sizeof(state->tmpBodyBuf);
                    }
                    if (state->result == NHTTP_ERROR_BUFFULL) {
                        received = NHTTPi_RecvBufN(mutexInfo, request, info->socket, 0, chunkSize, 0);
                    } else {
                        received =
                            NHTTPi_RecvBufN(mutexInfo, request, info->socket, response->bodyLen, chunkSize, 0);
                    }
                    if (received <= 0) {
                        return FALSE;
                    }
                    chunkSize -= received;
                    if (state->result != NHTTP_ERROR_BUFFULL) {
                        response->bodyLen += received;
                        response->totalBodyLen += received;
                    }
                    if (chunkSize == 0 && NHTTPi_SocRecv(mutexInfo, request, info->socket, buffer, 2, 0) <= 0) {
                        return FALSE;
                    }
                }
            }
            NHTTPi_SkipLineBuf(mutexInfo, request, info->socket);
            if (state->result != NHTTP_ERROR_BUFFULL) {  // the rest of the data is lost
                state->result = NHTTP_ERROR_NONE;
            }
        } else {
            while (TRUE) {
                if (!NHTTPi_BufFull(mutexInfo, response)) {
                    state->result = NHTTP_ERROR_BUFFULL;
                    response->recvBuf_p = state->tmpBodyBuf;
                    response->recvBufLen = sizeof(state->tmpBodyBuf);
                }
                if (state->result == NHTTP_ERROR_BUFFULL) {
                    received = NHTTPi_RecvBuf(mutexInfo, request, info->socket, 0, 0);
                } else {
                    received = NHTTPi_RecvBuf(mutexInfo, request, info->socket, response->bodyLen, 0);
                }
                if (received < 0) {
                    return FALSE;
                }
                if (received == 0) {
                    if (state->result != NHTTP_ERROR_BUFFULL) {
                        state->result = NHTTP_ERROR_NONE;
                    }
                    break;
                }
                if (state->result != NHTTP_ERROR_BUFFULL) {
                    response->bodyLen += received;
                    response->totalBodyLen += received;
                }
            }
        }
    }
    connection = NHTTPi_Response2Connection(mutexInfo, response);
    if (state->result == NHTTP_ERROR_NONE && connection != NULL) {
        NHTTPi_ReceivedCallback(mutexInfo, connection);
    }
    return TRUE;
}

// 0x8069FAC4: the function of the thread
void NHTTPi_CommThreadProcMain(void) {
    NHTTPThreadData state;
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPReqInfo* currentInfo = NHTTPi_GetReqInfoP(context);

    state.id = -1;
    NHTTPi_memclr(state.preHostname, sizeof(state.preHostname));
    NHTTPi_memclr(state.tmpBodyBuf, sizeof(state.tmpBodyBuf));
    state.hostaddr = -1;
    state.preHostaddr = -1;
    state.sendBufwp = 0;
    state.isKeepAlive = FALSE;
    state.isChunked = FALSE;
    state.restartConnect = FALSE;
    state.contentLength = 0;
    state.result = NHTTP_ERROR_NONE;
    while (!info->isQuitting) {
        if (!state.restartConnect) {
            if (!NHTTPi_ThreadExecReqQueue(&state)) {
                continue;
            }
            if (currentInfo->reqQueue->request->cancel) {
                NHTTPi_ThreadReqEnd(&state);
                continue;
            }
            if (!NHTTPi_ThreadHostAddrProc(&state)) {
                NHTTPi_ThreadReqEnd(&state);
                continue;
            }
        }
        if (state.restartConnect == TRUE) {
            state.restartConnect = FALSE;
        }
        if (!NHTTPi_ThreadConnectProc(&state)) {
            NHTTPi_ThreadReqEnd(&state);
            continue;
        }
        switch (NHTTPi_ThreadProxyProc(&state)) {
            case SEND_RECONNECT:
                state.restartConnect = TRUE;
                continue;
            case SEND_ERROR:
                NHTTPi_ThreadReqEnd(&state);
                continue;
            case SEND_OK:
                break;
        }
        switch (NHTTPi_ThreadSendProc(&state)) {
            case SEND_RECONNECT:
                state.restartConnect = TRUE;
                continue;
            case SEND_ERROR:
            case SEND_CALLBACK_ERROR:
                NHTTPi_ThreadReqEnd(&state);
                continue;
            case SEND_OK:
                break;
        }
        if (currentInfo->reqQueue->request->cancel) {
            NHTTPi_ThreadReqEnd(&state);
            continue;
        }
        if (!NHTTPi_ThreadRecvHeaderProc(&state)) {
            NHTTPi_ThreadReqEnd(&state);
            continue;
        }
        if (!NHTTPi_ThreadParseHeaderProc(&state)) {
            NHTTPi_ThreadReqEnd(&state);
            continue;
        }
        NHTTPi_ThreadRecvBodyProc(&state);
        NHTTPi_ThreadReqEnd(&state);
    }
}
