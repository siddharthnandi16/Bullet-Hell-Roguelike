#pragma once
#include <map>
#include <string>

#include "data/content_database.h"   // Rgba
#include "platform/shop_input.h"     // ShopScreenState, ShopFocus, ShopDialog
#include "render/layout.h"           // Layout, ToScreen
#include "run/run.h"                 // Run
#include "run/shop.h"                // Shop

// Draws one frame of the shop screen over the playfield area.
// Reads state only. Call it after shop_input has run for the frame.
//
// Palette roles used (add them to palette.json to recolour the screen; a
// missing role falls back to a built-in colour):
//   shop_background, shop_frame, shop_text, shop_text_dim, shop_accent,
//   shop_panel, shop_row, shop_row_cursor, shop_warning
void draw_shop(const Shop& shop, const Run& run, const ShopScreenState& s,
               const Layout& layout, const std::map<std::string, Rgba>& palette);
