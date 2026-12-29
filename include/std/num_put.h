#pragma once
#ifndef STD_NUM_PUT_H
#define STD_NUM_PUT_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <locale>
#else

#include <algorithm>
#include <math.h>

#include "std/basic_string.h"
#include "std/ios.h"
#include "std/locale_facets.h"
#include "std/streambuf.h"

// The part of <locale> that writes numbers: numpunct and num_put. The mangled names, RTTI and vtables prove the two
// facets and their virtual functions. The names in detail and of the private members are descriptive.
namespace std {

template <class charT>
class numpunct;
template <class charT, class OutputIterator = ostreambuf_iterator<charT> >
class num_put;

namespace detail {

// 0x80243514, name descriptive: text of the library in the character type of the caller; the second argument only
// selects the type.
template <class charT>
basic_string<charT> make_literal(const char* s, charT*) {
    return s;
}

// Keeps the format of a stream and sets it again at the end.
class ios_base_saver {
public:
    explicit ios_base_saver(ios_base& str)
        : mStr(str), mWidth(str.width()), mPrecision(str.precision()), mFlags(str.flags()),
          mExceptions(str.exceptions()) {}
    ~ios_base_saver() {
        mStr.flags(mFlags);
        mStr.width(mWidth);
        mStr.precision(mPrecision);
        mStr.exceptions(mExceptions);
    }

private:
    ios_base& mStr;                 // +0x0
    streamsize mWidth;              // +0x4
    streamsize mPrecision;          // +0x8
    ios_base::fmtflags mFlags;     // +0xC
    ios_base::iostate mExceptions;  // +0xE
};

}  // namespace detail

// sizeof 0x30
template <class charT>
class numpunct : public locale::facet {
public:
    typedef charT char_type;
    typedef basic_string<charT> string_type;

    static locale::id id;  // 0x8087F3C8 for char

    explicit numpunct(size_t refs = 0) : locale::facet(refs), mDecimalPoint('.'), mThousandsSep(',') {
        mTrueName.assign(detail::make_literal("true", (charT*)0));
        mFalseName.assign(detail::make_literal("false", (charT*)0));
    }

