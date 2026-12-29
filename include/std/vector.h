#pragma once
#ifndef STD_VECTOR_H
#define STD_VECTOR_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <algorithm>
#include <limits>
#include <string.h>
#include <vector>
#else

#include <algorithm>
#include <limits>
#include <memory>
#include <msl_utility>
#include <string.h>

#include "std/pair.h"
#include "std/stringfwd.h"

namespace std {

// What the compiler knows about a type. The bits of __builtin_trivial_members are 1 for the destructor, 2 for the
// assignment operator and 4 for the copy constructor; all are set for numbers and pointers. The names are descriptive.
template <typename T>
struct __vec_trivial {
    enum {
        destructor = (__builtin_trivial_members(T) & 1) != 0,
        assignment = (__builtin_trivial_members(T) & 2) != 0,
        copy = (__builtin_trivial_members(T) & 4) != 0,
        copy_and_assignment = (__builtin_trivial_members(T) & 6) == 6  // for push_back (0x80476ED4)
    };
};

template <typename T, typename Allocator, bool IsPod>
class __vec_constructor;
template <typename T, typename Allocator = allocator<T> >
class vector;

// Whether the elements are plain numbers or pointers, and the type that stands for them. The RSO has
// __vec_constructor<..., 1> for int, unsigned int, unsigned char, float and all pointers, but the matching
// <..., 0> and __vec_deleter only for unsigned long and char. The names of these two helpers are descriptive.
template <typename T>
struct __vec_is_scalar {
    enum { value = 0 };
};
template <typename T>
struct __vec_is_scalar<T*> {
    enum { value = 1 };
};
template <>
struct __vec_is_scalar<int> {
    enum { value = 1 };
};
template <>
struct __vec_is_scalar<unsigned int> {
    enum { value = 1 };
};
template <>
struct __vec_is_scalar<unsigned long> {
    enum { value = 1 };
};
template <>
struct __vec_is_scalar<float> {
    enum { value = 1 };
};
template <>
struct __vec_is_scalar<unsigned char> {
    enum { value = 1 };
};

// Whether the elements may be moved to another place as one block of memory: 0x803D73C8 and 0x805AC75C do it with
// strings (memcpy, then memset of the old place) and 0x805BD4BC with pairs of pointers, 0x805455D0 and 0x80545088 do
// not with classes of the game. 0x800DB6E0 does it with vectors. The name is descriptive.
template <typename T>
struct __vec_is_movable {
    enum { value = __vec_is_scalar<T>::value };
};
template <typename charT, typename traits, typename Allocator>
struct __vec_is_movable<basic_string<charT, traits, Allocator> > {
    enum { value = 1 };
};
template <typename T, typename Allocator>
struct __vec_is_movable<vector<T, Allocator> > {
    enum { value = 1 };
};
template <typename T1, typename T2>
struct __vec_is_movable<pair<T1, T2> > {
    enum { value = __vec_is_movable<T1>::value && __vec_is_movable<T2>::value };
};

template <int Size>
struct __vec_storage;
template <>
struct __vec_storage<1> {
    typedef char type;
};
template <>
struct __vec_storage<4> {
    typedef unsigned long type;
};

// Selects one of two overloads at compile time.
template <bool Value>
struct __vec_bool {};

#ifdef _MSL_NO_EXCEPTIONS
// Descriptive name. Static, because its string is in the string pool of the file that uses it (0x80745A79), while the
// strings of the templates are in .data.
static inline void __vector_error(const char* message) {
    fprintf(stderr, message);
    abort();
}
static inline void __vector_length_error() { __vector_error("vector length error"); }
#endif

// The game's MSL C++ vector: data, size, capacity; sizeof 0xC (0x8000D760, 0x8000DE44).
// The names of the bases, their template arguments and size() are in LastWorld_tools.rso. Only the parts that existing
// code needs are written out.
template <typename T, typename Allocator>
class __vec_deleter {
public:
    typedef unsigned long size_type;

