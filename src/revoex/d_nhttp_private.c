// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

// The interface to the connections.

// 0x8069FCC8: makes a connection with its request
NHTTPConnectionInfo* NHTTPCreateConnection(const char* url, int method, char* buffer, u32 bufferSize,
                             NHTTPConnectionCallback callback, void* userParam) {
    NHTTPConnectionInfo* connection;
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPBgnEndInfo* info = NHTTPi_GetBgnEndInfoP(context);
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(context);

    connection = (NHTTPConnectionInfo*)NHTTPi_alloc(sizeof(NHTTPConnectionInfo), 32);
    if (connection == NULL) {
        NHTTPi_SetError(info, NHTTP_ERROR_ALLOC);
        return NULL;
    }
    NHTTPi_memclr((char*)connection, sizeof(NHTTPConnectionInfo));
    connection->request = NHTTP_CreateRequest(info, url, method, buffer, bufferSize, userParam, NULL, NULL);
    if (connection->request == NULL) {
        NHTTPi_free(connection);
        return NULL;
    }
    connection->response = connection->request->response;
    connection->step = NHTTP_STEP_NONE;
    connection->callback = callback;
    connection->postSendBuf = NULL;
    connection->postSendSize = 0;
    connection->requestId = -1;
    NHTTPi_CommitConnectionList(mutexInfo, connection);
    connection->error = NHTTP_ERROR_BUSY;
    connection->sslError = 0;
    connection->inProgress = 1;
    NHTTPi_SetVirtualContentLength(connection, 0);
    connection->requestCallback = NULL;
    connection->recvBufferOffset = 0;
    connection->recvBufferRemaining = 0;
    NHTTPi_memclr(connection->recvBuffer, sizeof(connection->recvBuffer));
    return connection;
}

// 0x8069FE10: adds the request of a connection to the queue
int NHTTPStartConnection(NHTTPConnectionInfo* handle) {
    NHTTPSysInfo* context = NHTTPi_GetSystemInfoP();
    NHTTPConnectionInfo* connection = NHTTPi_GetConnection(NHTTPi_GetMutexInfoP(context), handle);

    if (connection == NULL) {
        return -1;
    }
    if (connection->request == NULL) {
        return -1;
    }
    connection->requestId = NHTTP_SendRequestAsync(context, connection->request);
    if (connection->requestId >= 0) {
        connection->step = NHTTP_STEP_WAITING;
    }
    return 0;
}

// 0x8069FE9C: gives the buffer of the answer, returns the length of the data
int NHTTPGetBodyBuffer(NHTTPConnectionInfo* handle, char** buffer, int* bufferSize) {
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(NHTTPi_GetSystemInfoP());
    NHTTPConnectionInfo* connection = NHTTPi_GetConnection(mutexInfo, handle);

    if (connection != NULL) {
        NHTTPResponseInfo* response = NHTTPi_Connection2Response(mutexInfo, connection);

        if (response != NULL) {
            *buffer = response->recvBuf_p;
            *bufferSize = response->recvBufLen;
            return response->bodyLen;
        }
        return -1;
    }
    return -1;
}

// 0x8069FF38
void* NHTTPGetUserParam(NHTTPConnectionInfo* handle) {
    NHTTPMutexInfo* mutexInfo = NHTTPi_GetMutexInfoP(NHTTPi_GetSystemInfoP());
    NHTTPConnectionInfo* connection = NHTTPi_GetConnection(mutexInfo, handle);

    if (connection != NULL) {
        NHTTPResponseInfo* response = NHTTPi_Connection2Response(mutexInfo, connection);

        if (response != NULL) {
            return response->param_p;
        }
        return NULL;
    }
    return NULL;
}

// 0x8069FFAC: error of a connection
int NHTTPGetConnectionError(NHTTPConnectionInfo* handle) {
    NHTTPConnectionInfo* connection = NHTTPi_GetConnection(NHTTPi_GetMutexInfoP(NHTTPi_GetSystemInfoP()), handle);

    if (connection != NULL) {
        return connection->error;
    }
    return -1;
}
