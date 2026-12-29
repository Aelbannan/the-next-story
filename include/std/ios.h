#pragma once
#ifndef STD_IOS_H
#define STD_IOS_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <ios>
#else

#include <stdexcept>

#include "std/basic_string.h"
#include "std/iosfwd.h"
#include "std/locale.h"
#include "std/locale_facets.h"

// The classes of <ios>.
namespace std {

typedef long long streamoff;
typedef long streamsize;

template <class stateT>
class fpos {
public:
    fpos(streamoff off) : offset(off), state(0) {}
    operator streamoff() const { return offset; }

private:
    streamoff offset;  // +0x0
    stateT state;      // +0x8
};

typedef fpos<int> streampos;

// Counted initialiser of the narrow standard streams; <iostream> puts one in every file. LastWorld_tools.rso imports the
// constructor and the destructor of both classes from the game by these names.
class __nInit {
public:
    __nInit();   // 0x8068B770
    ~__nInit();  // 0x8068BC30

private:
    static int sCount;  // 0x80880378
};

// Same for the wide standard streams.
class __wInit {
public:
    __wInit();   // 0x8068BD60
    ~__wInit();  // 0x8068C240

private:
    static int sCount;  // 0x8088037C
};

// sizeof 0x34. The layout comes from the destructor at 0x8068B50C and from the users of the stream classes; the names of
// the private members are descriptive.
class ios_base {
public:
    class failure;

    // The class that the C++ standard asks for. The game does not use it.
    class Init {
    public:
        Init();
    };

    enum event { erase_event, imbue_event, copyfmt_event };
    // The library's own functions store and compare these as types of one or two bytes (0x8068B610, 0x8068DCF8): it was
    // built with the smallest enums, the game was not. The pragma gives these enums that size in both.
#pragma push
#pragma enumsalwaysint off
    enum fmtflags {
        boolalpha = 0x1,
        dec = 0x2,
        fixed = 0x4,
        hex = 0x8,
        internal = 0x10,
        left = 0x20,
        oct = 0x40,
        right = 0x80,
        scientific = 0x100,
        showbase = 0x200,
        showpoint = 0x400,
        showpos = 0x800,
        skipws = 0x1000,
        unitbuf = 0x2000,
        uppercase = 0x4000,
        adjustfield = left | right | internal,
        basefield = dec | oct | hex,
        floatfield = scientific | fixed
    };
#pragma pop
    friend fmtflags operator|(fmtflags a, fmtflags b) { return (fmtflags)((int)a | (int)b); }
    friend fmtflags operator&(fmtflags a, fmtflags b) { return (fmtflags)((int)a & (int)b); }
    friend fmtflags operator~(fmtflags a) { return (fmtflags)~(int)a; }
    friend fmtflags& operator|=(fmtflags& a, fmtflags b) { return a = a | b; }
    friend fmtflags& operator&=(fmtflags& a, fmtflags b) { return a = a & b; }
#pragma push
#pragma enumsalwaysint off
    enum iostate { goodbit = 0, badbit = 1, eofbit = 2, failbit = 4 };
    enum openmode { app = 1, ate = 2, binary = 4, in = 8, out = 0x10, trunc = 0x20 };
    enum seekdir { beg = 1, cur = 2, end = 4 };
#pragma pop
    friend iostate operator|(iostate a, iostate b) { return (iostate)((int)a | (int)b); }
    friend iostate operator&(iostate a, iostate b) { return (iostate)((int)a & (int)b); }
    friend iostate& operator|=(iostate& a, iostate b) { return a = a | b; }
    friend openmode operator|(openmode a, openmode b) { return (openmode)((int)a | (int)b); }
    friend openmode operator&(openmode a, openmode b) { return (openmode)((int)a & (int)b); }
    typedef void (*event_callback)(event, ios_base&, int index);

    virtual ~ios_base();  // 0x8068B50C

    static bool sync_with_stdio(bool sync = true);  // removed by the linker

