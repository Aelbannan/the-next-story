#pragma once
#ifndef STD_STREAMBUF_H
#define STD_STREAMBUF_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <streambuf>
#else

#include "std/ios.h"

namespace std {

// sizeof 0x24
template <class charT, class traits>
class basic_streambuf {
public:
    typedef typename traits::int_type int_type;
    typedef fpos<int> pos_type;
    typedef streamoff off_type;

    virtual ~basic_streambuf() {}  // 0x800E0C20, 0x8068C0D4

    locale getloc() const { return mLocale; }  // 0x8068EA40, 0x8068EA10
    basic_streambuf* pubsetbuf(charT* s, streamsize n) { return setbuf(s, n); }  // 0x8068BC20, 0x8068C230
    int pubsync() { return sync(); }
    streamsize sputn(const charT* s, streamsize n) { return xsputn(s, n); }
    int_type sgetc() { return gptr() < egptr() ? traits::to_int_type(*gptr()) : underflow(); }
    int_type sbumpc() { return gptr() < egptr() ? traits::to_int_type(*mGptr++) : uflow(); }
    int_type sputc(charT c) {
        return pptr() < epptr() ? traits::to_int_type(*mPptr++ = c) : overflow(traits::to_int_type(c));
    }

protected:
    basic_streambuf() : mEback(0), mGptr(0), mEgptr(0), mPbase(0), mPptr(0), mEpptr(0) {}

    charT* eback() const { return mEback; }
    charT* gptr() const { return mGptr; }
    charT* egptr() const { return mEgptr; }
    void gbump(int n) { mGptr += n; }
    void setg(charT* first, charT* next, charT* last) {
        mEback = first;
        mGptr = next;
        mEgptr = last;
    }
    charT* pbase() const { return mPbase; }
    charT* pptr() const { return mPptr; }
    charT* epptr() const { return mEpptr; }
    void pbump(int n) { mPptr += n; }
    void setp(charT* first, charT* last) {
        mPbase = mPptr = first;
        mEpptr = last;
    }

    virtual void imbue(const locale&) {}                                       // 0x800E24CC
    virtual basic_streambuf* setbuf(charT*, streamsize) { return this; }       // 0x800E24D0
    virtual pos_type seekoff(off_type, ios_base::seekdir, ios_base::openmode);  // 0x800E24D4
    virtual pos_type seekpos(pos_type, ios_base::openmode);                    // 0x800E24EC
    virtual int sync() { return 0; }                                           // 0x800E1D4C
    virtual streamsize showmanyc() { return 0; }                               // 0x800E2504
    virtual streamsize xsgetn(charT* s, streamsize n);                         // 0x800E250C
    virtual int_type underflow() { return traits::eof(); }  // 0x800E2608
    virtual int_type uflow();                                                  // 0x800E2610
    virtual int_type pbackfail(int_type) { return traits::eof(); }  // 0x800E2668
    virtual streamsize xsputn(const charT* s, streamsize n);                   // 0x800E2670
    virtual int_type overflow(int_type) { return traits::eof(); }  // 0x800E1D54


    charT* mEback;   // +0x04
    charT* mGptr;    // +0x08
    charT* mEgptr;   // +0x0C
    charT* mPbase;   // +0x10
    charT* mPptr;    // +0x14
    charT* mEpptr;   // +0x18
    locale mLocale;  // +0x1C
};

template <class charT, class traits>
typename basic_streambuf<charT, traits>::pos_type basic_streambuf<charT, traits>::seekoff(off_type, ios_base::seekdir,
                                                                                         ios_base::openmode) {
    return pos_type(-1);
}

template <class charT, class traits>
typename basic_streambuf<charT, traits>::pos_type basic_streambuf<charT, traits>::seekpos(pos_type,
                                                                                         ios_base::openmode) {
    return pos_type(-1);
}

template <class charT, class traits>
streamsize basic_streambuf<charT, traits>::xsgetn(charT* s, streamsize n) {
    streamsize avail = egptr() - gptr();
    streamsize done = min(n, avail);
    if (done > 0) {
        traits::copy(s, gptr(), done);
        s += done;
        gbump(done);
        n -= done;
    }
    while (n > 0) {
        int_type c = sbumpc();
        if (c == traits::eof()) {
            break;
        }
        *s = c;
        done++;
        s++;
        n--;
    }
    return done;
}

template <class charT, class traits>
typename basic_streambuf<charT, traits>::int_type basic_streambuf<charT, traits>::uflow() {
    if (underflow() == traits::eof()) {
        return traits::eof();
    }
    return traits::to_int_type(*mGptr++);
}

template <class charT, class traits>
streamsize basic_streambuf<charT, traits>::xsputn(const charT* s, streamsize n) {
    streamsize avail = epptr() - pptr();
    streamsize done = min(n, avail);
    if (done > 0) {
        traits::copy(pptr(), s, done);
        s += done;
        pbump(done);
        n -= done;
    }
    while (n > 0) {
        if (sputc(*s++) == traits::eof()) {
            break;
        }
        done++;
        n--;
    }
    return done;
}

// sizeof 0x4
template <class charT, class traits = char_traits<charT> >
class ostreambuf_iterator {
public:
    ostreambuf_iterator(basic_streambuf<charT, traits>* sb) : mSb(sb) {}

    ostreambuf_iterator& operator=(charT c);
    ostreambuf_iterator& operator*() { return *this; }
    ostreambuf_iterator& operator++() { return *this; }
    ostreambuf_iterator& operator++(int) { return *this; }
    bool failed() const { return mSb == 0; }

private:
    basic_streambuf<charT, traits>* mSb;  // +0x0
};

// Outside of the class: overflow comes behind sync (0x800E1D54).
template <class charT, class traits>
ostreambuf_iterator<charT, traits>& ostreambuf_iterator<charT, traits>::operator=(charT c) {
    if (mSb != 0 && traits::eq_int_type(mSb->sputc(c), traits::eof())) {
        mSb = 0;
    }
    return *this;
}

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_STREAMBUF_H
