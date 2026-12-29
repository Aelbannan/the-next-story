#include <limits>
#include <locale.h>
#include <math.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "PowerPC_EABI_Support/MSL_C/MSL_Common/ansi_fp.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/ctype_api.h"
#include "std/locale.h"
#include "std/locale_facets.h"
#include "std/mutex.h"

// Names in detail and of the static functions are descriptive.
namespace std {

size_t locale::id::id_count_s;

// The mutex of the locales. It is made at the first use and destroyed by atexit.
static union {
    char data[sizeof(mutex)];
    double alignment;
} sMutexStorage;
static mutex* sMutex;

static void destroy_locale_mutex() {
    if (sMutex != 0) {
        sMutex->~mutex();
        sMutex = 0;
    }
}

static mutex& locale_mutex_object() {
    if (sMutex == 0) {
        sMutex = new (&sMutexStorage) mutex;
        atexit(destroy_locale_mutex);
    }
    return *sMutex;
}

static void init_locale_mutex() { locale_mutex_object(); }

static mutex& locale_mutex() {
    static bool ready;
    call_once(ready, init_locale_mutex);
    return locale_mutex_object();
}

// Removed by the linker. Reconstructed from the order of the functions: the destructors of the facet vector (0x80691E68) and
// of the lock (0x80691EE4) stand in front of ~__locale_imp, so a function before it copies the facets under the lock; the
// name and body are not proven.
__locale_imp::__locale_imp(const __locale_imp& other) : mFacets(other.mFacets), mName(other.mName) {
    scoped_lock<mutex> lock(locale_mutex());
    size_t n = mFacets.size();
    for (size_t i = 0; i < n; ++i) {
        if (mFacets[i] != 0) {
            mFacets[i]->add_ref();
        }
    }
}

__locale_imp::~__locale_imp() throw() {
    scoped_lock<mutex> lock(locale_mutex());
    size_t n = mFacets.size();
    for (size_t i = 0; i < n; ++i) {
        locale::facet* f = mFacets[i];  // with the element read at each use the exception table is shorter
        if (f != 0) {
            delete f->release_ref();
        }
    }
}

void __locale_imp::replace(const locale::facet& f, size_t index) {
    f.add_ref();
    if (index >= mFacets.size()) {
        try {
            mFacets.resize(index + 1);
        } catch (...) {
            delete f.release_ref();
            throw;
        }
    }
    locale::facet*& slot = mFacets[index];
    if (slot != 0) {
        delete slot->release_ref();
    }
    slot = const_cast<locale::facet*>(&f);
}

// Removed by the linker. Reconstructed from the texts "basic_string: out_of_range" and its exception types (0x807666D3)
// between those of replace() and "C" in the string pool: only a function that takes a part of a string from a variable
// place leaves them there. The name of a locale is the only string here; the name and body are not proven.
string __locale_imp::name_part(size_t pos, size_t n) const { return mName.substr(pos, n); }

locale& locale::global() throw() {
    static locale global(classic());
    return global;
}

// Removed by the linker. Reconstructed from the text "*" behind "C" in the string pool (0x80766727), the name of a locale
// without a name in the C++ standard, which this function has to test, and from its place in the standard between the
// other functions of the class; the name and body are not proven.
locale locale::global(const locale& loc) {
    scoped_lock<mutex> lock(locale_mutex());
    locale& current = global();
    locale old = current;
    current = loc;
    if (loc.mImp->mName != "*") {
        setlocale(LC_ALL, loc.mImp->mName.c_str());
    }
    return old;
}

// Behind global(): the guards (0x808803A5, 0x808803B0) and the entries for the destructors have this order.
const locale& locale::classic() throw() {
    scoped_lock<mutex> lock(locale_mutex());
    static locale c(tr1::shared_ptr<__locale_imp>(new __locale_imp("C")));
    return c;
}

// ctype<char>

ctype<char>::ctype(const mask* table, bool del, size_t refs)
    : locale::facet(refs), mTable(table), mLower(__lower_mapC), mUpper(__upper_mapC), mDeleteTable(del) {
    if (mTable == 0) {
        mTable = (const mask*)__ctype_mapC;
        mDeleteTable = false;
    }
}

ctype<char>::~ctype() {
    if (mDeleteTable) {
        delete[] mTable;
    }
}

char ctype<char>::do_toupper(char c) const { return mUpper[(unsigned char)c]; }

const char* ctype<char>::do_toupper(char* lo, const char* hi) const {
    for (; lo < hi; ++lo) {
        *lo = mUpper[(unsigned char)*lo];
    }
    return hi;
}

char ctype<char>::do_tolower(char c) const { return mLower[(unsigned char)c]; }

const char* ctype<char>::do_tolower(char* lo, const char* hi) const {
    for (; lo < hi; ++lo) {
        *lo = mLower[(unsigned char)*lo];
    }
    return hi;
}

char ctype<char>::do_widen(char c) const { return c; }

const char* ctype<char>::do_widen(const char* lo, const char* hi, char* to) const {
    memcpy(to, lo, hi - lo);
    return hi;
}

char ctype<char>::do_narrow(char c, char) const { return c; }

const char* ctype<char>::do_narrow(const char* lo, const char* hi, char, char* to) const {
    memcpy(to, lo, hi - lo);
    return hi;
}

// ctype<wchar_t>

ctype<wchar_t>::ctype(size_t refs) : locale::facet(refs) {
    mClass.insert(L'\0', L'\x08', cntrl);
    mClass.insert(L'\t', space | cntrl | blank);
    mClass.insert(L'\n', L'\r', space | cntrl);
    mClass.insert(L'\x0E', L'\x1F', cntrl);
    mClass.insert(L' ', space | print | blank);
    mClass.insert(L'!', L'/', punct | print | graph);
    mClass.insert(L'0', L'9', digit | print | graph | xdigit);
    mClass.insert(L':', L'@', punct | print | graph);
    mClass.insert(L'A', L'F', alpha | graph | print | upper | xdigit);
    mClass.insert(L'G', L'Z', alpha | graph | print | upper);
    mClass.insert(L'[', L'`', punct | print | graph);
    mClass.insert(L'a', L'f', alpha | graph | lower | print | xdigit);
    mClass.insert(L'g', L'z', alpha | graph | lower | print);
    mClass.insert(L'{', L'~', punct | print | graph);
    mClass.insert(L'\x7F', cntrl);
    mLower.insert(numeric_limits<wchar_t>::min(), numeric_limits<wchar_t>::max(), numeric_limits<wchar_t>::min(),
                  numeric_limits<wchar_t>::max());
    mLower.insert(L'A', L'Z', L'a', L'z');
    mUpper.insert(numeric_limits<wchar_t>::min(), numeric_limits<wchar_t>::max(), numeric_limits<wchar_t>::min(),
                  numeric_limits<wchar_t>::max());
    mUpper.insert(L'a', L'z', L'A', L'Z');
}

ctype<wchar_t>::~ctype() {}

const wchar_t* ctype<wchar_t>::do_is(const wchar_t* lo, const wchar_t* hi, mask* to) const {
    for (; lo < hi; ++lo, ++to) {
        *to = mClass[*lo];
    }
    return hi;
}

const wchar_t* ctype<wchar_t>::do_scan_is(mask m, const wchar_t* lo, const wchar_t* hi) const {
    for (; lo < hi; ++lo) {
        if (mClass[*lo] & m) {
            break;
        }
    }
    return lo;
}

const wchar_t* ctype<wchar_t>::do_scan_not(mask m, const wchar_t* lo, const wchar_t* hi) const {
    for (; lo < hi; ++lo) {
        if (!(mClass[*lo] & m)) {
            break;
        }
    }
    return lo;
}

const wchar_t* ctype<wchar_t>::do_toupper(wchar_t* lo, const wchar_t* hi) const {
    for (; lo < hi; ++lo) {
        *lo = mUpper[*lo];
    }
    return hi;
}

const wchar_t* ctype<wchar_t>::do_tolower(wchar_t* lo, const wchar_t* hi) const {
    for (; lo < hi; ++lo) {
        *lo = mLower[*lo];
    }
    return hi;
}

const char* ctype<wchar_t>::do_widen(const char* lo, const char* hi, wchar_t* to) const {
    for (; lo < hi; ++lo, ++to) {
        *to = *lo;
    }
    return hi;
}

const wchar_t* ctype<wchar_t>::do_narrow(const wchar_t* lo, const wchar_t* hi, char dfault, char* to) const {
    while (lo < hi) {
        *to++ = do_narrow(*lo++, dfault);
    }
    return hi;
}

char ctype<wchar_t>::do_narrow(wchar_t c, char dfault) const {
    if (c > 0xFF) {
        return dfault;
    }
    return c;
}

// codecvt

codecvt<char, char, int>::codecvt(size_t refs) : locale::facet(refs) {}

codecvt<char, char, int>::~codecvt() {}

codecvt<wchar_t, char, int>::codecvt(size_t refs) : locale::facet(refs) {}

codecvt_base::result codecvt<wchar_t, char, int>::do_out(int&, const wchar_t* from, const wchar_t* from_end,
                                                         const wchar_t*& from_next, char* to, char* to_limit,
                                                         char*& to_next) const {
    from_next = from;
    to_next = to;
    while (from_next < from_end && to_next < to_limit - 1) {
        const char* p = (const char*)from_next;
        to_next[0] = p[0];
        to_next[1] = p[1];
        ++from_next;
        to_next += sizeof(wchar_t);
    }
    if (from_next < from_end) {
        return partial;
    }
    return ok;
}

codecvt_base::result codecvt<wchar_t, char, int>::do_in(int&, const char* from, const char* from_end,
                                                        const char*& from_next, wchar_t* to, wchar_t* to_limit,
                                                        wchar_t*& to_next) const {
    from_next = from;
    to_next = to;
    while (from_next < from_end - 1 && to_next < to_limit) {
        char* p = (char*)to_next;
        p[0] = from_next[0];
        p[1] = from_next[1];
        from_next += sizeof(wchar_t);
        ++to_next;
    }
    if (from_next < from_end) {
        return partial;
    }
    return ok;
}

// 0x80695270 sets a guard for each of the four.
locale::id ctype<char>::id;
locale::id ctype<wchar_t>::id;
locale::id codecvt<char, char, int>::id;
locale::id codecvt<wchar_t, char, int>::id;

namespace detail {

decimal_digits::decimal_digits(double x) : mExponent(0), mKind(finite) {
    if (isinf(x)) {
        mKind = infinite;
        return;
    }
    if (isnan(x)) {
        mKind = nan;
        return;
    }
    decform form;
    decimal d;
    form.style = 0;
    form.digits = 32;
    __num2dec(&form, x, &d);
    mDigits.reserve(d.sig.length);
    for (size_t i = 0; i < d.sig.length; ++i) {
        mDigits.push_back((char)(d.sig.text[i] - '0'));
    }
    mExponent = d.sig.length + d.exp - 1;
}

// Compares the digits from pos on with one half of the digit before: -1 less, 0 equal, 1 greater.
int decimal_digits::compare_half(size_t pos) const {
    if (pos >= mDigits.size()) {
        return -1;
    }
    char digit = mDigits[pos];
    if (digit > 5) {
        return 1;
    }
    if (digit < 5) {
        return -1;
    }
    if (mDigits.find_first_not_of('\0', pos + 1) == string::npos) {
        return 0;
    }
    return 1;
}

// The first n digits as text, rounded to even.
string decimal_digits::round(int n, int& exponent) const {
    if (n <= 0) {
        return string();
    }
    string result(mDigits, 0, n);
    exponent = mExponent;
    if (n < mDigits.size()) {
        int half = compare_half(n);
        if (half >= 0) {
            string::iterator p = result.end() - 1;
            bool up = half == 1;
            if (half == 0) {
                up = *p % 2 != 0;
            }
            if (up) {
                for (;;) {
                    if (*p < 9) {
                        ++*p;
                        break;
                    }
                    *p = 0;
                    if (p == result.begin()) {
                        result.insert(result.begin(), (char)1);
                        result.resize(result.size() - 1);
                        ++exponent;
                        break;
                    }
                    --p;
                }
            }
        }
    }
    string::iterator end = result.end();
    for (string::iterator p = result.begin(); p < end; ++p) {
        *p += '0';
    }
    return result;
}

}  // namespace detail

}  // namespace std
