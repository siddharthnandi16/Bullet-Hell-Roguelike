# Stage Design Guide

For designers. This explains how stages are built from data files, what the rules are, and what to check before testing. You don't need to write code to use it.

The exact field names and types are in `Data_Files_and_Loader_Reference.md`. This guide explains what they mean.

## 1. The big picture

A run is a sequence of stages. Each stage is a fixed set of waves, followed by a boss. The waves are picked at random each visit, from a pool you define, so no two visits are identical.

A stage is built from four kinds of file:

| File | What it holds |
|---|---|
| `waves/*.json` | One wave: its enemies, when they appear, and how long the wave lasts |
| `wave_pools/*.json` | The waves a stage can draw from, with a weight for each difficulty |
| `stages/*.json` | The stage: its variants, its cutscene points, and whether it is the start or final stage |
| `cutscenes/*.json` | Text scenes played at set points. Not built yet |

## 2. Stages

There are three kinds of stage.

- **Start stage.** Exactly one. This is stage 1. It has one variant.
- **Final stage.** Exactly one. Its boss is followed by the ending instead of the shop. It has one variant.
- **Normal stage.** Everything else. It has two variants, one easy and one hard.

A stage that breaks these counts will not load.

Every stage also has a `next_stage` field. It names the stage unlocked when this one is cleared. The final stage uses bare `null`, with no quotation marks.

```json
{
  "id": "stage_01",
  "name": "Placeholder Start",
  "background": "backgrounds/placeholder.png",
  "is_start": true,
  "is_final": false,
  "next_stage": "stage_02",
  "variants": [
    {
      "difficulty": "easy",
      "wave_pool": "placeholder_pool",
      "boss": "placeholder_boss",
      "min_waves": 2,
      "max_waves": 2,
      "requires_no_continue": false
    }
  ],
  "cutscene_triggers": []
}
```

### 2.1 Variants

Each variant is one way to play the stage. It names:

- **Difficulty:** easy or hard.
- **Wave pool:** the pool to draw waves from.
- **Boss:** the boss fought at the end. Bosses are not built yet, so this name is stored but not checked.
- **Wave count range:** `min_waves` to `max_waves`. Each visit draws a number in this range. `min_waves` must be at least 2.
- **Requires no continue:** must be `yes` for hard and `no` for easy. Hard variants can only be played in a run that has used no continues.

### 2.2 Progression

- The start stage is unlocked at the start of every run.
- Clearing a stage unlocks its `next_stage` for the rest of the run. Unlocks are not kept after the run ends.
- Both difficulty variants of a stage unlock the same next stage. Difficulty changes the waves and the hard lock, not the path.
- The stages must form one chain from the start stage to the final stage.
- A loop of stages is an error and the game will not load.
- A stage that the chain never reaches is a warning. The game still loads, but that stage can never be unlocked.
- The final stage must use `null`. Every other stage must name a real stage.

### 2.3 Clearing a stage

A stage is cleared when its boss is finished, in either of two ways:

- The boss's health reaches 0.
- The boss's timer runs out.

Both count as a clear. A clear unlocks the next stage and leads on to the post-stage screens (section 7).

- A run that ends without a clear unlocks nothing.
- A clear in practice mode unlocks nothing.

## 3. Waves

Each wave file has a **difficulty** from 1 to 5. This is about the wave itself, not the stage.

- **Difficulty 1 means an intro wave.** It has only one kind of threat and introduces new enemies.
- Difficulties 2 to 5 get harder in order.

Waves are played in order of difficulty. A stage starts with two intro waves, then mixes in harder waves. So a player always meets new enemies gently before the difficulty rises.

## 4. Wave pools

A wave pool is the list of waves a stage can use, with a weight for each difficulty.

- **Weight** controls how likely a wave is to be picked. A higher weight means more likely.
- **Weight 0** means the wave is never picked at that difficulty. Use this to keep a wave out of easy, for example.
- **No repeats.** The same wave cannot appear twice in one visit.

Each pool must have **at least two intro waves** (difficulty 1) with weight above 0 on **both** easy and hard. Otherwise the pool won't load. This is what guarantees the two opening intro waves.

Each variant's `max_waves` must not be more than the number of waves in its pool with weight above 0 at that difficulty.

### 4.1 Example

A pool with two intro waves and two harder waves:

| Wave | Difficulty | Easy weight | Hard weight |
|---|---|---|---|
| `drones_single` | 1 (intro) | 1 | 1 |
| `turrets_single` | 1 (intro) | 1 | 1 |
| `drones_and_turrets` | 2 | 2 | 1 |
| `siren_swarm` | 3 | 0 | 3 |

In this pool, `siren_swarm` never appears on easy. On hard it is the most likely hard-only wave. Easy visits use only the first three waves.

For a hard variant with 14 to 20 waves, this pool has only four entries, so it would fail the rule that `max_waves` must not exceed the number of eligible waves. Add more waves to the pool before using it that way.

## 5. Cutscene points

A stage can list cutscene points, each tied to a wave number:

```
{ "after_wave": 3, "cutscene": "siren_intro" }
```

- The cutscene plays at the **end of wave 3**, counted in this visit's sequence.
- It plays whether wave 3 was cleared or ran out of time.
- The point must be between 1 and the shortest `min_waves` of the stage's variants. This guarantees the point is reached on every visit.
- Gameplay pauses while the cutscene plays. The next wave starts after it ends.
- Cutscene ids are not checked yet, because cutscenes are not built.

