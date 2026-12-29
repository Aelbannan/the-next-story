#ifndef BOOST_BIND_HPP_INCLUDED
#define BOOST_BIND_HPP_INCLUDED

//  bind.hpp - binds function objects to arguments
//
//  Copyright (c) 2001-2004 Peter Dimov and Multi Media Ltd.
//  Copyright (c) 2001 David Abrahams
//  Copyright (c) 2005 Peter Dimov
//
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
//
//  Subset of Boost.Bind and Boost.Mem_fn as used by the game: functions and member functions with
//  up to six arguments, bound to values or to the arguments _1 to _6 of the call.

namespace boost {

template <int I>
class arg {};

namespace _mfi {

template <class R, class T>
class mf0 {
public:
    typedef R result_type;

private:
    typedef R (T::*F)();
    F f_;

public:
    explicit mf0(F f) : f_(f) {}

    R operator()(T* p) const { return (p->*f_)(); }
};

template <class R, class T, class A1>
class mf1 {
public:
    typedef R result_type;

private:
    typedef R (T::*F)(A1);
    F f_;

public:
    explicit mf1(F f) : f_(f) {}

    R operator()(T* p, A1 a1) const { return (p->*f_)(a1); }
};

template <class R, class T, class A1, class A2>
class mf2 {
public:
    typedef R result_type;

private:
    typedef R (T::*F)(A1, A2);
    F f_;

public:
    explicit mf2(F f) : f_(f) {}

    R operator()(T* p, A1 a1, A2 a2) const { return (p->*f_)(a1, a2); }
};

template <class R, class T, class A1, class A2, class A3>
class mf3 {
public:
    typedef R result_type;

private:
    typedef R (T::*F)(A1, A2, A3);
    F f_;

public:
    explicit mf3(F f) : f_(f) {}

    R operator()(T* p, A1 a1, A2 a2, A3 a3) const { return (p->*f_)(a1, a2, a3); }
};

template <class R, class T, class A1, class A2, class A3, class A4>
class mf4 {
public:
    typedef R result_type;

private:
    typedef R (T::*F)(A1, A2, A3, A4);
    F f_;

public:
    explicit mf4(F f) : f_(f) {}

    R operator()(T* p, A1 a1, A2 a2, A3 a3, A4 a4) const { return (p->*f_)(a1, a2, a3, a4); }
};

template <class R, class T, class A1, class A2, class A3, class A4, class A5, class A6>
class mf6 {
public:
    typedef R result_type;

private:
    typedef R (T::*F)(A1, A2, A3, A4, A5, A6);
    F f_;

public:
    explicit mf6(F f) : f_(f) {}

    R operator()(T* p, A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6) const { return (p->*f_)(a1, a2, a3, a4, a5, a6); }
};

}  // namespace _mfi

namespace _bi {

template <class T>
class type {};

template <class T>
class value {
public:
    value(T const& t) : t_(t) {}

    T& get() { return t_; }
    T const& get() const { return t_; }

private:
    T t_;
};

// Opens a reference_wrapper around the function in the full library, which the game does not use.
template <class F>
struct unwrapper {
    static inline F& unwrap(F& f, long) { return f; }
};

class list0 {
public:
    list0() {}

    template <class T>
    T& operator[](_bi::value<T>& v) const { return v.get(); }
};

template <class A1>
struct storage1 {
    explicit storage1(A1 a1) : a1_(a1) {}

    A1 a1_;
};

template <class A1, class A2>
struct storage2 : public storage1<A1> {
    storage2(A1 a1, A2 a2) : storage1<A1>(a1), a2_(a2) {}

    A2 a2_;
};

// A placeholder takes no space.
template <int I>
struct storage1<boost::arg<I> > {
    explicit storage1(boost::arg<I>) {}

    static boost::arg<I> a1_() { return boost::arg<I>(); }
};

template <int I>
struct storage1<boost::arg<I> (*)()> {
    explicit storage1(boost::arg<I> (*)()) {}

    static boost::arg<I> a1_() { return boost::arg<I>(); }
};

template <class A1, int I>
struct storage2<A1, boost::arg<I> > : public storage1<A1> {
    storage2(A1 a1, boost::arg<I>) : storage1<A1>(a1) {}

