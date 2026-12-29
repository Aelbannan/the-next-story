#ifndef BOOST_SCOPED_PTR_HPP
#define BOOST_SCOPED_PTR_HPP

//  (C) Copyright Greg Colvin and Beman Dawes 1998, 1999.
//  Copyright (c) 2001, 2002 Peter Dimov
//
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
//
//  Text of Boost 1.34.1 without the debug hooks and the constructor from std::auto_ptr.

#include <boost/assert.hpp>
#include <boost/checked_delete.hpp>

namespace boost {

// sizeof 0x4
template <class T>
class scoped_ptr {
private:
    T* ptr;  // +0x00

    scoped_ptr(scoped_ptr const&);
    scoped_ptr& operator=(scoped_ptr const&);

    typedef scoped_ptr<T> this_type;

public:
    typedef T element_type;

    explicit scoped_ptr(T* p = 0) : ptr(p) {}

    ~scoped_ptr() { boost::checked_delete(ptr); }

    void reset(T* p = 0) {
        BOOST_ASSERT(p == 0 || p != ptr);  // catch self-reset errors
        this_type(p).swap(*this);
    }

    T& operator*() const {
        BOOST_ASSERT(ptr != 0);
        return *ptr;
    }

    T* operator->() const {
        BOOST_ASSERT(ptr != 0);
        return ptr;
    }

    T* get() const { return ptr; }

    // Implicit conversion to "bool", the form for this compiler.
    typedef T* (this_type::*unspecified_bool_type)() const;
    operator unspecified_bool_type() const { return ptr == 0 ? 0 : &this_type::get; }

    bool operator!() const { return ptr == 0; }

    void swap(scoped_ptr& b) {
        T* tmp = b.ptr;
        b.ptr = ptr;
        ptr = tmp;
    }
};

template <class T>
inline void swap(scoped_ptr<T>& a, scoped_ptr<T>& b) {
    a.swap(b);
}

}  // namespace boost

#endif  // BOOST_SCOPED_PTR_HPP
