# Payout System

Status: complete. Implemented, compiled, and play-tested. Covers the per-wave payout, the lives-lost counter, and the payout on the boss path. Tests are documented separately and are not covered here.

## 1. Overview

When a wave ends cleared, the player is paid a currency amount based on the base payout of that wave, how long the wave took compared with its par time, and how many lives the player lost during it. The amount is added to the run's `Ledger`, which increases both currency and score.

Timed-out waves pay nothing. Replays and practice sessions pay the same as first visits in a run. Bosses are not paid a wave payout. The boss pays only its `clear_bonus`, through `pay_boss_rewards`.

```
update_stage
  └─ stage->wave_ended() ──► advance_after_wave
                               ├─ stage->wave_cleared()?  ──► pay_wave(ledger, ...)
                               ├─ lives_lost_this_wave = 0
                               └─ stage->next()           ──► next wave / boss / complete
```

## 2. Files

| File | Contents |
|---|---|
| `src/economy/payout.h` | `PayoutRules`, `speed_factor`, `payout_multiplier`, `compute_wave_payout`, `pay_wave` |
| `src/economy/payout.cpp` | Implementations of the functions above |
| `src/economy/currency.h` | `Ledger`. `earn` adds to currency and score |
| `src/run/stage_runner.h/.cpp` | `ended_wave()`, `ended_wave_frames()`, plus existing `wave_cleared()` and `wave_ended()` |
| `src/run/play_state.h/.cpp` | `ledger`, `lives_lost_this_wave`, `advance_after_wave`, `update_stage` |
| `src/gameplay/play_state.cpp` (`resolve_enemy_hits`) | Increments `lives_lost` when a life is lost |

Payout code does not call raylib.

## 3. Formula

```
payout     = round(base_payout × multiplier)
multiplier = clamp(speed_factor − lives_penalty × lives_lost, multiplier_min, multiplier_max)
```

### 3.1 Speed factor

`elapsed_s` is the time the wave ran, in seconds. `par_s` is the wave's `par_seconds`. Let `F` be `multiplier_min` and `R` be `speed_floor_ratio`.

| Elapsed time | Speed factor |
|---|---|
| `elapsed ≤ par` | 1.0 |
| `par < elapsed < R × par` | Linear from 1.0 down to `F` |
| `elapsed ≥ R × par` | `F` |

The ramp is `1 − (1 − F) × (elapsed − par) / ((R − 1) × par)`.

The speed factor floor is `multiplier_min`. There is no separate floor value.

### 3.2 Multiplier

The lives penalty is subtracted from the speed factor, once per life lost in the wave. The result is clamped to `[multiplier_min, multiplier_max]`. Because the clamp is applied after the penalty, lives lost cannot push the multiplier below `multiplier_min`.

### 3.3 Worked example

`base_payout` = 100, `par_seconds` = 30, cleared at 45 s, one life lost, `speed_floor_ratio` = 3.0, `lives_penalty` = 0.1, `multiplier_min` = 0.6, `multiplier_max` = 1.0.

- Speed factor: 1 − 0.4 × (45 − 30) / 60 = 0.9
- Multiplier: 0.9 − 0.1 × 1 = 0.8
- Payout: round(100 × 0.8) = 80

### 3.4 Rounding

The payout is rounded to the nearest whole unit with `std::lround`. The multiplier is kept as a `double` until that step.

## 4. API

### 4.1 `PayoutRules`

```cpp
struct PayoutRules {
    double lives_penalty;        // multiplier lost per life lost in the wave
    double speed_floor_ratio;    // multiple of par_seconds where the speed factor reaches its floor
    double multiplier_min;       // also the speed factor's floor
    double multiplier_max;
};
```

The caller builds this from `db.tuning`. The field order matches the constructor's positional initializer.

### 4.2 Functions

```cpp
double speed_factor(double elapsed_s, double par_s, const PayoutRules& rules);
double payout_multiplier(double speed, int lives_lost, const PayoutRules& rules);
int    compute_wave_payout(const WaveDef& wave, double elapsed_s,
                           int lives_lost, const PayoutRules& rules);
int    pay_wave(Ledger& ledger, const WaveDef& wave, double elapsed_s,
                int lives_lost, const PayoutRules& rules);
```

