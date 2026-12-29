// boost::detail::sp_counted_base and sp_counted_impl_p, as in Boost 1.34.1 without exceptions.
//
//  Copyright (c) 2001-2005 Peter Dimov and Multi Media Ltd.
//
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
#pragma once
#ifndef BOOST_DETAIL_SP_COUNTED_BASE_H
#define BOOST_DETAIL_SP_COUNTED_BASE_H

#include <typeinfo>

#include <boost/checked_delete.hpp>

namespace boost {

namespace detail {

// Boost 1.34 has these two in PowerPC assembly for this compiler (sp_counted_base_cw_ppc.hpp), and the game has the same
// instructions: 0x80540B64 increments, 0x8053D540 decrements between sync and isync.
inline void atomic_increment(register long* pw) {
    register int a;
    asm {
loop:
        lwarx a, 0, pw
        addi a, a, 1
        stwcx. a, 0, pw
        bne- loop
    }
}
inline long atomic_decrement(register long* pw) {
    register int a;
    asm {
        sync
loop:
        lwarx a, 0, pw
        addi a, a, -1
        stwcx. a, 0, pw
        bne- loop
        isync
    }
    return a;
}

// The data stand before the first virtual function, so the vtable pointer is behind them (0x80540AAC).
class sp_counted_base {
private:
    sp_counted_base(const sp_counted_base&);
    sp_counted_base& operator=(const sp_counted_base&);

    long use_count_;   // +0x00
    long weak_count_;  // +0x04

public:
    sp_counted_base() : use_count_(1), weak_count_(1) {}
    virtual ~sp_counted_base() {}

    virtual void dispose() = 0;
    virtual void destroy() { delete this; }  // weak at 0x8053AC6C
    virtual void* get_deleter(const std::type_info& ti) = 0;

    void add_ref_copy() { atomic_increment(&use_count_); }
    void release() {
        if (atomic_decrement(&use_count_) == 0) {
            dispose();
            weak_release();
        }
    }
    void weak_release() {
        if (atomic_decrement(&weak_count_) == 0) {
            destroy();
        }
    }
};

template <typename T>
class sp_counted_impl_p : public sp_counted_base {
public:
    explicit sp_counted_impl_p(T* px) : px_(px) {}

    virtual void dispose() { boost::checked_delete(px_); }
    virtual void* get_deleter(const std::type_info&) { return 0; }

private:
    T* px_;  // +0x0C
};

}  // namespace detail
}  // namespace boost

#endif  // BOOST_DETAIL_SP_COUNTED_BASE_H
