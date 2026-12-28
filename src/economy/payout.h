#pragma once

#include "data/content_database.h"
#include "economy/currency.h"

// The tuning values the payout formula reads. The caller fills this from db.tuning.
struct PayoutRules {
    double lives_penalty;        // multiplier lost per life lost in the wave
    double speed_floor_ratio;    // multiple of par_seconds where the speed factor reaches its floor
    double multiplier_min;       // also the speed factor's floor
    double multiplier_max;
};

// Speed factor for a clear time: 1.0 up to par, linear down to multiplier_min at
// speed_floor_ratio * par, and multiplier_min after that.
double speed_factor(double elapsed_s, double par_s, const PayoutRules& rules);

// Speed factor minus the lives penalty, clamped to [multiplier_min, multiplier_max].
double payout_multiplier(double speed, int lives_lost, const PayoutRules& rules);

// Rounded to the nearest whole currency unit. Pure: no ledger, no state.
int compute_wave_payout(const WaveDef& wave, double elapsed_s,
                        int lives_lost, const PayoutRules& rules);

// Computes the payout and adds it to the ledger. Returns the amount paid.
int pay_wave(Ledger& ledger, const WaveDef& wave, double elapsed_s,
             int lives_lost, const PayoutRules& rules);