    char_type decimal_point() const { return do_decimal_point(); }
    char_type thousands_sep() const { return do_thousands_sep(); }
    string grouping() const { return do_grouping(); }          // 0x802435A8
    string_type truename() const { return do_truename(); }    // 0x8024067C
    string_type falsename() const { return do_falsename(); }  // 0x8024068C

protected:
    virtual ~numpunct() {}                                          // 0x8024365C
    virtual char_type do_decimal_point() const { return mDecimalPoint; }  // 0x8024359C
    virtual char_type do_thousands_sep() const { return mThousandsSep; }  // 0x80243650
    virtual string do_grouping() const { return mGrouping; }        // 0x802435B8
    virtual string_type do_truename() const { return mTrueName; }   // 0x8024069C
    virtual string_type do_falsename() const { return mFalseName; }  // 0x80240734

private:
    charT mDecimalPoint;     // +0x08
    charT mThousandsSep;     // +0x09
    string mGrouping;        // +0x0C
    string_type mTrueName;   // +0x18
    string_type mFalseName;  // +0x24
};

namespace detail {

// Writes the digits of value to first and returns their number. 0x80242FF4 for unsigned long, 0x80242A8C for
// unsigned long long.
template <class charT, class Integer>
int put_digits(ios_base& str, Integer value, charT* first, const ctype<charT>& ct, bool no_grouping = false) {
    locale loc = str.getloc();
    if (value == 0) {
        *first = ct.widen('0');
        return 1;
    }
    const numpunct<charT>& punct = use_facet<numpunct<charT> >(loc);
    unsigned long base = 10;
    switch (str.flags() & ios_base::basefield) {
        case ios_base::oct:
            base = 8;
            break;
        case ios_base::hex:
            base = 16;
            break;
    }
    charT* last = first;
    string grouping = punct.grouping();
    bool grouped = grouping.size() != 0;
    size_t group = 0;
    unsigned char count = 0;
    unsigned char group_size = 0;
    if (grouped) {
        group_size = grouping[0];
        if (group_size == 0) {
            grouped = false;
        }
    }
    if (no_grouping) {
        grouped = false;
    }
    charT separator = grouped ? punct.thousands_sep() : charT();
    bool upper = str.flags() & ios_base::uppercase;
    while (value != 0) {
        Integer digit = value % base;
        charT c;
        if (digit < 10) {
            c = ct.widen(digit + '0');
        } else if (upper) {
            c = ct.widen(digit - 10 + 'A');
        } else {
            c = ct.widen(digit - 10 + 'a');
        }
        *last++ = c;
        value /= base;
        if (value != 0 && grouped) {
            if (++count == group_size) {
                *last++ = separator;
                if (++group < grouping.size()) {
                    group_size = grouping[group];
                    if (group_size == 0) {
                        grouped = false;
                    }
                }
                count = 0;
            }
        }
    }
    reverse(first, last);
    return last - first;
}

// Writes the separators of the thousands into the text of a number. 0x802428D8
template <class charT>
void insert_separators(charT point, charT separator, const string& grouping, basic_string<charT>& s) {
    if (grouping.size() != 0 && s.size() > 1) {
        size_t pos = s.find(point);
        if (pos == basic_string<charT>::npos) {
            pos = s.size();
        }
        size_t group = 0;
        unsigned char group_size = grouping[0];
        size_t count = 0;
        while (--pos != 0) {
            if (++count == group_size) {
                s.insert(pos, 1, separator);
                if (++group < grouping.size()) {
                    group_size = grouping[group];
                }
                count = 0;
            }
        }
    }
}

template <class charT>
inline void fixed_zero(ios_base& str, basic_string<charT>& s, charT zero, charT point) {
    int precision = str.precision();
    s = zero;
    if ((str.flags() & ios_base::showpoint) || precision > 0) {
        s += point;
    }
    s.append(precision, zero);
}

// Text of a number with a fixed count of decimals, as %f. 0x80241CB8
template <class charT>
void put_fixed(ios_base& str, basic_string<charT>& s, double value) {
    locale loc = str.getloc();
    const ctype<charT>& ct = use_facet<ctype<charT> >(loc);
    const numpunct<charT>& punct = use_facet<numpunct<charT> >(loc);
    charT zero = ct.widen('0');
    charT one = ct.widen('1');
    charT point = punct.decimal_point();
    int precision = str.precision();
    if (value == 0.0) {
        fixed_zero(str, s, zero, point);
        return;
    }
    decimal_digits digits(value);
    int exponent = digits.exponent();
    int n = precision + exponent + 1;
    if (n < 0) {
        fixed_zero(str, s, zero, point);
        return;
    }
    if (n == 0) {
        if (exponent == -1) {
            if (digits.compare_half(0) == 1) {
                s = one;
            } else {
                s = zero;
            }
            if (str.flags() & ios_base::showpoint) {
                s += point;
            }
        } else {
            s = zero;
            s += point;
            if (exponent < -2) {
                s.append(-2 - exponent, zero);
            }
            if (digits.compare_half(0) == 1) {
                s += one;
            } else {
                s += zero;
            }
        }
        return;
    }
    s = ct.widen(digits.round(n, exponent));
    n = precision + exponent + 1;
    if (exponent < 0) {
        basic_string<charT> text;
        text = zero;
        text += point;
        if (exponent < -1) {
            text.append(-1 - exponent, zero);
        }
        text += s;
        s = text;
        if (precision + 2 - text.size() == 1) {
            s += zero;
        }
        return;
    }
    s.append(n - s.size(), zero);
    if ((str.flags() & ios_base::showpoint) || precision > 0) {
        s.insert(exponent + 1, 1, point);
    }
    insert_separators(point, punct.thousands_sep(), punct.grouping(), s);
}

// Text of a number with an exponent, as %e; returns the exponent. 0x802411B8
template <class charT>
int put_scientific(ios_base& str, basic_string<charT>& s, double value) {
    locale loc = str.getloc();
    const ctype<charT>& ct = use_facet<ctype<charT> >(loc);
    const numpunct<charT>& punct = use_facet<numpunct<charT> >(loc);
    charT zero = ct.widen('0');
    charT point = punct.decimal_point();
    charT e = (str.flags() & ios_base::uppercase) ? ct.widen('E') : ct.widen('e');
    int precision = str.precision();
    if (value == 0.0) {
        s = zero;
        if ((str.flags() & ios_base::showpoint) || precision > 0) {
            s += point;
        }
        if (precision > 0) {
            s.append(precision, zero);
        }
        s += e;
        s += ct.widen('+');
        s.append(2, zero);
        return 0;
    }
    decimal_digits digits(value);
    int exponent;
    s = ct.widen(digits.round(precision + 1, exponent));
    int result = exponent;
    int point_size = 0;
    if ((str.flags() & ios_base::showpoint) || precision > 0) {
        s.insert(s.begin() + 1, point);
        point_size = 1;
    }
    if (precision + point_size + 1 > (int)s.size()) {
        s.append(precision + point_size + 1 - s.size(), zero);
    }
    s += e;
    if (exponent < 0) {
        s += ct.widen('-');
        exponent = -exponent;
    } else {
        s += ct.widen('+');
    }
    if (exponent < 10) {
        s += ct.widen('0');
        s += ct.widen(exponent + '0');
    } else {
        int first = s.size();
        while (exponent > 0) {
            s += ct.widen(exponent % 10 + '0');
            exponent /= 10;
        }
        reverse(s.begin() + first, s.end());
    }
    return result;
}

// Text of a number in the shorter of the two forms, as %g. 0x802407CC
template <class charT>
void put_general(ios_base& str, basic_string<charT>& s, double value) {
    ios_base_saver saver(str);
    int precision = str.precision();
    if (precision == 0) {
        precision = 1;
    }
    str.precision(precision - 1);
    int exponent = put_scientific(str, s, value);
    locale loc = str.getloc();
    const ctype<charT>& ct = use_facet<ctype<charT> >(loc);
    const numpunct<charT>& punct = use_facet<numpunct<charT> >(loc);
    charT zero = ct.widen('0');
    charT point = punct.decimal_point();
    if (exponent >= -4 && exponent < precision) {
        if (point == s[1]) {
            s.erase(precision + 1);
        } else {
            s.erase(1);
        }
        if (exponent < 0) {
            if (point == s[1]) {
                s.erase(s.begin() + 1);
            }
            s.insert(0, -exponent, zero);
            s.insert(1, 1, point);
        } else if (exponent > 0) {
            s.erase(s.begin() + 1);
            if (exponent < precision - 1 || (str.flags() & ios_base::showpoint)) {
                s.insert(exponent + 1, 1, point);
            }
        }
        if (!(str.flags() & ios_base::showpoint) && s.find(point) != basic_string<charT>::npos) {
            typename basic_string<charT>::iterator last = s.end();
            typename basic_string<charT>::iterator first = last - 1;
            while (zero == *first) {
                --first;
            }
            ++first;
            s.erase(first, last);
            if (point == s[s.size() - 1]) {
                s.pop_back();
            }
        }
        insert_separators(point, punct.thousands_sep(), punct.grouping(), s);
        return;
    }
    if (!(str.flags() & ios_base::showpoint) && point == s[1]) {
        charT e = (str.flags() & ios_base::uppercase) ? ct.widen('E') : ct.widen('e');
        typename basic_string<charT>::iterator last = s.begin() + s.find(e);
        typename basic_string<charT>::iterator first = last - 1;
        while (zero == *first) {
            --first;
        }
        ++first;
        s.erase(first, last);
        if (e == s[2]) {
            s.erase(1, 1);
        }
    }
}

// Text of infinity or of a value that is not a number. Inlined in 0x8023F5E0.
template <class charT>
inline void put_nonfinite(ios_base& str, basic_string<charT>& s, double value) {
    if (isnan(value)) {
        s.assign(make_literal("nan", (charT*)0));
    } else {
        s.assign(make_literal("inf", (charT*)0));
    }
    if (str.flags() & ios_base::uppercase) {
        const ctype<charT>& ct = use_facet<ctype<charT> >(str.getloc());
        ct.toupper(&s[0], &s[0] + s.size());
    }
}

template <class charT, class OutputIterator>
inline OutputIterator put_fill(OutputIterator out, int n, charT c) {
    for (int i = 0; i < n; ++i) {
        *out++ = c;
    }
    return out;
}

template <class charT, class OutputIterator>
inline OutputIterator put_chars(OutputIterator out, const charT* s, int n) {
    for (int i = 0; i < n; ++i) {
        *out++ = *s++;
    }
    return out;
}

// Writes a text of n characters and fills it up to the width of the stream.
template <class charT, class OutputIterator>
inline OutputIterator put_padded(OutputIterator out, ios_base& str, charT fill, const charT* s, int n) {
    int pad = 0;
    if (str.width() > n) {
        pad = str.width() - n;
    }
    ios_base::fmtflags adjust = str.flags() & ios_base::adjustfield;
    if (adjust != ios_base::left && adjust != ios_base::internal) {
        out = put_fill(out, pad, fill);
    }
    if (adjust == ios_base::internal) {
        out = put_fill(out, pad, fill);
    }
    out = put_chars(out, s, n);
    if (adjust == ios_base::left) {
        out = put_fill(out, pad, fill);
    }
    str.width(0);
    return out;
}

// The same with a sign or the prefix of the base before the text.
template <class charT, class OutputIterator>
inline OutputIterator put_padded(OutputIterator out, ios_base& str, charT fill, const charT* prefix, int prefix_size,
                                 const charT* s, int n) {
    int pad = 0;
    if (str.width() > prefix_size + n) {
        pad = str.width() - (prefix_size + n);
    }
    ios_base::fmtflags adjust = str.flags() & ios_base::adjustfield;
    if (adjust != ios_base::left && adjust != ios_base::internal) {
        out = put_fill(out, pad, fill);
    }
    out = put_chars(out, prefix, prefix_size);
    if (adjust == ios_base::internal) {
        out = put_fill(out, pad, fill);
    }
    out = put_chars(out, s, n);
    if (adjust == ios_base::left) {
        out = put_fill(out, pad, fill);
    }
    str.width(0);
    return out;
}

// The buffers have room for 64 bits and a separator between all digits: 0x8023FD90 has 31 bytes for the hexadecimal one.
// Decimal, octal, hexadecimal: the last of them decides that put_digits<c, Ux> stands before put_digits<c, Ul>.
template <class charT, class OutputIterator, class Integer>
inline OutputIterator put_unsigned(OutputIterator out, ios_base& str, charT fill, Integer value) {
    const ctype<charT>& ct = use_facet<ctype<charT> >(str.getloc());
    charT buffer[2 * 20 - 1];
    int n = put_digits(str, value, buffer, ct);
    return put_padded(out, str, fill, buffer, n);
}

template <class charT, class Unsigned, class OutputIterator, class Integer>
inline OutputIterator put_signed(OutputIterator out, ios_base& str, charT fill, Integer value) {
    const ctype<charT>& ct = use_facet<ctype<charT> >(str.getloc());
    charT sign[1];
    int sign_size = 0;
    if (value >= 0 && (str.flags() & ios_base::showpos)) {
        sign[0] = ct.widen('+');
        sign_size = 1;
    } else if (value < 0) {
        sign_size = 1;
        sign[0] = ct.widen('-');
        value = -value;
    }
    charT buffer[2 * 20 - 1];
    int n = put_digits(str, (Unsigned)value, buffer, ct);
    return put_padded(out, str, fill, sign, sign_size, buffer, n);
}

template <class charT, class OutputIterator, class Integer>
inline OutputIterator put_oct(OutputIterator out, ios_base& str, charT fill, Integer value) {
    const ctype<charT>& ct = use_facet<ctype<charT> >(str.getloc());
    charT buffer[2 * 22 - 1];
    charT* p = buffer;
    int n = 0;
    if (value == 0 || (str.flags() & ios_base::showbase)) {
        *p++ = ct.widen('0');
        n = 1;
    }
    if (value != 0) {
        n += put_digits(str, value, p, ct);
    }
    return put_padded(out, str, fill, buffer, n);
}

template <class charT, class OutputIterator, class Integer>
inline OutputIterator put_hex(OutputIterator out, ios_base& str, charT fill, Integer value) {
    int prefix_size = 0;
    const ctype<charT>& ct = use_facet<ctype<charT> >(str.getloc());
    charT prefix[3];  // the third element is not used, the size shows in the order of the stores
    if (str.flags() & ios_base::showbase) {
        prefix[0] = ct.widen('0');
        if (str.flags() & ios_base::uppercase) {
            prefix[1] = ct.widen('X');
        } else {
            prefix[1] = ct.widen('x');
        }
        prefix_size = 2;
    }
    charT buffer[2 * 16 - 1];
    int n = put_digits(str, value, buffer, ct);
    return put_padded(out, str, fill, prefix, prefix_size, buffer, n);
}

}  // namespace detail

// sizeof 0x8
template <class charT, class OutputIterator>
class num_put : public locale::facet {
public:
    typedef charT char_type;
    typedef OutputIterator iter_type;

