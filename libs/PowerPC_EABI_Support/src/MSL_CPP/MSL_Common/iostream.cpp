#include <new>
#include <stdio.h>

#include "std/istream.h"
#include "std/ostream.h"

// These need the streams first for the order of the functions (0x8069194C).
#include "std/bufferedbuf.h"
#include "std/console_inputbuf.h"
#include "std/mutex.h"

// The standard streams. The class names are from the RTTI, the names of the virtual functions follow from the vtables;
// the names of the other members and functions are descriptive.
namespace Metrowerks {

// Output to a FILE, sizeof 0x54.
template <class charT, class traits>
class console_outputbuf : public bufferedbuf<charT, traits> {
public:
    // 0x8068C72C, 0x8068C4B8
    explicit console_outputbuf(FILE* file);
    // The implicit destructors are at 0x8068BB54 and 0x8068C164.

protected:
    // 0x8068EB20, 0x8068EA70
    virtual int sync() {
        int result = bufferedbuf<charT, traits>::sync();
        if (result >= 0) {
            result = fflush(mFile);
        }
        return result;
    }
    virtual int do_write(const char* s, int n) { return fwrite(s, 1, n, mFile); }  // 0x8068EBA8, 0x8068EAF8
    virtual int do_read(char*, int) { return -1; }                                 // 0x8068EBBC, 0x8068EB0C
    virtual long long do_seek(long long, int) { return -1; }                       // 0x8068EBC4, 0x8068EB14

private:
    FILE* mFile;  // +0x50
};

template <class charT, class traits>
console_outputbuf<charT, traits>::console_outputbuf(FILE* file) : mFile(file) {
    this->set_text(false);
    this->set_open(true);
}

}  // namespace Metrowerks

namespace std {

// Memory of a stream object, which __nInit and __wInit construct.
template <class T>
union stream_storage {
    char data[sizeof(T)];
    double alignment;
};

typedef basic_istream<char, char_traits<char> > istream;
typedef basic_ostream<char, char_traits<char> > ostream;
typedef basic_istream<wchar_t, char_traits<wchar_t> > wistream;
typedef basic_ostream<wchar_t, char_traits<wchar_t> > wostream;

stream_storage<istream> cin;    // 0x808327C0
stream_storage<ostream> cout;   // 0x80832810
stream_storage<ostream> clog;   // 0x80832858
stream_storage<ostream> cerr;   // 0x808328A0
stream_storage<wistream> wcin;  // 0x808328E8
stream_storage<wostream> wcout;  // 0x80832938
stream_storage<wostream> wclog;  // 0x80832980
stream_storage<wostream> wcerr;  // 0x808329C8

int __nInit::sCount;
int __wInit::sCount;

static mutex& stream_mutex_object() {
    static mutex m;
    return m;
}

static void init_stream_mutex() { stream_mutex_object(); }

// Destroys a stream. Inferred from the place of the weak destructors (0x8068C370): a call written in ~__wInit itself puts that
// of wistream in front of that of wostream, one from an instance of a function template puts them in the game's order. No
// removed function can do that, its weak functions would stand behind it. The name is descriptive.
template <class T>
inline void destroy(T& stream) {
    stream.~T();
}

// 0x8068B730
static mutex& stream_mutex() {
    static bool ready;
    call_once(ready, init_stream_mutex);
    return stream_mutex_object();
}

#pragma dont_inline on
__nInit::__nInit() {
    scoped_lock<mutex> lock(stream_mutex());
    static Metrowerks::console_inputbuf<char, char_traits<char> > in(stdin);
    static Metrowerks::console_outputbuf<char, char_traits<char> > out(stdout);
    static Metrowerks::console_outputbuf<char, char_traits<char> > err(stderr);
    if (sCount++ == 0) {
        new (&cin) istream(&in);
        new (&cout) ostream(&out);
        new (&cerr) ostream(&err);
        new (&clog) ostream(&err);
        ((istream&)cin).tie(&(ostream&)cout);
        ((ostream&)cerr).setf(ios_base::unitbuf);
        ((ostream&)cerr).tie(&(ostream&)cout);
        in.pubsetbuf(0, 0);
        out.pubsetbuf(0, 0);
        err.pubsetbuf(0, 0);
    }
}

#pragma dont_inline reset

__nInit::~__nInit() {
    scoped_lock<mutex> lock(stream_mutex());
    if (--sCount == 0) {
        ((ostream&)cout).flush();
        ((ostream&)cerr).flush();
        ((ostream&)clog).flush();
        destroy((istream&)cin);
        destroy((ostream&)cout);
        destroy((ostream&)cerr);
        destroy((ostream&)clog);
    }
}

#pragma dont_inline on
__wInit::__wInit() {
    scoped_lock<mutex> lock(stream_mutex());
    static Metrowerks::console_inputbuf<wchar_t, char_traits<wchar_t> > in(stdin);
    static Metrowerks::console_outputbuf<wchar_t, char_traits<wchar_t> > out(stdout);
    static Metrowerks::console_outputbuf<wchar_t, char_traits<wchar_t> > err(stderr);
    if (sCount++ == 0) {
        new (&wcin) wistream(&in);
        new (&wcout) wostream(&out);
        new (&wcerr) wostream(&err);
        new (&wclog) wostream(&err);
        ((wistream&)wcin).tie(&(wostream&)wcout);
        ((wostream&)wcerr).setf(ios_base::unitbuf);
        ((wostream&)wcerr).tie(&(wostream&)wcout);
        in.pubsetbuf(0, 0);
        out.pubsetbuf(0, 0);
        err.pubsetbuf(0, 0);
    }
}

#pragma dont_inline reset

__wInit::~__wInit() {
    scoped_lock<mutex> lock(stream_mutex());
    if (--sCount == 0) {
        ((wostream&)wcout).flush();
        ((wostream&)wcerr).flush();
        ((wostream&)wclog).flush();
        destroy((wistream&)wcin);
        destroy((wostream&)wcout);
        destroy((wostream&)wcerr);
        destroy((wostream&)wclog);
    }
}

// Removed by the linker. Reconstructed from the 0x18 bytes of .bss at 0x80832A58, behind the records for the destructors of
// the six buffers: two more such records, of two local statics. LastWorld_tools.rso shows that the initialisers of the
// streams are classes of their own, so the class of the C++ standard had to make one of each; the body is not proven.
ios_base::Init::Init() {
    static __nInit narrow;
    static __wInit wide;
}

}  // namespace std
