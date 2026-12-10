# Stage System: Technical Reference

For programmers. This covers the systems built for stages: loading, wave selection, running a stage, stage select, the screens after a stage, the shop, and the run's inventory. It explains how to call each function to run a stage from start to finish.

For the JSON field tables, see `Data_Files_and_Loader_Reference.md`. For the design rules in plain language, see `Stage_Design_Guide.md`.

Coordinates and sizes are in logic units. The playfield and shop screen are 384 × 448 units.

## 1. Status

| Area | State |
|---|---|
| Loading stages, wave pools, waves | Done (`data/content_database.cpp`) |
| Wave selection and ordering | Done (`content/wave_pool.cpp`) |
| Stage plan | Done (`run/stage_plan.cpp`) |
| Stage runner | Done (`run/stage_runner.cpp`) |
| Stage select | Done (`run/stage_select.cpp`) |
| Post-stage flow | Done (`run/post_stage.cpp`) |
| Stage endings rule | Done (`content/stage_def.cpp`). Not yet fed a real 1CC value |
| Shop offers and purchase logic | Done (`content/upgrades.cpp`, `run/shop.cpp`) |
| Run inventory from purchases | Done (`run/run.cpp`, `Player::add_upgrade`) |
| Shop screen (drawing and input) | Not written. Header designed, awaiting approval |
| Profile save and load | Designed, not written (`run/save.cpp`) |
| Currency | Not built. `Run::currency()` returns 0 |
| Continue system | Not built |
| Bosses (`BossFight`) | Not built. The stage hands off the boss id only |
| Cutscene queue | Not built. The stage returns cutscene ids only |
| `bosses/`, `cutscenes/`, `map.json`, `endings.json` | Not loaded |
| Roll weighting in the shop | Uniform. Ignores price and currency |

## 2. Data flow

```
Data/stages, Data/wave_pools, Data/waves
        │  load_content_database(dir)
        ▼
ContentDatabase  ── stages (map), wave_pools (map), waves (map), upgrades (map)
        │
        ├─► build_stage_select(...)          stage select screen
        ├─► build_stage_plan(...)            once per stage visit
        │       └─► StageRunner              runs waves, reports cutscenes
        │               └─► WaveRunner      one wave at a time
        ├─► PostStageFlow                    results → shop → stage select (or ending)
        │       └─► Shop ─► Run::buy ─► Player::add_upgrade
        └─► select_ending(...)               final stage ending
```

## 3. Loading

### 3.1 Loading the database

```cpp
#include "data/content_database.h"

ContentDatabase db = load_content_database("Data");
```

Throws `DataError` on the first problem, naming the file and the key. Load order is fixed: waves, then wave pools, then stages. Each file can only refer to files loaded before it.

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
    bool is_start;
    bool is_final;
    std::vector<StageVariant> variants;
    std::vector<CutsceneTrigger> cutscene_triggers;
    const StageVariant* variant(Difficulty d) const;   // nullptr if absent
};
```

Start and final stages have one variant. All other stages have two, one easy and one hard. The loader enforces this.

### 3.3 Wave pools (`content/wave_pool.h`)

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

### 4.1 Stage plan (`run/stage_plan.h`)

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

### 4.2 Wave selection (`content/wave_pool.h`)

`select_waves(pool, difficulty, count, waves, rng)` works like this:

1. Keeps entries with weight above 0 at the difficulty.
2. Draws two intro waves (difficulty 1) by weight, without replacement.
3. Draws the remaining `count − 2` from everything still eligible, without replacement.
4. Sorts by wave difficulty, ascending, with a stable sort.

The result always starts with two difficulty-1 waves, and no wave appears twice. Throws `DataError` if `count < 2`, if there are too few eligible waves, or if there are fewer than two intro waves.

### 4.3 Stage runner (`run/stage_runner.h`)

```cpp
StageRunner runner(plan, db);               // db must outlive the runner
StageEvent ev = runner.next();              // first event: StartWave
```

```cpp
enum class StageEventKind { StartWave, StartBoss, Complete };
struct StageEvent { StageEventKind kind; std::string id; };  // wave id, boss id, or empty
```

The game loop drives the runner. The loop below is the full sequence.

```cpp
StageEvent ev = runner.next();

while (true) {
    if (ev.kind == StageEventKind::StartWave) {
        // Play the wave one frame at a time.
        while (!runner.wave_ended()) {
            // Pause while cutscenes are playing: do not call tick.
            std::vector<std::string> cutscenes = runner.tick(world);
            for (const std::string& id : cutscenes) cutscene_queue.push(id);
            // ...draw runner.shots(), runner.pattern_starts(), runner.enemies()...
        }
        // The wave has ended. Play any queued cutscenes before the next wave.
        while (!cutscene_queue.empty()) { /* play, pause gameplay */ }
        ev = runner.next();
    }
    else if (ev.kind == StageEventKind::StartBoss) {
        // Boss fight is not built yet. When it ends in defeat:
        runner.on_boss_defeated();
        ev = runner.next();   // Complete
    }
    else {  // Complete
        break;
    }
}
```

Behavior to rely on:

- `tick` throws `std::logic_error` if no wave is running or if the wave has already ended. Stop calling it when `wave_ended()` is true.
- `tick` returns cutscene ids only on the frame a wave ends cleared, and only for triggers with `after_wave` equal to that wave's position. A timed-out wave returns none.
- `wave_ended()` is true for both a clear and a timeout. `wave_cleared()` tells them apart.
- `next()` throws if the current wave is still running, or if the boss has started but not been defeated.
- `on_boss_defeated()` throws if the boss has not started.
- `shots()` and `pattern_starts()` return empty vectors when no wave is running.
- `enemies()` throws `std::logic_error` when no wave is running.

Wave clearing comes from `WaveRunner` (`gameplay/wave_runner.h`). `cleared()` is true when every spawn has been made and no enemies remain. `finished()` is true at the timeout or when cleared.

## 5. Stage select (`run/stage_select.h`)

```cpp
enum class SelectMode { Practice, Run };

