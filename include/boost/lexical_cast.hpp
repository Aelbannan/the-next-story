// boost::lexical_cast, as in Boost 1.34.1 without exceptions (1.35.0 converts an int without a stream). Only the parts
// that the game uses.
//
//  Copyright Kevlin Henney, 2000-2005.
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
#ifndef BOOST_LEXICAL_CAST_INCLUDED
#define BOOST_LEXICAL_CAST_INCLUDED

#include <limits>
#include <typeinfo>

#include "std/sstream.h"

namespace boost {

void throw_exception(const std::exception& e);

// sizeof 0xC
class bad_lexical_cast : public std::bad_cast {
public:
    bad_lexical_cast(const std::type_info& s, const std::type_info& t) : source(&s), target(&t) {}
    virtual ~bad_lexical_cast() throw() {}  // 0x803940A8
    // 0x803AD130
    virtual const char* what() const throw() {
        return "bad lexical cast: source type value could not be interpreted as target";
    }

private:
    const std::type_info* source;  // +0x4
    const std::type_info* target;  // +0x8
};

namespace detail {

// Selects the character type of the stream for a type.
template <typename T>
struct stream_char {
    typedef char type;
};

// Writes the source to a string stream and reads the target back, sizeof 0x88.
template <typename Target, typename Source>
class lexical_stream {
public:
    lexical_stream() {
        stream.unsetf(std::ios_base::skipws);
        if (std::numeric_limits<Target>::is_specialized) {
            stream.precision(std::numeric_limits<Target>::digits10 + 1);
        } else if (std::numeric_limits<Source>::is_specialized) {
            stream.precision(std::numeric_limits<Source>::digits10 + 1);
        }
    }
    ~lexical_stream() {}
    bool operator<<(const Source& input) { return !(stream << input).fail(); }
    bool operator>>(std::string& output) {
        output = stream.str();
        return true;
    }

private:
    // Depends on the template arguments, so the stream class is made at the first cast and not in this header (order of the
    // tables at 0x8078B080).
    typedef typename stream_char<Target>::type char_type;

    std::basic_stringstream<char_type, std::char_traits<char_type>, std::allocator<char_type> > stream;
};

}  // namespace detail

template <typename Target, typename Source>
Target lexical_cast(const Source& arg) {
    detail::lexical_stream<Target, Source> interpreter;
    Target result;
    if (!(interpreter << arg && interpreter >> result)) {
        throw_exception(bad_lexical_cast(typeid(Source), typeid(Target)));
    }
    return result;
}

}  // namespace boost

#endif  // BOOST_LEXICAL_CAST_INCLUDED
