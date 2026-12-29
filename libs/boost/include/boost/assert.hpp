//
//  boost/assert.hpp - BOOST_ASSERT(expr), as in Boost 1.34.1
//
//  Copyright (c) 2001, 2002 Peter Dimov and Multi Media Ltd.
//
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
//
//  Note: There are no include guards. This is intentional.
//

#undef BOOST_ASSERT

// The game has no texts of assertions, so they were off (BOOST_DISABLE_ASSERTS or NDEBUG).
#define BOOST_ASSERT(expr) ((void)0)