    __vec_deleter() : mData(0), mSize(0) {}
    explicit __vec_deleter(Allocator& allocator) : mData(0), mSize(0), mCapacity(allocator) {}
    ~__vec_deleter();

    size_type size() const { return mSize; }
    bool empty() const { return mSize == 0; }
    T& operator[](size_type index) { return mData[index]; }
    const T& operator[](size_type index) const { return mData[index]; }
    T& back() { return mData[mSize - 1]; }
    size_type capacity() const { return mCapacity.first(); }
    static size_type max_size() { return numeric_limits<size_type>::max() / sizeof(T); }
    size_type& cap() { return mCapacity.first(); }
    Allocator& alloc() { return mCapacity.second(); }

    // The tags and the function behind them are inferred from the stack places in 0x806920C0 and 0x80694790 and from what
    // is inlined: without the tag 0x80545C40, 0x80545B94, 0x80542688 and 0x805428AC would not be functions of their own.
    void allocate(size_type n) { allocate(n, __vec_bool<false>()); }
    void allocate(size_type n, __vec_bool<false>) { allocate_exact(n); }
    // For a buffer that needs n elements and gets a larger capacity: 0x80545C40 and 0x80545B94 get both.
    void allocate(size_type n, size_type capacity);
    void allocate(size_type, size_type capacity, __vec_bool<false>) { allocate_exact(capacity); }
    void allocate_exact(size_type n);  // the name is descriptive
#ifndef _MSL_NO_EXCEPTIONS
    static void __vector_length_error();  // the name is descriptive
#endif

    T* end() { return mData + mSize; }  // inlined in 0x8049248C and 0x802A36B8
    // Inlined in 0x805444C4 and 0x80542688.
    const T* begin() const { return mData; }
    const T* end() const { return mData + mSize; }
    void clear() { erase_at_end(mSize); }

    // Frees the memory (0x8052E984).
    void deallocate() {
        clear();
        if (mData != 0) {
            alloc().deallocate(mData, cap());
            mData = 0;
            cap() = 0;
        }
    }
    // Replaces the memory by a buffer for n elements. A function of its own is inferred from the registers in 0x8052EEC0,
    // the name is descriptive.
    void reallocate(size_type n) {
        deallocate();
        allocate(n);
    }

    // Moves the elements from first to last behind the last one.
    void append(T* first, T* last, __vec_bool<true>) {
        size_type count = last - first;
        memcpy(this->mData + this->mSize, first, count * sizeof(T));
        memset(first, 0, count * sizeof(T));
        this->mSize += count;
    }
    void append(T* first, T* last, __vec_bool<false>);

    void append(T* first, T* last) { append(first, last, __vec_bool<__vec_is_movable<T>::value>()); }
    void swap_with(__vec_deleter& other) {
        swap(cap(), other.cap());
        swap(mData, other.mData);
        swap(mSize, other.mSize);
    }
    // Destroys the last elements, from the end (0x802B21FC).
    void erase_at_end(size_type count) { erase_at_end(count, __vec_bool<__vec_trivial<T>::destructor>()); }
    void erase_at_end(size_type count, __vec_bool<true>) { mSize -= count; }
    void erase_at_end(size_type count, __vec_bool<false>);
    // After the elements were moved to another buffer. The tag is on the stack of 0x806920C0, the name is descriptive.
    void forget() { forget(__vec_bool<__vec_trivial<T>::destructor>()); }
    void forget(__vec_bool<true>) { mSize = 0; }
    void forget(__vec_bool<false>) {}

