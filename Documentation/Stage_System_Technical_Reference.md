# Stage System: Technical Reference

For programmers. This covers the systems built for stages: loading, wave selection, running a stage, stage progression, stage select, the screens after a stage, the shop, the run's inventory, and the game loop that ties them together. It explains how to call each function to run a stage from start to finish.

For the JSON field tables, see `Data_Files_and_Loader_Reference.md`. For the design rules in plain language, see `Stage_Design_Guide.md`.

Coordinates and sizes are in logic units. The playfield and shop screen are 384 × 448 units.

## 1. Status

| Area | State |
|---|---|
| Loading stages, wave pools, waves | Done (`data/content_database.cpp`). Includes stage progression checks |
| Stage progression checks (`check_progression`) | Done. Called from `load_content_database` after `check_start_and_final` |
| `stage_loader.h/.cpp` | Deleted. Its contents are in `content_database.cpp` |
| Wave selection and ordering | Done (`content/wave_pool.cpp`) |
| Stage plan | Done (`run/stage_plan.cpp`) |
| Stage runner | Done (`run/stage_runner.cpp`) |
| Stage progression (unlocks, clears, replay cost) | Done (`run/progression.h/.cpp`). Includes `stage_status`. Tests not written |
| Run integration (`begin_stage`, `on_stage_cleared`) | Done (`run/run.h/.cpp`) |
| Game loop for a stage (start, per-frame update, clear, post-stage) | Done (`gameplay/play_state.h/.cpp`, `main.cpp`). Placeholder screens |
| Stage select logic | Done (`run/stage_select.h/.cpp`). Uses `Progression`. No raylib. Not yet called by the game loop |
| Continue lock in stage select | Logic done. `hard_locked` is always false until continues exist |
| Stage select drawing | Not written (`render/stage_select_render`). Needs `render/layout.h` and the palette |
| Stage select input | Not wired. `move_cursor` is not called by the game loop |
| Stage image field (`image` in `StageDef`) | Done. Optional key, loaded in `parse_stage`. Empty when absent. Not drawn yet (stage select renders the blank slot) |
| Practice entry from the title screen | Not built. Planned as a separate title button (to-be-added list) |
| Post-stage flow | Done (`run/post_stage.cpp`) |
| Stage endings rule | Done (`content/stage_def.cpp`). `one_credit` is passed as `true` until continues exist |
| Shop offers and purchase logic | Done (`content/upgrades.cpp`, `run/shop.cpp`) |
| Run inventory from purchases | Done (`run/run.cpp`, `Player::add_upgrade`) |
| Shop screen (drawing and input) | Placeholder. Enter leaves; nothing can be bought |
| Results and ending screens | Placeholder text only |
| Progression save and resume | Not written |
| Progression tests | Not written |
| Stage select tests | Not written |
| Lives reaching zero ending the run | Not built. Player keeps playing at 0 lives |
| Profile save and load | Removed. `load_profile` and `save_profile` are deleted, since nothing is saved from the profile yet |
| Atomic text writer (`write_text_atomic`) | Done (`run/save.h/.cpp`). Checks the stream and removes the temp file on failure. Shared by future suspend and high score saves |
| Suspend and resume, high scores | Not written. Out of scope for now |
| Currency | Not built. `Run::currency()` returns 0 |
| Continue system | Not built |
| Bosses (`BossFight`) | Not built. The game loop counts the boss as defeated when the waves run out |
| Cutscene queue | Not built. Cutscene ids are returned and ignored |
| `bosses/`, `cutscenes/`, `map.json`, `endings.json` | Not loaded |
| Roll weighting in the shop | Uniform. Ignores price and currency |

## 2. Data flow

