#include "gameplay/continues.h"

#include "gameplay/bullets.h"
#include "gameplay/pattern_runtime.h"

#include <stdexcept>

ZeroLivesAction on_zero_lives(SelectMode mode) {
    return mode == SelectMode::Practice ? ZeroLivesAction::ReturnToStageSelect
                                        : ZeroLivesAction::OfferContinue;
}

int apply_continue(ContinueState& state,
                   int max_lives,
                   BulletTracker& player_bullets,
                   BulletTracker& enemy_bullets,
                   PatternRuntime& patterns) {
    if (max_lives <= 0) {
        throw std::invalid_argument("apply_continue: max_lives must be positive");
    }

    state.used = true;

    player_bullets.clear();
    enemy_bullets.clear();
    patterns.clear();

    return max_lives;
}

bool continued(const ContinueState& state) {
    return state.used;
}