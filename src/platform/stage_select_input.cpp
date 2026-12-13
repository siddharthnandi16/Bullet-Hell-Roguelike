#include "platform/stage_select_input.h"

#include "raylib.h"

std::optional<CursorMove> read_cursor_move() {
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) return CursorMove::Left;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) return CursorMove::Right;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) return CursorMove::Up;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) return CursorMove::Down;
    return std::nullopt;
}
