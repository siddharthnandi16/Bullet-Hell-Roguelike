#pragma once
#include "raylib.h"
#include "gameplay/bullets.h"
#include "render/layout.h"

// Describes how a bullet looks. Pass a different BulletGraphic to change the
// appearance without touching the drawing code.
struct BulletGraphic {
    Color color = WHITE;                  // rectangle fill, or texture tint
    const Texture2D* texture = nullptr;   // if set, drawn instead of the rectangle
};

// Draws every bullet in the tracker. Reads state only.
void draw_bullets(const BulletTracker& tracker, const Layout& layout,
                  const BulletGraphic& graphic);