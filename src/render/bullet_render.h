#pragma once
#include "raylib.h"
#include "gameplay/bullets.h"
#include "render/layout.h"
#include "data/content_database.h"
#include <map>
#include <string>

// Draws every bullet. Each bullet's shape and colour come from its bullet_type.
// Shapes: "rect", "circle", "ring", "triangle", "hexagon", "ellipse", "line".
void draw_bullets(const BulletTracker& tracker, const Layout& layout,
                  const std::map<std::string, Rgba>& palette);