    static boost::arg<I> a2_() { return boost::arg<I>(); }
};

template <class A1, int I>
struct storage2<A1, boost::arg<I> (*)()> : public storage1<A1> {
    storage2(A1 a1, boost::arg<I> (*)()) : storage1<A1>(a1) {}

    static boost::arg<I> a2_() { return boost::arg<I>(); }
};

template <class A1>
class list1 : private storage1<A1> {
    typedef storage1<A1> base_type;

public:
    explicit list1(A1 a1) : base_type(a1) {}

    A1 operator[](boost::arg<1>) const { return base_type::a1_; }
    A1 operator[](boost::arg<1> (*)()) const { return base_type::a1_; }

    template <class T>
    T& operator[](_bi::value<T>& v) const { return v.get(); }

    template <class R, class F, class A>
    R operator()(type<R>, F& f, A& a, long) { return unwrapper<F>::unwrap(f, 0)(a[base_type::a1_]); }

    template <class F, class A>
    void operator()(type<void>, F& f, A& a, int) { unwrapper<F>::unwrap(f, 0)(a[base_type::a1_]); }
};

template <class A1, class A2>
class list2 : private storage2<A1, A2> {
    typedef storage2<A1, A2> base_type;

public:
    list2(A1 a1, A2 a2) : base_type(a1, a2) {}

    A1 operator[](boost::arg<1>) const { return base_type::a1_; }
    A1 operator[](boost::arg<1> (*)()) const { return base_type::a1_; }
    A2 operator[](boost::arg<2>) const { return base_type::a2_; }
    A2 operator[](boost::arg<2> (*)()) const { return base_type::a2_; }

    template <class T>
    T& operator[](_bi::value<T>& v) const { return v.get(); }

    template <class R, class F, class A>
    R operator()(type<R>, F& f, A& a, long) { return unwrapper<F>::unwrap(f, 0)(a[base_type::a1_], a[base_type::a2_]); }

    template <class F, class A>
    void operator()(type<void>, F& f, A& a, int) { unwrapper<F>::unwrap(f, 0)(a[base_type::a1_], a[base_type::a2_]); }
};

template <class A1, class A2, class A3>
struct storage3 : public storage2<A1, A2> {
    storage3(A1 a1, A2 a2, A3 a3) : storage2<A1, A2>(a1, a2), a3_(a3) {}

    A3 a3_;
};

template <class A1, class A2, int I>
struct storage3<A1, A2, boost::arg<I> > : public storage2<A1, A2> {
    storage3(A1 a1, A2 a2, boost::arg<I>) : storage2<A1, A2>(a1, a2) {}

    static boost::arg<I> a3_() { return boost::arg<I>(); }
};

template <class A1, class A2, int I>
struct storage3<A1, A2, boost::arg<I> (*)()> : public storage2<A1, A2> {
    storage3(A1 a1, A2 a2, boost::arg<I> (*)()) : storage2<A1, A2>(a1, a2) {}

    static boost::arg<I> a3_() { return boost::arg<I>(); }
};

template <class A1, class A2, class A3>
class list3 : private storage3<A1, A2, A3> {
    typedef storage3<A1, A2, A3> base_type;

public:
    list3(A1 a1, A2 a2, A3 a3) : base_type(a1, a2, a3) {}

    A1 operator[](boost::arg<1>) const { return base_type::a1_; }
    A1 operator[](boost::arg<1> (*)()) const { return base_type::a1_; }
    A2 operator[](boost::arg<2>) const { return base_type::a2_; }
    A2 operator[](boost::arg<2> (*)()) const { return base_type::a2_; }
    A3 operator[](boost::arg<3>) const { return base_type::a3_; }
    A3 operator[](boost::arg<3> (*)()) const { return base_type::a3_; }

    template <class T>
    T& operator[](_bi::value<T>& v) const { return v.get(); }

    template <class F, class A>
    void operator()(type<void>, F& f, A& a, int) {
        unwrapper<F>::unwrap(f, 0)(a[base_type::a1_], a[base_type::a2_], a[base_type::a3_]);
    }
};

template <class A1, class A2, class A3, class A4>
struct storage4 : public storage3<A1, A2, A3> {
    storage4(A1 a1, A2 a2, A3 a3, A4 a4) : storage3<A1, A2, A3>(a1, a2, a3), a4_(a4) {}

