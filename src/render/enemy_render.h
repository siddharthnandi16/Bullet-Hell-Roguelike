#pragma once
#include "gameplay/enemy.h"
#include "layout.h"
#include "gameplay/wave_runner.h"

// Draws every living enemy's glyph on the playfield. Read-only: it never changes enemies.
void draw_enemies(const EnemyPool& enemies, const Layout& layout);
void unload_enemy_textures();
