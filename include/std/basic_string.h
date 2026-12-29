#pragma once
#ifndef STD_BASIC_STRING_H
#define STD_BASIC_STRING_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <string>
#else

#include <algorithm>
#include <iterator>
#include <memory>
#include <msl_utility>
#include <stdexcept>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "std/iosfwd.h"
#include "std/stringfwd.h"

namespace std {

template <>
struct char_traits<char> {
    typedef int int_type;

    static unsigned long length(const char* s) { return strlen(s); }
    static int compare(const char* s1, const char* s2, unsigned long n) { return memcmp(s1, s2, n); }
    static char* copy(char* s1, const char* s2, unsigned long n) { return (char*)memcpy(s1, s2, n); }
    static char* move(char* s1, const char* s2, unsigned long n) { return (char*)memmove(s1, s2, n); }
    static void assign(char& c1, const char& c2) { c1 = c2; }
    static char* assign(char* s, unsigned long n, char c) { return (char*)memset(s, (unsigned char)c, n); }
    static bool eq(const char& c1, const char& c2) { return c1 == c2; }
    static int eof() { return -1; }
    static int to_int_type(const char& c) { return (unsigned char)c; }
    static char to_char_type(const int& c) { return (char)c; }
    static bool eq_int_type(const int& c1, const int& c2) { return c1 == c2; }
    static int not_eof(const int& c) { return c == eof() ? ~eof() : c; }
};

template <>
struct char_traits<wchar_t> {
    typedef wint_t int_type;

    static unsigned long length(const wchar_t* s) { return wcslen(s); }
    static int compare(const wchar_t* s1, const wchar_t* s2, unsigned long n) { return wmemcmp(s1, s2, n); }
    static wchar_t* copy(wchar_t* s1, const wchar_t* s2, unsigned long n) { return wmemcpy(s1, s2, n); }
    static wchar_t* move(wchar_t* s1, const wchar_t* s2, unsigned long n) { return wmemmove(s1, s2, n); }
    static void assign(wchar_t& c1, const wchar_t& c2) { c1 = c2; }
    static bool eq(const wchar_t& c1, const wchar_t& c2) { return c1 == c2; }
    static int_type eof() { return (int_type)-1; }
    static int_type to_int_type(const wchar_t& c) { return c; }
    static wchar_t to_char_type(const int_type& c) { return c; }
    static bool eq_int_type(const int_type& c1, const int_type& c2) { return c1 == c2; }
    static int_type not_eof(const int_type& c) { return c == eof() ? ~eof() : c; }
};

// The errors of a string are exceptions in the library (0x80766688) and end the program in the game, which is built
// without exceptions. Descriptive names. Static, because the strings are in the string pool of the file that uses them.
#ifdef _MSL_NO_EXCEPTIONS
static inline void __string_error(const char* message) {
    fprintf(stderr, message);
    abort();
}
static inline void __string_reserve_error() { __string_error("basic_string::reserve length_error"); }
static inline void __string_range_error() { __string_error("basic_string: out_of_range"); }
static inline void __string_length_error() { __string_error("basic_string: length_error"); }
#endif

// MSL basic_string, sizeof 0xC. The names of the methods and of rep_s are in LastWorld_tools.rso. Short strings are
// stored in place; the top bit of the first word selects the heap form. Only the parts that existing code needs are
// written out.
template <typename charT, typename traits, typename Allocator>
class basic_string {
public:
    typedef unsigned long size_type;
    typedef __wrap_iterator<basic_string, charT*> iterator;
    typedef __wrap_iterator<basic_string, const charT*> const_iterator;

    static const size_type npos = (size_type)-1;

    basic_string() { clear_rep(); }
    basic_string(const basic_string& other);  // 0x800E19AC, weak
    basic_string(const basic_string& other, size_type pos, size_type n);
    basic_string(const charT* s);  // 0x803E6CBC, weak: at the end of its file
    // Inlined in 0x8007C46C.
    basic_string(const charT* s, size_type n) {
        clear_rep();
        init(s, n);
    }
    template <class InputIterator>
    basic_string(InputIterator first, InputIterator last) {
        clear_rep();
        init(first, last);
    }
    // For the constructor from a range (0x803AD668), descriptive name.
    template <class InputIterator>
    void init(InputIterator first, InputIterator last) {
        reserve(last - first);
        do_replace(0, 0, first, last, random_access_iterator_tag());
    }
    ~basic_string();

#ifndef _MSL_NO_EXCEPTIONS
    // Members, as in the vector: the destructor of length_error (0x8069519C) stands behind the template functions, so no
    // ordinary function of the headers throws one.
    static void __string_reserve_error();
    static void __string_range_error();
    static void __string_length_error();
#endif