    A4 a4_;
};

template <class A1, class A2, class A3, int I>
struct storage4<A1, A2, A3, boost::arg<I> > : public storage3<A1, A2, A3> {
    storage4(A1 a1, A2 a2, A3 a3, boost::arg<I>) : storage3<A1, A2, A3>(a1, a2, a3) {}

    static boost::arg<I> a4_() { return boost::arg<I>(); }
};

template <class A1, class A2, class A3, int I>
struct storage4<A1, A2, A3, boost::arg<I> (*)()> : public storage3<A1, A2, A3> {
    storage4(A1 a1, A2 a2, A3 a3, boost::arg<I> (*)()) : storage3<A1, A2, A3>(a1, a2, a3) {}

    static boost::arg<I> a4_() { return boost::arg<I>(); }
};

template <class A1, class A2, class A3, class A4>
class list4 : private storage4<A1, A2, A3, A4> {
    typedef storage4<A1, A2, A3, A4> base_type;

public:
    list4(A1 a1, A2 a2, A3 a3, A4 a4) : base_type(a1, a2, a3, a4) {}

    A1 operator[](boost::arg<1>) const { return base_type::a1_; }
    A1 operator[](boost::arg<1> (*)()) const { return base_type::a1_; }
    A2 operator[](boost::arg<2>) const { return base_type::a2_; }
    A2 operator[](boost::arg<2> (*)()) const { return base_type::a2_; }
    A3 operator[](boost::arg<3>) const { return base_type::a3_; }
    A3 operator[](boost::arg<3> (*)()) const { return base_type::a3_; }
    A4 operator[](boost::arg<4>) const { return base_type::a4_; }
    A4 operator[](boost::arg<4> (*)()) const { return base_type::a4_; }

    template <class T>
    T& operator[](_bi::value<T>& v) const { return v.get(); }

    template <class F, class A>
    void operator()(type<void>, F& f, A& a, int) {
        unwrapper<F>::unwrap(f, 0)(a[base_type::a1_], a[base_type::a2_], a[base_type::a3_], a[base_type::a4_]);
    }
};

template <class A1, class A2, class A3, class A4, class A5>
struct storage5 : public storage4<A1, A2, A3, A4> {
    storage5(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5) : storage4<A1, A2, A3, A4>(a1, a2, a3, a4), a5_(a5) {}

    A5 a5_;
};

template <class A1, class A2, class A3, class A4, int I>
struct storage5<A1, A2, A3, A4, boost::arg<I> > : public storage4<A1, A2, A3, A4> {
    storage5(A1 a1, A2 a2, A3 a3, A4 a4, boost::arg<I>) : storage4<A1, A2, A3, A4>(a1, a2, a3, a4) {}

    static boost::arg<I> a5_() { return boost::arg<I>(); }
};

template <class A1, class A2, class A3, class A4, int I>
struct storage5<A1, A2, A3, A4, boost::arg<I> (*)()> : public storage4<A1, A2, A3, A4> {
    storage5(A1 a1, A2 a2, A3 a3, A4 a4, boost::arg<I> (*)()) : storage4<A1, A2, A3, A4>(a1, a2, a3, a4) {}

    static boost::arg<I> a5_() { return boost::arg<I>(); }
};

template <class A1, class A2, class A3, class A4, class A5>
class list5 : private storage5<A1, A2, A3, A4, A5> {
    typedef storage5<A1, A2, A3, A4, A5> base_type;

public:
    list5(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5) : base_type(a1, a2, a3, a4, a5) {}

    template <class F, class A>
    void operator()(type<void>, F& f, A& a, int) {
        unwrapper<F>::unwrap(f, 0)(a[base_type::a1_], a[base_type::a2_], a[base_type::a3_], a[base_type::a4_], a[base_type::a5_]);
    }
};

template <class A1, class A2, class A3, class A4, class A5, class A6>
struct storage6 : public storage5<A1, A2, A3, A4, A5> {
    storage6(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6) : storage5<A1, A2, A3, A4, A5>(a1, a2, a3, a4, a5), a6_(a6) {}