    T* mData;                                                 // +0x00
    size_type mSize;                                          // +0x04
    Metrowerks::compressed_pair<size_type, Allocator> mCapacity;  // +0x08
};

// The members that are functions of their own in the game stand outside of their classes. The compiler writes the members of
// the class templates in reverse order of the definitions: 0x804FC8D0 (MP/Manager2), 0x80544654 (Event/Sequence).
template <typename T, typename Allocator>
void __vec_deleter<T, Allocator>::allocate(size_type n, size_type capacity) {
    allocate(n, capacity, __vec_bool<false>());
}

// Outside of the class: 0x8053A514 (Event/Channel) stands in front of the destructor that it needs.
template <typename T, typename Allocator>
__vec_deleter<T, Allocator>::~__vec_deleter() {
    if (mData != 0) {
        clear();
        alloc().deallocate(mData, cap());
    }
}

// These two are outside of the class, so that the functions of the elements that they call are not placed behind the first
// function that clears or reserves a vector: the destructor and the copy constructor of Line (0x802212C4,
// 0x8022144C) stand behind Add instead of Init.
template <typename T, typename Allocator>
void __vec_deleter<T, Allocator>::erase_at_end(size_type count, __vec_bool<false>) {
    Allocator& a = alloc();
    T* last = mData + mSize;
    mSize -= count;
    for (; count != 0; count--) {
        a.destroy(--last);
    }
}

template <typename T, typename Allocator>
void __vec_deleter<T, Allocator>::append(T* first, T* last, __vec_bool<false>) {
    T* to = this->mData + this->mSize;
    for (; first < last; ++first, ++to) {
        this->alloc().construct(to, *first);
        ++this->mSize;
    }
}

#ifndef _MSL_NO_EXCEPTIONS
// The library itself was built with exceptions (0x806920C0, string at 0x80766688). A member outside of the class: the
// destructor of length_error (0x8069519C) stands behind the template functions, so no ordinary function mentions it before.
template <typename T, typename Allocator>
void __vec_deleter<T, Allocator>::__vector_length_error() {
    throw length_error("vector length error");
}
#endif

template <typename T, typename Allocator>
void __vec_deleter<T, Allocator>::allocate_exact(size_type n) {
    if (n > max_size()) {
        __vector_length_error();
    }
    mData = alloc().allocate(n);
    cap() = n;
}

// Buffer that a full vector grows into, sizeof 0x14 (0x8000DE44). Allocator is a reference to that of the vector.
template <typename T, typename Allocator>
class __vec_deleter_helper : public __vec_deleter<T, Allocator> {
    typedef __vec_deleter<T, Allocator> base;

public:
    typedef typename base::size_type size_type;

    explicit __vec_deleter_helper(Allocator allocator) : base(allocator), mBegin(0) {}

    // End of the elements. A function of its own is inferred from the registers in 0x804D0328.
    T* end() { return this->mData + mBegin + this->mSize; }
    // Destroys all elements, from the end (0x80544844, 0x80545294).
    ~__vec_deleter_helper();

    // Adds n copies behind the last element.
    void append(size_type n, const T& value);

    // Adds default elements behind the last one.
    void append_default(size_type n);

    // Moves the elements from first to last in front of those of the buffer.
    void push_front(T* first, T* last);

    void append(size_type n, const T& value, __vec_bool<true>) {
        T* to = end();
        for (; n != 0; --n) {
            *to = value;
            ++to;
            ++this->mSize;
        }
    }
    void append(size_type n, const T& value, __vec_bool<false>) {
        T* to = this->mData + mBegin + this->mSize;
        for (; n != 0; --n) {
            this->alloc().construct(to, value);
            ++to;
            ++this->mSize;
        }
    }
    void append_default(size_type n, __vec_bool<true>) {
        memset(end(), 0, n * sizeof(T));
        this->mSize += n;
    }
    void append_default(size_type n, __vec_bool<false>) {
        T* to = this->mData + mBegin + this->mSize;
        for (; n != 0; --n, ++to) {
            this->alloc().construct(to, T());
            ++this->mSize;
        }
    }
    void push_front(T* first, T* last, __vec_bool<true>) {
        size_type count = last - first;
        mBegin -= count;
        memcpy(this->mData + mBegin, first, count * sizeof(T));
        memset(first, 0, count * sizeof(T));
        this->mSize += count;
    }
    void push_front(T* first, T* last, __vec_bool<false>) {
        T* to = this->mData + mBegin;
        while (first < last) {
            --to;
            --last;
            this->alloc().construct(to, *last);
            --mBegin;
            ++this->mSize;
        }
    }

