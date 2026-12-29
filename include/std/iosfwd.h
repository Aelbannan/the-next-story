#pragma once
#ifndef STD_IOSFWD_H
#define STD_IOSFWD_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <iosfwd>
#else

namespace std {

// As in <iosfwd>. The compiler writes out the functions of class templates in the reverse order of these declarations:
// those of basic_istream come after those of basic_ostream (0x8068E6E8), and those of basic_string, which is declared
// later, stand between basic_ostream::sentry and basic_ostream (0x800E19AC).
template <class charT, class traits>
class basic_streambuf;
template <class charT, class traits, class Allocator>
class basic_stringbuf;
template <class charT, class traits>
class basic_istream;
template <class charT, class traits>
class basic_ostream;

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_IOSFWD_H