## 6. Stage select

When the player picks a stage, the choices depend on the mode.

**Practice** (from the title screen): every stage and both difficulties are open. Practice never unlocks anything, and it never changes the run's progress.

**Real run:**

- The start stage is always open.
- Any other stage opens once the stage before it has been cleared in this run.
- Entering a stage does not open the next one. The stage must be cleared (section 2.3).
- Hard variants are greyed out with the reason "Continue used this run" once a continue has been used in this run.

## 7. After a stage

What the player sees after the boss depends on the stage and the mode.

| | Non-final stage | Final stage |
|---|---|---|
| **Real run** | Results, then shop, then stage select | Results, then the ending |
| **Practice** | Results, then stage select. No shop | Results, then the ending, then stage select |

## 8. Endings

There are two endings.

- **Secret ending:** the stage before the final stage was played on hard, **and** the whole run used no continues. This is called a 1CC (one credit clear).
- **Bad ending:** every other case.

Practice always shows the bad ending, because practice is not a run and cannot be a 1CC.

## 9. The shop

The shop opens after each non-final stage in a real run.

- It offers up to **8 upgrades**, chosen at random from all upgrades the run does not already own.
- The player can **buy one** upgrade per visit. The shop then closes.
- Items the player cannot afford are greyed out. Currency is not built yet, so for now only free items can be bought.
- Upgrades that were offered but not bought can appear again on a later visit.
- The shop has a **Leave** button. It also has a **Buy** button, which asks for confirmation before the purchase.

## 10. Checklist before testing a stage

**Waves**

- [ ] Every wave has a difficulty from 1 to 5.
- [ ] Enemies used by the wave exist in `enemies.json`.
- [ ] The wave's timeout is long enough for its enemies to appear and be cleared.

**Pools**

- [ ] The pool lists at least two intro waves with weight above 0 on easy.
- [ ] The pool lists at least two intro waves with weight above 0 on hard.
- [ ] No wave is listed twice.
- [ ] Each variant's `max_waves` is not more than the eligible waves for that difficulty.

**Stages**

- [ ] Exactly one start stage and exactly one final stage exist in the whole game.
- [ ] Start and final stages have one variant. Other stages have one easy and one hard.
- [ ] Hard variants require no continue. Easy variants do not.
- [ ] `min_waves` is at least 2, and `max_waves` is at least `min_waves`.
- [ ] Every cutscene point is between 1 and the shortest `min_waves`.
- [ ] Every non-final stage has a `next_stage` that names a real stage.
- [ ] The final stage has `next_stage` set to bare `null`.
- [ ] Following `next_stage` from the start stage reaches the final stage with no loops.
- [ ] No stage is left unreachable from the start stage. The game warns if one is.
- [ ] Every boss id and cutscene id is spelled correctly. These are not checked yet.

## 11. Common errors

The game reports the file and the key that caused each error. These are the ones to expect.

| Message contains | Meaning | Fix |
|---|---|---|
| "needs at least two intro waves" | The pool has fewer than two difficulty-1 waves with weight above 0 on easy or hard | Add waves with difficulty 1 or raise their weights |
| "listed twice" | A wave appears twice in one pool | Remove the duplicate |
| "fewer waves with weight > 0 than max_waves" | `max_waves` is larger than the eligible waves | Lower `max_waves` or add waves |
| "must be at least 2" | `min_waves` is 1 or less | Set `min_waves` to 2 or more |
| "hard variants must require no continue" | A hard variant has `requires_no_continue` set to no | Set it to yes |
| "exactly one start stage" / "exactly one final stage" | The count of start or final stages is wrong | Mark exactly one of each |
| "start and final stages need exactly 1 variant" | A start or final stage has two variants | Keep one |
| "this stage needs exactly 2 variants" | A normal stage has one variant | Add the missing difficulty |
| "unknown wave" / "unknown wave pool" | An id is misspelled or the file is missing | Check the name and the file |
| "does not name a stage" | `next_stage` names a stage id that doesn't exist | Check the spelling, or create the stage |
| "only the final stage may have next_stage null" | A normal stage has `null` | Name the next stage |
| "the final stage must have next_stage null" | The final stage names another stage | Set it to bare `null` |
| "next_stage must not be empty" | `next_stage` is `""` | Name the next stage, or use `null` on the final stage |
| "progression loops back to" | Following `next_stage` returns to an earlier stage | Remove one link in the loop |
| Warning: "not on the progression" | A stage can never be unlocked | Point an earlier stage's `next_stage` at it, or remove it |

## 12. Not built yet

These affect what designers can test:

- **Bosses.** The boss id is stored, but no boss plays.
- **Cutscenes.** Cutscene points are stored, but nothing plays them.
- **Endings file.** The ending text is not loaded. The choice between secret and bad is made in code.
- **Continues.** No run can use one, so the hard lock never turns on.
- **Currency.** The shop cannot charge for items.
- **Shop screen.** Its layout is designed, but not drawn.
- **Saving progress.** Unlocks are part of the run's saved state. Run saving is designed but not written.
- **Map.** There is no route map screen. Stages are played in the order their `next_stage` links set.