    size_type mBegin;  // +0x10
};

// These members, grow_by and append_realloc are outside of their classes: Event/Sequence (0x80544654 to 0x80545C40) and
// MP/Manager2 (0x804FC8D0 to 0x804FF3D4) have them behind the functions of the elements, in this order and once per type.
template <typename T, typename Allocator>
__vec_deleter_helper<T, Allocator>::~__vec_deleter_helper() {
    if (!__vec_trivial<T>::destructor) {
        T* first = this->mData + mBegin;
        T* last = first + this->mSize;
        while (last > first) {
            this->alloc().destroy(--last);
        }
    }
    this->mSize = 0;
}

template <typename T, typename Allocator>
void __vec_deleter_helper<T, Allocator>::append(size_type n, const T& value) {
    append(n, value, __vec_bool<__vec_trivial<T>::copy_and_assignment>());
}

template <typename T, typename Allocator>
void __vec_deleter_helper<T, Allocator>::append_default(size_type n) {
    append_default(n, __vec_bool<__vec_is_scalar<T>::value>());
}

template <typename T, typename Allocator>
void __vec_deleter_helper<T, Allocator>::push_front(T* first, T* last) {
    push_front(first, last, __vec_bool<__vec_is_movable<T>::value>());
}

template <typename T, typename Allocator, bool IsPod>
class __vec_constructor : public __vec_deleter<T, Allocator> {
    typedef __vec_deleter<T, Allocator> base;
    typedef __vec_deleter_helper<T, Allocator&> buffer_type;

public:
    typedef typename base::size_type size_type;

    typedef T value_type;

    __vec_constructor() {}
    // 0x8032B6F8, inlined in 0x80552464.
    explicit __vec_constructor(size_type n) {
        if (n != 0) {
            this->allocate(n);
            append_default(n, __vec_bool<__vec_is_scalar<T>::value>());
        }
    }
    __vec_constructor(const __vec_constructor& other) {
        copy(other.begin(), other.end());
    }
    ~__vec_constructor() {}

    // The two calls by tag are inferred from the stack places of the string copies in 0x801F36C8 and 0x8057854C.
    void push_back(const T& value) { push_back(value, __vec_bool<__vec_trivial<T>::copy_and_assignment>()); }
    void push_back(const T& value, __vec_bool<true>) {
        if (this->mSize < this->cap()) {
            ++this->mSize;
            this->back() = value;
        } else {
            push_back_slow(value);
        }
    }
    void push_back(const T& value, __vec_bool<false>) {
        if (this->mSize < this->cap()) {
            this->alloc().construct(this->end(), value);
            ++this->mSize;
        } else {
            push_back_slow(value);
        }
    }

    // Grows the full vector and appends (0x805428AC, 0x8057DB18).
    void push_back_slow(const T& value) { push_back_slow(value, __vec_bool<__vec_trivial<T>::copy_and_assignment>()); }
    void push_back_slow(const T& value, __vec_bool<true>) {
        if (extend(1)) {
            ++this->mSize;
            this->back() = value;
        } else {
            append_realloc(1, value);
        }
    }
    void push_back_slow(const T& value, __vec_bool<false>) {
        if (extend(1)) {
            this->alloc().construct(this->end(), value);
            ++this->mSize;
        } else {
            append_realloc(1, value);
        }
    }

    // Asks for more memory behind the elements (0x8049003C). The tag says whether the allocator can do that, which it
    // never can; it is inferred from the order of the loads in 0x8000E18C. The unused capacity leaves its comparisons in
    // 0x80484088 and 0x80542050.
    bool extend(size_type n);
    bool extend(size_type n, __vec_bool<false>) {
        size_type c = this->grow_by(n);
        return false;
    }

    // Appends n copies in a new buffer (0x80490098).
    void append_realloc(size_type n, const T& value);