```
Data/stages, Data/wave_pools, Data/waves
        │  load_content_database(dir)   (includes check_progression)
        ▼
ContentDatabase  ── stages (map), wave_pools (map), waves (map), upgrades (map)
        │
        ├─► PlayState (gameplay/play_state.h)          one per run
        │       ├─► Run (run/run.h)
        │       │       ├─► Progression                unlocks, clears, replay cost, stage status
        │       │       └─► Player::add_upgrade        from purchases
        │       ├─► build_stage_plan(...)              once per stage visit
        │       │       └─► StageRunner                waves, boss, cutscene ids
        │       │               └─► WaveRunner         one wave at a time
        │       ├─► PostStageFlow                      results → shop → stage select (or ending)
        │       └─► select_ending(...)                 final stage ending
        └─► build_stage_select(...)                    stage select logic (uses Progression; not yet called by the game loop)
```

## 3. Loading

### 3.1 Loading the database

```cpp
#include "data/content_database.h"

ContentDatabase db = load_content_database("Data");
```

Throws `DataError` on the first problem, naming the file and the key. Load order is fixed: waves, then wave pools, then stages. Each file can only refer to files loaded before it.

After the stages are read, `load_content_database` calls `check_start_and_final`, then `check_progression`. Both run on the complete stage map. `check_progression` is in the anonymous namespace of `content_database.cpp`, so it is not called from outside that file.

After loading, `db.stages`, `db.wave_pools`, `db.waves`, and `db.upgrades` are keyed by id.

### 3.2 Stage data types (`content/stage_def.h`)

```cpp
enum class Difficulty { Easy, Hard };
enum class Ending { Secret, Bad };

struct CutsceneTrigger {
    int after_wave;            // 1-based, counted in the stage's own sequence
    std::string cutscene_id;
};

struct StageVariant {
    Difficulty difficulty;
    std::string wave_pool_id;
    std::string boss_id;
    int min_waves;             // at least 2
    int max_waves;             // at least min_waves
    bool requires_no_continue; // true for hard
};

struct StageDef {
    std::string id;
    std::string name;
    std::string background;
    std::string image;         // optional stage picture; empty when absent
    bool is_start;
    bool is_final;
    std::string next_stage;    // id unlocked when this stage is cleared; empty on the final stage
    std::vector<StageVariant> variants;
    std::vector<CutsceneTrigger> cutscene_triggers;
    const StageVariant* variant(Difficulty d) const;   // nullptr if absent
};
```

Start and final stages have one variant. All other stages have two, one easy and one hard. The loader enforces this.

In JSON, `next_stage` is a stage id string on every stage except the final stage, which uses bare `null`. The loader turns `null` into an empty string.

### 3.3 Progression rules checked at load (`check_progression`)

- Every non-empty `next_stage` must name a stage that exists.
- Following `next_stage` from any stage must not loop.
- A stage not on the chain from the start stage gives a warning on stderr. It still loads, but it can never be unlocked.

A loop is an error even when the loop is not reachable from the start stage.

### 3.4 Wave pools (`content/wave_pool.h`)

```cpp
struct WavePoolEntry {
    std::string wave_id;
    std::map<Difficulty, int> weight;   // 0 = never picked at that difficulty
};

struct WavePool {
    std::string id;
    std::vector<WavePoolEntry> entries;
};
```

The wave's own `difficulty` field (1 to 5) controls ordering. A wave with difficulty 1 is an intro wave.

## 4. Choosing and running a stage

### 4.1 Stage progression (`run/progression.h`)

`Progression` decides which stages a run can reach and what the run has cleared. It does not hold stage content. It is owned by `Run`.

```cpp
enum class StageStatus { Locked, NotEnoughLives, Replay, Selectable };

class Progression {
public:
    explicit Progression(const ContentDatabase& db);   // unlocks the start stage

    const std::set<std::string>& unlocked() const;
    const std::set<std::string>& cleared() const;

    bool is_unlocked(const std::string& stage_id) const;
    bool is_replay(const std::string& stage_id) const;     // cleared earlier in this run

    // Locked: not unlocked. NotEnoughLives: a replay with fewer than 2 lives.
    // Replay: cleared, with enough lives. Selectable: unlocked and not cleared.
    StageStatus stage_status(const std::string& stage_id, int lives) const;

    // True for Selectable and Replay.
    bool can_start(const std::string& stage_id, int lives) const;

    // Records the clear, unlocks next_stage, and stores the difficulty played.
    // Throws std::logic_error if the stage was never unlocked.
    void on_stage_cleared(const StageDef& stage, Difficulty played);

    std::optional<Difficulty> last_cleared_difficulty() const;
};
```

