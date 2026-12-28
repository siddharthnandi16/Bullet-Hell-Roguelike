#pragma once

#include "gameplay/play_state.h"
#include "render/layout.h"

// Dims the playfield and draws the pause menu over it.
void draw_pause_menu(const Layout& layout, PauseOption selected);