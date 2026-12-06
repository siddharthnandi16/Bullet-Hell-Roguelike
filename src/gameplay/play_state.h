#pragma once
#include "data/content_database.h"
#include "gameplay/bullets.h"
#include "gameplay/player.h"
#include "wave_runner.h"
#include "gameplay/pattern_runtime.h"

#include <string>

// Input for one frame of gameplay. main fills this in from the keyboard.
struct PlayerInput {
    double dx = 0.0;
    double dy = 0.0;
    bool moving_diagonally = false;
    bool slow_mode = false;
    bool fire_held = false;
};

// Everything one run of the playing screen needs. The database must outlive it.
// Member order matters: the constructor initializes db, player_tracker,
// enemy_tracker, player, and wave in this order. patterns uses its default initializer.
struct PlayState {
    PlayState(const ContentDatabase& db, const std::string& wave_id);

    const ContentDatabase& db;
    BulletTracker player_tracker;
    BulletTracker enemy_tracker;
    PatternRuntime patterns{100};   // placeholder cap; move to tuning.json later
    Player player;
    WaveRunner wave;
};

// Runs one frame of gameplay. Called from main only while the game is in the Playing state.
void update_playing(PlayState& s, const PlayerInput& input, double dt);
