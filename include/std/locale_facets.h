#pragma once
#ifndef STD_LOCALE_FACETS_H
#define STD_LOCALE_FACETS_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <locale>
#else

#include <algorithm>

#include "std/basic_string.h"
#include "std/locale.h"
#include "std/vector.h"

// The facets of <locale> that the streams use, and the object behind std::locale. The mangled names, RTTI and vtables
// prove the facet classes and the slots of the virtual functions; the names of the private members, of facet_tag and of
// range_map are descriptive. The names of the ids and that they are members of the facets are in LastWorld_tools.rso.
namespace std {

namespace detail {

// Selects the facet that add_facet makes.
template <class Facet>
struct facet_tag {};

// Maps ranges of characters to values, value = slope * c + offset. Used for the classes and the case of wide
// characters.
template <class charT, class T>
class range_map {
public:
    // sizeof 0x8
    struct range {
        charT lo;  // +0x0
        charT hi;  // +0x2
        charT slope;   // +0x4
        charT offset;  // +0x6
    };

    void insert(const charT& lo, const charT& hi, const T& first, const T& last);
    void insert(const charT& lo, const charT& hi, const T& value) { insert(lo, hi, value, value); }
    void insert(const charT& c, const T& value) { insert(c, c, value, value); }

    T operator[](const charT& c) const {
        typename vector<range>::const_iterator b = mRanges.begin();
        typename vector<range>::const_iterator e = mRanges.end();
        typename vector<range>::const_iterator it = lower_bound(b, e, c, before());
        if (it == mRanges.end() || !contains(*it, c)) {
            return T();
        }
        return T(it->slope * c + it->offset);
    }

private:
    struct before {
        bool operator()(const range& r, const charT& c) const { return r.hi < c; }
        bool operator()(const range& a, const range& b) const { return a.hi < b.lo; }
    };
    static bool contains(const range& r, const charT& c) { return !(c < r.lo) && !(r.hi < c); }

    vector<range> mRanges;  // +0x0
};

// 0x806943B8 for the case, 0x806945A4 for the classes.
template <class charT, class T>
void range_map<charT, T>::insert(const charT& lo, const charT& hi, const T& first, const T& last) {
    range r;
    r.lo = lo;
    r.hi = hi;
    r.slope = lo != hi ? charT((last - first) / (hi - lo)) : charT(0);
    r.offset = first - r.slope * lo;
    typename vector<range>::iterator b = mRanges.begin();
    typename vector<range>::iterator e = mRanges.end();
    typename vector<range>::iterator it = lower_bound(b, e, r, before());
    if (it == mRanges.end() || r.hi < it->lo) {
        mRanges.insert(it, r);
        return;
    }
    long index = it - mRanges.begin();
    range old = *it;
    if (old.lo < r.lo) {
        it->hi = r.lo - 1;
        ++it;
        ++index;
        mRanges.insert(it, r);
    } else {
        *it = r;
    }
    if (r.hi < old.hi) {
        it = mRanges.begin() + (index + 1);
        old.lo = r.hi + 1;
        mRanges.insert(it, old);
    }
}

}  // namespace detail

namespace detail {

// Decimal digits of a number, sizeof 0x10.
class decimal_digits {
public:
    explicit decimal_digits(double x);          // 0x80693884
    int exponent() const { return mExponent; }  // inlined in 0x80241CB8
    int compare_half(size_t pos) const;         // 0x806939C8
    string round(int n, int& exponent) const;   // 0x80693AB8

private:
    enum { finite, nan, infinite };

    string mDigits;   // +0x0, values from 0 to 9
    short mExponent;  // +0xC, of the first digit
    short mKind;      // +0xE
};

}  // namespace detail

// The object behind a locale, sizeof 0x18.
class __locale_imp {
public:
    explicit __locale_imp(const char* name) : mName(name) {}  // inlined in 0x806926D4
    __locale_imp(const __locale_imp& other);                  // removed by the linker
    ~__locale_imp() throw();                                  // 0x80691F24

    void replace(const locale::facet& f, size_t index);  // 0x806920C0, the name is in LastWorld_tools.rso
    void replace(const locale::facet& f, locale::id& id) { replace(f, id.get()); }
    template <class Facet>
    void insert_new(Facet* f, locale::id& id) { replace(*f, id.get()); }

    string name_part(size_t pos, size_t n) const;  // removed by the linker, see locale.cpp

