#pragma once
#ifndef BOOST_RANDOM_HPP
#define BOOST_RANDOM_HPP

#include "std/ios_base/Init.h"

#include <boost/assert.hpp>

// Boost.Random 1.34.1: only the parts the game uses (mt19937, uniform_real, variate_generator).
//
//  Copyright Jens Maurer 2000-2001
//  Distributed under the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)

namespace boost {
namespace random {

template <class UIntType, int w, int n, int m, int r, UIntType a, int u,
          int s, UIntType b, int t, UIntType c, int l, UIntType val>
class mersenne_twister {
public:
    typedef UIntType result_type;

    explicit mersenne_twister(UIntType value) {
        seed(value);
    }

    void seed(UIntType value) {
        x[0] = value & (~0u);
        for (i = 1; i < n; i++) {
            x[i] = (1812433253UL * (x[i - 1] ^ (x[i - 1] >> 30)) + i);
        }
    }

    result_type min() const { return 0; }
    result_type max() const {
        result_type res = 0;
        for (int j = 0; j < w; ++j) {
            res |= (1u << j);
        }
        return res;
    }

    result_type operator()() {
        if (i == n) {
            twist(0);
        } else if (i >= 2 * n) {
            twist(1);
        }
        UIntType z = x[i];
        ++i;
        z ^= (z >> u);
        z ^= (z << s) & b;
        z ^= (z << t) & c;
        z ^= (z >> l);
        return z;
    }

private:
    void twist(int block);

    UIntType x[2 * n];
    int i;
};

template <class UIntType, int w, int n, int m, int r, UIntType a, int u,
          int s, UIntType b, int t, UIntType c, int l, UIntType val>
void mersenne_twister<UIntType, w, n, m, r, a, u, s, b, t, c, l, val>::twist(int block) {
    const UIntType upper_mask = (~0u) << r;
    const UIntType lower_mask = ~upper_mask;

    if (block == 0) {
        for (int j = n; j < 2 * n; j++) {
            UIntType y = (x[j - n] & upper_mask) | (x[j - (n - 1)] & lower_mask);
            x[j] = x[j - (n - m)] ^ (y >> 1) ^ (y & 1 ? a : 0);
        }
    } else if (block == 1) {
        for (int j = 0; j < n - m; j++) {
            UIntType y = (x[j + n] & upper_mask) | (x[j + n + 1] & lower_mask);
            x[j] = x[j + n + m] ^ (y >> 1) ^ (y & 1 ? a : 0);
        }
        for (int j = n - m; j < n - 1; j++) {
            UIntType y = (x[j + n] & upper_mask) | (x[j + n + 1] & lower_mask);
            x[j] = x[j - (n - m)] ^ (y >> 1) ^ (y & 1 ? a : 0);
        }
        UIntType y = (x[2 * n - 1] & upper_mask) | (x[0] & lower_mask);
        x[n - 1] = x[m - 1] ^ (y >> 1) ^ (y & 1 ? a : 0);
        i = 0;
    }
}

namespace detail {

template <class T>
struct ptr_helper {
    typedef T value_type;
    typedef T& reference_type;
    typedef const T& rvalue_type;

    static reference_type ref(T& r) { return r; }
    static const T& ref(const T& r) { return r; }
};

template <class UniformRandomNumberGenerator>
class pass_through_engine {
private:
    typedef ptr_helper<UniformRandomNumberGenerator> helper_type;

public:
    typedef typename helper_type::value_type base_type;
    typedef typename base_type::result_type result_type;

    explicit pass_through_engine(UniformRandomNumberGenerator rng)
        : _rng(static_cast<typename helper_type::rvalue_type>(rng)) {}

    result_type min() const { return base().min(); }
    result_type max() const { return base().max(); }
    base_type& base() { return helper_type::ref(_rng); }
    const base_type& base() const { return helper_type::ref(_rng); }
    result_type operator()() { return base()(); }

private:
    UniformRandomNumberGenerator _rng;
};

}  // namespace detail
}  // namespace random

typedef random::mersenne_twister<unsigned int, 32, 624, 397, 31, 0x9908b0df, 11,
                                 7, 0x9d2c5680, 15, 0xefc60000, 18, 3346425566U>
    mt19937;

template <class UniformRandomNumberGenerator, class RealType = double>
class uniform_01 {
public:
    typedef UniformRandomNumberGenerator base_type;
    typedef RealType result_type;

    explicit uniform_01(base_type rng)
        : _rng(rng),
          _factor(result_type(1) / (result_type(_rng.max() - _rng.min()) + result_type(1))) {}

    result_type min() const { return result_type(0); }
    result_type max() const { return result_type(1); }
    result_type operator()() {
        return result_type(_rng() - _rng.min()) * _factor;
    }

private:
    base_type _rng;
    result_type _factor;
};

template <class RealType = double>
class uniform_real {
public:
    typedef RealType input_type;
    typedef RealType result_type;

    explicit uniform_real(RealType min_arg = RealType(0), RealType max_arg = RealType(1))
        : _min(min_arg), _max(max_arg) {
        BOOST_ASSERT(min_arg < max_arg);  // assert in the published header
    }

    RealType min() const { return _min; }
    RealType max() const { return _max; }

    template <class Engine>
    result_type operator()(Engine& eng) {
        return static_cast<result_type>(eng() - eng.min())
             / static_cast<result_type>(eng.max() - eng.min())
             * (_max - _min) + _min;
    }

private:
    RealType _min;
    RealType _max;
};

template <class Engine, class Distribution>
class variate_generator {
private:
    typedef random::detail::pass_through_engine<Engine> decorated_engine;

public:
    typedef uniform_01<decorated_engine, typename Distribution::input_type> engine_type;
    typedef Distribution distribution_type;
    typedef typename Distribution::result_type result_type;

    variate_generator(Engine e, Distribution d)
        : _eng(decorated_engine(e)), _distribution(d) {}

    result_type operator()() {
        return _distribution(_eng);
    }

private:
    engine_type _eng;
    distribution_type _distribution;
};

}  // namespace boost

#endif  // BOOST_RANDOM_HPP
