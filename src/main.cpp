// main.cpp
#include "raylib.h"
#include "data/content_database.h"
#include "platform/input.h"
#include "render/player_render.h"
#include "render/layout.h"
#include "render/bullet_render.h"
#include "render/enemy_render.h"
#include "gameplay/play_state.h"

#include <algorithm>
#include <optional>

// Title: the menu. Run: a run is in progress, and step says which screen it is on.
enum class Screen { Title, Run };

// Button is laid out in screen space, centered on the window.
Rectangle StartButtonRect(int winW, int winH) {
    const float w = 240.0f, h = 56.0f;
    return { (winW - w) / 2.0f, winH * 0.6f, w, h };
}

void DrawTitle(int winW, int winH, Rectangle button, bool hovered) {
    ClearBackground(BLACK);

    const char* title = "BULLET-HELL ROGUELIKE";
    int titleSize = 40;
    DrawText(title, (winW - MeasureText(title, titleSize)) / 2, (int)(winH * 0.3f),
             titleSize, { 80, 200, 255, 255 });

    Color fill = hovered ? Color{ 40, 90, 120, 255 } : Color{ 20, 50, 70, 255 };
    DrawRectangleRec(button, fill);
    DrawRectangleLinesEx(button, 2.0f, { 80, 200, 255, 255 });

    const char* label = "START GAME";
    int labelSize = 28;
    DrawText(label,
             (int)(button.x + (button.width - MeasureText(label, labelSize)) / 2),
             (int)(button.y + (button.height - labelSize) / 2),
             labelSize, WHITE);
}

void DrawPlayfieldFrame(const Layout& l) {
    DrawRectangleRec(l.play, { 0, 0, 0, 255 });                // playfield background
    DrawRectangleLinesEx(l.play, 2.0f, { 80, 200, 255, 255 }); // border
}

void DrawHudFrame(const Layout& l) {
    DrawRectangleRec(l.hud, { 20, 20, 30, 255 });              // HUD background, empty for now
    DrawLine((int)l.hud.x, 0, (int)l.hud.x, (int)l.hud.height,
             { 80, 200, 255, 255 });                           // separator
}

// Placeholder for the screens not drawn yet: results, shop, stage select, ending.
void DrawPlaceholderScreen(int winW, int winH, const char* heading, const char* hint) {
    const int headingSize = 32;
    const int hintSize = 20;
    DrawText(heading, (winW - MeasureText(heading, headingSize)) / 2, (int)(winH * 0.3f),
             headingSize, { 80, 200, 255, 255 });
    DrawText(hint, (winW - MeasureText(hint, hintSize)) / 2, (int)(winH * 0.45f),
             hintSize, WHITE);
}

const char* EndingHeading(const PlayState& play) {
    if (!play.ending) return "ENDING";
    return *play.ending == Ending::Secret ? "SECRET ENDING" : "BAD ENDING";
}

int main() {
    InitWindow(858, 721, "Bullet-Hell Roguelike");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetTargetFPS(60);

    Screen screen = Screen::Title;
    ContentDatabase db = load_content_database("Data");

    // Created when a run starts, so each run begins from fresh state.
    std::optional<PlayState> play;

    while (!WindowShouldClose()) {
        const float dt = std::min(GetFrameTime(), 0.05f);
        const int winW = GetScreenWidth();
        const int winH = GetScreenHeight();
        const Layout layout = ComputeLayout(winW, winH);
        const Rectangle button = StartButtonRect(winW, winH);
        const bool hovered = CheckCollisionPointRec(GetMousePosition(), button);

        if (screen == Screen::Title) {
            const bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            if (IsKeyPressed(KEY_ENTER) || clicked) {
                play.emplace(db);
                screen = Screen::Run;
            }
        } else if (play) {
            switch (play->step) {
                case RunStep::Stage: {
                    const Direction dir = read_direction();

                    PlayerInput input;
                    input.dx = dir.dx;
                    input.dy = dir.dy;
                    input.moving_diagonally = dir.moving_diagonally;
                    input.slow_mode = dir.slow_mode;
                    input.fire_held = IsKeyDown(KEY_SPACE);

                    update_stage(*play, input, dt);
                    break;
                }
                case RunStep::Over:
                    play.reset();
                    screen = Screen::Title;
                    break;
                default:
                    if (IsKeyPressed(KEY_ENTER)) {
                        confirm(*play);
                    }
                    break;
            }
        }

        BeginDrawing();
        ClearBackground(BLACK);
        if (screen == Screen::Title) {
            DrawTitle(winW, winH, button, hovered);
        } else if (play) {
            switch (play->step) {
                case RunStep::Stage:
                    DrawPlayfieldFrame(layout);
                    DrawHudFrame(layout);
                    draw_player(play->player, layout);
                    draw_bullets(play->player_tracker, layout, db.palette);
                    draw_bullets(play->enemy_tracker, layout, db.palette);
                    if (play->stage && !play->stage->wave_ended()) {
                        draw_enemies(play->stage->enemies(), layout);
                    }
                    break;
                case RunStep::StageSelect:
                    DrawPlaceholderScreen(winW, winH, "STAGE SELECT",
                                          "Press Enter to start the next stage");
                    break;
                case RunStep::Results:
                    DrawPlaceholderScreen(winW, winH, "RESULTS", "Press Enter to continue");
                    break;
                case RunStep::Shop:
                    DrawPlaceholderScreen(winW, winH, "SHOP", "Press Enter to leave");
                    break;
                case RunStep::Ending:
                    DrawPlaceholderScreen(winW, winH, EndingHeading(*play),
                                          "Press Enter to return to the title");
                    break;
                case RunStep::Over:
                    break;
            }
        }
        EndDrawing();
    }
    unload_enemy_textures();
    CloseWindow();
    return 0;
}
