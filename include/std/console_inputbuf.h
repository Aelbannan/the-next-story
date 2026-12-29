#pragma once
#ifndef STD_CONSOLE_INPUTBUF_H
#define STD_CONSOLE_INPUTBUF_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <streambuf>
#else

#include <algorithm>
#include <stdexcept>
#include <stdio.h>
#include <string.h>

#include "std/streambuf.h"

namespace Metrowerks {

// Input from a FILE without a buffer of its own, sizeof 0x3C. The class name is from the RTTI, the names of the members
// and of the functions that are not in std::basic_streambuf are descriptive.
template <class charT, class traits>
class console_inputbuf : public std::basic_streambuf<charT, traits> {
public:
    typedef std::basic_streambuf<charT, traits> base;
    typedef typename traits::int_type int_type;
    typedef std::codecvt<charT, char, int> codecvt_type;

    explicit console_inputbuf(FILE* file);  // 0x8068CD2C, 0x8068C9A0
    // The implicit destructors are at 0x8068BAC0 and 0x8068C040.

protected:
    virtual std::streamsize showmanyc();                // 0x8068F630, 0x8068EBD0
    virtual int_type underflow();                       // 0x8068F658, 0x8068EBF8
    virtual int_type uflow();                           // 0x8068F6D0, 0x8068EC74
    virtual int_type pbackfail(int_type c);             // 0x8068F74C, 0x8068ECF4
    virtual base* setbuf(charT* s, std::streamsize n);  // 0x8068F9B8, 0x8068EF6C
    virtual int sync();                                 // 0x8068FA48, 0x8068EFFC
    virtual void imbue(const std::locale& loc);         // 0x8068FB84, 0x8068F138

private:
    enum { max_bytes = 12 };

    void use_locale(const std::locale& loc);
    int_type read(bool consume);  // 0x8068FE5C, 0x8068F410
    int put_back(charT c);

