// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

// The list of the connections and the one object of the library.

enum {
    FIND_CONNECTION = 0,
    FIND_REQUEST = 1,
    FIND_RESPONSE = 2,
    LIST_ADD = 3,
    LIST_REMOVE = 4
};

typedef struct NHTTPCompletionInfo {
    BOOL initialized;  // +0x00
    OSMutex mutex;     // +0x04
    OSCond cond;       // +0x1C
} NHTTPCompletionInfo;

static NHTTPCompletionInfo NHTTPiStaticResource;
static NHTTPSysInfo sysInfo;
static NHTTPSysInfo* sysInfo_p;
static NHTTPConnectionInfo* sConnectionList;

// 0x806A0B48: tells the waiting threads that the connection has ended
void NHTTPi_NotifyCompletion(NHTTPConnectionInfo* connection) {
    NHTTPCompletionInfo* info = &NHTTPiStaticResource;

    if (!info->initialized) {
        OSInitMutex(&info->mutex);
        OSInitCond(&info->cond);
        info->initialized = TRUE;
    }
    OSLockMutex(&info->mutex);
    connection->inProgress = 0;
    OSSignalCond(&info->cond);
    OSUnlockMutex(&info->mutex);
}

// 0x806A0BC4: finds, adds or removes a connection
NHTTPConnectionInfo* NHTTPi_ControlConnectionList(NHTTPMutexInfo* mutexInfo, void* handle, u32 mode) {
    NHTTPConnectionInfo* result = NULL;

    NHTTPi_lockReqList(mutexInfo);
    if (mode == LIST_ADD) {
        result = (NHTTPConnectionInfo*)handle;
        result->next = sConnectionList;
        sConnectionList = result;
    } else {
        NHTTPConnectionInfo* connection;
        NHTTPConnectionInfo** link = &sConnectionList;

        while ((connection = *link) != NULL) {
            switch ((int)mode) {
                case FIND_CONNECTION:
                    if (connection == handle) {
                        result = connection;
                    }
                    break;
                case FIND_REQUEST:
                    if (connection->request == handle) {
                        result = connection;
                    }
                    break;
                case FIND_RESPONSE:
                    if (connection->response == handle) {
                        result = connection;
                    }
                    break;
                case LIST_REMOVE:
                    if (connection == handle) {
                        result = connection;
                        *link = connection->next;
                    }
                    break;
            }
            if (result != NULL) {
                break;
            }
            link = &(*link)->next;
        }
    }
    NHTTPi_unlockReqList(mutexInfo);
    return result;
}

// 0x806A0CD4
int NHTTPi_CommitConnectionList(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection) {
    return NHTTPi_ControlConnectionList(mutexInfo, connection, LIST_ADD) != NULL ? 0 : -1;
}

// 0x806A0D04
int NHTTPi_OmitConnectionList(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection) {
    return NHTTPi_ControlConnectionList(mutexInfo, connection, LIST_REMOVE) != NULL ? 0 : -1;
}

// 0x806A0D34: request of a connection
NHTTPRequestInfo* NHTTPi_Connection2Request(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection) {
    NHTTPConnectionInfo* found = NHTTPi_ControlConnectionList(mutexInfo, connection, FIND_CONNECTION);

    return found != NULL ? found->request : NULL;
}

// 0x806A0D6C: answer of a connection
NHTTPResponseInfo* NHTTPi_Connection2Response(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection) {
    NHTTPConnectionInfo* found = NHTTPi_ControlConnectionList(mutexInfo, connection, FIND_CONNECTION);

    return found != NULL ? found->response : NULL;
}

// 0x806A0DA4
NHTTPConnectionInfo* NHTTPi_Request2Connection(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request) {
    return NHTTPi_ControlConnectionList(mutexInfo, request, FIND_REQUEST);
}

// 0x806A0DAC
NHTTPConnectionInfo* NHTTPi_Response2Connection(NHTTPMutexInfo* mutexInfo, NHTTPResponseInfo* response) {
    return NHTTPi_ControlConnectionList(mutexInfo, response, FIND_RESPONSE);
}

// 0x806A0DB4
NHTTPConnectionInfo* NHTTPi_GetConnection(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection) {
    return NHTTPi_ControlConnectionList(mutexInfo, connection, FIND_CONNECTION);
}

// 0x806A0DBC: request of a handle that may be a connection
NHTTPRequestInfo* NHTTPi_GetRequest(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* handle) {
    NHTTPConnectionInfo* connection = NHTTPi_ControlConnectionList(mutexInfo, handle, FIND_CONNECTION);

    return connection != NULL ? connection->request : handle;
}

// 0x806A0E00: answer of a handle that may be a connection
NHTTPResponseInfo* NHTTPi_GetResponse(NHTTPMutexInfo* mutexInfo, NHTTPResponseInfo* handle) {
    NHTTPConnectionInfo* connection = NHTTPi_ControlConnectionList(mutexInfo, handle, FIND_CONNECTION);

    return connection != NULL ? connection->response : handle;
}

// 0x806A0E44: number of connections
int NHTTPi_GetConnectionListLength(void) {
    NHTTPConnectionInfo* connection;
    int count = 0;

    for (connection = sConnectionList; connection != NULL; connection = connection->next) {
        count++;
    }
    return count;
}