    A6 a6_;
};

template <class A1, class A2, class A3, class A4, class A5, int I>
struct storage6<A1, A2, A3, A4, A5, boost::arg<I> > : public storage5<A1, A2, A3, A4, A5> {
    storage6(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, boost::arg<I>) : storage5<A1, A2, A3, A4, A5>(a1, a2, a3, a4, a5) {}

    static boost::arg<I> a6_() { return boost::arg<I>(); }
};

template <class A1, class A2, class A3, class A4, class A5, class A6>
class list6 : private storage6<A1, A2, A3, A4, A5, A6> {
    typedef storage6<A1, A2, A3, A4, A5, A6> base_type;

public:
    list6(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6) : base_type(a1, a2, a3, a4, a5, a6) {}

    A1 operator[](boost::arg<1>) const { return base_type::a1_; }
    A1 operator[](boost::arg<1> (*)()) const { return base_type::a1_; }
    A2 operator[](boost::arg<2>) const { return base_type::a2_; }
    A2 operator[](boost::arg<2> (*)()) const { return base_type::a2_; }
    A3 operator[](boost::arg<3>) const { return base_type::a3_; }
    A3 operator[](boost::arg<3> (*)()) const { return base_type::a3_; }
    A4 operator[](boost::arg<4>) const { return base_type::a4_; }
    A4 operator[](boost::arg<4> (*)()) const { return base_type::a4_; }
    A5 operator[](boost::arg<5>) const { return base_type::a5_; }
    A5 operator[](boost::arg<5> (*)()) const { return base_type::a5_; }
    A6 operator[](boost::arg<6>) const { return base_type::a6_; }
    A6 operator[](boost::arg<6> (*)()) const { return base_type::a6_; }

    template <class T>
    T& operator[](_bi::value<T>& v) const { return v.get(); }
};

template <class A1, class A2, class A3, class A4, class A5, class A6, class A7>
struct storage7 : public storage6<A1, A2, A3, A4, A5, A6> {
    storage7(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6, A7 a7) : storage6<A1, A2, A3, A4, A5, A6>(a1, a2, a3, a4, a5, a6), a7_(a7) {}

    A7 a7_;
};

template <class A1, class A2, class A3, class A4, class A5, class A6, int I>
struct storage7<A1, A2, A3, A4, A5, A6, boost::arg<I> > : public storage6<A1, A2, A3, A4, A5, A6> {
    storage7(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6, boost::arg<I>) : storage6<A1, A2, A3, A4, A5, A6>(a1, a2, a3, a4, a5, a6) {}

    static boost::arg<I> a7_() { return boost::arg<I>(); }
};

template <class A1, class A2, class A3, class A4, class A5, class A6, class A7>
class list7 : private storage7<A1, A2, A3, A4, A5, A6, A7> {
    typedef storage7<A1, A2, A3, A4, A5, A6, A7> base_type;

public:
    list7(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6, A7 a7) : base_type(a1, a2, a3, a4, a5, a6, a7) {}

    template <class F, class A>
    void operator()(type<void>, F& f, A& a, int) {
        unwrapper<F>::unwrap(f, 0)(a[base_type::a1_], a[base_type::a2_], a[base_type::a3_], a[base_type::a4_], a[base_type::a5_], a[base_type::a6_], a[base_type::a7_]);
    }
};

template <class R, class F, class L>
class bind_t {
public:
    typedef R result_type;

    bind_t(F f, L const& l) : f_(f), l_(l) {}

    result_type operator()() {
        list0 a;
        return l_(type<result_type>(), f_, a, 0);
    }

    template <class A1>
    result_type operator()(A1& a1) {
        list1<A1&> a(a1);
        return l_(type<result_type>(), f_, a, 0);
    }

    template <class A1, class A2>
    result_type operator()(A1& a1, A2& a2) {
        list2<A1&, A2&> a(a1, a2);
        return l_(type<result_type>(), f_, a, 0);
    }

