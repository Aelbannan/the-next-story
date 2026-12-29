#ifndef BOOST_LAMBDA_BIND_HPP
#define BOOST_LAMBDA_BIND_HPP

#include "boost/lambda/core.hpp"

namespace boost {
namespace lambda {

template <class T>
struct function_adaptor;

template <class Object, class T>
struct function_adaptor<T (Object::*const)() const> {
    typedef T type;

    template <class RET>
    static RET apply(T (Object::*func)() const, const Object* o) {
        return (o->*func)();
    }
    template <class RET>
    static RET apply(T (Object::*func)() const, const Object& o) {
        return (o.*func)();
    }
};

template <int I>
class function_action;

template <class Args>
class lambda_functor_base<action<2, function_action<2> >, Args> {
public:
    Args args;

    explicit lambda_functor_base(const Args& a) : args(a) {}

    typedef function_adaptor<typename tuples::element<0, Args>::type> adaptor;

    template <class A>
    struct sig {
        typedef r_select<const typename tuples::element<1, Args>::type, A> operand;
        typedef typename adaptor::type type;
    };

    template <class RET, class A>
    RET call(A& a) const {
        return adaptor::template apply<RET>(tuples::get<0>(args),
                                            sig<A>::operand::go(tuples::get<1>(args), a));
    }
};

template <class Arg1, class Arg2>
inline const lambda_functor<lambda_functor_base<action<2, function_action<2> >, tuple<const Arg1, const Arg2> > >
bind(const Arg1& a1, const Arg2& a2) {
    return lambda_functor_base<action<2, function_action<2> >, tuple<const Arg1, const Arg2> >(
        tuple<const Arg1, const Arg2>(a1, a2));
}

}  // namespace lambda
}  // namespace boost

#endif  // BOOST_LAMBDA_BIND_HPP