Rules:

- The start stage is unlocked when the run begins.
- Clearing a stage unlocks its `next_stage`. Clearing the final stage unlocks nothing.
- A stage is a replay once it is in `cleared()`. A replay costs one life.
- A replay is blocked when it would leave no lives. The check is `lives >= 2`.
- `last_cleared_difficulty()` is the difficulty of the most recent clear, replays included. It is empty before the first clear.
- A replay does not unlock anything new. It can change `last_cleared_difficulty()`.
- `stage_status` covers progression only. The continue lock belongs to the run and is applied by stage select (section 4.6).

`Progression` does not touch lives. `Run` takes the life.

### 4.2 Run integration (`run/run.h`)

```cpp
Run run(player, db);                 // creates Progression from db
```

```cpp
bool Run::begin_stage(const std::string& stage_id);
void Run::on_stage_cleared(const StageDef& stage, Difficulty played);
Progression& Run::progression();
const Progression& Run::progression() const;
```

- `begin_stage` calls `can_start` with the player's current lives. If it returns false, nothing changes and the caller must not start the stage. If the stage is a replay, it calls `player.take_hit()` to take the life. It returns true when the stage may start.
- `on_stage_cleared` is the single clear hookup. Both a boss at 0 HP and a boss timeout must call it, once per visit.
- `take_hit()` is used for the replay cost. If it later causes invulnerability or hit effects, add `Player::spend_life()` and use it here.

The run's `bought` set and `rebuild_inventory()` are unchanged (section 7).

### 4.3 Stage plan (`run/stage_plan.h`)

```cpp
StagePlan build_stage_plan(const StageDef& stage, Difficulty difficulty,
                           const WavePool& pool,
                           const std::map<std::string, WaveDef>& waves,
                           Rng& rng);
```

- `pool` must be the pool named by the variant. Pass `db.wave_pools.at(stage.variant(difficulty)->wave_pool_id)`. A mismatch throws `DataError`.
- Draws a wave count from `[min_waves, max_waves]`, then selects waves with `select_waves`.
- The result is fixed for the visit. Build it once, before the stage starts.

```cpp
struct StagePlan {
    std::string stage_id;
    Difficulty difficulty;
    std::string boss_id;
    std::vector<PlannedWave> waves;       // position is 1-based
    std::vector<CutsceneTrigger> triggers;
};
```

The plan must outlive the `StageRunner` built from it.

### 4.4 Wave selection (`content/wave_pool.h`)

`select_waves(pool, difficulty, count, waves, rng)` works like this:

1. Keeps entries with weight above 0 at the difficulty.
2. Draws two intro waves (difficulty 1) by weight, without replacement.
3. Draws the remaining `count − 2` from everything still eligible, without replacement.
4. Sorts by wave difficulty, ascending, with a stable sort.

The result always starts with two difficulty-1 waves, and no wave appears twice. Throws `DataError` if `count < 2`, if there are too few eligible waves, or if there are fewer than two intro waves.

### 4.5 Stage runner (`run/stage_runner.h`)

```cpp
StageRunner runner(plan, db);               // plan and db must outlive the runner
StageEvent ev = runner.next();              // first event: StartWave
```

```cpp
enum class StageEventKind { StartWave, StartBoss, Complete };
struct StageEvent { StageEventKind kind; std::string id; };  // wave id, boss id, or empty
```

The stage runner is driven one frame at a time. `play_state.cpp` (section 4.7) is the reference loop. The sketch below shows the event sequence.

```cpp
StageEvent ev = runner.next();

while (true) {
    if (ev.kind == StageEventKind::StartWave) {
        while (!runner.wave_ended()) {
            std::vector<std::string> cutscenes = runner.tick(world);
            for (const std::string& id : cutscenes) cutscene_queue.push(id);
        }
        ev = runner.next();
    }
    else if (ev.kind == StageEventKind::StartBoss) {
        runner.on_boss_defeated();   // placeholder until the boss fight exists
        ev = runner.next();          // Complete
    }
    else {
        break;                       // Complete
    }
}
```

