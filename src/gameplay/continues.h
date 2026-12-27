#pragma once

#include "run/stage_select.h"   // SelectMode

class BulletTracker;
class PatternRuntime;

// Run-wide continue record. Owned by Run and saved with it.
// Continues are unlimited, so the only state is whether one has been used.
// It affects the final ending only, not stage selection.
struct ContinueState {
    bool used = false;
};

enum class ZeroLivesAction {
    OfferContinue,          // Run: show the continue prompt
    ReturnToStageSelect     // Practice: no prompt, go back to stage select
};

// What happens when the player reaches 0 lives.
ZeroLivesAction on_zero_lives(SelectMode mode);

// Applies a continue. Records that one was used, clears all bullets and pattern
// instances once, and returns the lives the player should have afterwards.
// The caller sets the player's lives to the returned value.
//
// Enemies, bosses, waves, score, currency, weapons, upgrades, stage state and
// hard stage availability are not touched.
//
// Throws std::invalid_argument if max_lives is not positive.
int apply_continue(ContinueState& state,
                   int max_lives,
                   BulletTracker& player_bullets,
                   BulletTracker& enemy_bullets,
                   PatternRuntime& patterns);

// True if any continue has been used in this run. finish_stage uses it for the
// ending: one_credit = !continued(state). It is not used for stage selection.
bool continued(const ContinueState& state);