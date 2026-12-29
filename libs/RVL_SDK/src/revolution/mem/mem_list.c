#include <revolution/MEM.h>

// Gets the list node from a list object
#define OBJECT_GET_NODE(list, object) ((MEMLink*)((char*)object + list->offset))

void MEMInitList(MEMList* list, u16 offset) {
    list->headObject = NULL;
    list->tailObject = NULL;
    list->numObjects = 0;
    list->offset = offset;
}

static void SetFirstObject_(MEMList* list, void* object) {
    MEMLink* node = OBJECT_GET_NODE(list, object);
    node->nextObject = NULL;
    node->prevObject = NULL;

    list->headObject = object;
    list->tailObject = object;
    list->numObjects++;
}

void MEMAppendListObject(MEMList* list, void* object) {
    MEMLink* node;
    MEMLink* tail;

    if (list->headObject == NULL) {
        SetFirstObject_(list, object);
    } else {
        node = OBJECT_GET_NODE(list, object);
        node->prevObject = list->tailObject;
        node->nextObject = NULL;

        tail = OBJECT_GET_NODE(list, list->tailObject);
        tail->nextObject = object;

        list->tailObject = object;
        list->numObjects++;
    }
}

void MEMRemoveListObject(MEMList* list, void* object) {
    MEMLink* node = OBJECT_GET_NODE(list, object);

    if (node->prevObject == NULL) {
        list->headObject = node->nextObject;
    } else {
        OBJECT_GET_NODE(list, node->prevObject)->nextObject = node->nextObject;
    }

    if (node->nextObject == NULL) {
        list->tailObject = node->prevObject;
    } else {
        OBJECT_GET_NODE(list, node->nextObject)->prevObject = node->prevObject;
    }

    node->prevObject = NULL;
    node->nextObject = NULL;

    list->numObjects--;
}

void* MEMGetNextListObject(MEMList* list, void* object) {
    if (object == NULL) {
        return list->headObject;
    }

    return OBJECT_GET_NODE(list, object)->nextObject;
}