Behavior to rely on:

- `tick` throws `std::logic_error` if no wave is running or if the wave has already ended. Stop calling it when `wave_ended()` is true.
- `tick` returns cutscene ids only on the frame a wave ends cleared, and only for triggers with `after_wave` equal to that wave's position. A timed-out wave returns none. (Design change pending: timed-out waves should also return their cutscenes. See section 10.)
- `wave_ended()` is true for both a clear and a timeout. `wave_cleared()` tells them apart.
- `next()` throws if the current wave is still running, or if the boss has started but not been defeated.
- `on_boss_defeated()` throws if the boss has not started.
- `shots()` and `pattern_starts()` return empty vectors when no wave is running.
- `enemies()` throws `std::logic_error` when no wave is running.

Wave clearing comes from `WaveRunner` (`gameplay/wave_runner.h`). `cleared()` is true when every spawn has been made and no enemies remain. `finished()` is true at the timeout or when cleared.

### 4.6 Stage select (`run/stage_select.h`, `run/stage_select.cpp`)

This is the stage select logic. It holds no drawing and no raylib. `play_state` owns its state and calls it (section 4.7). Only Run mode is wired. Practice is not built.

```cpp
enum class SelectMode { Run, Practice };
enum class FrameStatus { Selectable, Replay, NotEnoughLives, Locked, Practice };
enum class CursorMove { Left, Right, Up, Down };

// The clear that just happened. Its frame is where the line on screen starts.
struct LastClear {
    std::string stage_id;
    Difficulty played;
};

struct StageFrame {
    std::string stage_id;
    Difficulty difficulty;      // the variant this frame stands for
    FrameStatus status;
    std::string reason;         // shown in the status box when blocked; empty otherwise
    std::size_t column;         // 0 is the start stage
    bool is_start;
    bool is_final;

    bool is_large() const;      // start and final stages
    bool enterable() const;     // Selectable, Replay, or Practice
};

struct StageSelectState {
    std::vector<StageFrame> frames;      // column by column; within a column, hard above easy
    std::size_t column_count = 0;
    std::size_t cursor = 0;              // index into frames
    std::optional<LastClear> last_clear;
    std::optional<std::size_t> from;     // frame of last_clear; empty when nothing is cleared
};

StageSelectState build_stage_select(const ContentDatabase& db,
                                    const Progression& progression,
                                    SelectMode mode,
                                    int lives,
                                    bool hard_locked,
                                    const std::optional<LastClear>& last_clear);

void move_cursor(StageSelectState& s, CursorMove d);
std::optional<Difficulty> line_difficulty(const StageSelectState& s);
std::string status_text(const StageSelectState& s);
```

Building the state:

```cpp
std::optional<LastClear> last_clear;               // nullopt before the first clear
if (cleared) last_clear = LastClear{stage_id, played};

StageSelectState state = build_stage_select(db, run.progression(),
                                            SelectMode::Run, lives,
                                            run.hard_locked(), last_clear);
```

Pass `nullopt` for `last_clear` in Practice mode, and before any clear.

**Frames.**

- The chain is walked from the start stage by `next_stage`, so the order is the chain, not the id order.
- The start stage and the final stage each have one large frame, using their only variant.
- Every other stage has two frames, hard above easy.
- The `frames` vector is ordered column by column.
- A broken chain (missing `next_stage`, a loop, or a stage with no variant) throws `std::logic_error`.

**Status (Run mode).** Applied in this order, and the first match wins:

| Check | Status | Reason |
|---|---|---|
| Stage is not unlocked | `Locked` | "Not reached yet" |
| Variant has `requires_no_continue` and `hard_locked` is true | `Locked` | "Continue used this run" |
| Replay with fewer than 2 lives | `NotEnoughLives` | "Not enough lives" |
| Cleared stage with enough lives | `Replay` | none |
| Otherwise | `Selectable` | none |

**Status (Practice mode).** Every frame is `Practice`. No checks apply, including the continue lock.

