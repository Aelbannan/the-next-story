#ifndef BOOST_TT_IS_CONVERTIBLE_HPP_INCLUDED
#define BOOST_TT_IS_CONVERTIBLE_HPP_INCLUDED

// Copyright 2000 John Maddock (john@johnmaddock.co.uk)
// Copyright 2000 Jeremy Siek (jsiek@lsc.nd.edu)
// Copyright 1999, 2000 Jaakko Jarvi (jaakko.jarvi@cs.utu.fi)
//
//  Use, modification and distribution are subject to the Boost Software License,
//  Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
//  http://www.boost.org/LICENSE_1_0.txt).
//
//  Subset of Boost 1.34.1; the result of the original is an integral_constant, which derives from mpl::bool_.

#include <boost/mpl/bool.hpp>

namespace boost {
namespace detail {

struct any_conversion {
    template <typename T> any_conversion(const volatile T&);
    template <typename T> any_conversion(T&);
};

template <typename T>
struct checker {
    static char _m_check(any_conversion, ...);
    static double _m_check(T, int);
};

template <typename From, typename To>
struct is_convertible_basic_impl {
    static From _m_from;
    static const bool value = sizeof(checker<To>::_m_check(_m_from, 0)) == sizeof(double);
};

}  // namespace detail

template <typename From, typename To>
struct is_convertible : public mpl::bool_<detail::is_convertible_basic_impl<From, To>::value> {};

}  // namespace boost

#endif  // BOOST_TT_IS_CONVERTIBLE_HPP_INCLUDED