    vector<locale::facet*> mFacets;  // +0x0
    string mName;                    // +0xC
};

namespace detail {

template <class Facet>
inline void add_facet(const tr1::shared_ptr<__locale_imp>& imp, facet_tag<Facet>) {
    imp->insert_new(new Facet(0), Facet::id);
}

}  // namespace detail

// The tag is made before the lookup (0x8068E270) and is a copy of an empty object.
template <class Facet>
inline const Facet& use_facet(const locale& loc) {
    detail::facet_tag<Facet> facet = detail::facet_tag<Facet>();
    size_t index = Facet::id.get();
    locale::facet* f;
    if (index >= loc.mImp->mFacets.size() || (f = loc.mImp->mFacets[index]) == 0) {
        detail::add_facet(loc.mImp, facet);
        f = loc.mImp->mFacets[index];
    }
    return static_cast<const Facet&>(*f);
}

// sizeof 0x18
template <>
class ctype<char> : public locale::facet, public ctype_base {
public:
    static locale::id id;  // 0x808803C0

    explicit ctype(const mask* table = 0, bool del = false, size_t refs = 0);  // 0x8069293C

    const char* toupper(char* lo, const char* hi) const { return do_toupper(lo, hi); }
    char widen(char c) const { return do_widen(c); }
    string widen(const string& s) const { return s; }  // 0x80241C20

protected:
    virtual ~ctype();                                                                            // 0x8069298C
    virtual char do_toupper(char c) const;                                                       // 0x806929FC
    virtual const char* do_toupper(char* lo, const char* hi) const;                              // 0x80692A10
    virtual char do_tolower(char c) const;                                                       // 0x80692ADC
    virtual const char* do_tolower(char* lo, const char* hi) const;                              // 0x80692AF0
    virtual char do_widen(char c) const;                                                         // 0x80692BBC
    virtual const char* do_widen(const char* lo, const char* hi, char* to) const;                // 0x80692BC4
    virtual char do_narrow(char c, char dfault) const;                                           // 0x80692BFC
    virtual const char* do_narrow(const char* lo, const char* hi, char dfault, char* to) const;  // 0x80692C04

private:
    const mask* mTable;           // +0x08
    const unsigned char* mLower;  // +0x0C
    const unsigned char* mUpper;  // +0x10
    bool mDeleteTable;            // +0x14
};

// sizeof 0x2C
template <>
class ctype<wchar_t> : public locale::facet, public ctype_base {
public:
    static locale::id id;  // 0x808803C4

    explicit ctype(size_t refs = 0);  // 0x80692C3C

    wchar_t widen(char c) const { return do_widen(c); }
    char narrow(wchar_t c, char dfault) const { return do_narrow(c, dfault); }

protected:
    virtual ~ctype();                                                                            // 0x80692FF4
    virtual bool do_is(mask m, wchar_t c) const { return (mClass[c] & m) != 0; }                 // 0x806940A8, weak
    virtual const wchar_t* do_is(const wchar_t* lo, const wchar_t* hi, mask* to) const;          // 0x806930D4
    virtual const wchar_t* do_scan_is(mask m, const wchar_t* lo, const wchar_t* hi) const;       // 0x806931E0
    virtual const wchar_t* do_scan_not(mask m, const wchar_t* lo, const wchar_t* hi) const;      // 0x806932F0
    virtual wchar_t do_toupper(wchar_t c) const { return mUpper[c]; }                            // 0x80694188, weak
    virtual const wchar_t* do_toupper(wchar_t* lo, const wchar_t* hi) const;                     // 0x80693400
    virtual wchar_t do_tolower(wchar_t c) const { return mLower[c]; }                            // 0x80694254, weak
    virtual const wchar_t* do_tolower(wchar_t* lo, const wchar_t* hi) const;                     // 0x80693508
    virtual wchar_t do_widen(char c) const { return c; }                                         // 0x8068EA68, weak
    virtual const char* do_widen(const char* lo, const char* hi, wchar_t* to) const;             // 0x80693610
    virtual char do_narrow(wchar_t c, char dfault) const;                                        // 0x80693730
    virtual const wchar_t* do_narrow(const wchar_t* lo, const wchar_t* hi, char dfault, char* to) const;  // 0x806936C0

private:
    detail::range_map<wchar_t, mask> mClass;     // +0x08
    detail::range_map<wchar_t, wchar_t> mLower;  // +0x14
    detail::range_map<wchar_t, wchar_t> mUpper;  // +0x20
};

// Declared here: its RTTI stands between those of the codecvt and the ctype classes (0x8087ECE8).
class codecvt_base {
public:
    enum result { ok, partial, error, noconv };
};

// sizeof 0x8
template <>
class codecvt<char, char, int> : public locale::facet, public codecvt_base {
public:
    static locale::id id;  // 0x808803C8

