#pragma once

#include <cstddef>
#include <vector>

#include "gameplay/bullets.h"
#include "gameplay/patterns.h"

// Converts one layer's spawn requests into bullets and adds them to `tracker`.
// origin_x and origin_y are the pattern origin in logic units.
// Returns the number of bullets actually added. Refused adds are counted by the tracker.
std::size_t spawn_pattern_bullets(BulletTracker& tracker,
                                  const std::vector<SpawnRequest>& requests,
                                  double origin_x,
                                  double origin_y,
                                  const BulletTypeDef& type,
                                  BulletWorld& world);