#ifndef BOOST_TOKEN_ITERATOR_HPP
#define BOOST_TOKEN_ITERATOR_HPP

//  (c) Copyright John R. Bandela 2001.
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
//
//  Subset of Boost 1.34.1.

#include <boost/assert.hpp>
#include <boost/iterator/iterator_facade.hpp>

namespace boost {

// sizeof 0x3C with char_separator<char>.
template <class TokenizerFunc, class Iterator, class Type>
class token_iterator : public iterator_facade<token_iterator<TokenizerFunc, Iterator, Type>, const Type> {
    friend class iterator_core_access;

    TokenizerFunc f_;  // +0x00
    Iterator begin_;   // +0x24
    Iterator end_;     // +0x28
    bool valid_;       // +0x2C
    Type tok_;         // +0x30

    void increment() {
        BOOST_ASSERT(valid_);
        valid_ = f_(begin_, end_, tok_);
    }
    const Type& dereference() const {
        BOOST_ASSERT(valid_);
        return tok_;
    }
    template <class Other>
    bool equal(const Other& a) const {
        return (a.valid_ && valid_) ? ((a.begin_ == begin_) && (a.end_ == end_)) : (a.valid_ == valid_);
    }
    void initialize() {
        if (valid_) {
            return;
        }
        f_.reset();
        valid_ = (begin_ != end_) ? f_(begin_, end_, tok_) : false;
    }

public:
    token_iterator(TokenizerFunc f, Iterator begin, Iterator e = Iterator())
        : f_(f), begin_(begin), end_(e), valid_(false), tok_() {
        initialize();
    }
};

}  // namespace boost

#endif  // BOOST_TOKEN_ITERATOR_HPP