    basic_string& operator=(const basic_string& other);
    basic_string& operator=(const charT* s) { return assign(s); }
    basic_string& operator=(charT c) {  // inlined in 0x80241CB8
        charT* p;
        if (is_long()) {
            rep().l.size = 1;
            p = rep().l.data;
        } else {
            rep().s.size = 1;
            p = rep().s.data;
        }
        traits::assign(p[0], c);
        p[1] = charT();
        return *this;
    }
    basic_string& operator+=(const basic_string& other) { return append(other); }
    basic_string& operator+=(const charT* s) { return append(s); }
    basic_string& operator+=(charT c) {  // inlined in 0x800E1E64
        return replace(size(), 0, &c, &c + 1);
    }

    basic_string& assign(const basic_string& other) { return *this = other; }
    basic_string& assign(const charT* s) { return replace(0, size(), s); }
    basic_string& assign(const charT* first, const charT* last) { return replace(0, size(), first, last); }
    // From the address of the first one, as in the token functions of boost (0x80205BE8).
    basic_string& assign(const_iterator first, const_iterator last) {
        return assign(&*first, &*first + (last - first));
    }
    basic_string& append(const basic_string& other) {
        return replace(size(), 0, other);
    }
    basic_string& append(const charT* s, size_type n) {
        return replace(size(), 0, s, s + n);
    }
    basic_string& append(const charT* s) { return replace(size(), 0, s); }
    basic_string& append(size_type n, charT c) { return replace(size(), 0, n, c); }
    basic_string& replace(size_type pos, size_type n, const basic_string& other) {
        const charT* p;
        size_type length;
        other.get(p, length);
        return do_replace(pos, n, p, p + length, random_access_iterator_tag());
    }
    basic_string& replace(size_type pos, size_type n, const charT* first, const charT* last) {
        return do_replace(pos, n, first, last, random_access_iterator_tag());
    }
    basic_string& replace(size_type pos, size_type n, const charT* s) {
        return do_replace(pos, n, s, s + traits::length(s), random_access_iterator_tag());
    }

    // Inlined in 0x80476220.
    basic_string& replace(size_type pos, size_type n1, size_type n2, charT c);  // 0x800E2778
    void push_back(charT c) { *this += c; }  // inlined in the constructor of decimal_digits
    void resize(size_type n, charT c = charT()) {                // inlined in 0x800E1E64
        size_type sz = size();
        if (n > sz) {
            replace(sz, 0, n - sz, c);
        } else {
            replace(n, sz - n, 0, c);
        }
    }
    basic_string& erase(size_type pos = 0, size_type n = npos) {
        return replace(pos, n, (const charT*)0, (const charT*)0);
    }

    // Inlined in 0x802407CC.
    iterator erase(iterator position) {
        size_type pos = position - begin();
        replace(pos, 1, (const charT*)0, (const charT*)0);
        return begin() + pos;
    }
    // Without a new buffer, so first stays valid.
    iterator erase(iterator first, iterator last) {
        if (first != last) {
            size_type n = last - first;
            size_type pos = first - begin();
            replace(pos, n, (const charT*)0, (const charT*)0);
        }
        return first;
    }
    // Inlined in 0x802407CC. The memory stays.
    void pop_back() {
        if (!is_long()) {
            size_type n = rep().s.size;
            rep().s.data[--n] = charT();
            rep().s.size = n;
        } else {
            size_type n = rep().l.size;
            rep().l.data[--n] = charT();
            rep().l.size = n;
        }
    }

    basic_string& insert(size_type pos, const charT* s, size_type n) { return replace(pos, 0, s, s + n); }
    basic_string& insert(size_type pos, size_type n, charT c) { return replace(pos, 0, n, c); }
    // Inlined in 0x80693AB8.
    iterator insert(iterator position, charT c) {
        size_type pos = position - begin();
        insert(pos, &c, 1);
        return begin() + pos;
    }

    iterator begin() { return iterator(data()); }
    iterator end() {
        charT* p;
        size_type n;
        get(p, n);
        return iterator(p + n);
    }
    const_iterator begin() const { return const_iterator(data()); }
    const_iterator end() const {
        const charT* p;
        size_type n;
        get(p, n);
        return const_iterator(p + n);
    }

