#ifndef BOOST_ITERATOR_FACADE_23022003THW_HPP
#define BOOST_ITERATOR_FACADE_23022003THW_HPP

#include <boost/type_traits/is_convertible.hpp>

namespace boost {

template <class I, class V, class R>
class iterator_facade;

// The only way from iterator_facade to the private members of the iterator.
class iterator_core_access {
public:
    template <class Facade>
    static typename Facade::reference dereference(const Facade& f) {
        return f.dereference();
    }
    template <class Facade>
    static void increment(Facade& f) {
        f.increment();
    }
    template <class Facade1, class Facade2>
    static bool equal(const Facade1& f1, const Facade2& f2, mpl::true_) {
        return f1.equal(f2);
    }
    template <class Facade1, class Facade2>
    static bool equal(const Facade1& f1, const Facade2& f2, mpl::false_) {
        return f2.equal(f1);
    }
    template <class I, class V, class R>
    static I& derived(iterator_facade<I, V, R>& facade) {
        return *static_cast<I*>(&facade);
    }
    template <class I, class V, class R>
    static const I& derived(const iterator_facade<I, V, R>& facade) {
        return *static_cast<const I*>(&facade);
    }
};

// The boost class for forward iterators whose reference is a real one.
template <class Derived, class Value, class Reference = Value&>
class iterator_facade {
    Derived& derived() { return *static_cast<Derived*>(this); }
    const Derived& derived() const { return *static_cast<const Derived*>(this); }

public:
    typedef Reference reference;
    typedef Value* pointer;

    reference operator*() const { return iterator_core_access::dereference(this->derived()); }
    pointer operator->() const { return &*this->derived(); }
    Derived& operator++() {
        iterator_core_access::increment(this->derived());
        return this->derived();
    }
};

// Result of the postfix increment for iterators whose value stays valid after the increment (0x80205BE8).
template <class I, class V, class R>
inline I operator++(iterator_facade<I, V, R>& i, int) {
    I tmp(*static_cast<I*>(&i));
    ++i;
    return tmp;
}

template <class I1, class V1, class R1, class I2, class V2, class R2>
inline bool operator==(const iterator_facade<I1, V1, R1>& lhs, const iterator_facade<I2, V2, R2>& rhs) {
    return iterator_core_access::equal(*static_cast<const I1*>(&lhs), *static_cast<const I2*>(&rhs),
                                       is_convertible<I2, I1>());
}

template <class I1, class V1, class R1, class I2, class V2, class R2>
inline bool operator!=(const iterator_facade<I1, V1, R1>& lhs, const iterator_facade<I2, V2, R2>& rhs) {
    return !iterator_core_access::equal(*static_cast<const I1*>(&lhs), *static_cast<const I2*>(&rhs),
                                       is_convertible<I2, I1>());
}

}  // namespace boost

#endif  // BOOST_ITERATOR_FACADE_23022003THW_HPP
