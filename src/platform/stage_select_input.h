#pragma once

#include <optional>

#include "run/stage_select.h"

// Reads the arrow keys and WASD. Returns the first move pressed this frame, or nothing.
// Each press moves once; holding a key does not repeat.
std::optional<CursorMove> read_cursor_move();
