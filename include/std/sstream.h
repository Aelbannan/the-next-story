#pragma once
#ifndef STD_SSTREAM_H
#define STD_SSTREAM_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <sstream>
#else

#include "std/istream.h"

namespace std {

// sizeof 0x38
template <class charT, class traits, class Allocator>
class basic_stringbuf : public basic_streambuf<charT, traits> {
public:
    typedef int int_type;
    typedef fpos<int> pos_type;
    typedef streamoff off_type;

    explicit basic_stringbuf(ios_base::openmode which);
    virtual ~basic_stringbuf() {}  // 0x800E0B90

    basic_string<charT, traits, Allocator> str() const;  // 0x803AD668

protected:
    virtual int_type underflow();                                               // 0x800E1D88
    virtual int_type pbackfail(int_type c);                                     // 0x800E1DE4
    virtual int_type overflow(int_type c);                                      // 0x800E1E64
    virtual pos_type seekoff(off_type off, ios_base::seekdir way, ios_base::openmode which);  // 0x800E2064
    virtual pos_type seekpos(pos_type pos, ios_base::openmode which);           // 0x800E22E8

private:
    typedef basic_string<charT, traits, Allocator> string_type;

    ios_base::openmode mMode;  // +0x24
    mutable charT* mHigh;         // +0x28, end of the characters written so far
    string_type mString;  // +0x2C
};

// Outside of the class: the destructors of the buffer come in front of its other functions (0x800E0B90).
template <class charT, class traits, class Allocator>
basic_stringbuf<charT, traits, Allocator>::basic_stringbuf(ios_base::openmode which) : mMode(which) {  // inlined in 0x80393BEC
    charT* p = &mString[0];
    mHigh = p;
    if (mMode & ios_base::out) {
        this->setp(p, p);
    }
    if (mMode & ios_base::in) {
        this->setg(p, p, p);
    }
}

template <class charT, class traits, class Allocator>
basic_string<charT, traits, Allocator> basic_stringbuf<charT, traits, Allocator>::str() const {
    if (mMode & ios_base::out) {
        if (mHigh < this->pptr()) {
            mHigh = this->pptr();
        }
        return string_type(this->pbase(), mHigh);
    }
    return string_type(this->eback(), this->egptr());
}

template <class charT, class traits, class Allocator>
typename basic_stringbuf<charT, traits, Allocator>::int_type basic_stringbuf<charT, traits, Allocator>::underflow() {
    if (this->gptr() == 0) {
        return traits::eof();
    }
    if (mHigh < this->pptr()) {
        mHigh = this->pptr();
    }
    if (this->egptr() < mHigh) {
        this->setg(this->eback(), this->gptr(), mHigh);
    }
    if (this->gptr() < this->egptr()) {
        return traits::to_int_type(*this->gptr());
    }
    return traits::eof();
}

template <class charT, class traits, class Allocator>
typename basic_stringbuf<charT, traits, Allocator>::int_type basic_stringbuf<charT, traits, Allocator>::pbackfail(
    int_type c) {
    if (this->eback() >= this->gptr()) {
        return traits::eof();
    }
    if (c == traits::eof()) {
        this->gbump(-1);
        return traits::not_eof(c);
    }
    charT ch = traits::to_char_type(c);
    if (!(mMode & ios_base::out) && ch != this->gptr()[-1]) {
        return traits::eof();
    }
    this->gbump(-1);
    *this->gptr() = ch;
    return c;
}

template <class charT, class traits, class Allocator>
typename basic_stringbuf<charT, traits, Allocator>::int_type basic_stringbuf<charT, traits, Allocator>::overflow(
    int_type c) {
    if (!(mMode & ios_base::out)) {
        return traits::eof();
    }
    if (c == traits::eof()) {
        return 0;
    }
    if (this->pptr() < this->epptr()) {
        *this->pptr() = c;
        this->pbump(1);
        if (mHigh < this->pptr()) {
            mHigh = this->pptr();
        }
        if ((mMode & ios_base::in) && this->egptr() < mHigh) {
            this->setg(this->eback(), this->gptr(), mHigh);
        }
        return c;
    }
    long next = this->gptr() - this->eback();
    long put = this->pptr() - this->pbase() + 1;
    long high = mHigh - this->pbase();
    if (high < put) {
        high = put;
    }
    mString += c;
    mString.resize(mString.capacity());
    charT* p = &mString[0];
    if (mMode & ios_base::in) {
        this->setg(p, p + next, p + high);
    }
    this->setp(p, p + mString.size());
    this->pbump(put);
    mHigh = p + high;
    return c;
}

template <class charT, class traits, class Allocator>
typename basic_stringbuf<charT, traits, Allocator>::pos_type basic_stringbuf<charT, traits, Allocator>::seekoff(
    off_type off, ios_base::seekdir way, ios_base::openmode which) {
    const ios_base::openmode both = ios_base::in | ios_base::out;
    if (((which & both) == both && way == ios_base::cur) ||
        (which & both) == 0) {
        return pos_type(-1);
    }
    if (((which & ios_base::in) && !(mMode & ios_base::in)) || ((which & ios_base::out) && !(mMode & ios_base::out))) {
        return pos_type(-1);
    }
    if (((which & ios_base::in) && this->gptr() == 0) || ((which & ios_base::out) && this->pptr() == 0)) {
        return pos_type(-1);
    }
    if (mHigh < this->pptr()) {
        mHigh = this->pptr();
    }
    if (this->egptr() != 0 && this->egptr() < mHigh) {
        this->setg(this->eback(), this->gptr(), mHigh);
    }
    off_type from;
    off_type size = (which & ios_base::out) ? mHigh - this->pbase() : mHigh - this->eback();
    switch (way) {
        case ios_base::beg:
            from = 0;
            break;
        case ios_base::cur:
            if (which & ios_base::out) {
                from = this->pptr() - this->pbase();
            } else {
                from = this->gptr() - this->eback();
            }
            break;
        case ios_base::end:
            if (which & ios_base::out) {
                from = size;
            } else {
                from = this->egptr() - this->eback();
            }
            break;
        default:
            return pos_type(-1);
    }
    from += off;
    if (from < 0 || from > size) {
        return pos_type(-1);
    }
    if ((mMode & ios_base::app) && (which & ios_base::out) && from != size) {
        return pos_type(-1);
    }
    if (which & ios_base::in) {
        this->setg(this->eback(), this->eback() + from, this->egptr());
    }
    if (which & ios_base::out) {
        this->setp(this->pbase(), this->epptr());
        this->pbump(from);
    }
    return pos_type(from);
}

template <class charT, class traits, class Allocator>
typename basic_stringbuf<charT, traits, Allocator>::pos_type basic_stringbuf<charT, traits, Allocator>::seekpos(
    pos_type pos, ios_base::openmode which) {
    if ((which & (ios_base::in | ios_base::out)) == 0) {
        return pos_type(-1);
    }
    if (((which & ios_base::in) && !(mMode & ios_base::in)) || ((which & ios_base::out) && !(mMode & ios_base::out))) {
        return pos_type(-1);
    }
    if (((which & ios_base::in) && this->gptr() == 0) || ((which & ios_base::out) && this->pptr() == 0)) {
        return pos_type(-1);
    }
    if (mHigh < this->pptr()) {
        mHigh = this->pptr();
    }
    if (this->egptr() != 0 && this->egptr() < mHigh) {
        this->setg(this->eback(), this->gptr(), mHigh);
    }
    off_type newoff = pos;
    off_type size = (which & ios_base::out) ? mHigh - this->pbase() : mHigh - this->eback();
    if (newoff < 0 || newoff > size) {
        return pos_type(-1);
    }
    if ((mMode & ios_base::app) && (which & ios_base::out) && newoff != size) {
        return pos_type(-1);
    }
    if (which & ios_base::in) {
        this->setg(this->eback(), this->eback() + newoff, this->egptr());
    }
    if (which & ios_base::out) {
        this->setp(this->pbase(), this->epptr());
        this->pbump(newoff);
    }
    return pos;
}

// Its functions are not in the game, only those of its base classes (0x800E0AC0-0x800E0C8C).
template <class charT, class traits, class Allocator>
class basic_ostringstream : public basic_ostream<charT, traits> {
public:
    explicit basic_ostringstream(ios_base::openmode which = ios_base::out)
        : basic_ostream<charT, traits>(&mBuf), mBuf(which) {}
    virtual ~basic_ostringstream() {}

    basic_string<charT, traits, Allocator> str() const { return mBuf.str(); }

private:
    basic_stringbuf<charT, traits, Allocator> mBuf;
};

typedef basic_ostringstream<char, char_traits<char>, allocator<char> > ostringstream;

// sizeof 0x88
template <class charT, class traits, class Allocator>
class basic_stringstream : public basic_iostream<charT, traits> {
public:
    explicit basic_stringstream(ios_base::openmode which = ios_base::out | ios_base::in)
        : basic_iostream<charT, traits>(&mBuf), mBuf(which) {}
    virtual ~basic_stringstream() {}  // 0x80394208

    basic_string<charT, traits, Allocator> str() const { return mBuf.str(); }  // 0x80394318

private:
    basic_stringbuf<charT, traits, Allocator> mBuf;  // +0x14
};

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_SSTREAM_H