    // Puts a copy of value before position, for elements that can be copied as plain data (0x8031ACC0, 0x800C507C).
    T* insert(T* position, const T& value) { return insert(position, value, __vec_bool<__vec_trivial<T>::copy>()); }
    T* insert(T* position, const T& value, __vec_bool<true>);

    // Removes one element. A member of this class like insert; both forms have the same locals (registers of 0x8031D6DC).
    T* erase(T* position, __vec_bool<true>) {
        T* last = this->end();
        size_type count = last - position - 1;
        memmove(position, position + 1, count * sizeof(T));
        --this->mSize;
        return position;
    }
    T* erase(T* position, __vec_bool<false>) {
        T* last = this->end();
        size_type count = last - position - 1;
        if (count != 0) {
            std::copy(position + 1, last, position);
        }
        this->erase_at_end(1);
        return position;
    }

    // 0x8032B314, 0x8032BE88, 0x8048A584, 0x804D668C.
    void resize(size_type n) {
        if (n > this->mSize) {
            extend_default(n - this->mSize);
        } else if (n < this->mSize) {
            this->erase_at_end(this->mSize - n);
        }
    }

    // Appends n default elements, in place if there is room. One tag covers all of it: the tags are on the stack of
    // 0x806920C0, which is built with exceptions.
    void extend_default(size_type count) { extend_default(count, __vec_bool<__vec_is_scalar<T>::value>()); }
    void extend_default(size_type count, __vec_bool<true>) {
        if ((count <= this->capacity() && this->mSize <= this->capacity() - count) || extend(missing(count))) {
            memset(this->mData + this->mSize, 0, count * sizeof(T));
            this->mSize += count;
        } else {
            append_realloc(count);
        }
    }
    void extend_default(size_type count, __vec_bool<false>) {
        if ((count <= this->capacity() && this->mSize <= this->capacity() - count) || extend(missing(count))) {
            T* to = this->end();
            for (; count != 0; --count, ++to) {
                this->alloc().construct(to, T());
                ++this->mSize;
            }
        } else {
            append_realloc(count);
        }
    }

    // How much larger the buffer has to be for n more elements. Inlined in 0x8032B314, the name is descriptive.
    size_type missing(size_type n) const { return this->mSize + n - this->capacity(); }

    // Appends n default elements in a new buffer.
    void append_realloc(size_type n);

    // Inlined in 0x8052E984 and 0x8052EEC0.
    void assign(const T* first, const T* last) { assign(first, last, __vec_bool<false>()); }
    void assign(const T* first, const T* last, __vec_bool<false>) {
        size_type n = last - first;
        size_type c;
        const T* middle;  // declared before the difference: registers of 0x80220660
        if (n > this->cap()) {
            size_type more = n - this->cap();
            c = this->grow_by(more);
        } else {
            middle = first + min(n, this->mSize);
            std::copy(first, middle, this->mData);
            if (n < this->mSize) {
                this->erase_at_end(this->mSize - n);
            } else if (this->mSize < n) {
                append_copy(middle, last);
            }
            return;
        }
        this->reallocate(c);
        append_copy(first, last);
    }

    // Inlined in 0x800C3834.
    void reserve(size_type n) { reserve(n, __vec_bool<false>()); }
    void reserve(size_type n, __vec_bool<false>);

