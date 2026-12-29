#ifndef BOOST_TOKEN_FUNCTIONS_HPP
#define BOOST_TOKEN_FUNCTIONS_HPP

//  Copyright 2001, John R. Bandela.
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
//
//  Subset of Boost 1.34.1.

#include "std/basic_string.h"

#include <cctype>
#include <iterator>

namespace boost {

namespace tokenizer_detail {

// How the tokens are made, for forward iterators: assigned once at the end, so nothing is appended on the way. The boost
// class also has a form for input iterators.
template <class IteratorCategory>
struct assign_or_plus_equal {
    template <class Iterator, class Token>
    static void assign(Iterator b, Iterator e, Token& t) {
        t.assign(b, e);
    }
    template <class Token, class Value>
    static void plus_equal(Token&, const Value&) {}
    template <class Token>
    static void clear(Token&) {}
};

}  // namespace tokenizer_detail

enum empty_token_policy { drop_empty_tokens, keep_empty_tokens };

// The boost class for the case that the game uses (iterators of std::string), sizeof 0x24 for char.
template <typename Char, typename Traits = std::char_traits<Char> >
class char_separator {
    typedef std::basic_string<Char, Traits, std::allocator<Char> > string_type;

public:
    explicit char_separator(const Char* dropped_delims, const Char* kept_delims = 0,
                            empty_token_policy empty_tokens = drop_empty_tokens)
        : m_dropped_delims(dropped_delims),
          m_use_ispunct(false),
          m_use_isspace(false),
          m_empty_tokens(empty_tokens),
          m_output_done(false) {
        if (kept_delims) {
            m_kept_delims = kept_delims;
        }
    }

    void reset() {}

    template <typename InputIterator, typename Token>
    bool operator()(InputIterator& next, InputIterator end, Token& tok) {
        typedef tokenizer_detail::assign_or_plus_equal<std::random_access_iterator_tag> assigner;

        assigner::clear(tok);

        // Skip past all dropped delimiters.
        if (m_empty_tokens == drop_empty_tokens) {
            for (; next != end && is_dropped(*next); ++next) {
            }
        }

        InputIterator start(next);

        if (m_empty_tokens == drop_empty_tokens) {
            if (next == end) {
                return false;
            }
            // A kept delimiter is a token of its own.
            if (is_kept(*next)) {
                assigner::plus_equal(tok, *next);
                ++next;
            } else {
                for (; next != end && !is_dropped(*next) && !is_kept(*next); ++next) {
                    assigner::plus_equal(tok, *next);
                }
            }
        } else {
            // Empty token at the end.
            if (next == end) {
                if (m_output_done == false) {
                    m_output_done = true;
                    assigner::assign(start, next, tok);
                    return true;
                } else {
                    return false;
                }
            }

            if (is_kept(*next)) {
                if (m_output_done == false) {
                    m_output_done = true;
                } else {
                    assigner::plus_equal(tok, *next);
                    ++next;
                    m_output_done = false;
                }
            } else if (m_output_done == false && is_dropped(*next)) {
                m_output_done = true;
            } else {
                if (is_dropped(*next)) {
                    start = ++next;
                }
                for (; next != end && !is_dropped(*next) && !is_kept(*next); ++next) {
                    assigner::plus_equal(tok, *next);
                }
                m_output_done = true;
            }
        }
        assigner::assign(start, next, tok);
        return true;
    }

private:
    string_type m_kept_delims;          // +0x00
    string_type m_dropped_delims;       // +0x0C
    bool m_use_ispunct;                 // +0x18
    bool m_use_isspace;                 // +0x19
    empty_token_policy m_empty_tokens;  // +0x1C
    bool m_output_done;                 // +0x20

    bool is_kept(Char E) const {
        if (m_kept_delims.length()) {
            return m_kept_delims.find(E) != string_type::npos;
        } else if (m_use_ispunct) {
            return std::ispunct(E) != 0;
        } else {
            return false;
        }
    }
    bool is_dropped(Char E) const {
        if (m_dropped_delims.length()) {
            return m_dropped_delims.find(E) != string_type::npos;
        } else if (m_use_isspace) {
            return std::isspace(E) != 0;
        } else {
            return false;
        }
    }
};

}  // namespace boost

#endif  // BOOST_TOKEN_FUNCTIONS_HPP
