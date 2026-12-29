#ifndef BOOST_TUPLE_HPP
#define BOOST_TUPLE_HPP

// Written after the public Boost 1.3x source (boost/tuple/detail/tuple_basic.hpp), reduced to what code in this
// project uses: construction from one or two values and get<N>().

namespace boost {
namespace tuples {

struct null_type {};

namespace detail {

inline const null_type cnull() { return null_type(); }

}  // namespace detail

template <class HT, class TT>
struct cons {
    typedef HT head_type;
    typedef TT tail_type;

    head_type head;
    tail_type tail;

    template <class T1, class T2, class T3>
    cons(T1& t1, T2& t2, const T3& t3) : head(t1), tail(t2, t3, detail::cnull()) {}
};

template <class HT>
struct cons<HT, null_type> {
    typedef HT head_type;
    typedef null_type tail_type;

    head_type head;

    template <class T1>
    cons(T1& t1, const null_type&, const null_type&) : head(t1) {}
};

template <int N>
struct get_class {
    template <class RET, class HT, class TT>
    static RET get(const cons<HT, TT>& t) {
        return get_class<N - 1>::template get<RET>(t.tail);
    }
};

template <>
struct get_class<0> {
    template <class RET, class HT, class TT>
    static RET get(const cons<HT, TT>& t) {
        return t.head;
    }
};

template <int N, class T>
struct element {
    typedef typename element<N - 1, typename T::tail_type>::type type;
};

template <class T>
struct element<0, T> {
    typedef typename T::head_type type;
};

template <int N, class HT, class TT>
inline const typename element<N, cons<HT, TT> >::type& get(const cons<HT, TT>& c) {
    return get_class<N>::template get<const typename element<N, cons<HT, TT> >::type&>(c);
}

namespace detail {

template <class T0, class T1, class T2, class T3, class T4, class T5, class T6, class T7, class T8, class T9>
struct map_tuple_to_cons {
    typedef cons<T0, typename map_tuple_to_cons<T1, T2, T3, T4, T5, T6, T7, T8, T9, null_type>::type> type;
};

template <>
struct map_tuple_to_cons<null_type, null_type, null_type, null_type, null_type, null_type, null_type, null_type,
                         null_type, null_type> {
    typedef null_type type;
};

}  // namespace detail

template <class T0 = null_type, class T1 = null_type, class T2 = null_type, class T3 = null_type,
          class T4 = null_type, class T5 = null_type, class T6 = null_type, class T7 = null_type,
          class T8 = null_type, class T9 = null_type>
class tuple : public detail::map_tuple_to_cons<T0, T1, T2, T3, T4, T5, T6, T7, T8, T9>::type {
public:
    typedef typename detail::map_tuple_to_cons<T0, T1, T2, T3, T4, T5, T6, T7, T8, T9>::type inherited;

    explicit tuple(const T0& t0) : inherited(t0, detail::cnull(), detail::cnull()) {}
    tuple(const T0& t0, const T1& t1) : inherited(t0, t1, detail::cnull()) {}
};

}  // namespace tuples

using tuples::get;
using tuples::tuple;

}  // namespace boost

#endif  // BOOST_TUPLE_HPP
