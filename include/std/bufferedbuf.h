#pragma once
#ifndef STD_BUFFEREDBUF_H
#define STD_BUFFEREDBUF_H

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

// Stream buffer that converts its characters with the codecvt facet and leaves the transfer of the bytes to the class
// derived from it. sizeof 0x50. The class name is from the RTTI, the names of the members and of the functions that are
// not in std::basic_streambuf are descriptive.
template <class charT, class traits>
class bufferedbuf : public std::basic_streambuf<charT, traits> {
public:
    typedef std::basic_streambuf<charT, traits> base;
    typedef typename traits::int_type int_type;
    typedef std::fpos<int> pos_type;
    typedef std::streamoff off_type;
    typedef std::codecvt<charT, char, int> codecvt_type;

    bufferedbuf() : mSize(0), mBuffer(0), mState(0), mNeedUnshift(false), mBuffered(false), mOwnsBuffer(false), mOpen(false) {
        set_none();
        use_locale(this->getloc());
        setbuf(0, 0);
    }
    // 0x8068D9BC, 0x8068D0B8
    virtual ~bufferedbuf();

protected:
    virtual std::streamsize showmanyc() { return this->egptr() - this->gptr(); }          // 0x80690D60, 0x80690078
    virtual int_type underflow();                                                         // 0x80690D70, 0x80690094
    virtual int_type pbackfail(int_type c);                                               // 0x80690E9C, 0x806901D0
    virtual int_type overflow(int_type c);                                                // 0x80690EF4, 0x80690230
    virtual base* setbuf(charT* s, std::streamsize n);                                    // 0x8068DA74, 0x8068D170
    virtual pos_type seekoff(off_type off, std::ios_base::seekdir way, std::ios_base::openmode which);  // 0x80691050, 0x806903A8
    virtual pos_type seekpos(pos_type pos, std::ios_base::openmode which);                // 0x806911CC, 0x80690524
    virtual int sync();                                                                   // 0x8068DC84, 0x8068D3A0
    virtual void imbue(const std::locale& loc);                                           // 0x806912D8, 0x80690630

    // The transfer of the bytes.
    virtual int do_write(const char* s, int n) = 0;
    virtual int do_read(char* s, int n) = 0;
    virtual long long do_seek(long long off, int whence) = 0;

    void set_open(bool open) { mOpen = open; }
    void set_text(bool text) { mText = text; }

private:
    enum { putback_size = 4 };

    void use_locale(const std::locale& loc) {
        mCodecvt = &std::use_facet<codecvt_type>(loc);
        mAlwaysNoconv = mCodecvt->always_noconv();
        mEncoding = mCodecvt->encoding();
        mMaxLength = mCodecvt->max_length();
    }

    // The most bytes that one character needs when the encoding has a fixed width.
    int char_size() const {
        if (mEncoding <= 0) {
            return 1;
        }
        return mEncoding > (int)sizeof(charT) ? (int)sizeof(charT) : mEncoding;
    }

    void set_none() {
        this->setg(0, 0, 0);
        this->setp(0, 0);
        mExtNext = mExtEnd = mExtLimit = 0;
    }
    // Uses the buffer for output. Its first part holds the converted bytes, so that the conversion can be done in place.
    void set_write() {
        this->setg(0, 0, 0);
        charT* first = mBuffer;
        if (!mAlwaysNoconv) {
            ++first;
            if (mMaxLength > (int)sizeof(charT)) {
                first += mSize - mSize * sizeof(charT) / mMaxLength;
            }
        }
        if (mBuffered) {
            this->setp(first, mBuffer + mSize - 1);
        } else {
            this->setp(first, first);
        }
        mExtNext = mExtEnd = (char*)mBuffer;
        mExtLimit = (char*)(mBuffer + mSize);
    }
    // Uses the buffer for input. Its last part holds the bytes that are not converted yet.
    void set_read() {
        this->setp(0, 0);
        this->setg(mBuffer, mBuffer, mBuffer);
        mExtNext = mExtEnd = mExtLimit = (char*)(mBuffer + mSize);
        if (!mAlwaysNoconv) {
            mExtNext -= (mSize - 1) * char_size();
        }
    }