struct ProfileProgress {
    std::set<std::string> entered_stages;
};

struct StageEntry {
    std::string stage_id;
    Difficulty difficulty;
    bool selectable;
    std::string reason;   // empty when selectable
};

std::vector<StageEntry> build_stage_select(const std::vector<StageDef>& stages,
                                           SelectMode mode,
                                           const ProfileProgress& progress,
                                           bool run_hard_locked);

void record_entered(ProfileProgress& progress, const std::string& stage_id);
```

Build the stage list from the database when the screen opens:

```cpp
std::vector<StageDef> list;
list.reserve(db.stages.size());
for (const auto& [id, stage] : db.stages) list.push_back(stage);
auto entries = build_stage_select(list, mode, progress, run.hard_locked());
```

Rules:

- **Practice:** every variant is selectable, with no reason. The hard lock and reach rules are ignored.
- **Run:** a stage is reachable if it is the start stage or its id is in `entered_stages`. Unreachable entries have the reason "Not reached yet". A hard variant with `run_hard_locked` true has the reason "Continue used this run". Reach takes priority over the lock.
- Entries follow the order of the vector passed in, then the variant order.
- `record_entered` must only be called in a real run. The function does not check the mode.

The hard lock value comes from the run. The run must set it once any continue is used. The continue system is not built yet.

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

`advance()` throws `std::logic_error` when called after `Done`. Create the flow when `StageRunner` returns `Complete`.

`Done` means the post-stage screens are finished. In a real run, the game then continues with the stage select choice, or returns to the title screen after a final stage. `StageSelect` does not yet record the player's choice, so the caller must track it.

### 6.1 Endings (`content/stage_def.h`)

```cpp
Ending select_ending(Difficulty source_difficulty, bool one_credit);
```

- `source_difficulty` is the difficulty of the variant played in the stage before the final stage.
- `one_credit` is true only when the whole run used no continues.
- Returns `Secret` when the source was hard and `one_credit` is true. Otherwise `Bad`.
- Practice always passes `one_credit = false`.

Until the continue system exists, the caller has no real value for `one_credit`, so it must pass `false`.

## 7. Shop (`content/upgrades.h`, `run/shop.h`)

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

## 8. Run and inventory (`run/run.h`, `gameplay/player.h`)

```cpp
Run run(player, db);        // refers to both; the caller keeps them alive
```

- `run.bought` is the set of purchased upgrade ids. It is the saved record.
- `run.currency()` returns 0. Currency is not built.
- `run.buy(upgrade)` returns false if already bought. Otherwise it calls `player.add_upgrade(upgrade, db)`, then records the id. Currency is not subtracted yet.
- `run.rebuild_inventory()` applies every bought upgrade to the player again. Use it after resuming a suspended run, on a freshly constructed `Player`. The starting weapon is the caller's job, and the function does not remove weapons.

`Player::add_upgrade(const UpgradeDef&, const ContentDatabase&)` applies each effect. Only `grant_weapon` is handled, through `add_weapon`. Stat changes, specials, extra levels, and lives are TODOs.

Bought ids are stored in a `std::set`, so `rebuild_inventory` adds weapons in id order, not purchase order. If firing order matters, the record must become a vector.

## 9. Random numbers (`util/rng.h`)

```cpp
Rng rng(seed);              // repeatable
Rng rng = Rng::from_device();   // normal play
int n = rng.uniform_int(lo, hi);       // both ends included; throws if lo > hi
double r = rng.uniform_real(lo, hi);   // lo included, hi excluded
```

Pass one `Rng` through the stage. Do not use `std::rand`.

## 10. Known risks and gaps

- **Overflow in wave selection.** `draw_weighted` totals weights in an `int`. Very large weights overflow it. The loader does not cap weights yet. Planned fix: a cap in the loader, plus a 64-bit total.
- **Bosses and cutscenes are not validated.** `boss` and `cutscene` ids in stage data are stored without checks, because those maps do not exist yet. A typo passes load and fails when the boss or cutscene is used.
- **Background paths are not checked.**
- **`Run::buy` gives items without charging.** Until currency exists, any item priced above 0 is unaffordable, and the placeholder upgrade (price 0, no effects) can be bought with no visible result.
- **Stage ids and ordering.** Stage select uses the order of the vector it is given. The caller builds that vector from a map, so the order is alphabetical by id. Use zero-padded ids such as `stage_01`.
- **`stage_loader.h` is superseded.** Its functions now live in `content_database.cpp`. Delete the header and its `.cpp`.
- **`WaveRunner::cleared()`.** Must exist in `wave_runner.h` and `wave_runner.cpp` for `StageRunner` to compile.
- **`Run` refers to `Player`.** The caller must keep the player alive for the whole run.
