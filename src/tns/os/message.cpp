// Message queues (OSMessage.h): ring buffers that threads can wait on.

#include "os_internal.hpp"

using tns::os::InterruptLock;

namespace {

// Waits until the queue has room. False if it is full and the caller does not
// want to wait.
bool waitForRoom(OSMessageQueue* queue, u32 flags) {
    while (queue->size >= queue->capacity) {
        if (!(flags & OS_MSG_BLOCKING)) {
            return false;
        }
        OSSleepThread(&queue->sendQueue);
    }
    return true;
}

} // namespace

extern "C" {

void OSInitMessageQueue(OSMessageQueue* queue, OSMessage* buffer,
                        s32 capacity) {
    OSInitThreadQueue(&queue->sendQueue);
    OSInitThreadQueue(&queue->recvQueue);
    queue->buffer = buffer;
    queue->capacity = capacity;
    queue->front = 0;
    queue->size = 0;
}

BOOL OSSendMessage(OSMessageQueue* queue, OSMessage mesg, u32 flags) {
    InterruptLock lock;
    if (!waitForRoom(queue, flags)) {
        return FALSE;
    }

    queue->buffer[(queue->front + queue->size) % queue->capacity] = mesg;
    queue->size++;
    OSWakeupThread(&queue->recvQueue);
    return TRUE;
}

BOOL OSJamMessage(OSMessageQueue* queue, OSMessage mesg, u32 flags) {
    InterruptLock lock;
    if (!waitForRoom(queue, flags)) {
        return FALSE;
    }

    queue->front = (queue->front + queue->capacity - 1) % queue->capacity;
    queue->buffer[queue->front] = mesg;
    queue->size++;
    OSWakeupThread(&queue->recvQueue);
    return TRUE;
}

BOOL OSReceiveMessage(OSMessageQueue* queue, OSMessage* mesg, u32 flags) {
    InterruptLock lock;
    while (queue->size == 0) {
        if (!(flags & OS_MSG_BLOCKING)) {
            return FALSE;
        }
        OSSleepThread(&queue->recvQueue);
    }

    if (mesg != nullptr) {
        *mesg = queue->buffer[queue->front];
    }
    queue->front = (queue->front + 1) % queue->capacity;
    queue->size--;
    OSWakeupThread(&queue->sendQueue);
    return TRUE;
}

} // extern "C"