    // Writes the converted bytes, -1 for an error.
    int write_ext() {
        while (mExtNext < mExtEnd) {
            int n = do_write(mExtNext, mExtEnd - mExtNext);
            if (n <= 0) {
                return -1;
            }
            mExtNext += n;
        }
        return 0;
    }
    int flush_write();  // 0x8068DCF8, 0x8068D414
    int drop_read();    // 0x8068E09C, 0x8068D7B8
    int fill();         // 0x8069172C, 0x80690A98

    size_t mSize;                    // +0x24, in characters
    charT* mBuffer;                  // +0x28
    char* mExtNext;                  // +0x2C
    char* mExtEnd;                   // +0x30
    char* mExtLimit;                 // +0x34
    int mState;                      // +0x38
    int mMaxLength;                  // +0x3C
    int mEncoding;                   // +0x40
    const codecvt_type* mCodecvt;    // +0x44
    bool mNeedUnshift;               // +0x48
    bool mAlwaysNoconv;              // +0x49
    bool mBuffered;                  // +0x4A
    bool mOwnsBuffer;                // +0x4B
    bool mOpen;                      // +0x4C
    bool mText;                      // +0x4D, a line end takes two bytes
};

template <class charT, class traits>
bufferedbuf<charT, traits>::~bufferedbuf() {
    if (mOwnsBuffer) {
        delete[] mBuffer;
    }
}

template <class charT, class traits>
typename bufferedbuf<charT, traits>::base* bufferedbuf<charT, traits>::setbuf(charT* s, std::streamsize n) {
    bool writing = this->pptr() != 0;
    if (sync() < 0) {
        return 0;
    }
    set_none();
    if (s == 0) {
        if (mOwnsBuffer) {
            delete[] mBuffer;
        }
        mBuffer = 0;
        mSize = std::max(std::max((size_t)mMaxLength * 2 / sizeof(charT), (size_t)n), (size_t)16);
        mBuffer = new charT[mSize];
        mOwnsBuffer = true;
        mBuffered = n != 0;
    } else {
        if (n < mMaxLength * 2 / (int)sizeof(charT)) {
            return 0;
        }
        if (mOwnsBuffer) {
            delete[] mBuffer;
        }
        mBuffer = s;
        mSize = n;
        mOwnsBuffer = false;
        mBuffered = true;
    }
    if (mBuffered && writing) {
        set_write();
    }
    return this;
}

template <class charT, class traits>
int bufferedbuf<charT, traits>::sync() {
    if (this->pptr() != 0) {
        mNeedUnshift = mEncoding < 0;
        if (flush_write() < 0) {
            return -1;
        }
    } else if (this->gptr() != 0) {
        if (drop_read() < 0) {
            return -1;
        }
    }
    return 0;
}

template <class charT, class traits>
int bufferedbuf<charT, traits>::flush_write() {
    if (mAlwaysNoconv) {
        mExtEnd = (char*)this->pptr();
        if (write_ext() == -1) {
            return -1;
        }
    } else {
        const charT* from = this->pbase();
        while (from < this->pptr()) {
            const charT* from_next;
            switch (mCodecvt->out(mState, from, this->pptr(), from_next, mExtNext, (char*)(this->pptr() - 1), mExtEnd)) {
                case std::codecvt_base::error:
                    return -1;
                case std::codecvt_base::noconv:
                    mExtNext = (char*)from;
                    mExtEnd = (char*)this->pptr();
                    from_next = this->pptr();
                    // fall through
                case std::codecvt_base::ok:
                    if (mNeedUnshift && mExtEnd < mExtLimit) {
                        switch (mCodecvt->unshift(mState, mExtEnd, mExtLimit, mExtEnd)) {
                            case std::codecvt_base::error:
                                return -1;
                            case std::codecvt_base::noconv:
                            case std::codecvt_base::ok:
                                mNeedUnshift = false;
                                break;
                            case std::codecvt_base::partial:
                                break;
                        }
                    }
                    // fall through
                case std::codecvt_base::partial:
                    if (write_ext() == -1) {
                        return -1;
                    }
                    mExtNext = mExtEnd = (char*)mBuffer;
                    break;
            }
            from = from_next;
        }
        if (mNeedUnshift) {
            std::codecvt_base::result result;
            do {
                result = mCodecvt->unshift(mState, mExtNext, mExtLimit, mExtEnd);
                switch (result) {
                    case std::codecvt_base::error:
                        return -1;
                    case std::codecvt_base::ok:
                    case std::codecvt_base::partial:
                        if (write_ext() == -1) {
                            return -1;
                        }
                        break;
                    case std::codecvt_base::noconv:
                        break;
                }
            } while (result == std::codecvt_base::partial);
            mNeedUnshift = false;
        }
    }
    if (mBuffered) {
        set_write();
    } else {
        set_none();
    }
    return 0;
}

