#pragma once
#ifndef RANDOM_GENERATOR_H
#define RANDOM_GENERATOR_H

#include <boost/random.hpp>

// Random numbers of a range, sizeof 0x13A0. The names of the class and of its constructor's arguments are descriptive;
// that there is a class around the generator of Boost, with the range as references, is known from the constants 0.0
// and 1.0 in .data (0x807789C8, 0x807908C0) and the order of the temporaries in GetRandomGenerator
// and MP::CryptMP::GetKey.
class RandomGenerator {
public:
    RandomGenerator(unsigned int seed, const double& min, const double& max)
        : mGenerator(boost::mt19937(seed), boost::uniform_real<>(min, max)) {}

    double operator()() { return mGenerator(); }

private:
    boost::variate_generator<boost::mt19937, boost::uniform_real<> > mGenerator;  // +0x00
};

RandomGenerator* GetRandomGenerator();  // 0x800A2664, name descriptive: the generator of the whole game

#endif  // RANDOM_GENERATOR_H
