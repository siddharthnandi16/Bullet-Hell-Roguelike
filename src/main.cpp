// main.cpp
#include "raylib.h"
#include "data/content_database.h"
#include "platform/input.h"
#include "platform/stage_select_input.h"
#include "render/player_render.h"
#include "render/layout.h"
#include "render/bullet_render.h"
#include "render/enemy_render.h"
#include "render/stage_select_render.h"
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

// Confirmation box over the stage select screen. Drawn only while a dialog is open.
void DrawStageDialog(const Layout& l, Dialog dialog) {
    if (dialog == Dialog::None) return;

    const char* message = (dialog == Dialog::ConfirmReplay)
                              ? "This stage costs one life. Start it?"
                              : "Leave this run and return to the title?";
    const char* hint = "Enter: yes     Escape: no";

    DrawRectangleRec(l.play, { 0, 0, 0, 160 });   // dim the screen behind

    const Rectangle box = { l.play.x + l.play.width * 0.1f,
                            l.play.y + l.play.height * 0.4f,
                            l.play.width * 0.8f,
                            l.play.height * 0.2f };
    DrawRectangleRec(box, { 10, 14, 30, 255 });
    DrawRectangleLinesEx(box, 2.0f, { 80, 200, 255, 255 });

    const int messageSize = std::max(10, static_cast<int>(12.0f * l.scale));
    const int hintSize = std::max(8, static_cast<int>(10.0f * l.scale));
    const int messageY = static_cast<int>(box.y + box.height * 0.25f);
    const int hintY = static_cast<int>(box.y + box.height * 0.6f);

    DrawText(message,
             static_cast<int>(box.x + (box.width - MeasureText(message, messageSize)) / 2.0f),
             messageY, messageSize, WHITE);
    DrawText(hint,
             static_cast<int>(box.x + (box.width - MeasureText(hint, hintSize)) / 2.0f),
             hintY, hintSize, { 200, 220, 255, 255 });
}

// Placeholder for the screens not drawn yet: results, shop, ending.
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
    // raylib closes the window on Escape by default. Escape is used by the stage select
    // dialogs, so disable that and handle Escape on the title screen below.
    SetExitKey(KEY_NULL);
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
            if (IsKeyPressed(KEY_ESCAPE)) {
                break;   // quit from the title, as before
            }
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
                case RunStep::StageSelect:
                    stage_select_input(*play,
                                       read_cursor_move(),
                                       IsKeyPressed(KEY_ENTER),
                                       IsKeyPressed(KEY_ESCAPE));
                    break;
                case RunStep::Results:
                case RunStep::Shop:
                case RunStep::Ending:
                    if (IsKeyPressed(KEY_ENTER)) {
                        confirm(*play);
                    }
                    break;
                case RunStep::Over:
                    play.reset();
                    screen = Screen::Title;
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
                    DrawHudFrame(layout);
                    if (play->select) {
                        draw_stage_select(*play->select, db, layout);
                    }
                    DrawRectangleLinesEx(layout.play, 2.0f, { 80, 200, 255, 255 });
                    DrawStageDialog(layout, play->dialog);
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
    unload_stage_select_textures();
    CloseWindow();
    return 0;
}
