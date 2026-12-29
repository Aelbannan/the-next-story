#ifndef BOOST_LAMBDA_OPERATORS_HPP
#define BOOST_LAMBDA_OPERATORS_HPP

#include "boost/lambda/core.hpp"

namespace boost {
namespace lambda {

class contentof_action;
class equal_action;

template <class Action>
class other_action;
template <class Action>
class relational_action;

template <class T>
struct contentof_type;

template <class T>
struct contentof_type<T*&> {
    typedef T& type;
};

template <class T>
struct contentof_type<T* const&> {
    typedef T& type;
};

template <class Args>
class lambda_functor_base<action<1, other_action<contentof_action> >, Args> {
public:
    Args args;

    explicit lambda_functor_base(const Args& a) : args(a) {}

    template <class A>
    struct sig {
        typedef r_select<const typename tuples::element<0, Args>::type, A> operand;
        typedef typename contentof_type<typename operand::type>::type type;
    };

    template <class RET, class A>
    RET call(A& a) const {
        return *sig<A>::operand::go(tuples::get<0>(args), a);
    }
};

template <class Args>
class lambda_functor_base<action<2, relational_action<equal_action> >, Args> {
public:
    Args args;

    explicit lambda_functor_base(const Args& a) : args(a) {}

    template <class A>
    struct sig {
        typedef r_select<const typename tuples::element<0, Args>::type, A> left;
        typedef r_select<const typename tuples::element<1, Args>::type, A> right;
        typedef bool type;
    };

    template <class RET, class A>
    RET call(A& a) const {
        return sig<A>::left::go(tuples::get<0>(args), a) ==
               sig<A>::right::go(tuples::get<1>(args), a);
    }
};

template <class Arg>
inline const lambda_functor<
    lambda_functor_base<action<1, other_action<contentof_action> >, tuple<lambda_functor<Arg> > > >
operator*(const lambda_functor<Arg>& a) {
    return lambda_functor_base<action<1, other_action<contentof_action> >, tuple<lambda_functor<Arg> > >(
        tuple<lambda_functor<Arg> >(a));
}

template <class Arg, class B>
inline const lambda_functor<
    lambda_functor_base<action<2, relational_action<equal_action> >, tuple<lambda_functor<Arg>, const B> > >
operator==(const lambda_functor<Arg>& a, const B& b) {
    return lambda_functor_base<action<2, relational_action<equal_action> >, tuple<lambda_functor<Arg>, const B> >(
        tuple<lambda_functor<Arg>, const B>(a, b));
}

}  // namespace lambda
}  // namespace boost

#endif  // BOOST_LAMBDA_OPERATORS_HPP
