#pragma once

#include "data/content_database.h"
#include "render/layout.h"
#include "run/stage_select.h"

// Draws the stage select screen into the playfield. Reads state only; never changes it.
// Stage names come from db. Colours come from the stage select roles in Data/palette.json.
// A stage's picture is loaded from Data/textures/<image> on first use. A missing picture
// leaves the slot blank and logs a warning once.
void draw_stage_select(const StageSelectState& state,
                       const ContentDatabase& db,
                       const Layout& layout);

// Frees the stage picture textures. Call once at shutdown, before CloseWindow().
void unload_stage_select_textures();
