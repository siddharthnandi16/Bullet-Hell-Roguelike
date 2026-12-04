#include "wave_runner.h"

void spawn_due_enemies(const WaveDef& wave, int frame, const ContentDatabase& db,
                       WaveCursor& cursor, std::vector<Enemy>& enemies) {
    while (cursor.next_spawn < wave.spawns.size() &&
           wave.spawns[cursor.next_spawn].start_frame <= frame) {
        const SpawnDef& spawn = wave.spawns[cursor.next_spawn];
        enemies.push_back(Enemy::from_spawn(spawn, db, cursor.next_owner_index++));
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
    spawn_due_enemies(wave_, wave_frame_, db_, cursor_, enemies_);
    update_enemies(enemies_, world, shots_);
    ++wave_frame_;
}

bool WaveRunner::finished() const {
    if (wave_frame_ >= wave_.timeout_frames) {
        return true;
    }
    return all_spawns_made(wave_, cursor_) && enemies_.empty();
}