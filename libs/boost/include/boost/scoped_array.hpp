#ifndef BOOST_SCOPED_ARRAY_HPP
#define BOOST_SCOPED_ARRAY_HPP

//  (C) Copyright Greg Colvin and Beman Dawes 1998, 1999.
//  Copyright (c) 2001, 2002 Peter Dimov
//
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
//
//  Text of Boost 1.34.1 without the debug hooks.

#include <boost/assert.hpp>
#include <boost/checked_delete.hpp>
#include <stddef.h>

namespace boost {

// sizeof 0x4
template <class T>
class scoped_array {
private:
    T* ptr;  // +0x00

    scoped_array(scoped_array const&);
    scoped_array& operator=(scoped_array const&);

    typedef scoped_array<T> this_type;

public:
    typedef T element_type;

    explicit scoped_array(T* p = 0) : ptr(p) {}

    ~scoped_array() { boost::checked_array_delete(ptr); }

    void reset(T* p = 0) {
        BOOST_ASSERT(p == 0 || p != ptr);  // catch self-reset errors
        this_type(p).swap(*this);
    }

    // The assertions leave no code, but gmk/Chain 0x8043B9E0 needs them.
    T& operator[](ptrdiff_t i) const {
        BOOST_ASSERT(ptr != 0);
        BOOST_ASSERT(i >= 0);
        return ptr[i];
    }

    T* get() const { return ptr; }

    // Implicit conversion to "bool", the form for this compiler.
    typedef T* (this_type::*unspecified_bool_type)() const;
    operator unspecified_bool_type() const { return ptr == 0 ? 0 : &this_type::get; }

    bool operator!() const { return ptr == 0; }

    void swap(scoped_array& b) {
        T* tmp = b.ptr;
        b.ptr = ptr;
        ptr = tmp;
    }
};

template <class T>
inline void swap(scoped_array<T>& a, scoped_array<T>& b) {
    a.swap(b);
}

}  // namespace boost

#endif  // BOOST_SCOPED_ARRAY_HPP
