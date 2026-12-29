// Lists of the effects, linked with atn::eff::NB_LINK. The name of the file is descriptive. It is not a part of
// EfpFile.cpp, whose static initialiser ends at 0x8023793C.
#include "atn/EffSystem.h"

using atn::eff::NB_LINK;

// Element of an array whose elements have the given size and begin with a link.
static inline NB_LINK* GetItem(NB_LINK* items, int size, int index) {
    return (NB_LINK*)((uintptr_t)items + (intptr_t)index * size);
}

// 0x8023793C
void InitLists(NB_LINK** used, NB_LINK** free, NB_LINK* items, int size, int num) {
    *used = 0;
    *free = items;
    items->mPrev = 0;
    items->mNext = GetItem(items, size, 1);
    int i;
    for (i = 1; i < num - 1; i++) {
        NB_LINK* item = GetItem(items, size, i);
        item->mPrev = GetItem(items, size, i - 1);
        item->mNext = GetItem(items, size, i + 1);
    }
    NB_LINK* item = GetItem(items, size, i);
    item->mPrev = GetItem(items, size, i - 1);
    item->mNext = 0;
}

// 0x80237B20
NB_LINK* AddToList(NB_LINK** list, NB_LINK* node, int atEnd) {
    NB_LINK* other = *list;
    if (other == 0) {
        node->mPrev = 0;
        node->mNext = 0;
        *list = node;
    } else if (atEnd == 0) {
        *list = node;
        node->mPrev = 0;
        node->mNext = other;
        other->mPrev = node;
    } else {
        while (other->mNext != 0) {
            other = other->mNext;
        }
        node->mNext = 0;
        node->mPrev = other;
        other->mNext = node;
    }
    return node;
}

// Takes a node out of a list.
static inline void Remove(NB_LINK** list, NB_LINK* node) {
    NB_LINK* first = *list;
    if (node->mPrev != 0) {
        node->mPrev->mNext = node->mNext;
    }
    if (node->mNext != 0) {
        node->mNext->mPrev = node->mPrev;
    }
    if (first == node) {
        *list = node->mNext;
        if (*list != 0) {
            (*list)->mPrev = 0;
        }
    }
    node->mPrev = 0;
    node->mNext = 0;
}

// 0x80237B8C
NB_LINK* TakeFree(NB_LINK** used, NB_LINK** free, int steal) {
    NB_LINK* node = *free;
    if (node != 0) {
        Remove(free, node);
        AddToList(used, node, 1);
    } else if (steal) {
        node = *used;
        if (node != 0) {
            Remove(used, node);
            AddToList(used, node, 1);
        }
    }
    return node;
}

// 0x80237C88
void MoveToList(NB_LINK** from, NB_LINK** to, NB_LINK* node) {
    Remove(from, node);
    AddToList(to, node, 0);
}
