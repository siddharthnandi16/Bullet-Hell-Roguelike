#include "util/rng.h"

#include <stdexcept>
#include <string>

Rng::Rng(std::uint64_t seed) : engine_(seed) {}

Rng Rng::from_device() {
    std::random_device rd;
    // random_device gives 32 bits per call. Combine two calls for a 64-bit seed.
    const std::uint64_t high = rd();
    const std::uint64_t low = rd();
    return Rng((high << 32) | low);
}

void Rng::reseed(std::uint64_t seed) {
    engine_.seed(seed);
}

int Rng::uniform_int(int lo, int hi) {
    if (lo > hi)
        throw std::invalid_argument("Rng::uniform_int: lo (" + std::to_string(lo) +
                                    ") is greater than hi (" + std::to_string(hi) + ")");
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(engine_);
}

double Rng::uniform_real(double lo, double hi) {
    if (lo > hi)
        throw std::invalid_argument("Rng::uniform_real: lo is greater than hi");
    if (lo == hi) return lo;
    std::uniform_real_distribution<double> dist(lo, hi);
    return dist(engine_);
}
