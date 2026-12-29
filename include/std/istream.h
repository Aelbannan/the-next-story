#pragma once
#ifndef STD_ISTREAM_H
#define STD_ISTREAM_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <istream>
#else

#include "std/ostream.h"

namespace std {

// sizeof 0xC without basic_ios
template <class charT, class traits>
class basic_istream : virtual public basic_ios<charT, traits> {
private:
    streamsize mCount;  // +0x4, characters read by the last unformatted input

public:
    explicit basic_istream(basic_streambuf<charT, traits>* sb);  // 0x8068E878, 0x8068E6E8
    virtual ~basic_istream() {}  // 0x8068C440
};

template <class charT, class traits>
basic_istream<charT, traits>::basic_istream(basic_streambuf<charT, traits>* sb) : mCount(0) {
    this->init(sb);
}

// sizeof 0x14 without basic_ios
template <class charT, class traits>
class basic_iostream : public basic_istream<charT, traits>, public basic_ostream<charT, traits> {
public:
    explicit basic_iostream(basic_streambuf<charT, traits>* sb);
    virtual ~basic_iostream() {}                                                                       // 0x803940E8
};

template <class charT, class traits>
basic_iostream<charT, traits>::basic_iostream(basic_streambuf<charT, traits>* sb) : basic_istream<charT, traits>(sb) {}

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_ISTREAM_H