    FILE* mFile;                   // +0x24
    int mState;                    // +0x28
    const codecvt_type* mCodecvt;  // +0x2C
    int mEncoding;                 // +0x30
    charT mChar;                   // +0x34, the last character read
    bool mAlwaysNoconv;            // +0x35, wide +0x36
    bool mBuffered;                // +0x36, wide +0x37
    bool mHasNext;                 // +0x37, wide +0x38, mChar is the next character
    bool mHasChar;                 // +0x38, wide +0x39
};

template <class charT, class traits>
console_inputbuf<charT, traits>::console_inputbuf(FILE* file)
    : mFile(file), mState(0), mBuffered(false), mHasNext(false), mHasChar(false) {
    if (mFile == 0) {
        throw std::runtime_error("console_inputbuf constructor given null FILE*");
    }
    use_locale(this->getloc());
}

template <class charT, class traits>
void console_inputbuf<charT, traits>::use_locale(const std::locale& loc) {
    mCodecvt = &std::use_facet<codecvt_type>(loc);
    mAlwaysNoconv = mCodecvt->always_noconv();
    mEncoding = mCodecvt->encoding();
    if ((unsigned int)mEncoding > max_bytes || (mAlwaysNoconv && mEncoding != sizeof(charT))) {
        throw std::runtime_error("console_inputbuf: bad encoding");
    }
}

template <class charT, class traits>
std::streamsize console_inputbuf<charT, traits>::showmanyc() {
    std::streamsize n = mHasNext;
    if (mEncoding > 0) {
        n += (int)mFile->buffer_len / mEncoding;
    }
    return n;
}

template <class charT, class traits>
typename console_inputbuf<charT, traits>::int_type console_inputbuf<charT, traits>::underflow() {
    if (mHasNext) {
        return traits::to_int_type(mChar);
    }
    int_type c = read(mBuffered);
    if (mBuffered && !traits::eq_int_type(c, traits::eof())) {
        mChar = traits::to_char_type(c);
        mHasNext = true;
        mHasChar = true;
    }
    return c;
}

template <class charT, class traits>
typename console_inputbuf<charT, traits>::int_type console_inputbuf<charT, traits>::uflow() {
    if (mHasNext) {
        mHasNext = false;
        return traits::to_int_type(mChar);
    }
    int_type c = read(true);
    if (mBuffered && !traits::eq_int_type(c, traits::eof())) {
        mChar = traits::to_char_type(c);
        mHasChar = true;
    }
    return c;
}

template <class charT, class traits>
typename console_inputbuf<charT, traits>::int_type console_inputbuf<charT, traits>::pbackfail(int_type c) {
    if (mBuffered) {
        if (mHasNext) {
            if (traits::eq_int_type(c, traits::eof())) {
                return c;
            }
            if (put_back(mChar) < 0) {
                return traits::eof();
            }
            mChar = traits::to_char_type(c);
            mHasChar = true;
        } else {
            if (!traits::eq_int_type(c, traits::eof())) {
                mChar = traits::to_char_type(c);
                mHasChar = true;
            } else if (!mHasChar) {
                return traits::eof();
            }
            mHasNext = true;
        }
    } else {
        if (traits::eq_int_type(c, traits::eof())) {
            return c;
        }
        if (put_back(traits::to_char_type(c)) < 0) {
            return traits::eof();
        }
    }
    return traits::not_eof(c);
}

template <class charT, class traits>
typename console_inputbuf<charT, traits>::base* console_inputbuf<charT, traits>::setbuf(charT* s, std::streamsize n) {
    if (sync() < 0) {
        return 0;
    }
    mBuffered = s != 0 || n != 0;
    if (!mBuffered) {
        mHasChar = false;
    }
    return this;
}

template <class charT, class traits>
int console_inputbuf<charT, traits>::sync() {
    if (mBuffered) {
        if (mHasNext && put_back(mChar) < 0) {
            return -1;
        }
        mHasNext = false;
    }
    return 0;
}

template <class charT, class traits>
void console_inputbuf<charT, traits>::imbue(const std::locale& loc) {
    if (sync() < 0) {
        throw std::runtime_error("console_inputbuf::imbue failed");
    }
    use_locale(loc);
}

// Gives the bytes of a character back to the file.
template <class charT, class traits>
inline int console_inputbuf<charT, traits>::put_back(charT c) {
    char buffer[max_bytes];
    char* to_next;
    const charT* from_next;
    size_t n;
    switch (mCodecvt->out(mState, &c, &c + 1, from_next, buffer, buffer + max_bytes, to_next)) {
        case std::codecvt_base::partial:
        case std::codecvt_base::error:
            return -1;
        case std::codecvt_base::noconv:
            n = sizeof(charT);
            memcpy(buffer, &c, sizeof(charT));
            break;
        case std::codecvt_base::ok:
            n = to_next - buffer;
            break;
    }
    for (size_t i = 0; i < n; ++i) {
        if (ungetc(buffer[i], mFile) == EOF) {
            return -1;
        }
    }
    return 0;
}

// Reads one character. Without consume its bytes go back to the file.
template <class charT, class traits>
typename console_inputbuf<charT, traits>::int_type console_inputbuf<charT, traits>::read(bool consume) {
    char buffer[max_bytes];
    int n = std::max(1, mEncoding);
    for (int i = 0; i < n; ++i) {
        int c = getc(mFile);
        if (c == EOF) {
            return traits::eof();
        }
        buffer[i] = c;
    }
    charT result;
    if (mAlwaysNoconv) {
        result = *(charT*)buffer;
    } else {
        size_t done = 0;
        std::codecvt_base::result state;
        do {
            const char* from_next;
            charT* to_next;
            state = mCodecvt->in(mState, buffer + done, buffer + n, from_next, &result, &result + 1, to_next);
            switch (state) {
                case std::codecvt_base::error:
                    return traits::eof();
                case std::codecvt_base::partial: {
                    done = from_next - buffer;
                    if (n == max_bytes) {
                        return traits::eof();
                    }
                    int c = getc(mFile);
                    if (c == EOF) {
                        return traits::eof();
                    }
                    buffer[n++] = c;
                    break;
                }
                case std::codecvt_base::noconv:
                    result = *(charT*)buffer;
                    break;
                case std::codecvt_base::ok:
                    break;
            }
        } while (state == std::codecvt_base::partial);
    }
    if (!consume) {
        while (n > 0) {
            if (ungetc(buffer[--n], mFile) == EOF) {
                return traits::eof();
            }
        }
    }
    return traits::to_int_type(result);
}

}  // namespace Metrowerks

#endif  // __MWERKS__

#endif  // STD_CONSOLE_INPUTBUF_H
