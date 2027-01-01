// titlescreen_render.h (place in src/render/)
#pragma once

#include <optional>

#include "raylib.h"

// Title screen buttons, in the order they are stacked on screen.
enum class TitleButton { Start, Practice, Settings };
inline constexpr int kTitleButtonCount = 3;

// Button rectangle in screen space, centred horizontally, stacked from the upper middle of the window.
Rectangle TitleButtonRect(int winW, int winH, TitleButton button);

// The button under the point, or nothing when the point is on no button.
std::optional<TitleButton> TitleButtonAt(int winW, int winH, Vector2 point);

// Draws the title and all buttons. The selected button gets the highlight.
void DrawTitle(int winW, int winH, TitleButton selected);
