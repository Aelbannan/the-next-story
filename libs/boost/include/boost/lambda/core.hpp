#ifndef BOOST_LAMBDA_CORE_HPP
#define BOOST_LAMBDA_CORE_HPP

// Written after the public Boost 1.3x source, reduced to what code in this project uses: the placeholders, the
// functors of one argument, contentof (*a), equality (a == b) and bind of a member function (lambda/bind.hpp).

#include "boost/tuple/tuple.hpp"

// All functors here are called with one argument, so the second and third placeholder have no value to select.
namespace boost {
namespace lambda {

using tuples::null_type;
using tuples::tuple;

enum { NONE = 0x00, FIRST = 0x01, SECOND = 0x02, THIRD = 0x04, EXCEPTION = 0x08, RETHROW = 0x10 };

template <int I>
struct placeholder;

template <>
struct placeholder<FIRST> {
    template <class A>
    struct sig {
        typedef A& type;
    };

    template <class RET, class A>
    RET call(A& a) const {
        return a;
    }
};

template <>
struct placeholder<SECOND> {
    template <class A>
    struct sig {
        typedef null_type type;
    };
};

template <>
struct placeholder<THIRD> {
    template <class A>
    struct sig {
        typedef null_type type;
    };
};

template <class T>
class lambda_functor : public T {
public:
    typedef T inherited;

    lambda_functor() {}
    lambda_functor(const lambda_functor& l) : inherited(l) {}
    lambda_functor(const T& t) : inherited(t) {}

    template <class A>
    typename inherited::template sig<A>::type operator()(A& a) const {
        return inherited::template call<typename inherited::template sig<A>::type>(a);
    }
};

typedef const lambda_functor<placeholder<FIRST> > placeholder1_type;
typedef const lambda_functor<placeholder<SECOND> > placeholder2_type;
typedef const lambda_functor<placeholder<THIRD> > placeholder3_type;

// Every file that includes this header has its own copies (0x8087F560) and sets the references when it starts
// (0x8049CDA0).
namespace {

placeholder1_type free1 = placeholder1_type();
placeholder2_type free2 = placeholder2_type();
placeholder3_type free3 = placeholder3_type();

placeholder1_type& _1 = free1;
placeholder2_type& _2 = free2;
placeholder3_type& _3 = free3;

}  // namespace

// The value of an operand: a functor is called, everything else stands for itself.
template <class T, class A>
struct r_select {
    typedef T& type;

    static type go(T& op, A&) { return op; }
};

template <class T, class A>
struct r_select<const lambda_functor<T>, A> {
    typedef typename T::template sig<A>::type type;

    static type go(const lambda_functor<T>& op, A& a) { return op.template call<type>(a); }
};

template <int I, class Action>
class action {};

template <class Action, class Args>
class lambda_functor_base;

}  // namespace lambda
}  // namespace boost

#endif  // BOOST_LAMBDA_CORE_HPP
