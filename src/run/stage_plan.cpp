#include "run/stage_plan.h"
#include "data/content_database.h"   // WaveDef: needed to use the waves map
#include "data/json_loader.h"        // DataError
#include "util/rng.h"               // Rng (used through pick_wave_count and select_waves)
StagePlan build_stage_plan(const StageDef& stage, Difficulty difficulty,
                           const WavePool& pool,
                           const std::map<std::string, WaveDef>& waves,
                           Rng& rng) {
    const StageVariant* variant = stage.variant(difficulty);
    if (!variant)
        throw DataError("stage '" + stage.id + "' has no variant at this difficulty");

    if (pool.id != variant->wave_pool_id)
        throw DataError("stage '" + stage.id + "': given pool '" + pool.id +
                        "' but the variant uses '" + variant->wave_pool_id + "'");

    const int count = pick_wave_count(*variant, rng);
    const std::vector<std::string> ids = select_waves(pool, difficulty, count, waves, rng);

    StagePlan plan;
    plan.stage_id = stage.id;
    plan.difficulty = difficulty;
    plan.boss_id = variant->boss_id;
    plan.triggers = stage.cutscene_triggers;

    plan.waves.reserve(ids.size());
    for (std::size_t i = 0; i < ids.size(); ++i) {
        PlannedWave pw;
        pw.position = static_cast<int>(i) + 1;
        pw.wave_id = ids[i];
        plan.waves.push_back(std::move(pw));
    }
    return plan;
}
