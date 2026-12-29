#pragma once
#ifndef STD_ALGORITHM_MORE_H
#define STD_ALGORITHM_MORE_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <algorithm>
#include <functional>
#else

#include <algorithm>
#include <functional>

namespace std {

// Parts of <algorithm> that the copy of the library does not have yet. All are used by
// GameTask::Execute (0x80368584).
template <typename T>
inline void sort(T* first, T* last) {
    less<T> compare;
    sort<T*, less<T>&>(first, last, compare);
}

template <typename TContainer, typename TPointer>
inline void sort(__wrap_iterator<TContainer, TPointer> first, __wrap_iterator<TContainer, TPointer> last) {
    less<typename iterator_traits<TPointer>::value_type> compare;
    sort<__wrap_iterator<TContainer, TPointer>, less<typename iterator_traits<TPointer>::value_type>&>(
        first, last, compare);
}

template <typename TIt, typename TPredicate>
inline TIt adjacent_find(TIt first, TIt last, TPredicate predicate) {
    if (first != last) {
        TIt it = first;
        for (++it; it != last; ++it) {
            if (predicate(*first, *it)) {
                return first;
            }
            first = it;
        }
    }
    return last;
}

template <typename TIt, typename TPredicate>
inline TIt unique(TIt first, TIt last, TPredicate predicate) {
    first = adjacent_find(first, last, predicate);
    if (first != last) {
        TIt it = first;
        for (++it, ++it; it != last; ++it) {
            if (!predicate(*first, *it)) {
                *++first = *it;
            }
        }
        ++first;
    }
    return first;
}

template <typename T>
inline T* unique(T* first, T* last) {
    return unique(first, last, equal_to<T>());
}

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_ALGORITHM_MORE_H
