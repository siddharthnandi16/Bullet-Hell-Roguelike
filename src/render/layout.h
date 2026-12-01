// src/render/layout.h
#pragma once
#include "raylib.h"
#include <algorithm>

// Logic dimensions (Touhou playfield, 6:7). One unit = one original Touhou pixel.
constexpr float kPlayW = 384.0f;
constexpr float kPlayH = 448.0f;
constexpr int kHudW = 240;  // reserved space on the right for the HUD

struct Layout {
    float scale;     // screen pixels per logic unit
    Rectangle play;  // playfield rectangle on screen
    Rectangle hud;   // HUD rectangle on screen
};

inline Layout ComputeLayout(int winW, int winH) {
    float scaleByH = winH / kPlayH;
    float scaleByW = (winW - kHudW) / kPlayW;
    float scale = (scaleByH < scaleByW) ? scaleByH : scaleByW;
    if (scale < 1.0f) scale = 1.0f;

    float playW = kPlayW * scale;
    float playH = kPlayH * scale;

    Layout l;
    l.scale = scale;
    l.play = { 0.0f, 0.0f, playW, playH };
    l.hud  = { playW, 0.0f, (float)winW - playW, (float)winH };
    return l;
}

// Convert a logic-unit position to screen pixels.
inline Vector2 ToScreen(const Layout& l, float x, float y) {
    return { l.play.x + x * l.scale, l.play.y + y * l.scale };
}