#pragma once
#include <cstdint>
#include <random>

// Seeded random number source. The same seed gives the same sequence, so tests
// and replays can reproduce a run exactly. Gameplay code should draw all of its
// randomness from an Rng it was given, never from std::rand or a global engine.
class Rng {
public:
    explicit Rng(std::uint64_t seed);

    // An Rng seeded from the operating system's random device, for normal play.
    static Rng from_device();

    // Restarts the sequence from a new seed.
    void reseed(std::uint64_t seed);

    // A whole number from lo to hi, both included.
    // Throws std::invalid_argument if lo > hi.
    int uniform_int(int lo, int hi);

    // A real number from lo to hi. lo is included, hi is not.
    // Throws std::invalid_argument if lo > hi.
    double uniform_real(double lo, double hi);

private:
    std::mt19937_64 engine_;
};
