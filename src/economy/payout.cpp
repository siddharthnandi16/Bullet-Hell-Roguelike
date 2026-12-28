#include "economy/payout.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

double speed_factor(double elapsed_s, double par_s, const PayoutRules& rules) {
    if (elapsed_s <= par_s) {
        return 1.0;
    }
    const double floor_at = rules.speed_floor_ratio * par_s;
    if (elapsed_s >= floor_at) {
        return rules.multiplier_min;
    }
    const double into_ramp = (elapsed_s - par_s) / (floor_at - par_s);
    return 1.0 - (1.0 - rules.multiplier_min) * into_ramp;
}

double payout_multiplier(double speed, int lives_lost, const PayoutRules& rules) {
    if (lives_lost < 0) {
        throw std::invalid_argument("payout_multiplier: lives_lost must be 0 or more");
    }
    const double raw = speed - rules.lives_penalty * lives_lost;
    return std::clamp(raw, rules.multiplier_min, rules.multiplier_max);
}

int compute_wave_payout(const WaveDef& wave, double elapsed_s,
                        int lives_lost, const PayoutRules& rules) {
    const double speed = speed_factor(elapsed_s, wave.par_seconds, rules);
    const double mult = payout_multiplier(speed, lives_lost, rules);
    return static_cast<int>(std::lround(wave.base_payout * mult));
}

int pay_wave(Ledger& ledger, const WaveDef& wave, double elapsed_s,
             int lives_lost, const PayoutRules& rules) {
    const int amount = compute_wave_payout(wave, elapsed_s, lives_lost, rules);
    ledger.earn(amount);
    return amount;
}