    explicit codecvt(size_t refs = 0);  // 0x80693744

    result out(int& state, const char* from, const char* from_end, const char*& from_next, char* to, char* to_limit,
               char*& to_next) const {
        return do_out(state, from, from_end, from_next, to, to_limit, to_next);
    }
    result in(int& state, const char* from, const char* from_end, const char*& from_next, char* to, char* to_limit,
              char*& to_next) const {
        return do_in(state, from, from_end, from_next, to, to_limit, to_next);
    }
    result unshift(int& state, char* to, char* to_limit, char*& to_next) const {
        return do_unshift(state, to, to_limit, to_next);
    }
    int encoding() const throw() { return do_encoding(); }
    bool always_noconv() const throw() { return do_always_noconv(); }
    int length(int& state, const char* from, const char* end, size_t max) const {
        return do_length(state, from, end, max);
    }
    int max_length() const throw() { return do_max_length(); }

protected:
    virtual ~codecvt();  // 0x80693758
    // 0x8068E080
    virtual result do_out(int&, const char* from, const char*, const char*& from_next, char* to, char*,
                          char*& to_next) const {
        from_next = from;
        to_next = to;
        return noconv;
    }
    // 0x80690068
    virtual result do_in(int&, const char* from, const char*, const char*& from_next, char* to, char*,
                         char*& to_next) const {
        from_next = from;
        to_next = to;
        return noconv;
    }
    // 0x8068E090
    virtual result do_unshift(int&, char* to, char*, char*& to_next) const {
        to_next = to;
        return noconv;
    }
    virtual int do_encoding() const throw() { return 1; }         // 0x8068D0B0
    virtual bool do_always_noconv() const throw() { return true; }  // 0x8068D0A8
    // 0x8069407C
    virtual int do_length(int&, const char* from, const char* end, size_t max) const {
        return min((int)(end - from), (int)max);
    }
    virtual int do_max_length() const throw() { return 1; }  // 0x8068DCF0
};

// sizeof 0x8
template <>
class codecvt<wchar_t, char, int> : public locale::facet, public codecvt_base {
public:
    static locale::id id;  // 0x808803CC

    explicit codecvt(size_t refs = 0);  // 0x80693798

    result out(int& state, const wchar_t* from, const wchar_t* from_end, const wchar_t*& from_next, char* to,
               char* to_limit, char*& to_next) const {
        return do_out(state, from, from_end, from_next, to, to_limit, to_next);
    }
    result in(int& state, const char* from, const char* from_end, const char*& from_next, wchar_t* to,
              wchar_t* to_limit, wchar_t*& to_next) const {
        return do_in(state, from, from_end, from_next, to, to_limit, to_next);
    }
    result unshift(int& state, char* to, char* to_limit, char*& to_next) const {
        return do_unshift(state, to, to_limit, to_next);
    }
    int encoding() const throw() { return do_encoding(); }
    bool always_noconv() const throw() { return do_always_noconv(); }
    int length(int& state, const char* from, const char* end, size_t max) const {
        return do_length(state, from, end, max);
    }
    int max_length() const throw() { return do_max_length(); }

protected:
    virtual ~codecvt() {}  // 0x80694008, weak
    // 0x806937AC
    virtual result do_out(int& state, const wchar_t* from, const wchar_t* from_end, const wchar_t*& from_next, char* to,
                          char* to_limit, char*& to_next) const;
    // 0x80693818
    virtual result do_in(int& state, const char* from, const char* from_end, const char*& from_next, wchar_t* to,
                         wchar_t* to_limit, wchar_t*& to_next) const;
    // 0x8068D7AC
    virtual result do_unshift(int&, char* to, char*, char*& to_next) const {
        to_next = to;
        return noconv;
    }
    virtual int do_encoding() const throw() { return sizeof(wchar_t); }  // 0x8068CD24
    virtual bool do_always_noconv() const throw() { return true; }       // 0x8068CD1C
    // 0x80694048
    virtual int do_length(int&, const char* from, const char* end, size_t max) const {
        return min((int)((end - from) / sizeof(wchar_t)), (int)max) * sizeof(wchar_t);
    }
    virtual int do_max_length() const throw() { return sizeof(wchar_t); }  // 0x8068D40C
};

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_LOCALE_FACETS_H
