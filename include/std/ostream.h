#pragma once
#ifndef STD_OSTREAM_H
#define STD_OSTREAM_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <ostream>
#else

#include "std/num_put.h"
#include "std/streambuf.h"

namespace std {

// sizeof 0x8 without basic_ios
template <class charT, class traits>
class basic_ostream : virtual public basic_ios<charT, traits> {
public:
    class sentry;
    friend class sentry;

    explicit basic_ostream(basic_streambuf<charT, traits>* sb);  // 0x8068E554, 0x8068E270
    virtual ~basic_ostream() {}  // 0x800E0B18

    basic_ostream& flush();  // 0x800E1A48

    basic_ostream& operator<<(int value);  // 0x8023BA10

protected:
    // For basic_iostream, whose basic_istream has set up basic_ios (inlined in 0x80393BEC).
    basic_ostream() {}
};

template <class charT, class traits>
class basic_ostream<charT, traits>::sentry {
public:
    explicit sentry(basic_ostream<charT, traits>& os);  // 0x800E14A4
    ~sentry();                                          // 0x800E1630
    operator bool() const { return mOk; }

private:
    friend class basic_ostream<charT, traits>;

    bool mOk;                           // +0x0
    bool mNoFlush;                      // +0x1, set by flush() itself
    basic_ostream<charT, traits>& mOs;  // +0x4
};

template <class charT, class traits>
basic_ostream<charT, traits>::sentry::sentry(basic_ostream<charT, traits>& os) : mOk(false), mNoFlush(false), mOs(os) {
#ifndef _MSL_NO_EXCEPTIONS
    try {
#endif
        if (mOs.good()) {
            if (mOs.tie() != 0) {
                mOs.tie()->flush();
            }
            if (mOs.good()) {
                mOk = true;
            } else {
                mOs.setstate(ios_base::failbit);
            }
        } else {
            mOs.setstate(ios_base::failbit);
        }
#ifndef _MSL_NO_EXCEPTIONS
    } catch (...) {
        if (!(mOs.rdstate() & ios_base::failbit)) {
            mOs.set_badbit();
        }
        if (mOs.exceptions() & mOs.rdstate()) {
            throw;
        }
    }
#endif
}

template <class charT, class traits>
basic_ostream<charT, traits>::sentry::~sentry() {
    if (!mOs.fail() && (mOs.flags() & ios_base::unitbuf) && !mNoFlush) {
        mOs.flush();
    }
}

template <class charT, class traits>
basic_ostream<charT, traits>::basic_ostream(basic_streambuf<charT, traits>* sb) {
    this->init(sb);
}

template <class charT, class traits>
basic_ostream<charT, traits>& basic_ostream<charT, traits>::flush() {
    sentry ok(*this);
    ok.mNoFlush = true;
    if (this->rdbuf() != 0) {
        bool failed = false;
#ifndef _MSL_NO_EXCEPTIONS
        try {
#endif
            if (this->rdbuf()->pubsync() == -1) {
                failed = true;
            }
#ifndef _MSL_NO_EXCEPTIONS
        } catch (...) {
            this->set_badbit();
            if (this->exceptions() & ios_base::badbit) {
                throw;
            }
        }
#endif
        if (failed) {
            this->setstate(ios_base::badbit);
        }
    }
    return *this;
}

template <class charT, class traits>
basic_ostream<charT, traits>& basic_ostream<charT, traits>::operator<<(int value) {
    sentry ok(*this);
    if (ok) {
        const num_put<charT>& put = use_facet<num_put<charT> >(this->getloc());
        ios_base::fmtflags base = this->flags() & ios_base::basefield;
        bool failed;
        if (base == ios_base::oct || base == ios_base::hex) {
            failed = put.put(this->rdbuf(), *this, this->fill(), (unsigned long)value).failed();
        } else {
            failed = put.put(this->rdbuf(), *this, this->fill(), (long)value).failed();
        }
        if (failed) {
            this->setstate(ios_base::badbit | ios_base::failbit);
        }
    }
    return *this;
}

// Not in the game as functions: only the removed writer of 0x800E0A64 needs them. The name of put_text is descriptive.
template <class charT, class traits>
inline basic_ostream<charT, traits>& put_text(basic_ostream<charT, traits>& os, const charT* s, int n) {
    typename basic_ostream<charT, traits>::sentry ok(os);
    if (ok) {
        ostreambuf_iterator<charT, traits> out(os.rdbuf());
        if (detail::put_padded(out, os, os.fill(), s, n).failed()) {
            os.setstate(ios_base::badbit | ios_base::failbit);
        }
    }
    return os;
}

template <class charT, class traits>
inline basic_ostream<charT, traits>& operator<<(basic_ostream<charT, traits>& os, charT c) {
    return put_text(os, &c, 1);
}

template <class charT, class traits>
inline basic_ostream<charT, traits>& operator<<(basic_ostream<charT, traits>& os, const charT* s) {
    return put_text(os, s, traits::length(s));
}

template <class charT, class traits, class Allocator>
inline basic_ostream<charT, traits>& operator<<(basic_ostream<charT, traits>& os,
                                                const basic_string<charT, traits, Allocator>& s) {
    return put_text(os, s.data(), s.size());
}

typedef basic_ostream<char, char_traits<char> > ostream;

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_OSTREAM_H
