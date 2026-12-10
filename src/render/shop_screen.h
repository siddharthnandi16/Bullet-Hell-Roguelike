#pragma once
#include "platform/input.h"
#include "render/palette.h"
#include "run/shop.h"

class Run;
class Portrait;

// Draws the shop from read-only state. The renderer never changes the shop or the run.
void draw_shop_screen(const Shop& shop, const Run& run,
                      const Palette& palette, const Portrait& ship_portrait);

// Maps input to a shop selection. Returns the index chosen, or -1 for "leave".
int shop_selection(const Shop& shop, const Run& run, const InputState& input);
