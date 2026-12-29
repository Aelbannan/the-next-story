#pragma once
#ifndef ATN_STATIC_VECTOR_H
#define ATN_STATIC_VECTOR_H

#include <new>

namespace atn {

// The part that does not depend on the type: size, empty and clear are one function each for all instances (0x80372574,
// 0x803D6EDC, 0x803CF734). The name is in LastWorld_tools.rso.
class static_container_base {
public:
    static_container_base() : m_size(0) {}

    unsigned int size() const { return m_size; }
    bool empty() const { return m_size == 0; }
    void clear() { m_size = 0; }

protected:
    unsigned int m_size;  // +0x00, name in an assert text of LastWorld_tools.rso
};

// The elements. A class of its own explains the second test for null in the destructors of the classes that have a
// static_vector (0x800CDD8C, 0x803334D0, 0x8001486C). The name is in LastWorld_tools.rso, and so is full(), which
// belongs to this class there. MAX_SIZE is the name in the assert of push_back; that it is the parameter is inferred.
template <typename T, int MAX_SIZE>
class static_container : public static_container_base {
public:
    bool full() const { return m_size >= MAX_SIZE; }

protected:
    T mItems[MAX_SIZE];  // +0x04
};

// Fixed-capacity vector: the count comes first, then N elements in place.
// Names from LastWorld_tools.rso: atn::static_vector<T, N>.
template <typename T, int MAX_SIZE>
class static_vector : public static_container<T, MAX_SIZE> {
protected:
    // Names of a base class that depends on a template parameter are not found without this
    using static_container<T, MAX_SIZE>::mItems;
    using static_container<T, MAX_SIZE>::m_size;

public:
    static_vector() {}

    T* begin() { return &mItems[0]; }
    T* end() { return &mItems[m_size]; }
    const T* begin() const { return &mItems[0]; }
    const T* end() const { return &mItems[m_size]; }
    // The one in LastWorld_tools.rso (static_vector<int, 10>). Loops with an unsigned index need it: 0x80445130.
    // Only with an unsigned index, as named in LastWorld_tools.rso: __vc__Q23atn19static_vector<i,10>FUi. An int index
    // is converted and added again at every use (0x80520638), an unsigned one becomes a moving pointer (0x80445130).
    T& operator[](unsigned int index) { return mItems[index]; }
    const T& operator[](unsigned int index) const { return mItems[index]; }

    T& back() { return mItems[m_size - 1]; }  // 0x8050C12C and 0x805A7820 load the element with an offset

    // Does not check the capacity (0x8018374C); the version in LastWorld_tools.rso reports an overflow.
    void push_back(const T& value) {
        new (&mItems[m_size]) T(value);
        m_size++;
    }
    // Makes room at the position (inlined in CharaTask::EquipArms). Does not check the capacity either.
    void insert(T* position, const T& value) {
        unsigned int index = position - begin();
        for (unsigned int i = m_size; i > index; i--) {
            mItems[i] = mItems[i - 1];
        }
        mItems[index] = value;
        m_size++;
    }
    // Closes the gap (inlined in CharaStatus::RemoveWeaponSP and ClearBuffSP). It returns the position, as
    // in LastWorld_tools.rso (static_vector<int, 10>), which also shows the unsigned index.
    T* erase(T* position) {
        unsigned int index = position - mItems;
        for (unsigned int i = index; i < m_size - 1; i++) {
            mItems[i] = mItems[i + 1];
        }
        m_size--;
        return position;
    }
    // Inlined in Loader::DeleteUnusedCores. It copies the next element whatever the number of the erased ones is.
    void erase(T* first, T* last) {
        unsigned int index = first - begin();
        unsigned int lastIndex = last - begin();
        unsigned int count = lastIndex - index;
        for (unsigned int i = index; i < m_size - 1; i++) {
            if (i + count > m_size) {
                break;
            }
            mItems[i] = mItems[i + 1];
        }
        m_size -= lastIndex - index;
    }
    void pop_back() { m_size--; }  // inlined in Inventory::GetRandomDropItemList and MP::Manager2::DecidePlayRule
    void resize(unsigned int size) { m_size = size; }  // inlined in 0x804E4860, 0x80508DA0 and 0x8050B228
};

}  // namespace atn

#endif  // ATN_STATIC_VECTOR_H
