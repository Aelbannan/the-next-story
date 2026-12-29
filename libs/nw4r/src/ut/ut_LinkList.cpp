#include "nw4r/ut/LinkList.h"

namespace nw4r {
namespace ut {
namespace detail {

LinkListImpl::~LinkListImpl() {
    Clear();
}

LinkListImpl::Iterator LinkListImpl::Erase(LinkListImpl::Iterator it) {
    Iterator copy(it);
    return Erase(it, ++copy);
}

void LinkListImpl::Clear() {
    Erase(GetBeginIter(), GetEndIter());
}

LinkListImpl::Iterator LinkListImpl::Insert(Iterator it, LinkListNode *p) {
    LinkListNode *next = it.mNode;
    LinkListNode *prev = next->mPrev;

    // prev <- p -> next
    p->mNext = next;
    p->mPrev = prev;
    // prev <-> p <-> next
    next->mPrev = p;
    prev->mNext = p;

    mSize++;

    return Iterator(p);
}

LinkListImpl::Iterator LinkListImpl::Erase(LinkListNode *p) {
    LinkListNode *next = p->mNext;
    LinkListNode *prev = p->mPrev;

    // Remove connections to node
    next->mPrev = prev;
    prev->mNext = next;

    mSize--;

    // Isolate node
    p->mNext = NULL;
    p->mPrev = NULL;

    return Iterator(next);
}

} // namespace detail
} // namespace ut
} // namespace nw4r
