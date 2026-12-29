#pragma once
#ifndef ATN_STATIC_DEQUE_H
#define ATN_STATIC_DEQUE_H

#include "atn/static_vector.h"

namespace atn {

// Fixed-capacity ring buffer: the count, N elements in place, then the index of the first element.
// Names from LastWorld_tools.rso: atn::static_deque<T, N>; the game has <int, 8> and <BattleTask::AttackLog, 32>.
// The count and the elements are those of static_vector: Event::Manager::Execute calls the same empty (0x803D6EDC).
template <typename T, int N>
class static_deque : public static_container<T, N> {
protected:
    // Names of a base class that depends on a template parameter are not found without this
    using static_container<T, N>::mItems;
    using static_container<T, N>::m_size;

public:
    // Two classes as in the deque of the Microsoft standard library (Dinkumware): the position is in const_iterator,
    // and the operators of iterator go through a pointer to that base class. The game shows it: the size is read again
    // on each pass of the loops in BattleTask::Execute (0x800F3EF4), BattleTask::Draw (0x800F5314) and
    // Event::Manager::Play (0x8047EA34), Draw keeps the copy that `it++` makes,
    // and only `!(a == b)` gives its registers.
    class const_iterator {
    public:
        const_iterator(const static_deque* deque, unsigned int index) : mDeque(deque), mIndex(index) {}

        const T& operator*() const { return (*mDeque)[mIndex]; }
        const T* operator->() const { return &**this; }
        const_iterator& operator++() {
            ++mIndex;
            return *this;
        }
        const_iterator operator++(int) {
            const_iterator result = *this;
            ++*this;
            return result;
        }
        bool operator==(const const_iterator& other) const { return mIndex == other.mIndex; }
        bool operator!=(const const_iterator& other) const { return !(*this == other); }

    protected:
        friend class static_deque;
        const static_deque* mDeque;
        unsigned int mIndex;
    };
    class iterator : public const_iterator {
    public:
        iterator(static_deque* deque, unsigned int index) : const_iterator(deque, index) {}

        T& operator*() const { return const_cast<T&>(**static_cast<const const_iterator*>(this)); }
        T* operator->() const { return &**this; }
        iterator& operator++() {
            ++*static_cast<const_iterator*>(this);
            return *this;
        }
        iterator operator++(int) {
            iterator result = *this;
            ++*this;
            return result;
        }
    };

    static_deque() : mHead(0) {}

    iterator begin() { return iterator(this, 0); }
    iterator end() { return iterator(this, m_size); }
    T& operator[](unsigned int index) { return mItems[(mHead + index) % N]; }
    const T& operator[](unsigned int index) const { return mItems[(mHead + index) % N]; }

    bool full() const { return m_size >= N; }

    // Appends without an overflow check; the caller tests full() (0x80376374).
    void push_back(const T& value) {
        mItems[(mHead + m_size) % N] = value;
        m_size++;
    }
    // Inlined in BattleTask::Explode (0x800FAB80) and at 0x8032F764; does not check the size.
    void pop_front() {
        mHead = (mHead + 1) % N;
        m_size--;
    }

    // Closes the gap; returns the position of the element after it.
    iterator erase(iterator position) {
        for (unsigned int i = position.mIndex; i < m_size - 1; i++) {
            (*this)[i] = (*this)[i + 1];
        }
        m_size--;
        return position;
    }

    T& front() { return mItems[mHead]; }  // weak at 0x80487C08, inlined in 0x80372964; no modulo
    T& back() { return mItems[(mHead + m_size - 1) % N]; }  // inlined in EnemyJill::SelectNextVoice

private:
    unsigned int mHead;  // +0x04 + N * sizeof(T)
};

}  // namespace atn

#endif  // ATN_STATIC_DEQUE_H
