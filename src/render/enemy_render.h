#pragma once
#include "gameplay/enemy.h"
#include "layout.h"
#include "gameplay/wave_runner.h"
#include <vector>

// Draws every living enemy's glyph on the playfield. Read-only: it never changes enemies.
void draw_enemies(const std::vector<Enemy>& enemies, const Layout& layout);
void unload_enemy_textures();