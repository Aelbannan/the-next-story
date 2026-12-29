#pragma once
#ifndef STD_LOCALE_H
#define STD_LOCALE_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <locale>
#else

#include <ctype.h>
#include <tr1/memory>

#include "std/basic_string.h"

// The parts of <locale> that the streams use. The mangled names, RTTI and vtables prove the classes and the virtual
// functions. The names of the private members and of the functions marked so are descriptive.
namespace std {

class __locale_imp;

// sizeof 0x8
class locale {
public:
    class facet;
    class id;

    locale() throw() : mImp(global().mImp) {}
    explicit locale(const tr1::shared_ptr<__locale_imp>& imp) : mImp(imp) {}  // inlined in 0x806926D4
    // The implicit destructor is at 0x800E0C8C, weak.

    static locale global(const locale& loc);  // removed by the linker
    static const locale& classic() throw();  // inlined in 0x806926D4

private:
    static locale& global() throw();  // 0x806926D4, the name is in LastWorld_tools.rso

    template <class Facet>
    friend const Facet& use_facet(const locale& loc);

    tr1::shared_ptr<__locale_imp> mImp;  // +0x0
};

// sizeof 0x8
class locale::facet {
public:
    // Descriptive names, always inlined.
    void add_ref() const { ++mRefs; }
    const facet* release_ref() const { return --mRefs == 0 ? this : 0; }

protected:
    explicit facet(size_t refs = 0) : mRefs(refs) {}
    virtual ~facet() {}

    friend class __locale_imp;

private:
    // Mutable: the facets read their members again after every store (0x80692A10, 0x8024069C).
    mutable size_t mRefs;  // +0x4
};

// Index of a facet in a locale; it is given out at the first use.
class locale::id {
public:
    id() {}

    // Descriptive name, always inlined.
    size_t get() {
        if (mIndex == 0) {
            mIndex = ++id_count_s;
        }
        return mIndex;
    }

private:
    size_t mIndex;  // +0x0

    static size_t id_count_s;  // 0x80880390
};

class ctype_base {
public:
    // An enum: the constructor of ctype<wchar_t> has the single masks in .sdata and the combined ones on the stack
    // (0x80692C3C). Two bytes in the library, which was built with the smallest enums.
    enum mask {
        alpha = 0x1,
        blank = 0x2,
        cntrl = 0x4,
        digit = 0x8,
        graph = 0x10,
        lower = 0x20,
        print = 0x40,
        punct = 0x80,
        space = 0x100,
        upper = 0x200,
        xdigit = 0x400,
        alnum = alpha | digit
    };
    friend mask operator|(mask a, mask b) { return (mask)((int)a | (int)b); }
    friend mask operator&(mask a, mask b) { return (mask)((int)a & (int)b); }
};

template <class charT>
class ctype;

template <class internT, class externT, class stateT>
class codecvt;

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_LOCALE_H
