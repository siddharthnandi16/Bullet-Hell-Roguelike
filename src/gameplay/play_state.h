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
#include "run/stage_select.h"
#include "util/rng.h"
#include "gameplay/boss.h"
#include "economy/currency.h"
#include <memory>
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

// The confirmation open on the stage select screen. None means the grid takes input.
enum class Dialog { None, ConfirmReplay, ConfirmExit };

// One playthrough, from the first stage to the ending. Created when a run or a practice session starts.
// Member order matters: the constructor initializes db, mode, player_tracker, enemy_tracker,
// player, and run in this order. Everything else uses its default initializer.
struct PlayState {
    // Run: a real playthrough, with progression and lives.
    // Practice: every stage is open at both difficulties, and nothing is recorded to progression.
    explicit PlayState(const ContentDatabase& db, SelectMode mode = SelectMode::Run);

    const ContentDatabase& db;
    const SelectMode mode;
    BulletTracker player_tracker;
    BulletTracker enemy_tracker;
    PatternRuntime patterns{100};   // placeholder cap; move to tuning.json later
EnemyPool boss_pool;                 // the boss body lives here, not in the wave pool
std::unique_ptr<BossFsm> boss;       // engaged while a boss fight is running
int pending_capture_bonus = 0;       // summed from captured spells, not yet paid out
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

    // Stage select. Engaged while step == StageSelect.
    std::optional<StageSelectState> select;
    Dialog dialog = Dialog::None;

    // The stage just cleared. Set in finish_stage in Run mode only. The stage select line starts here.
    std::optional<LastClear> last_clear;

    // Set when the final stage is cleared. Used by the ending screen.
    std::optional<Ending> ending;
    Ledger ledger;
  
};

// Advances the screen the player is on. Enter does this on the placeholder screens.
// On the stage select screen it is the same as stage_select_input with enter pressed.
void confirm(PlayState& s);

// Runs one frame of gameplay. Called from main only while step == Stage.
void update_stage(PlayState& s, const PlayerInput& input, double dt);

// Handles the stage select screen for one frame. Called from main only while
// step == StageSelect. Do not also call confirm() on that step.
//   move:   one move from read_cursor_move(), or nothing
//   enter:  Enter was pressed this frame
//   escape: Escape was pressed this frame
// While a dialog is open, Enter means yes and Escape means no, and the grid ignores moves.
void stage_select_input(PlayState& s, std::optional<CursorMove> move, bool enter, bool escape);

