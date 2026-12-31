// enemy_fire.h
#pragma once
#include "data/content_database.h"
#include "enemy.h"
#include "gameplay/bullets.h"

#include <vector>

// Turns the shots fired this frame into bullets in enemy_tracker.
// Failed spawns are counted by enemy_tracker.failed_spawns().
void spawn_enemy_bullets(const std::vector<WeaponShot>& shots,
                         const ContentDatabase& db,
                         BulletTracker& enemy_tracker,
                         BulletWorld& world);