    template <class A1, class A2, class A3>
    result_type operator()(A1& a1, A2& a2, A3& a3) {
        list3<A1&, A2&, A3&> a(a1, a2, a3);
        return l_(type<result_type>(), f_, a, 0);
    }

    template <class A1, class A2, class A3, class A4>
    result_type operator()(A1& a1, A2& a2, A3& a3, A4& a4) {
        list4<A1&, A2&, A3&, A4&> a(a1, a2, a3, a4);
        return l_(type<result_type>(), f_, a, 0);
    }

    template <class A1, class A2, class A3, class A4, class A5, class A6>
    result_type operator()(A1& a1, A2& a2, A3& a3, A4& a4, A5& a5, A6& a6) {
        list6<A1&, A2&, A3&, A4&, A5&, A6&> a(a1, a2, a3, a4, a5, a6);
        return l_(type<result_type>(), f_, a, 0);
    }

private:
    F f_;
    L l_;
};

template <class T>
struct add_value {
    typedef _bi::value<T> type;
};

template <int I>
struct add_value<boost::arg<I> > {
    typedef boost::arg<I> type;
};

template <int I>
struct add_value<boost::arg<I> (*)()> {
    typedef boost::arg<I> (*type)();
};

template <class A1>
struct list_av_1 {
    typedef list1<typename add_value<A1>::type> type;
};

template <class A1, class A2>
struct list_av_2 {
    typedef list2<typename add_value<A1>::type, typename add_value<A2>::type> type;
};

template <class A1, class A2, class A3>
struct list_av_3 {
    typedef list3<typename add_value<A1>::type, typename add_value<A2>::type, typename add_value<A3>::type> type;
};

template <class A1, class A2, class A3, class A4>
struct list_av_4 {
    typedef list4<typename add_value<A1>::type, typename add_value<A2>::type, typename add_value<A3>::type,
                  typename add_value<A4>::type>
        type;
};

template <class A1, class A2, class A3, class A4, class A5>
struct list_av_5 {
    typedef list5<typename add_value<A1>::type, typename add_value<A2>::type, typename add_value<A3>::type,
                  typename add_value<A4>::type, typename add_value<A5>::type>
        type;
};

template <class A1, class A2, class A3, class A4, class A5, class A6, class A7>
struct list_av_7 {
    typedef list7<typename add_value<A1>::type, typename add_value<A2>::type, typename add_value<A3>::type, typename add_value<A4>::type, typename add_value<A5>::type, typename add_value<A6>::type, typename add_value<A7>::type>
        type;
};

}  // namespace _bi

// Functions that are no members.
template <class R, class B1, class A1>
_bi::bind_t<R, R (*)(B1), typename _bi::list_av_1<A1>::type> bind(R (*f)(B1), A1 a1) {
    typedef R (*F)(B1);
    typedef typename _bi::list_av_1<A1>::type list_type;
    return _bi::bind_t<R, F, list_type>(f, list_type(a1));
}

template <class R, class B1, class B2, class A1, class A2>
_bi::bind_t<R, R (*)(B1, B2), typename _bi::list_av_2<A1, A2>::type> bind(R (*f)(B1, B2), A1 a1, A2 a2) {
    typedef R (*F)(B1, B2);
    typedef typename _bi::list_av_2<A1, A2>::type list_type;
    return _bi::bind_t<R, F, list_type>(f, list_type(a1, a2));
}

template <class R, class B1, class B2, class B3, class A1, class A2, class A3>
_bi::bind_t<R, R (*)(B1, B2, B3), typename _bi::list_av_3<A1, A2, A3>::type> bind(R (*f)(B1, B2, B3), A1 a1, A2 a2,
                                                                                  A3 a3) {
    typedef R (*F)(B1, B2, B3);
    typedef typename _bi::list_av_3<A1, A2, A3>::type list_type;
    return _bi::bind_t<R, F, list_type>(f, list_type(a1, a2, a3));
}

template <class R, class B1, class B2, class B3, class B4, class A1, class A2, class A3, class A4>
_bi::bind_t<R, R (*)(B1, B2, B3, B4), typename _bi::list_av_4<A1, A2, A3, A4>::type> bind(
    R (*f)(B1, B2, B3, B4), A1 a1, A2 a2, A3 a3, A4 a4) {
    typedef R (*F)(B1, B2, B3, B4);
    typedef typename _bi::list_av_4<A1, A2, A3, A4>::type list_type;
    return _bi::bind_t<R, F, list_type>(f, list_type(a1, a2, a3, a4));
}

template <class R, class T, class A1>
_bi::bind_t<R, _mfi::mf0<R, T>, typename _bi::list_av_1<A1>::type> bind(R (T::*f)(), A1 a1) {
    typedef _mfi::mf0<R, T> F;
    typedef typename _bi::list_av_1<A1>::type list_type;
    return _bi::bind_t<R, F, list_type>(F(f), list_type(a1));
}

template <class R, class T, class B1, class A1, class A2>
_bi::bind_t<R, _mfi::mf1<R, T, B1>, typename _bi::list_av_2<A1, A2>::type> bind(R (T::*f)(B1), A1 a1, A2 a2) {
    typedef _mfi::mf1<R, T, B1> F;
    typedef typename _bi::list_av_2<A1, A2>::type list_type;
    return _bi::bind_t<R, F, list_type>(F(f), list_type(a1, a2));
}

template <class R, class T, class B1, class B2, class A1, class A2, class A3>
_bi::bind_t<R, _mfi::mf2<R, T, B1, B2>, typename _bi::list_av_3<A1, A2, A3>::type> bind(R (T::*f)(B1, B2), A1 a1,
                                                                                         A2 a2, A3 a3) {
    typedef _mfi::mf2<R, T, B1, B2> F;
    typedef typename _bi::list_av_3<A1, A2, A3>::type list_type;
    return _bi::bind_t<R, F, list_type>(F(f), list_type(a1, a2, a3));
}

template <class R, class T, class B1, class B2, class B3, class A1, class A2, class A3, class A4>
_bi::bind_t<R, _mfi::mf3<R, T, B1, B2, B3>, typename _bi::list_av_4<A1, A2, A3, A4>::type> bind(
    R (T::*f)(B1, B2, B3), A1 a1, A2 a2, A3 a3, A4 a4) {
    typedef _mfi::mf3<R, T, B1, B2, B3> F;
    typedef typename _bi::list_av_4<A1, A2, A3, A4>::type list_type;
    return _bi::bind_t<R, F, list_type>(F(f), list_type(a1, a2, a3, a4));
}

template <class R, class T, class B1, class B2, class B3, class B4, class A1, class A2, class A3, class A4, class A5>
_bi::bind_t<R, _mfi::mf4<R, T, B1, B2, B3, B4>, typename _bi::list_av_5<A1, A2, A3, A4, A5>::type> bind(
    R (T::*f)(B1, B2, B3, B4), A1 a1, A2 a2, A3 a3, A4 a4, A5 a5) {
    typedef _mfi::mf4<R, T, B1, B2, B3, B4> F;
    typedef typename _bi::list_av_5<A1, A2, A3, A4, A5>::type list_type;
    return _bi::bind_t<R, F, list_type>(F(f), list_type(a1, a2, a3, a4, a5));
}

template <class R, class T, class B1, class B2, class B3, class B4, class B5, class B6, class A1, class A2, class A3, class A4, class A5, class A6, class A7>
_bi::bind_t<R, _mfi::mf6<R, T, B1, B2, B3, B4, B5, B6>, typename _bi::list_av_7<A1, A2, A3, A4, A5, A6, A7>::type> bind(
    R (T::*f)(B1, B2, B3, B4, B5, B6), A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6, A7 a7) {
    typedef _mfi::mf6<R, T, B1, B2, B3, B4, B5, B6> F;
    typedef typename _bi::list_av_7<A1, A2, A3, A4, A5, A6, A7>::type list_type;
    return _bi::bind_t<R, F, list_type>(F(f), list_type(a1, a2, a3, a4, a5, a6, a7));
}

}  // namespace boost

namespace {

static boost::arg<1> _1;
static boost::arg<2> _2;
static boost::arg<3> _3;
static boost::arg<4> _4;
static boost::arg<5> _5;
static boost::arg<6> _6;

}  // namespace

#endif  // BOOST_BIND_HPP_INCLUDED
