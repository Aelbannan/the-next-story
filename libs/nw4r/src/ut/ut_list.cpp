// Ported From https://github.com/kiwi515/ogws/blob/master/src/nw4r/ut/ut_list.cpp

#include "nw4r/ut/ut_list.h"

namespace nw4r {
namespace ut {

#define NODE_PTR(list, object) ((Link *)(((char *)object) + list->offset))

void List_Init(List *list, u16 offset) {
    list->headObject = nullptr;
    list->tailObject = nullptr;
    list->numObjects = 0;
    list->offset = offset;
}

void List_Append(List *list, void *object) {
    if (list->headObject == nullptr) {
        Link *node = NODE_PTR(list, object);
        node->nextObject = nullptr;
        node->prevObject = nullptr;
        list->headObject = object;
        list->tailObject = object;
        list->numObjects++;
    } else {
        Link *node = NODE_PTR(list, object);
        node->prevObject = list->tailObject;
        node->nextObject = nullptr;
        NODE_PTR(list, list->tailObject)->nextObject = object;
        list->tailObject = object;
        list->numObjects++;
    }
}

void List_Prepend(List *list, void *object) {
    if (list->headObject == nullptr) {
        Link *node = NODE_PTR(list, object);
        node->nextObject = nullptr;
        node->prevObject = nullptr;
        list->headObject = object;
        list->tailObject = object;
        list->numObjects++;
    } else {
        Link *node = NODE_PTR(list, object);
        node->prevObject = nullptr;
        node->nextObject = list->headObject;
        NODE_PTR(list, list->headObject)->prevObject = object;
        list->headObject = object;
        list->numObjects++;
    }
}

void List_Insert(List *list, void *next, void *object) {
    if (next == nullptr) {
        List_Append(list, object);
    } else if (next == list->headObject) {
        List_Prepend(list, object);
    } else {
        Link *newNode = NODE_PTR(list, object);
        void *prevObj = NODE_PTR(list, next)->prevObject;
        Link *prevNode = NODE_PTR(list, prevObj);
        newNode->prevObject = prevObj;
        newNode->nextObject = next;
        prevNode->nextObject = object;
        NODE_PTR(list, next)->prevObject = object;
        list->numObjects++;
    }
}

void List_Remove(List *list, void *object) {
    Link *node = NODE_PTR(list, object);
    if (node->prevObject == nullptr) {
        list->headObject = node->nextObject;
    } else {
        NODE_PTR(list, node->prevObject)->nextObject = node->nextObject;
    }

    if (node->nextObject == nullptr) {
        list->tailObject = node->prevObject;
    } else {
        NODE_PTR(list, node->nextObject)->prevObject = node->prevObject;
    }

    node->prevObject = nullptr;
    node->nextObject = nullptr;
    list->numObjects--;
}

void *List_GetNext(const List *list, const void *object) {
    if (object == nullptr) {
        return list->headObject;
    } else {
        return NODE_PTR(list, object)->nextObject;
    }
}

void *List_GetPrev(const List *list, const void *object) {
    if (object == nullptr) {
        return list->tailObject;
    } else {
        return NODE_PTR(list, object)->prevObject;
    }
}

void *List_GetNth(const List *list, u16 n) {
    void *object;
    int c;

    for (c = 0, object = nullptr; (object = List_GetNext(list, object)); c++) {
        if (n == c) {
            return object;
        }
    }

    return nullptr;
}

} // namespace ut
} // namespace nw4r