// Puts the file back to the character that is read next.
template <class charT, class traits>
int bufferedbuf<charT, traits>::drop_read() {
    if (mEncoding < 0 && this->gptr() < this->egptr()) {
        return -1;
    }
    int n = mExtLimit - mExtEnd;
    mExtEnd = mExtLimit = (char*)(mBuffer + mSize);
    if (this->gptr() < this->egptr()) {
        if (mEncoding == 0) {
            const charT* end = (const charT*)mExtEnd;
            char* to = (char*)this->gptr();
            charT* to_limit = (charT*)end - (this->egptr() - this->gptr());
            const charT* from_next = to_limit;
            memmove(to_limit, this->gptr(), (this->egptr() - this->gptr()) * sizeof(charT));
            std::codecvt_base::result result;
            do {
                char* to_next;
                result = mCodecvt->out(mState, from_next, end, from_next, to, (char*)to_limit, to_next);
                switch (result) {
                    case std::codecvt_base::error:
                        return -1;
                    case std::codecvt_base::noconv:
                        n += (end - from_next) * sizeof(charT);
                        break;
                    case std::codecvt_base::partial:
                        if (to_next == to) {
                            return -1;
                        }
                        to_limit = (charT*)from_next;
                        // fall through
                    case std::codecvt_base::ok:
                        n += to_next - to;
                        break;
                }
            } while (result == std::codecvt_base::partial);
        } else {
            n += mEncoding * (this->egptr() - this->gptr());
        }
    }
    if (n > 0) {
        if (mText) {
            for (charT* p = this->gptr(); p < this->egptr(); ++p) {
                if (*p == (charT)'\n') {
                    ++n;
                }
            }
        }
        n = do_seek(-n, SEEK_CUR);
    }
    if (n < 0) {
        return -1;
    }
    this->setg(this->eback(), this->gptr(), this->gptr());
    return 0;
}

template <class charT, class traits>
typename bufferedbuf<charT, traits>::int_type bufferedbuf<charT, traits>::underflow() {
    if (!mOpen) {
        return traits::eof();
    }
    if (this->pptr() != 0) {
        mNeedUnshift = mEncoding < 0;
        if (flush_write() < 0) {
            return traits::eof();
        }
        this->setp(0, 0);
    }
    if (this->gptr() == 0) {
        set_read();
    }
    if (this->gptr() >= this->egptr() && fill() <= 0) {
        return traits::eof();
    }
    return traits::to_int_type(*this->gptr());
}

template <class charT, class traits>
typename bufferedbuf<charT, traits>::int_type bufferedbuf<charT, traits>::pbackfail(int_type c) {
    if (!mOpen) {
        return traits::eof();
    }
    if (this->gptr() <= this->eback()) {
        return traits::eof();
    }
    this->gbump(-1);
    if (!traits::eq_int_type(c, traits::eof())) {
        *this->gptr() = traits::to_char_type(c);
    }
    return traits::not_eof(c);
}

template <class charT, class traits>
typename bufferedbuf<charT, traits>::int_type bufferedbuf<charT, traits>::overflow(int_type c) {
    if (!mOpen) {
        return traits::eof();
    }
    if (this->gptr() != 0) {
        if (drop_read() < 0) {
            return traits::eof();
        }
        this->setg(0, 0, 0);
    }
    if (this->pptr() == 0) {
        set_write();
    }
    if (!traits::eq_int_type(c, traits::eof())) {
        *this->pptr() = traits::to_char_type(c);
        this->pbump(1);
    }
    if (flush_write() < 0) {
        return traits::eof();
    }
    return traits::not_eof(c);
}