    static locale::id id;  // 0x8087F3C4 for char

    explicit num_put(size_t refs = 0) : locale::facet(refs) {}

    iter_type put(iter_type out, ios_base& str, char_type fill, long value) const {
        return do_put(out, str, fill, value);
    }
    iter_type put(iter_type out, ios_base& str, char_type fill, unsigned long value) const {
        return do_put(out, str, fill, value);
    }

protected:
    virtual ~num_put() {}                                                                         // 0x8023C080
    virtual iter_type do_put(iter_type out, ios_base& str, char_type fill, bool value) const;     // 0x8023C0C0
    virtual iter_type do_put(iter_type out, ios_base& str, char_type fill, long value) const;     // 0x8023C6F4
    virtual iter_type do_put(iter_type out, ios_base& str, char_type fill, unsigned long value) const;  // 0x8023D308
    virtual iter_type do_put(iter_type out, ios_base& str, char_type fill, long long value) const;  // 0x8023DE24
    virtual iter_type do_put(iter_type out, ios_base& str, char_type fill, unsigned long long value) const;  // 0x8023EA78
    virtual iter_type do_put(iter_type out, ios_base& str, char_type fill, double value) const;   // 0x8023F5A4
    virtual iter_type do_put(iter_type out, ios_base& str, char_type fill, long double value) const;  // 0x8023F5E0
    virtual iter_type do_put(iter_type out, ios_base& str, char_type fill, const void* value) const;  // 0x8023FD90
};

template <class charT, class OutputIterator>
OutputIterator num_put<charT, OutputIterator>::do_put(iter_type out, ios_base& str, char_type fill, bool value) const {
    if (str.flags() & ios_base::boolalpha) {
        const numpunct<charT>& punct = use_facet<numpunct<charT> >(str.getloc());
        basic_string<charT> name = value ? punct.truename() : punct.falsename();
        return detail::put_padded(out, str, fill, name.c_str(), name.size());
    }
    return do_put(out, str, fill, (long)value);
}

template <class charT, class OutputIterator>
OutputIterator num_put<charT, OutputIterator>::do_put(iter_type out, ios_base& str, char_type fill, long value) const {
    switch (str.flags() & ios_base::basefield) {
        case ios_base::oct:
            return detail::put_oct(out, str, fill, (unsigned long)value);
        case ios_base::hex:
            return detail::put_hex(out, str, fill, (unsigned long)value);
    }
    return detail::put_signed<charT, unsigned long>(out, str, fill, value);
}

template <class charT, class OutputIterator>
OutputIterator num_put<charT, OutputIterator>::do_put(iter_type out, ios_base& str, char_type fill,
                                                      unsigned long value) const {
    switch (str.flags() & ios_base::basefield) {
        case ios_base::oct:
            return detail::put_oct(out, str, fill, value);
        case ios_base::hex:
            return detail::put_hex(out, str, fill, value);
    }
    return detail::put_unsigned(out, str, fill, value);
}

template <class charT, class OutputIterator>
OutputIterator num_put<charT, OutputIterator>::do_put(iter_type out, ios_base& str, char_type fill,
                                                      long long value) const {
    switch (str.flags() & ios_base::basefield) {
        case ios_base::oct:
            return detail::put_oct(out, str, fill, (unsigned long long)value);
        case ios_base::hex:
            return detail::put_hex(out, str, fill, (unsigned long long)value);
    }
    return detail::put_signed<charT, unsigned long long>(out, str, fill, value);
}

template <class charT, class OutputIterator>
OutputIterator num_put<charT, OutputIterator>::do_put(iter_type out, ios_base& str, char_type fill,
                                                      unsigned long long value) const {
    switch (str.flags() & ios_base::basefield) {
        case ios_base::oct:
            return detail::put_oct(out, str, fill, value);
        case ios_base::hex:
            return detail::put_hex(out, str, fill, value);
    }
    return detail::put_unsigned(out, str, fill, value);
}

template <class charT, class OutputIterator>
OutputIterator num_put<charT, OutputIterator>::do_put(iter_type out, ios_base& str, char_type fill,
                                                      double value) const {
    return do_put(out, str, fill, (long double)value);
}

template <class charT, class OutputIterator>
OutputIterator num_put<charT, OutputIterator>::do_put(iter_type out, ios_base& str, char_type fill,
                                                      long double value) const {
    const ctype<charT>& ct = use_facet<ctype<charT> >(str.getloc());
    charT sign[1];
    int sign_size = 0;
    bool negative = signbit(value) != 0;
    if (!negative && (str.flags() & ios_base::showpos)) {
        sign_size = 1;
        sign[0] = ct.widen('+');
    } else if (negative) {
        sign_size = 1;
        sign[0] = ct.widen('-');
        value = -value;
    }
    basic_string<charT> s;
    if (isfinite(value)) {
        switch (str.flags() & ios_base::floatfield) {
            case ios_base::fixed:
                detail::put_fixed(str, s, value);
                break;
            case ios_base::scientific:
                detail::put_scientific(str, s, value);
                break;
            default:
                detail::put_general(str, s, value);
                break;
        }
    } else {
        detail::put_nonfinite(str, s, value);
    }
    return detail::put_padded(out, str, fill, sign, sign_size, s.c_str(), s.size());
}

template <class charT, class OutputIterator>
OutputIterator num_put<charT, OutputIterator>::do_put(iter_type out, ios_base& str, char_type fill,
                                                      const void* value) const {
    charT buffer[10];
    {
        detail::ios_base_saver saver(str);
        str.setf(ios_base::hex, ios_base::basefield);
        str.setf(ios_base::showbase);
        str.setf(ios_base::internal, ios_base::adjustfield);
        str.width(10);
        const ctype<charT>& ct = use_facet<ctype<charT> >(str.getloc());
        charT zero = ct.widen('0');
        detail::put_hex(buffer, str, zero, (unsigned long)value);
    }
    return detail::put_padded(out, str, fill, buffer, 10);
}

// The ids of the facets of the narrow and the wide type are in every file that uses them (guards in 0x80243700).
template <class charT, class OutputIterator>
locale::id num_put<charT, OutputIterator>::id;
template <class charT>
locale::id numpunct<charT>::id;

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_NUM_PUT_H
