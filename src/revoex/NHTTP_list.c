// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

// Queue of the waiting requests.

// 0x8069A768
void NHTTPi_InitListInfo(NHTTPListInfo* info) {
    info->reqQueue = NULL;
    info->nextRequestId = 0;
}

// 0x8069A778
int NHTTPi_setReqQueue(NHTTPListInfo* info, NHTTPRequestInfo* request) {
    int id = -1;
    NHTTPReqQueue* item = (NHTTPReqQueue*)NHTTPi_alloc(sizeof(NHTTPReqQueue), 4);

    if (item != NULL) {
        if (info->reqQueue != NULL) {
            item->prev = info->reqQueue->prev;
            item->next = info->reqQueue;
            info->reqQueue->prev->next = item;
            info->reqQueue->prev = item;
        } else {
            item->prev = item;
            item->next = item;
            info->reqQueue = item;
        }
        item->requestId = info->nextRequestId++;
        item->request = request;
        item->socket = -1;
        id = item->requestId;
        if (info->nextRequestId < 0) {
            info->nextRequestId = 0;
        }
    }
    return id;
}

// 0x8069A844
BOOL NHTTPi_freeReqQueue(NHTTPListInfo* info, NHTTPMutexInfo* mutexInfo, int id) {
    NHTTPReqQueue* current;
    NHTTPReqQueue* queue = info->reqQueue;
    NHTTPReqQueue* found = NULL;
    BOOL result = FALSE;

    if (queue != NULL) {
        if (queue->requestId == id) {
            found = queue;
        } else {
            for (current = queue->next; current != queue; current = current->next) {
                if (current->requestId == id) {
                    found = current;
                    break;
                }
            }
        }
    }
    if (found != NULL) {
        NHTTPConnectionInfo* connection;

        if (queue != queue->prev) {
            found->prev->next = found->next;
            found->next->prev = found->prev;
            if (info->reqQueue == found) {
                info->reqQueue = found->next;
            }
        } else {
            info->reqQueue = NULL;
        }
        connection = NHTTPi_Request2Connection(mutexInfo, found->request);
        NHTTPi_destroyRequestObject(mutexInfo, found->request);
        NHTTPi_free(found);
        if (connection != NULL) {
            connection->error = NHTTP_ERROR_CANCELED;
            NHTTPi_CompleteCallback(mutexInfo, connection);
        }
        result = TRUE;
    }
    return result;
}

// 0x8069A960
void NHTTPi_allFreeReqQueue(NHTTPListInfo* info, NHTTPMutexInfo* mutexInfo) {
    while (info->reqQueue != NULL) {
        NHTTPi_freeReqQueue(info, mutexInfo, info->reqQueue->requestId);
    }
}

// 0x8069A9B4
NHTTPReqQueue* NHTTPi_getReqFromReqQueue(NHTTPListInfo* info) {
    return (NHTTPReqQueue*)NHTTPi_getHdrFromList((NHTTPHeader**)&info->reqQueue);
}