**Cursor.**

- On build, the cursor goes to the first frame whose status is `Selectable` or `Practice`. If there is none, it goes to frame 0.
- `move_cursor` with `Left` or `Right` moves to the neighbouring column. It keeps the current difficulty row when that frame exists, and otherwise takes the first frame in the column. It does nothing at the ends of the chain.
- `move_cursor` with `Up` or `Down` switches between hard and easy in the same column. Large frames ignore it.
- Locked frames can be reached by the cursor. The caller checks `enterable()` before starting a stage.

**Line.**

- The line runs from `from` (the cleared frame) to the cursor frame. Only one line is drawn.
- `line_difficulty` gives its colour. The cursor frame's difficulty decides the colour (red for hard, blue for easy). On the final stage, the colour is the difficulty played before it, which is `last_clear->played`.
- `line_difficulty` returns nothing when there is no `from`. The caller draws no line.

**Status box.** `status_text` returns the cursor frame's reason when it is blocked, and "Stage unlocked" otherwise. The box always shows the reason for the frame under the cursor.

**Enter.** The caller checks `enterable()`. A replay shows a warning that it costs one life, and starts only after confirmation. Escape in Run mode asks for confirmation before returning to the title. Practice asks the same.

### 4.7 Game loop (`gameplay/play_state.h`, `gameplay/play_state.cpp`)

`PlayState` holds everything for one run. It is created when the title screen starts a run and reset when the run returns to the title.

```cpp
enum class RunStep { StageSelect, Stage, Results, Shop, Ending, Over };

struct PlayState {
    explicit PlayState(const ContentDatabase& db);
    const ContentDatabase& db;
    BulletTracker player_tracker;
    BulletTracker enemy_tracker;
    PatternRuntime patterns{100};
    Player player;
    Run run;
    Rng rng = Rng::from_device();

    RunStep step = RunStep::StageSelect;
    std::string stage_id;
    Difficulty difficulty;
    std::optional<StagePlan> plan;
    std::optional<StageRunner> stage;
    std::optional<PostStageFlow> post;

    // Stage select. Engaged while step == StageSelect.
    std::optional<StageSelectState> select;
    Dialog dialog = Dialog::None;            // None, ConfirmReplay, or ConfirmExit

    // The stage just cleared. The stage select line starts here.
    std::optional<LastClear> last_clear;

    std::optional<Ending> ending;
};

void confirm(PlayState& s);                                   // Enter on non-stage screens
void update_stage(PlayState& s, const PlayerInput& input, double dt);   // one frame of gameplay
```

Member order matters. The constructor initializes `db`, `player_tracker`, `enemy_tracker`, `player`, and `run` in that order. The ship is hardcoded to `"fighter_jet"` and gets its starting weapon from the ship data.

**Stage start (internal `start_stage`):**

1. Looks up the stage and variant. Returns if the variant is missing.
2. Calls `run.begin_stage(id)`. Returns if the run refuses. A replay takes its life here.
3. Clears the previous visit's state: stage, plan, post-stage flow, both bullet trackers, and the pattern runtime.
4. Builds the plan and the stage runner.
5. Sets `step = Stage` and calls `stage->next()` to start the first wave.

**Frame update (`update_stage`, called only while `step == Stage`):**

1. Moves the player and updates shooting.
2. If the current wave has already ended, advances to the next event (`advance_after_wave`) and returns.
3. Calls `stage->tick(world)`. If the tick ended the wave, returns. This frame's shots and pattern starts are dropped.
4. Starts patterns requested this frame, skipping any whose owner has died.
5. Spawns enemy bullets from the stage's shots, and moves both trackers.
6. Resolves player bullets against enemies, then sweeps the dead.
7. Updates patterns, passing a callback that checks enemy handles.
8. Resolves enemy bullets against the player.

**After a wave (`advance_after_wave`):**

- Calls `stage->next()`. For a boss event, calls `on_boss_defeated()` at once (placeholder), then `next()` again.
- On `Complete`, calls `finish_stage`.

**Clear (`finish_stage`):**

