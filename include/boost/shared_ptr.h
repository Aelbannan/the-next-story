// boost::shared_ptr, as in Boost 1.34.1 without exceptions. Only the parts that the game uses.
//
//  (C) Copyright Greg Colvin and Beman Dawes 1998, 1999.
//  Copyright (c) 2001-2006 Peter Dimov
//
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
#pragma once
#ifndef BOOST_SHARED_PTR_H
#define BOOST_SHARED_PTR_H

#include "MemoryTag.h"
#include "boost/detail/sp_counted_base.h"
#include <new>

#include <boost/assert.hpp>
#include <boost/checked_delete.hpp>

namespace boost {

void throw_exception(const std::exception& e);

namespace detail {

class shared_count {
public:
    shared_count() : pi_(0) {}
    template <typename Y>
    explicit shared_count(Y* p) : pi_(0) {
        // The game's own operator new, which only has a tag since the plain one belongs to the host.
        pi_ = new (MEMORY_TAG_0, "", "", 0) sp_counted_impl_p<Y>(p);
        if (pi_ == 0) {
            boost::checked_delete(p);
            boost::throw_exception(std::bad_alloc());
        }
    }
    shared_count(const shared_count& r) : pi_(r.pi_) {
        if (pi_ != 0) {
            pi_->add_ref_copy();
        }
    }
    ~shared_count() {
        if (pi_ != 0) {
            pi_->release();
        }
    }
    shared_count& operator=(const shared_count& r) {
        sp_counted_base* tmp = r.pi_;
        if (tmp != pi_) {
            if (tmp != 0) {
                tmp->add_ref_copy();
            }
            if (pi_ != 0) {
                pi_->release();
            }
            pi_ = tmp;
        }
        return *this;
    }

private:
    sp_counted_base* pi_;
};

inline void sp_enable_shared_from_this(const shared_count*, ...) {}  // weak at 0x8053AC8C

}  // namespace detail

// sizeof 0x8.
template <typename T>
class shared_ptr {
public:
    shared_ptr() : px(0), pn() {}
    template <typename Y>
    explicit shared_ptr(Y* p) : px(p), pn(p) {
        detail::sp_enable_shared_from_this(&pn, p, p);
    }

    T* get() const { return px; }
    T* operator->() const {
        BOOST_ASSERT(px != 0);
        return px;
    }

private:
    T* px;                    // +0x00
    detail::shared_count pn;  // +0x04
};

}  // namespace boost

#endif  // BOOST_SHARED_PTR_H