// 0x806A0E64: asks the user for data of a POST
int NHTTPi_PostSendCallback(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection, const char* name, int offset) {
    const char* data;
    int size;
    int result = -1;

    if (NHTTPi_GetConnection(mutexInfo, connection) != NULL && NHTTPi_Connection2Response(mutexInfo, connection) != NULL &&
        connection->callback != NULL) {
        NHTTPPostSendArg arg;
        NHTTPConnectionInfo* found;

        arg.label = name;
        arg.buf = connection->postSendBuf;
        arg.size = connection->postSendSize;
        arg.offset = offset;
        result = connection->callback(connection, NHTTP_EVENT_POST_SEND, &arg);
        size = arg.size;
        data = arg.buf;
        found = NHTTPi_GetConnection(mutexInfo, connection);
        if (found != NULL) {
            found->postSendBuf = data;
            found->postSendSize = size;
        }
    }
    return result;
}

// 0x806A0F4C: the buffer is full, the user may give a new one
void NHTTPi_BufferFullCallback(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection) {
    if (NHTTPi_GetConnection(mutexInfo, connection) != NULL) {
        NHTTPResponseInfo* response = NHTTPi_Connection2Response(mutexInfo, connection);

        if (response != NULL && connection->callback != NULL) {
            NHTTPBodyBufArg arg;
            char* buffer;
            int bufferSize;
            int bodyLen;

            arg.buf = response->recvBuf_p;
            arg.size = response->recvBufLen;
            arg.offset = response->bodyLen;
            connection->callback(connection, NHTTP_EVENT_BODY_RECV_FULL, &arg);
            bodyLen = arg.offset;
            bufferSize = arg.size;
            buffer = arg.buf;
            connection = NHTTPi_GetConnection(mutexInfo, connection);
            if (connection != NULL) {
                response = NHTTPi_Connection2Response(mutexInfo, connection);
                if (response != NULL) {
                    response->recvBuf_p = buffer;
                    response->recvBufLen = bufferSize;
                    response->bodyLen = bodyLen;
                }
            }
        }
    }
}

// 0x806A1064: all data is received
void NHTTPi_ReceivedCallback(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection) {
    if (NHTTPi_GetConnection(mutexInfo, connection) != NULL) {
        NHTTPResponseInfo* response = NHTTPi_Connection2Response(mutexInfo, connection);

        if (response != NULL && connection->callback != NULL) {
            NHTTPBodyBufArg arg;
            char* buffer;
            int bufferSize;
            int bodyLen;

            arg.buf = response->recvBuf_p;
            arg.size = response->recvBufLen;
            arg.offset = response->bodyLen;
            connection->callback(connection, NHTTP_EVENT_BODY_RECV_DONE, &arg);
            bodyLen = arg.offset;
            bufferSize = arg.size;
            buffer = arg.buf;
            connection = NHTTPi_GetConnection(mutexInfo, connection);
            if (connection != NULL) {
                response = NHTTPi_Connection2Response(mutexInfo, connection);
                if (response != NULL) {
                    response->recvBuf_p = buffer;
                    response->recvBufLen = bufferSize;
                    response->bodyLen = bodyLen;
                }
            }
        }
    }
}

// 0x806A117C: the request has ended
void NHTTPi_CompleteCallback(NHTTPMutexInfo* mutexInfo, NHTTPConnectionInfo* connection) {
    if (NHTTPi_GetConnection(mutexInfo, connection) != NULL && connection->callback != NULL) {
        connection->callback(connection, NHTTP_EVENT_COMPLETE, NULL);
    }
}

// 0x806A11D4: the one object of the library
NHTTPSysInfo* NHTTPi_GetSystemInfoP(void) {
    if (sysInfo_p == NULL) {
        sysInfo_p = &sysInfo;
        NHTTPi_InitBgnEndInfo(&sysInfo.bgnEndInfo);
        NHTTPi_InitListInfo(&sysInfo.listInfo);
        NHTTPi_InitRequestInfo(&sysInfo.reqInfo);
        NHTTPi_InitMutexInfo(&sysInfo.mutexInfo);
        NHTTPi_InitThreadInfo(&sysInfo.threadInfo);
    }
    return sysInfo_p;
}

// 0x806A123C
NHTTPBgnEndInfo* NHTTPi_GetBgnEndInfoP(NHTTPSysInfo* context) {
    return &context->bgnEndInfo;
}

// 0x806A1240
NHTTPListInfo* NHTTPi_GetListInfoP(NHTTPSysInfo* context) {
    return &context->listInfo;
}

// 0x806A1248
NHTTPReqInfo* NHTTPi_GetReqInfoP(NHTTPSysInfo* context) {
    return &context->reqInfo;
}

// 0x806A1250
NHTTPThreadInfo* NHTTPi_GetThreadInfoP(NHTTPSysInfo* context) {
    return &context->threadInfo;
}

// 0x806A1258
NHTTPMutexInfo* NHTTPi_GetMutexInfoP(NHTTPSysInfo* context) {
    return &context->mutexInfo;
}

// 0x806A1260
void NHTTPi_SetVirtualContentLength(NHTTPConnectionInfo* connection, int length) {
    if (connection != NULL) {
        connection->virtualContentLength = length;
    }
}

// 0x806A1270
int NHTTPi_GetVirtualContentLength(NHTTPConnectionInfo* connection) {
    if (connection != NULL) {
        return connection->virtualContentLength;
    }
    return 0;
}

// 0x806A1288
void NHTTPi_InitConnectionList(void) {
    if (sConnectionList != NULL) {
        int count = NHTTPi_GetConnectionListLength();

        if (count != 0) {
            printf("*warning: %d connections rests! Please free connections.\n", count);
        }
    }
    sConnectionList = NULL;
}