    size_type size() const { return !is_long() ? rep().s.size : rep().l.size; }
    size_type length() const { return size(); }
    size_type max_size() const { return ((size_type)-1 >> 1) - 1; }
    size_type capacity() const { return (!is_long() ? (size_type)short_capacity : rep().l.capacity) - 1; }
    bool empty() const { return size() == 0; }
    void reserve(size_type n);
    // Inlined at 0x80520874. The memory stays.
    void clear() {
        if (!is_long()) {
            rep().s.data[0] = 0;
            rep().s.size = 0;
        } else {
            rep().l.data[0] = 0;
            rep().l.size = 0;
        }
    }

    const charT& operator[](size_type pos) const { return data()[pos]; }
    charT& operator[](size_type pos) { return data()[pos]; }

    const charT* c_str() const { return data(); }
    const charT* data() const { return !is_long() ? rep().s.data : rep().l.data; }

    size_type find(const basic_string& s, size_type pos = 0) const {
        const charT* p;
        size_type n;
        s.get(p, n);
        return find(p, pos, n);
    }
    size_type find(const charT* s, size_type pos = 0) const { return find(s, pos, traits::length(s)); }
    size_type find(const charT* s, size_type pos, size_type n) const;
    // Inlined in boost::char_separator (0x800ED4E0).
    size_type find(charT c, size_type pos = 0) const {
        const charT* p;
        size_type n;
        get(p, n);
        if (pos < n) {
            const charT* last = p + n;
            for (const charT* s = p + pos; s < last; ++s) {
                if (traits::eq(c, *s)) {
                    return s - p;
                }
            }
        }
        return npos;
    }
    // Inlined in 0x80093158.
    size_type find_first_of(charT c, size_type pos = 0) const { return find(c, pos); }
    // Inlined in 0x8006AC08, 0x8006AD24 and 0x8006B2D8.
    size_type find_last_of(charT c, size_type pos = npos) const { return rfind(c, pos); }
    // Inlined in 0x806939C8.
    size_type find_first_not_of(charT c, size_type pos = 0) const {
        const charT* p;
        size_type n;
        get(p, n);
        if (pos < n) {
            const charT* last = p + n;
            for (const charT* s = p + pos; s < last; ++s) {
                if (!traits::eq(*s, c)) {
                    return s - p;
                }
            }
        }
        return npos;
    }
    size_type rfind(charT c, size_type pos = npos) const;
    basic_string substr(size_type pos = 0, size_type n = npos) const;
    int compare(const basic_string& other) const {
        const charT* p;
        size_type n;
        other.get(p, n);
        return compare(0, size(), p, n);
    }
    int compare(const charT* s) const { return compare(0, size(), s, traits::length(s)); }
    int compare(size_type pos, size_type n1, const charT* s, size_type n2) const;

    // These two join strings, for operator+.
    basic_string(const basic_string& a, const basic_string& b) {
        clear_rep();
        const charT* p2;
        const charT* p1;
        size_type n2;
        size_type n1;
        a.get(p1, n1);
        b.get(p2, n2);
        join(p1, n1, p2, n2);
    }
    basic_string(const basic_string& a, const charT* b) {
        clear_rep();
        size_type n2 = traits::length(b);
        const charT* p1;
        size_type n1;
        a.get(p1, n1);
        join(p1, n1, b, n2);
    }

private:
    template <typename C, typename T, typename A>
    friend basic_string<C, T, A> operator+(const C* a, const basic_string<C, T, A>& b);

    enum { short_capacity = (3 * sizeof(unsigned long) - sizeof(charT)) / sizeof(charT) };

    // The names of these five types are in LastWorld_tools.rso, those of their members are descriptive.
    struct long_t {
        unsigned long is_long : 1;
        unsigned long capacity : 31;
        unsigned long size;
        charT* data;
    };
    struct short_t {
        unsigned char is_long : 1;
        unsigned char size : 7;
        charT data[short_capacity];
    };
    struct raw_t {
        unsigned long words[3];
    };
    union rep_u {
        long_t l;
        short_t s;
        raw_t r;
    };
    struct rep_s {
        rep_u rep;
    };

