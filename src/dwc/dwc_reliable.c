// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_reliable.h"

#include "dwc/dwc_common.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"

#define QUEUE_SIZE_MAX 0x8000
#define QUEUE_SIZE_LIMIT 0x6000
#define RETRY_MAX 3

typedef struct DWCReliableQueueNode {
    /* 0x00 */ GT2Connection connection;
    /* 0x04 */ GT2Byte* buffer; // NULL when it is sent
    /* 0x08 */ int size;
    /* 0x0C */ struct DWCReliableQueueNode* next;
} DWCReliableQueueNode;

typedef struct ReliableQueue {
    /* 0x00 */ DWCReliableQueueNode* head;
    /* 0x04 */ int size;
} ReliableQueue;

static ReliableQueue s_reliable_queue;

void DWCi_InitReliableQueue(void) {
    s_reliable_queue.head = NULL;
    s_reliable_queue.size = 0;
}

void DWCi_CleanupReliableQueue(void) {
    DWCReliableQueueNode* entry = s_reliable_queue.head;

    while (entry != NULL) {
        s_reliable_queue.head = entry->next;
        DWC_Free(DWC_ALLOCTYPE_BASE, entry->buffer, entry->size);
        DWC_Free(DWC_ALLOCTYPE_BASE, entry, 0);
        entry = s_reliable_queue.head;
    }

    DWCi_InitReliableQueue();
}

BOOL DWCi_IsReliableQueueFree(void) {
    return s_reliable_queue.size < QUEUE_SIZE_LIMIT;
}

BOOL DWCi_ProcessReliableQueue(void) {
    return DWCi_ProcessReliableQueueEx(gt2Send);
}

BOOL DWCi_ProcessReliableQueueEx(DWCReliableSendCallback sendCallback) {
    DWCReliableQueueNode* entry;
    int retry;

    for (entry = s_reliable_queue.head; entry != NULL; entry = entry->next) {
        for (retry = 0; retry < RETRY_MAX; retry++) {
            if (sendCallback(entry->connection, entry->buffer, entry->size, GT2True) == GT2Success) {
                s_reliable_queue.size -= entry->size;
                DWC_Free(DWC_ALLOCTYPE_BASE, entry->buffer, entry->size);
                entry->buffer = NULL;
                entry->size = 0;
                entry->connection = NULL;
                break;
            }
        }

        if (retry == RETRY_MAX) {
            DWC_Printf(DWC_REPORTFLAG_TRANSPORT, "DWCi_ProcessReliableQueue() retry count exceeded!\n");
            break;
        }
    }

    // remove the entries that are sent
    entry = s_reliable_queue.head;
    while (entry != NULL) {
        if (entry->buffer != NULL) {
            break;
        }
        s_reliable_queue.head = entry->next;
        DWC_Free(DWC_ALLOCTYPE_BASE, entry, 0);
        entry = s_reliable_queue.head;
    }

    return entry == NULL;
}

BOOL DWCi_InsertReliableQueue(GT2Connection connection, const void* data, int size) {
    DWCReliableQueueNode** link;
    DWCReliableQueueNode* entry;

    if (s_reliable_queue.size + size > QUEUE_SIZE_MAX) {
        return FALSE;
    }

    link = &s_reliable_queue.head;
    entry = s_reliable_queue.head;
    while (entry != NULL) {
        link = &entry->next;
        entry = entry->next;
    }

    *link = DWC_Alloc(DWC_ALLOCTYPE_BASE, sizeof(DWCReliableQueueNode));
    if (*link == NULL) {
        return FALSE;
    }

    (*link)->buffer = DWC_Alloc(DWC_ALLOCTYPE_BASE, size);
    if ((*link)->buffer == NULL) {
        DWC_Free(DWC_ALLOCTYPE_BASE, *link, sizeof(DWCReliableQueueNode));
        *link = NULL;
        return FALSE;
    }

    (*link)->connection = connection;
    (*link)->size = size;
    (*link)->next = NULL;
    DWCi_Np_CPUCopyFast((*link)->buffer, data, size);
    s_reliable_queue.size += size;
    return TRUE;
}
