#ifndef BOOST_TOKENIZER_HPP
#define BOOST_TOKENIZER_HPP

//  (c) Copyright Jeremy Siek and John R. Bandela 2001.
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
//
//  Subset of Boost 1.34.1.

#include "std/basic_string.h"

#include <boost/token_functions.hpp>
#include <boost/token_iterator.hpp>

namespace boost {

// sizeof 0x2C with char_separator<char>.
template <typename TokenizerFunc, typename Iterator = std::string::const_iterator, typename Type = std::string>
class tokenizer {
public:
    typedef token_iterator<TokenizerFunc, Iterator, Type> iterator;

    template <typename Container>
    tokenizer(const Container& c, const TokenizerFunc& f) : first_(c.begin()), last_(c.end()), f_(f) {}

    template <typename Container>
    void assign(const Container& c, const TokenizerFunc& f) {  // 0x8020A5D4
        assign(c.begin(), c.end(), f);
    }
    void assign(Iterator first, Iterator last) {
        first_ = first;
        last_ = last;
    }
    void assign(Iterator first, Iterator last, const TokenizerFunc& f) {
        assign(first, last);
        f_ = f;
    }

    iterator begin() const { return iterator(f_, first_, last_); }
    iterator end() const { return iterator(f_, last_, last_); }

private:
    Iterator first_;   // +0x00
    Iterator last_;    // +0x04
    TokenizerFunc f_;  // +0x08
};

}  // namespace boost

#endif  // BOOST_TOKENIZER_HPP