1. If the stage is final, reads `run.progression().last_cleared_difficulty()` before the clear. Throws `std::logic_error` if it is empty.
2. Calls `run.on_stage_cleared(stage, difficulty)`. This is the single clear hookup.
3. If the stage is final, sets `ending = select_ending(source, /*one_credit=*/true)`.
4. Resets the stage and plan, creates `PostStageFlow(stage.is_final, false)`, and syncs `step`.

The ending uses the difficulty read in step 1, because the clear in step 2 overwrites it.

`finish_stage` sets `last_clear` after step 2, so the stage select line starts at the stage just cleared.

**Screen steps:**

| Step | Drawn by | Enter does |
|---|---|---|
| `StageSelect` | `draw_stage_select` (`render/stage_select_render`). Not yet called from `main` | Handled by `stage_select_input` (arrows, Enter, Escape). Do not also call `confirm` |
| `Stage` | Playfield, HUD, ship, bullets, enemies | Nothing. Input is read every frame |
| `Results` | Placeholder | `post->advance()` |
| `Shop` | Placeholder | `post->advance()`. Nothing can be bought |
| `Ending` | Placeholder with the ending name | `post->advance()` |
| `Over` | Nothing | Main returns to the title screen |

`choose_next_stage` has been removed. Stage select works like this:

- The constructor calls `open_stage_select`, so a new run starts on stage select.
- `finish_stage` sets `last_clear`. When the post-stage flow reaches `StageSelect`, `sync_step` calls `open_stage_select` again, so the screen rebuilds with the new line.
- `stage_select_input(s, move, enter, escape)` runs once per frame on the StageSelect step. Arrow keys and WASD move the cursor. Enter on an enterable frame starts it. Enter on a Replay frame opens `ConfirmReplay`. Escape opens `ConfirmExit`.
- While a dialog is open, Enter means yes and Escape means no, and moves are ignored. `ConfirmExit` with yes sets the step to `Over`, which returns to the title.
- A blocked frame does nothing when entered. The status box shows its reason.
- `start_stage` clears `select` and `dialog`. `enter_selected_frame` and `answer_dialog` copy the frame's id and difficulty before calling it.

### 4.8 Main loop (`main.cpp`)

`main` holds `Screen { Title, Run }` and an `std::optional<PlayState>`.

- On the title screen, Enter or clicking the button calls `play.emplace(db)` and switches to `Run`.
- On `Run`, the step decides the action: `Stage` reads the keyboard and calls `update_stage`. `Over` destroys the run and returns to the title. Any other step calls `confirm` on Enter.
- Drawing follows the same switch. `Stage` draws the playfield. Enemies are drawn only while a wave is running. The other steps draw placeholder text.
- A Practice button on the title screen is planned (section 10). It is not built.

## 5. Shop (`content/upgrades.h`, `run/shop.h`)

```cpp
using UpgradePool = std::map<std::string, UpgradeDef>;

UpgradePool placeholder_upgrade_pool();    // one blank upgrade, id "placeholder"
std::vector<UpgradeDef> roll_shop(const UpgradePool& pool,
                                  const std::set<std::string>& owned,
                                  int count, Rng& rng);
```

`roll_shop` returns up to `count` distinct upgrades whose ids are not in `owned`. It draws uniformly. It returns fewer than `count` when fewer are available, and throws `DataError` if `count` is negative.

```cpp
Shop shop(db.upgrades, run, db.tuning.shop_size, rng);

const std::vector<UpgradeDef>& offers = shop.items();
bool ok = shop.can_buy(index, run);
bool bought = shop.buy(index, run);   // one purchase per visit
shop.leave();                         // ends the visit
bool done = shop.finished();
```

- The offer is rolled once, in the constructor.
- `can_buy` is false after a purchase, after leaving, for an out-of-range index, for an id already in `run.bought`, or when `run.currency()` is below the price.
- `buy` calls `run.buy` and marks the visit as purchased only if that succeeds.

The game loop does not yet create a `Shop`. The shop step is a placeholder.

## 6. After a stage (`run/post_stage.h`)

