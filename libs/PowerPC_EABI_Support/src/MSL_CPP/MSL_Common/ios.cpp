#include <stdlib.h>

#include "std/istream.h"
#include "std/ostream.h"

namespace std {

// The standard streams, constructed in iostream.cpp.
extern basic_istream<char, char_traits<char> > cin;
extern basic_ostream<char, char_traits<char> > cout;
extern basic_istream<wchar_t, char_traits<wchar_t> > wcin;
extern basic_ostream<wchar_t, char_traits<wchar_t> > wcout;

// Descriptive name.
void ios_base::throw_failure(const char* message) {
    throw failure(message);
}

ios_base::failure::~failure() {}

ios_base::~ios_base() {
    int i = mCallbackCount;
    while (i != 0) {
        Callback& callback = mCallbacks[--i];
        callback.function(erase_event, *this, callback.index);
    }
    delete mLocale;
    free(mPwords);
    free(mIwords);
    free(mCallbacks);
}

// Removed by the linker. Reconstructed from basic_streambuf<wchar_t>::setbuf at 0x8068B60C, the only function of the stream
// buffers in this file: it follows the first function that calls pubsetbuf for wide streams. The function is the one of
// the C++ standard; the name and body are not proven.
bool ios_base::sync_with_stdio(bool sync) {
    static bool synchronized = true;  // __nInit and __wInit set all buffers to size 0
    bool old = synchronized;
    if (sync != old) {
        streamsize size = sync ? 0 : 0x1000;  // any size but 0 turns the buffering on
        cin.rdbuf()->pubsetbuf(0, size);
        cout.rdbuf()->pubsetbuf(0, size);
        wcin.rdbuf()->pubsetbuf(0, size);
        wcout.rdbuf()->pubsetbuf(0, size);
        synchronized = sync;
    }
    return old;
}

void ios_base::init(void* sb) {
    mRdbuf = sb;
    mExceptions = goodbit;
    mState = sb == 0 ? badbit : goodbit;
    mFlags = skipws | dec;
    mWidth = 0;
    mPrecision = 6;
    mCallbacks = 0;
    mCallbackCount = 0;
    mCallbackCapacity = 0;
    mIwords = 0;
    mIwordCount = 0;
    mPwords = 0;
    mPwordCount = 0;
    mLocale = 0;
    try {
        mLocale = new locale;
    } catch (...) {
        mState = badbit;
        throw;
    }
}

const char* ios_base::failure::what() const {
    return mMessage.c_str();
}

}  // namespace std