| Function | Pure | Behaviour |
|---|---|---|
| `speed_factor` | Yes | Section 3.1 |
| `payout_multiplier` | Yes | Throws `std::invalid_argument` if `lives_lost` is negative |
| `compute_wave_payout` | Yes | Combines the above and rounds. Returns 0 when `base_payout` is 0 |
| `pay_wave` | No | Calls `compute_wave_payout`, calls `ledger.earn` with the result, and returns the amount |

The first three functions take no ledger and keep no state, so they can be tested without a running stage. `pay_wave` is the only function that changes the ledger.

## 5. Runtime integration

### 5.1 Lives-lost counter

`PlayState::lives_lost_this_wave` is an `int` that counts real life losses in the current wave.

- It is reset to 0 in `advance_after_wave`, after the payout and before `next()` starts the next wave.
- It is incremented in `resolve_enemy_hits`, immediately after `player.take_hit()`. The function takes it as an `int&` parameter.
- It is not changed by continues, so a continue during a wave does not reduce the count.

Call site:

```cpp
resolve_enemy_hits(s.enemy_tracker, s.player, s.lives_lost_this_wave);
```

### 5.2 StageRunner accessors

`ended_wave()` returns the `WaveDef` of the wave that was most recently started. It indexes `plan_.waves[next_wave_ − 1]`, so it is valid only after `next()` has started a wave, and it throws `std::logic_error` otherwise.

`ended_wave_frames()` returns the frame count of the current wave, or 0 when no wave is running.

Both are valid until the next call to `next()`.

### 5.3 advance_after_wave

```cpp
void advance_after_wave(PlayState& s) {
    if (s.stage->wave_cleared()) {
        const PayoutRules rules{
            s.db.tuning.lives_penalty,
            s.db.tuning.speed_floor_ratio,
            s.db.tuning.multiplier_min,
            s.db.tuning.multiplier_max,
        };
        pay_wave(s.ledger, s.stage->ended_wave(),
                 s.stage->ended_wave_frames() / 60.0,
                 s.lives_lost_this_wave, rules);
    }
    s.lives_lost_this_wave = 0;

    StageEvent ev = s.stage->next();
    if (ev.kind == StageEventKind::StartBoss) {
        begin_boss(s);
        return;
    }
    if (ev.kind == StageEventKind::Complete) {
        finish_stage(s);
    }
}
```

The payout runs before `next()`, because `next()` replaces the current wave.

### 5.4 update_stage

```cpp
if (s.stage->wave_ended()) {
    advance_after_wave(s);
    return;
}
```

`wave_ended()` is true for both cleared and timed-out waves. `advance_after_wave` makes the cleared check itself, so timed-out waves are not paid.

## 6. Rules

| Case | Result |
|---|---|
| Wave cleared | Paid once |
| Wave timed out | Nothing paid |
| Replay of a cleared stage | Paid like a first visit |
| Practice mode | Paid like a run |
| Boss fight | No wave payout. The boss pays its `clear_bonus` through `pay_boss_rewards` |
| Continue during a wave | Not counted as a life lost. Real losses still count |
| Zero `base_payout` | Pays 0 |

## 7. Assumptions and known limits

- **One payout per wave.** `advance_after_wave` runs once per wave because `next()` starts the next wave before the next frame's `wave_ended()` check. A double payout would mean that ordering changed.
- **`take_hit()` removes exactly one life.** If it can be blocked (for example by invulnerability), the counter increment must move inside that branch.
- **`speed_floor_ratio` is greater than 1.0.** The loader checks this. `speed_factor` divides by `(R − 1) × par`, so a value of 1.0 or less would divide by zero or go negative.
- **`par_seconds` is positive.** The loader checks this, and `speed_factor` also relies on it.
- **Lives penalty is per wave.** It is not carried across waves or stages.
- **Bosses have no base payout.** `BossDef` has no `base_payout` or `par_seconds`. Adding them would let `compute_wave_payout` be reused for bosses.
- **`ended_wave()` depends on call order.** It must be called before the next `next()`. `advance_after_wave` does this correctly.