```cpp
PostStageFlow flow(is_final, practice);
PostStageStep step = flow.current();   // Results
flow.advance();                        // move to the next step
```

| Mode | Stage | Order |
|---|---|---|
| Real run | Non-final | Results → Shop → StageSelect → Done |
| Real run | Final | Results → Ending → Done |
| Practice | Non-final | Results → StageSelect → Done |
| Practice | Final | Results → Ending → StageSelect → Done |

`PostStageStep` values: `Results`, `Shop`, `StageSelect`, `Ending`, `Done`.

`advance()` throws `std::logic_error` when called after `Done`. The game loop creates the flow when the stage runner returns `Complete`, and `sync_step` maps the current step to a `RunStep`.

### 6.1 Endings (`content/stage_def.h`)

```cpp
Ending select_ending(Difficulty source_difficulty, bool one_credit);
```

- `source_difficulty` is the difficulty of the variant played in the stage before the final stage. The game loop gets it from `run.progression().last_cleared_difficulty()`, read before the final clear.
- `one_credit` is true only when the whole run used no continues.
- Returns `Secret` when the source was hard and `one_credit` is true. Otherwise `Bad`.
- Practice always passes `one_credit = false`.

The game loop passes `one_credit = true` for now, because the continue system does not exist. Until continues are built, a hard-sourced run always gets the secret ending, even if it used continues. This is a known deviation from the design, recorded in section 10.

## 7. Run and inventory (`run/run.h`, `gameplay/player.h`)

```cpp
Run run(player, db);        // refers to both; the caller keeps them alive
```

- `run.bought` is the set of purchased upgrade ids. It is the saved record.
- `run.currency()` returns 0. Currency is not built.
- `run.buy(upgrade)` returns false if already bought. Otherwise it calls `player.add_upgrade(upgrade, db)`, then records the id. Currency is not subtracted yet.
- `run.rebuild_inventory()` applies every bought upgrade to the player again. Use it after resuming a suspended run, on a freshly constructed `Player`. The starting weapon is the caller's job, and the function does not remove weapons.
- `run.begin_stage` and `run.on_stage_cleared` are described in section 4.2.

`Player::add_upgrade(const UpgradeDef&, const ContentDatabase&)` applies each effect. Only `grant_weapon` is handled, through `add_weapon`. Stat changes, specials, extra levels, and lives are TODOs.

Bought ids are stored in a `std::set`, so `rebuild_inventory` adds weapons in id order, not purchase order. If firing order matters, the record must become a vector.

## 8. Bullet and pattern clearing

- `BulletTracker::clear()` removes every bullet. `failed_spawns()` is kept, so the count covers the whole run.
- `PatternRuntime::clear()` removes every active instance. Bullets already fired are not removed by this call. `failed_starts()` is kept.

The game loop calls both when a stage starts, so a new stage does not inherit the last stage's bullets.

## 9. Random numbers and save helpers

### 9.1 Random numbers (`util/rng.h`)

```cpp
Rng rng(seed);              // repeatable
Rng rng = Rng::from_device();   // normal play
int n = rng.uniform_int(lo, hi);       // both ends included; throws if lo > hi
double r = rng.uniform_real(lo, hi);   // lo included, hi excluded
```

Pass one `Rng` through the stage. Do not use `std::rand`. `PlayState` owns the run's `Rng`.

### 9.2 Save helpers (`run/save.h`, `run/save.cpp`)

```cpp
void write_text_atomic(const std::string& path, const std::string& text);
```

- Writes to `path + ".tmp"`, then renames it over `path`.
- Throws `DataError` if the temp file cannot be opened, if the write fails on close, or if the rename fails. On failure the file at `path` is unchanged, and the temp file is removed.

No profile data is saved yet. `load_profile` and `save_profile` were removed along with `ProfileProgress`. Suspend and high scores, when they are built, will use this helper.

## 10. Known risks, gaps, and deviations