    rep_u& rep() { return data_.first().rep; }
    const rep_u& rep() const { return data_.first().rep; }
    Allocator& alloc() { return data_.second(); }
    bool is_long() const { return rep().l.is_long; }
    charT* data() { return !is_long() ? rep().s.data : rep().l.data; }
    static size_type round_up(size_type n) {
        return (n + 16 / sizeof(charT) - 1) & ~(size_type)(16 / sizeof(charT) - 1);
    }
    void clear_rep() {
        rep_u& u = rep();
        for (int i = 0; i < 3; ++i) {
            u.r.words[i] = 0;
        }
    }
    // Both parts of the string with one test.
    void get(const charT*& p, size_type& sz) const {
        if (!is_long()) {
            p = rep().s.data;
            sz = rep().s.size;
        } else {
            p = rep().l.data;
            sz = rep().l.size;
        }
    }
    void get(charT*& p, size_type& sz) {
        if (!is_long()) {
            p = rep().s.data;
            sz = rep().s.size;
        } else {
            p = rep().l.data;
            sz = rep().l.size;
        }
    }
    void assign_part(const basic_string& other, size_type pos, size_type n) {
        const charT* p;
        size_type sz;
        other.get(p, sz);
        if (pos > sz) {
            __string_range_error();
        }
        p += pos;
        n = min(n, sz - pos);
        do_replace(0, 0, p, p + n, random_access_iterator_tag());
    }
    void join(const charT* s1, size_type n1, const charT* s2, size_type n2) {
        reserve(n1 + n2);
        replace(0, 0, s1, s1 + n1).replace(n1, 0, s2, s2 + n2);
    }
    void init(const charT* s, size_type n) {
        reserve(n);
        replace(0, 0, s, s + n);
    }
    basic_string& do_replace(size_type pos, size_type n, const charT* first, const charT* last,
                             random_access_iterator_tag);