template <class charT, class traits>
typename bufferedbuf<charT, traits>::pos_type bufferedbuf<charT, traits>::seekoff(off_type off,
                                                                                 std::ios_base::seekdir way,
                                                                                 std::ios_base::openmode which) {
    if (!mOpen || !(which & (std::ios_base::in | std::ios_base::out)) || (off != 0 && mEncoding <= 0)) {
        return pos_type(-1);
    }
    if (sync() < 0) {
        return pos_type(-1);
    }
    int whence;
    switch (way) {
        case std::ios_base::beg:
            whence = SEEK_SET;
            break;
        case std::ios_base::cur:
            whence = SEEK_CUR;
            break;
        case std::ios_base::end:
            whence = SEEK_END;
            break;
        default:
            return pos_type(-1);
    }
    off_type pos = do_seek(off * (mEncoding > 0 ? mEncoding : 0), whence);
    if (pos < 0) {
        return pos_type(-1);
    }
    return pos_type(pos);
}

template <class charT, class traits>
typename bufferedbuf<charT, traits>::pos_type bufferedbuf<charT, traits>::seekpos(pos_type pos,
                                                                                 std::ios_base::openmode which) {
    if (!mOpen || !(which & (std::ios_base::in | std::ios_base::out))) {
        return pos_type(-1);
    }
    if (sync() < 0) {
        return pos_type(-1);
    }
    if (do_seek(pos, SEEK_SET) < 0) {
        return pos_type(-1);
    }
    return pos;
}

template <class charT, class traits>
void bufferedbuf<charT, traits>::imbue(const std::locale& loc) {
    if (sync() < 0) {
        throw std::runtime_error("bufferedbuf::imbue failed");
    }
    use_locale(loc);
    if (mMaxLength <= 0 || mMaxLength > mSize * sizeof(charT) / 2) {
        if (mMaxLength > 0 && mOwnsBuffer) {
            setbuf(0, mBuffered);
        } else {
            throw std::runtime_error("codecvt facet max_length is out of range");
        }
    }
    if (this->pptr() != 0) {
        set_write();
    } else if (this->gptr() != 0) {
        set_read();
    }
}

// Reads more characters, returns how many can be read now.
template <class charT, class traits>
int bufferedbuf<charT, traits>::fill() {
    int kept = this->gptr() - this->eback();
    if (kept > putback_size) {
        kept = putback_size;
        memmove(this->eback(), this->gptr() - putback_size, putback_size * sizeof(charT));
        this->setg(this->eback(), this->eback() + putback_size, this->eback() + putback_size);
    }
    if (mAlwaysNoconv) {
        int n = do_read((char*)this->gptr(), (mSize - kept) * sizeof(charT));
        if (n <= 0) {
            return n;
        }
        int rest = n % (int)sizeof(charT);
        if (rest != 0) {
            if (do_seek(-rest, SEEK_CUR) < 0) {
                return -1;
            }
            n -= rest;
        }
        this->setg(this->eback(), this->gptr(), this->gptr() + n / sizeof(charT));
    } else {
        mExtNext = (char*)(mBuffer + mSize) - char_size() * (mSize - (this->gptr() - this->eback()) - 1);
        int left = 0;
        if (mExtEnd < mExtLimit) {
            left = mExtLimit - mExtEnd;
            memmove(mExtNext, mExtEnd, left);
        }
        mExtEnd = mExtNext + left;
        mExtLimit = (char*)(mBuffer + mSize);
        int n = do_read(mExtEnd, mExtLimit - mExtEnd);
        mExtLimit = mExtEnd;
        mExtEnd = mExtNext;
        if (n <= 0) {
            return n;
        }
        mExtLimit += n;
        charT* to_next;
        const char* from_next;
        std::codecvt_base::result result =
            mCodecvt->in(mState, mExtNext, mExtLimit, from_next, this->gptr(), mBuffer + mSize - 1, to_next);
        mExtEnd = (char*)from_next;
        switch (result) {
            case std::codecvt_base::error:
                return -1;
            case std::codecvt_base::noconv:
                memmove(this->gptr(), mExtNext, mExtLimit - mExtNext);
                mExtEnd = mExtLimit;
                to_next = this->gptr() + (mExtLimit - mExtNext) / sizeof(charT);
                // fall through
            case std::codecvt_base::ok:
            case std::codecvt_base::partial:
                this->setg(this->eback(), this->gptr(), to_next);
                break;
        }
    }
    return this->egptr() - this->gptr();
}

}  // namespace Metrowerks

#endif  // __MWERKS__

#endif  // STD_BUFFEREDBUF_H