    // New capacity for n more elements (0x80544654, 0x8054474C, 0x804FC8D0). Not const: push_back shares one load of the
    // capacity with it, resize (0x8032BE88) does not.
    size_type grow_by(size_type n);

private:
    void copy(const T* first, const T* last) {
        size_type count = distance(first, last);
        if (count != 0) {
            this->allocate(count);
            append_copy(first, last);
        }
    }
    void append_copy(const T* first, const T* last) { append_copy(first, last, __vec_bool<__vec_is_scalar<T>::value>()); }
    void append_copy(const T* first, const T* last, __vec_bool<true>) {
        std::copy(first, last, this->mData + this->mSize);
        this->mSize += last - first;
    }
    void append_copy(const T* first, const T* last, __vec_bool<false>) {
        for (T* to = this->mData + this->mSize; first != last; ++first, ++to) {
            this->alloc().construct(to, *first);
            ++this->mSize;
        }
    }
    // Adds default elements behind the last one.
    void append_default(size_type n) { append_default(n, __vec_bool<__vec_is_scalar<T>::value>()); }
    void append_default(size_type n, __vec_bool<true>) {
        memset(this->mData + this->mSize, 0, n * sizeof(T));
        this->mSize += n;
    }
    void append_default(size_type n, __vec_bool<false>) {
        T* to = this->end();
        for (; n != 0; --n, ++to) {
            this->alloc().construct(to, T());
            ++this->mSize;
        }
    }
};

// Not in the class: the game has the functions of these members at the end of Event/Manager, and the string of the
// allocator that they use first in the data of Event/DebugDisplay.
template <typename T, typename Allocator, bool IsPod>
bool __vec_constructor<T, Allocator, IsPod>::extend(size_type n) { return extend(n, __vec_bool<false>()); }

template <typename T, typename Allocator, bool IsPod>
typename __vec_constructor<T, Allocator, IsPod>::size_type
__vec_constructor<T, Allocator, IsPod>::grow_by(size_type n) {
    const size_type limit = this->max_size();
    size_type c = this->cap();
    if (n > limit - c) {
        __vector_length_error();
    }
    const size_type third = limit / 3;
    if (c < third) {
        const size_type more = (c + 1) * 3 / 5;
        return c + max(more, n);
    }
    if (c < third * 2) {
        const size_type more = (c + 1) / 2;
        return c + max(more, n);
    }
    return limit;
}

template <typename T, typename Allocator, bool IsPod>
void __vec_constructor<T, Allocator, IsPod>::append_realloc(size_type n, const T& value) {
    buffer_type buffer(this->alloc());
    buffer.allocate(this->mSize + n, this->grow_by(this->mSize + n - this->cap()));
    buffer.mBegin = this->mSize;
    buffer.append(n, value);
    buffer.push_front(this->mData, this->end());
    this->forget();
    swap(this->cap(), buffer.cap());
    swap(this->mData, buffer.mData);
    swap(this->mSize, buffer.mSize);
}

template <typename T, typename Allocator, bool IsPod>
void __vec_constructor<T, Allocator, IsPod>::append_realloc(size_type n) {
    buffer_type buffer(this->alloc());
    buffer.allocate(this->mSize + n, this->grow_by(this->mSize + n - this->cap()));
    buffer.mBegin = this->mSize;
    buffer.append_default(n);
    buffer.push_front(this->mData, this->end());
    this->forget();
    swap(this->cap(), buffer.cap());
    swap(this->mData, buffer.mData);
    swap(this->mSize, buffer.mSize);
}

template <typename T, typename Allocator, bool IsPod>
void __vec_constructor<T, Allocator, IsPod>::reserve(size_type n, __vec_bool<false>) {
    if (n > this->capacity()) {
        __vec_deleter<T, Allocator> buffer;
        buffer.allocate(n);
        buffer.append(this->mData, this->end());
        this->forget();
        swap(this->cap(), buffer.cap());
        swap(this->mData, buffer.mData);
        swap(this->mSize, buffer.mSize);
    }
}

// Defined outside of the class: a call of it is not inlined, unlike those of the others.
template <typename T, typename Allocator, bool IsPod>
T* __vec_constructor<T, Allocator, IsPod>::insert(T* position, const T& value, __vec_bool<true>) {
    if (this->mSize < this->cap() || extend(1)) {
        T* end = this->mData + this->mSize;
        const T* from = addressof(value);  // its own operator& may do something else; registers of 0x8031AD68
        if (position <= from && from < end) {
            ++from;
        }
        ++this->mSize;
        std::copy_backward(position, end, end + 1);
        *position = *from;
    } else {
        T* data = this->mData;
        size_type oldCapacity = this->cap();
        size_type index = position - data;
        this->allocate(this->grow_by(1));
        this->mData[index] = value;
        if (data != 0) {
            T* next = std::copy(data, data + index, this->mData);
            // The end is the result of an inline function (registers of 0x800C507C); that it is addressof is inferred.
            std::copy(addressof(data[index]), addressof(data[this->mSize]), next + 1);
            this->alloc().deallocate(data, oldCapacity);
        }
        ++this->mSize;
        position = this->mData + index;
    }
    return position;
}

// All numbers and pointers of one size share the code of one type (0x8000E18C, 0x800DB3EC and 0x80244CCC are the same
// for int, float and pointers), which adds a base level: the destructors of vector<int> and vector<T*> test the address
// four times (0x8017D04C, 0x80491324), those of structs three times (0x8053A410).
template <typename T, typename Allocator>
class __vec_constructor<T, Allocator, true>
    : public __vec_constructor<typename __vec_storage<sizeof(T)>::type, allocator<typename __vec_storage<sizeof(T)>::type>,
                               false> {
    typedef typename __vec_storage<sizeof(T)>::type storage;
    typedef __vec_constructor<storage, allocator<storage>, false> base;

public:
    __vec_constructor() {}
    explicit __vec_constructor(typename base::size_type n) : base(n) {}
    __vec_constructor(const __vec_constructor& other) : base(other) {}
    ~__vec_constructor() {}

    void push_back(const T& value) { base::push_back((const storage&)value); }
    void resize(typename base::size_type n) { base::resize(n); }
};

template <typename T, typename Allocator>
class vector : private __vec_constructor<T, Allocator, __vec_is_scalar<T>::value> {
    typedef __vec_constructor<T, Allocator, __vec_is_scalar<T>::value> base;

public:
    typedef __wrap_iterator<vector, T*> iterator;
    typedef __wrap_iterator<vector, const T*> const_iterator;
    typedef typename base::size_type size_type;

