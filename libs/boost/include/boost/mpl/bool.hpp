#ifndef BOOST_MPL_BOOL_HPP_INCLUDED
#define BOOST_MPL_BOOL_HPP_INCLUDED

// Copyright Aleksey Gurtovoy 2000-2004
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
//  Subset of Boost 1.34.1.

namespace boost {
namespace mpl {

template <bool C_>
struct bool_ {
    static const bool value = C_;
    typedef bool_ type;
    typedef bool value_type;
    operator bool() const { return this->value; }
};

typedef bool_<true> true_;
typedef bool_<false> false_;

}  // namespace mpl
}  // namespace boost

#endif  // BOOST_MPL_BOOL_HPP_INCLUDED
