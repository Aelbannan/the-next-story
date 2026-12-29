#pragma once
#ifndef STD_PAIR_H
#define STD_PAIR_H

namespace std {

template <class T1, class T2>
struct pair {
    typedef T1 first_type;
    typedef T2 second_type;

    pair() : first(), second() {}
    pair(const T1& a, const T2& b) : first(a), second(b) {}
    template <class U1, class U2>
    pair(const pair<U1, U2>& other) : first(other.first), second(other.second) {}

    T1 first;
    T2 second;
};

template <class T1, class T2>
inline pair<T1, T2> make_pair(T1 a, T2 b) {
    return pair<T1, T2>(a, b);
}

}  // namespace std

#endif  // STD_PAIR_H
