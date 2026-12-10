#pragma once
#include "content/stage_def.h"
#include "data/content_database.h"
#include "gameplay/bullets.h"
#include "gameplay/pattern_runtime.h"
#include "gameplay/player.h"
#include "run/post_stage.h"
#include "run/run.h"
#include "run/stage_plan.h"
#include "run/stage_runner.h"
#include "util/rng.h"

#include <optional>
#include <string>

// Input for one frame of gameplay. main fills this in from the keyboard.
struct PlayerInput {
    double dx = 0.0;
    double dy = 0.0;
    bool moving_diagonally = false;
    bool slow_mode = false;
    bool fire_held = false;
};

// Where the run is. Only Stage runs gameplay. The others are placeholder screens.
enum class RunStep { StageSelect, Stage, Results, Shop, Ending, Over };

// One playthrough, from the first stage to the ending. Created when a run starts.
// Member order matters: the constructor initializes db, player_tracker, enemy_tracker,
// player, and run in this order. Everything else uses its default initializer.
struct PlayState {
    explicit PlayState(const ContentDatabase& db);

    const ContentDatabase& db;
    BulletTracker player_tracker;
    BulletTracker enemy_tracker;
    PatternRuntime patterns{100};   // placeholder cap; move to tuning.json later
    Player player;
    Run run;
    Rng rng = Rng::from_device();

    RunStep step = RunStep::StageSelect;

    // The current stage visit. stage and plan are engaged only while step == Stage.
    std::string stage_id;
    Difficulty difficulty = Difficulty::Easy;
    std::optional<StagePlan> plan;       // must outlive stage
    std::optional<StageRunner> stage;
    std::optional<PostStageFlow> post;   // engaged between a stage's end and the next start

    // Set when the final stage is cleared. Used by the ending screen.
    std::optional<Ending> ending;
};

// Advances the screen the player is on. Enter does this on the placeholder screens.
// On the stage select screen it starts the next stage. On the others it moves on.
void confirm(PlayState& s);

// Runs one frame of gameplay. Called from main only while step == Stage.
void update_stage(PlayState& s, const PlayerInput& input, double dt);