    vector() {}
    explicit vector(size_type n) : base(n) {}
    vector& operator=(const vector& other) {
        if (this != &other) {
            base::assign(other.base::begin(), other.base::end());
        }
        return *this;
    }
    vector(const vector& other) : base(other) {}
    ~vector() {}

    iterator begin() { return iterator((T*)this->mData); }
    const_iterator begin() const { return const_iterator((const T*)this->mData); }
    iterator end() { return iterator((T*)this->mData + this->mSize); }
    const_iterator end() const { return const_iterator((const T*)this->mData + this->mSize); }
    // One function for all scalars of the same size (0x800E0AA8, 0x800E0AB0), as __vec_deleter<unsigned long>::size() in
    // LastWorld_tools.rso.
    using base::size;
    using base::empty;
    size_type capacity() const { return base::capacity(); }
    // The element of the base is converted, not the pointer to all of them (0x80495788, 0x800DBC1C). The call of the
    // base is inferred from the registers in 0x802946BC and 0x80296268, where its result is a value of its own.
    T& operator[](size_type index) { return (T&)base::operator[](index); }
    const T& operator[](size_type index) const { return (const T&)base::operator[](index); }
    T& back() { return ((T*)this->mData)[this->mSize - 1]; }  // weak at 0x8031E060
    void push_back(const T& value) { base::push_back(value); }  // 0x8000DE44, 0x8000E18C, 0x800DB3EC, 0x80244CCC
    iterator insert(iterator position, const T& value) {
        typedef typename base::value_type storage;
        return iterator((T*)base::insert((storage*)position.base(), (const storage&)value));
    }
    void reserve(size_type n) { base::reserve(n); }
    void resize(size_type n) { base::resize(n); }
    // Inlined in 0x802478C4 for plain data, in 0x8007A154 for a class with an assignment operator.
    iterator erase(iterator position) {
        typedef typename base::value_type storage;
        return iterator((T*)base::erase((storage*)position.base(), __vec_bool<__vec_trivial<T>::assignment>()));
    }
    void clear() { base::clear(); }
};

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_VECTOR_H
