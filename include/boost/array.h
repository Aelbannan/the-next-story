#pragma once
#ifndef BOOST_ARRAY_H
#define BOOST_ARRAY_H

//  (C) Copyright Nicolai M. Josuttis 2001.
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)

#include <boost/assert.hpp>
#include <stddef.h>

namespace boost {

// boost::array of Boost 1.34.1: an aggregate with one public member. Only the parts that the game uses.
template <typename T, size_t N>
class array {
public:
    T elems[N];

    T* begin() { return elems; }
    T& operator[](size_t index) {
        BOOST_ASSERT(index < N && "out of range");
        return elems[index];
    }
    const T& operator[](size_t index) const {
        BOOST_ASSERT(index < N && "out of range");
        return elems[index];
    }
    static size_t size() { return N; }
};

}  // namespace boost

#endif  // BOOST_ARRAY_H