    iostate rdstate() const { return mState; }
    // Not in basic_ios: the streams of wchar_t use the same text (0x80779AB8, 0x8068E4F0).
    void clear(iostate state = goodbit) {
        mState = state;
        if (mRdbuf == 0) {
            mState |= badbit;
        }
        if (mState & mExceptions) {
            throw_failure("ios_base failure in clear");
        }
    }
    iostate exceptions() const { return mExceptions; }
    void exceptions(iostate mask) {  // inlined in 0x8023FD90
        mExceptions = mask;
        if (mRdbuf == 0) {
            mState |= badbit;
        }
        if (rdstate() & exceptions()) {
            throw_failure("ios_base failure in exceptions");
        }
    }
    fmtflags flags() const { return (fmtflags)mFlags; }
    fmtflags flags(fmtflags value) {
        fmtflags old = flags();
        mFlags = value;
        return old;
    }
    locale getloc() const { return *mLocale; }  // 0x800E1D5C, weak

    fmtflags setf(fmtflags mask) {  // 0x8068BA5C, weak
        fmtflags old = mFlags;
        mFlags |= mask;
        return old;
    }

    fmtflags setf(fmtflags value, fmtflags mask) {
        fmtflags old = flags();
        mFlags = (mFlags & ~mask) | (value & mask);
        return old;
    }
    void unsetf(fmtflags mask) { mFlags &= ~mask; }
    streamsize precision() const { return mPrecision; }
    streamsize precision(streamsize value) {
        streamsize old = mPrecision;
        mPrecision = value;
        return old;
    }
    streamsize width() const { return mWidth; }
    streamsize width(streamsize value) {
        streamsize old = mWidth;
        mWidth = value;
        return old;
    }

    // Sets badbit without an exception of its own; for the handlers of the stream functions. Descriptive name.
    void set_badbit() { mState |= badbit; }

protected:
    ios_base() {}

    void init(void* sb);  // 0x8068B610

    struct Callback {
        event_callback function;
        int index;
    };

    void throw_failure(const char* message);  // 0x8068B39C, name descriptive: throws ios_base::failure

    Callback* mCallbacks;       // +0x04
    int mCallbackCount;         // +0x08
    int mCallbackCapacity;      // +0x0C
    long* mIwords;              // +0x10
    int mIwordCount;            // +0x14
    void** mPwords;             // +0x18, void* by the standard, for pword()
    int mPwordCount;            // +0x1C
    locale* mLocale;            // +0x20
    void* mRdbuf;               // +0x24, ios_base does not know charT
    streamsize mPrecision;      // +0x28
    streamsize mWidth;          // +0x2C
    fmtflags mFlags;            // +0x30
    iostate mState;             // +0x32
    iostate mExceptions;        // +0x33
};

// sizeof 0xC
class ios_base::failure : public exception {
public:
    explicit failure(const char* message) : mMessage(message) {}
    virtual ~failure();                // 0x8068B47C
    virtual const char* what() const;  // 0x8068B728

private:
    detail::shared_message mMessage;  // +0x4
};

// sizeof 0x3C
template <class charT, class traits>
class basic_ios : public ios_base {
public:
    virtual ~basic_ios() {}  // 0x800E0AC0, 0x8068C3E8

    void setstate(iostate state) { clear(rdstate() | state); }  // 0x800E0A64
    bool good() const { return mState == goodbit; }
    bool fail() const { return (rdstate() & (badbit | failbit)) != 0; }

    basic_ostream<charT, traits>* tie() const { return mTie; }
    basic_ostream<charT, traits>* tie(basic_ostream<charT, traits>* os) {  // 0x8068BC10, 0x8068C220
        basic_ostream<charT, traits>* old = mTie;
        mTie = os;
        return old;
    }
    basic_streambuf<charT, traits>* rdbuf() const { return (basic_streambuf<charT, traits>*)mRdbuf; }
    charT fill() const { return mFill; }
    charT widen(char c) const { return use_facet<ctype<charT> >(getloc()).widen(c); }

protected:
    basic_ios() {}

    void init(basic_streambuf<charT, traits>* sb) {
        ios_base::init(sb);
        mTie = 0;
        mFill = widen(' ');
    }

private:
    basic_ostream<charT, traits>* mTie;  // +0x34
    charT mFill;                         // +0x38
};

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_IOS_H
