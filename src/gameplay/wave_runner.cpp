#include "wave_runner.h"
#include "enemy_fire.h"

void spawn_due_enemies(const WaveDef& wave, int frame, const ContentDatabase& db,
                       WaveCursor& cursor, EnemyPool& enemies) {
    while (cursor.next_spawn < wave.spawns.size() &&
           wave.spawns[cursor.next_spawn].start_frame <= frame) {
        const SpawnDef& spawn = wave.spawns[cursor.next_spawn];
        enemies.spawn(Enemy::from_spawn(spawn, db, cursor.next_owner_index++));
        ++cursor.next_spawn;
    }
}

bool all_spawns_made(const WaveDef& wave, const WaveCursor& cursor) {
    return cursor.next_spawn >= wave.spawns.size();
}

WaveRunner::WaveRunner(const WaveDef& wave, const ContentDatabase& db)
    : wave_(wave), db_(db) {}

void WaveRunner::tick(const ConditionContext& world) {
    shots_.clear();
    pattern_starts_.clear();
    spawn_due_enemies(wave_, wave_frame_, db_, cursor_, enemies_);
    update_enemies(enemies_, world, shots_, pattern_starts_);
    //Debug print to check that bullets are firing
    //std::fprintf(stderr, "shots this frame: %zu\n", shots_.size());
    ++wave_frame_;
}


bool WaveRunner::cleared() const {
    return all_spawns_made(wave_, cursor_) && enemies_.empty();
}

bool WaveRunner::finished() const {
    return wave_frame_ >= wave_.timeout_frames || cleared();
}