- **Stage select is not called from `main.cpp`.** `play_state` owns its state and input handling. `main.cpp` must call `read_cursor_move()` and `stage_select_input` each frame on the StageSelect step, and `draw_stage_select` when drawing that step.
- **Stage select has no drawing.** The layout, lines, status box, and confirmation dialogs are not written. Drawing needs `render/layout.h` and the palette.
- **Stage select has no tests.**
- **Stage select dialogs are not drawn.** The replay warning and the exit confirmation have no renderer yet. `main.cpp` must draw them from `PlayState::dialog`.
- **Removed profile API.** `ProfileProgress`, `record_entered`, `load_profile`, and `save_profile` are gone. Any caller in `main.cpp` or `play_state.cpp` will fail to build until it is updated. Those files are not yet reviewed against the change.
- **Practice entry is not built.** Practice is planned as a separate title button, and it is on the to-be-added list.
- **Continue lock is always off.** `hard_locked` comes from the run, which is always false until continues exist.
- **Timed-out waves do not return cutscenes.** The design says they should. `StageRunner::tick` must return cutscene ids for timed-out waves too. Change pending.
- **Endings ignore continues.** `one_credit` is always `true`, so a hard-sourced run with continues gets the secret ending. The design requires a 1CC. Change pending when continues exist.
- **Lives at zero do not end the run.** The player keeps playing at 0 lives. The game loop needs a run-over check.
- **Replay cost uses `take_hit()`.** If `take_hit` gains side effects, add `Player::spend_life()`.
- **Progression is not saved.** `unlocked`, `cleared`, and `last_cleared` are lost on suspend and resume. Save and resume code is not written.
- **Progression has no tests.** Planned checks: the start stage is unlocked at construction; clearing unlocks `next_stage`; clearing the final stage unlocks nothing; a replay at one life is blocked and at two is allowed; a replay unlocks nothing new; clearing an unlocked-only-later stage throws; `last_clear_difficulty` follows the latest clear; `stage_status` returns each of its four values in the right case.
- **Boss is a placeholder.** The game loop counts the boss as defeated when the waves run out. The clear rule (0 HP or timeout) is not yet tied to a boss fight.
- **Shop cannot buy.** The shop step only advances.
- **Results and ending screens are text placeholders.**
- **Wave end frame.** When a wave ends mid-tick, that frame's shots and pattern starts are dropped.
- **Overflow in wave selection.** `draw_weighted` totals weights in an `int`. Very large weights overflow it. The loader does not cap weights yet. Planned fix: a cap in the loader, plus a 64-bit total.
- **Bosses and cutscenes are not validated.** `boss` and `cutscene` ids in stage data are stored without checks, because those maps do not exist yet. A typo passes load and fails when the boss or cutscene is used.
- **Background paths are not checked.**
- **`Run::buy` gives items without charging.** Until currency exists, any item priced above 0 is unaffordable, and the placeholder upgrade (price 0, no effects) can be bought with no visible result.
- **Stage ordering.** Stage select follows the `next_stage` chain, so id order does not matter for it. `choose_next_stage` still uses the order of the map, which is alphabetical by id. Zero-padded ids such as `stage_01` keep that order predictable until it is replaced.
- **`WaveRunner::cleared()`.** Must exist in `wave_runner.h` and `wave_runner.cpp` for `StageRunner` to compile.
- **Lifetimes.** `Run` refers to `Player`. `PlayState` holds both, so the caller keeps only the `PlayState` alive. `StageRunner` refers to its `StagePlan`, which is held in `PlayState::plan`.
- **Ship is hardcoded.** `PlayState` always uses `"fighter_jet"` until ship selection exists.

## 11. Change log

- Progression: added `StageStatus` and `stage_status`. `can_start` now uses it. Added `#pragma once`.
- Stage select: replaced the `ProfileProgress` version with the chain-based logic in section 4.6. Removed `ProfileProgress` and `record_entered`.
- Save: removed `load_profile` and `save_profile`. Added `write_text_atomic`, which checks the stream and removes the temp file on failure.
- Practice entry and the stage image field are recorded as pending.
- Play state: stage select is wired in. `stage_select_input` handles arrows, Enter, Escape, and the replay and exit dialogs. `finish_stage` sets `last_clear`. `choose_next_stage` is removed.