    Metrowerks::compressed_pair<rep_s, Allocator> data_;  // from the type names in LastWorld_tools.rso
};

#ifndef _MSL_NO_EXCEPTIONS
template <typename charT, typename traits, typename Allocator>
void basic_string<charT, traits, Allocator>::__string_reserve_error() {
    throw length_error("basic_string::reserve length_error");
}

template <typename charT, typename traits, typename Allocator>
void basic_string<charT, traits, Allocator>::__string_range_error() {
    throw out_of_range("basic_string: out_of_range");
}

template <typename charT, typename traits, typename Allocator>
void basic_string<charT, traits, Allocator>::__string_length_error() {
    throw length_error("basic_string: length_error");
}
#endif

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator>::basic_string(const charT* s) {
    clear_rep();
    init(s, traits::length(s));
}

template <typename charT, typename traits, typename Allocator>
inline basic_string<charT, traits, Allocator>& basic_string<charT, traits, Allocator>::operator=(const basic_string& other) {
    bool was_long = is_long();
    if (!was_long && !other.is_long()) {
        rep() = other.rep();
        return *this;
    }
    size_type old_size = was_long ? rep().l.size : rep().s.size;
    const charT* p;
    size_type n;
    other.get(p, n);
    return do_replace(0, old_size, p, p + n, random_access_iterator_tag());
}

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator>::basic_string(const basic_string& other) {
    if (!other.is_long()) {
        rep() = other.rep();
    } else {
        clear_rep();
        reserve(other.rep().l.size);
        do_replace(0, 0, other.rep().l.data, other.rep().l.data + other.rep().l.size, random_access_iterator_tag());
    }
}

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator>::~basic_string() {
    if (is_long()) {
        size_type cap = rep().l.capacity;
        alloc().deallocate(rep().l.data, cap);
    }
}

template <typename charT, typename traits, typename Allocator>
void basic_string<charT, traits, Allocator>::reserve(size_type n) {
    if (n > max_size()) {
        __string_reserve_error();
    }
    rep_u& r = rep();
    bool was_long = r.l.is_long;
    size_type sz;
    size_type cap;
    if (!was_long) {
        sz = r.s.size;
        cap = short_capacity;
    } else {
        sz = r.l.size;
        cap = r.l.capacity;
    }
    if (n < sz) {
        n = sz;
    }
    size_type new_cap = n + 1 > short_capacity ? round_up(n + 1) : (size_type)short_capacity;
    if (new_cap != cap) {
        charT* new_data;
        charT* old_data;
        bool now_long;
        if (new_cap == short_capacity) {
            now_long = false;
            old_data = r.l.data;
            new_data = r.s.data;
        } else {
            if (new_cap > cap) {
                new_data = alloc().allocate(new_cap);
            } else {
                new_data = alloc().allocate(new_cap);
                if (new_data == 0) {
                    return;
                }
            }
            now_long = true;
            old_data = was_long ? r.l.data : r.s.data;
        }
        *copy(old_data, old_data + sz, new_data) = charT();
        if (was_long) {
            alloc().deallocate(old_data, cap);
        }
        r.l.is_long = now_long;
        if (!now_long) {
            r.s.size = sz;
        } else {
            r.l.data = new_data;
            r.l.size = sz;
            r.l.capacity = new_cap;
        }
    }
}

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator>& basic_string<charT, traits, Allocator>::do_replace(
    size_type pos, size_type n, const charT* first, const charT* last, random_access_iterator_tag) {
    rep_u& r = rep();
    bool was_long = r.l.is_long;
    charT* p;
    size_type sz;
    size_type cap;
    if (!was_long) {
        p = r.s.data;
        sz = r.s.size;
        cap = short_capacity;
    } else {
        p = r.l.data;
        sz = r.l.size;
        cap = r.l.capacity;
    }
    if (pos > sz) {
        __string_range_error();
    }
    size_type removed = min(n, sz - pos);
    size_type added = distance(first, last);
    if (added > max_size() || sz - removed > max_size() - added) {
        __string_length_error();
    }
    size_type new_size = sz - removed + added;
    size_type tail = sz - (pos + removed);
    if (new_size >= cap) {
        size_type new_cap = round_up(cap);
        while (new_cap < new_size + 1) {
            new_cap = round_up(new_cap * 2);
        }
        charT* new_data = alloc().allocate(new_cap);
        if (pos != 0) {
            traits::copy(new_data, p, pos);
        }
        copy(first, last, new_data + pos);
        if (tail != 0) {
            traits::copy(new_data + pos + added, p + pos + removed, tail);
        }
        traits::assign(new_data[new_size], charT());
        if (was_long) {
            alloc().deallocate(p, cap);
        } else {
            r.l.is_long = true;
        }
        r.l.data = new_data;
        r.l.size = new_size;
        r.l.capacity = new_cap;
    } else {
        basic_string temp;
        if (tail != 0 && p + pos + added < last && last <= p + sz) {
            temp.assign(first, last);
            first = temp.is_long() ? temp.rep().l.data : temp.rep().s.data;
        }
        if (tail != 0) {
            traits::move(p + pos + added, p + pos + removed, tail);
        }
        traits::move(p + pos, first, added);
        traits::assign(p[new_size], charT());
        if (!was_long) {
            r.s.size = new_size;
        } else {
            r.l.size = new_size;
        }
    }
    return *this;
}

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator>& basic_string<charT, traits, Allocator>::replace(size_type pos, size_type n1,
                                                                                       size_type n2, charT c) {
    rep_u& r = rep();
    bool was_long = r.l.is_long;
    charT* p;
    size_type sz;
    size_type cap;
    if (!was_long) {
        p = r.s.data;
        sz = r.s.size;
        cap = short_capacity;
    } else {
        p = r.l.data;
        sz = r.l.size;
        cap = r.l.capacity;
    }
    if (pos > sz) {
        __string_range_error();
    }
    size_type removed = min(n1, sz - pos);
    if (n2 > max_size() || sz - removed > max_size() - n2) {
        __string_length_error();
    }
    size_type new_size = sz - removed + n2;
    size_type tail = sz - (pos + removed);
    if (new_size >= cap) {
        size_type new_cap = round_up(cap);
        while (new_cap < new_size + 1) {
            new_cap = round_up(new_cap * 2);
        }
        charT* new_data = alloc().allocate(new_cap);
        if (pos != 0) {
            traits::copy(new_data, p, pos);
        }
        traits::assign(new_data + pos, n2, c);
        if (tail != 0) {
            traits::copy(new_data + pos + n2, p + pos + removed, tail);
        }
        traits::assign(new_data[new_size], charT());
        if (was_long) {
            alloc().deallocate(p, cap);
        } else {
            r.l.is_long = true;
        }
        r.l.data = new_data;
        r.l.size = new_size;
        r.l.capacity = new_cap;
    } else {
        if (tail != 0) {
            traits::move(p + pos + n2, p + pos + removed, tail);
        }
        traits::assign(p + pos, n2, c);
        traits::assign(p[new_size], charT());
        if (!was_long) {
            r.s.size = new_size;
        } else {
            r.l.size = new_size;
        }
    }
    return *this;
}

template <typename charT, typename traits, typename Allocator>
typename basic_string<charT, traits, Allocator>::size_type basic_string<charT, traits, Allocator>::find(
    const charT* s, size_type pos, size_type n) const {
    size_type sz;
    const charT* p;
    get(p, sz);
    if (pos <= sz) {
        size_type left = sz - pos;
        const charT* end = s + n;
        for (const charT* from = p + pos; left >= n; ++from, --left) {
            const charT* a = from;
            for (const charT* b = s; b < end; ++b, ++a) {
                if (!traits::eq(*b, *a)) {
                    goto next;
                }
            }
            return from - p;
        next:;
        }
    }
    return npos;
}

template <typename charT, typename traits, typename Allocator>
inline typename basic_string<charT, traits, Allocator>::size_type basic_string<charT, traits, Allocator>::rfind(
    charT c, size_type pos) const {
    const charT* p;
    size_type sz;
    get(p, sz);
    if (sz != 0) {
        if (sz - 1 < pos) {
            pos = sz - 1;
        }
        for (const charT* from = p + pos;; --from) {
            if (*from == c) {
                return from - p;
            }
            if (from <= p) {
                break;
            }
        }
    }
    return npos;
}

template <typename charT, typename traits, typename Allocator>
inline basic_string<charT, traits, Allocator> basic_string<charT, traits, Allocator>::substr(size_type pos, size_type n) const {
    return basic_string(*this, pos, n);
}

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator>::basic_string(const basic_string& other, size_type pos, size_type n) {
    clear_rep();
    size_type sz = other.size();
    reserve(pos <= sz ? min(n, sz - pos) : 0);
    assign_part(other, pos, n);
}

template <typename charT, typename traits, typename Allocator>
int basic_string<charT, traits, Allocator>::compare(size_type pos, size_type n1, const charT* s,
                                                    size_type n2) const {
    const charT* p;
    size_type sz;
    get(p, sz);
    // Never in the game, which only compares from the start, but the inliner counts it (0x803EEEDC).
    if (pos > sz) {
        __string_range_error();
    }
    size_type len = min(sz - pos, n1);
    int result = traits::compare(p + pos, s, min(len, n2));
    if (result == 0) {
        if (len < n2) {
            return -1;
        }
        if (len == n2) {
            return 0;
        }
        return 1;
    }
    return result;
}

template <typename charT, typename traits, typename Allocator>
inline bool operator==(const basic_string<charT, traits, Allocator>& a,
                       const basic_string<charT, traits, Allocator>& b) {
    return a.size() == b.size() && a.compare(b) == 0;
}

template <typename charT, typename traits, typename Allocator>
inline bool operator==(const basic_string<charT, traits, Allocator>& a, const charT* b) {
    return a.compare(b) == 0;
}

template <typename charT, typename traits, typename Allocator>
inline bool operator!=(const basic_string<charT, traits, Allocator>& a, const charT* b) {
    return a.compare(b) != 0;
}

template <typename charT, typename traits, typename Allocator>
inline bool operator<(const basic_string<charT, traits, Allocator>& a,
                      const basic_string<charT, traits, Allocator>& b) {
    return a.compare(b) < 0;
}

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator> operator+(const basic_string<charT, traits, Allocator>& a,
                                                 const basic_string<charT, traits, Allocator>& b) {
    return basic_string<charT, traits, Allocator>(a, b);
}

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator> operator+(const charT* a, const basic_string<charT, traits, Allocator>& b) {
    typedef typename basic_string<charT, traits, Allocator>::size_type size_type;
    basic_string<charT, traits, Allocator> result;
    size_type n1 = traits::length(a);
    size_type n2;
    const charT* p2;
    b.get(p2, n2);
    result.reserve(n1 + n2);
    result.replace(0, 0, a, a + n1).replace(n1, 0, p2, p2 + n2);
    return result;
}

template <typename charT, typename traits, typename Allocator>
basic_string<charT, traits, Allocator> operator+(const basic_string<charT, traits, Allocator>& a, const charT* b) {
    return basic_string<charT, traits, Allocator>(a, b);
}

typedef basic_string<char> string;
typedef basic_string<wchar_t> wstring;

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_BASIC_STRING_H
