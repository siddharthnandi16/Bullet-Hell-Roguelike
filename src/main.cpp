// main.cpp
#include "raylib.h"
#include "data/content_database.h"
#include "data/json_loader.h"            // DataError
#include "platform/input.h"
#include "platform/controls.h"
#include "platform/settings_menu.h"
#include "platform/stage_select_input.h"
#include "render/player_render.h"
#include "render/layout.h"
#include "render/bullet_render.h"
#include "render/enemy_render.h"
#include "render/stage_select_render.h"
#include "render/titlescreen_render.h"
#include "render/settings_render.h"
#include "gameplay/play_state.h"
#include "render/shop_render.h"
#include "render/draw_results.h"
#include "render/continue_render.h"
#include "render/pause.h"
#include "platform/settings_menu.h"
#include "platform/controls.h"
#include "render/settings_render.h"

#include <algorithm>
#include <optional>
#include <string>

static const char* const kControlsPath = "src/platform/controls.txt";

// Title: the menu. Run: a run is in progress, and step says which screen it is on.
// Settings: the controls menu, opened from the title.
enum class Screen { Title, Run, Settings };

// Moves the title cursor up (delta -1) or down (delta +1), wrapping at the ends.
TitleButton MoveTitleSelection(TitleButton b, int delta) {
    const int n = kTitleButtonCount;
    const int i = ((static_cast<int>(b) + delta) % n + n) % n;
    return static_cast<TitleButton>(i);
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

// Placeholder for the screens not drawn yet: ending.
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
    // dialogs and the settings menu, so disable that and handle Escape ourselves.
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    Screen screen = Screen::Title;
    TitleButton title_selected = TitleButton::Start;
    ContentDatabase db = load_content_database("Data");

    // Loaded once. Gameplay and the settings menu both use this copy,
    // and it is replaced only after a successful save.
    Controls controls = load_controls(kControlsPath);

    // Created when a run starts, so each run begins from fresh state.
    std::optional<PlayState> play;

    // Created when the settings menu opens, destroyed when it closes.
    std::optional<SettingsState> settings;

    while (!WindowShouldClose()) {
        const float dt = std::min(GetFrameTime(), 0.05f);
        const int winW = GetScreenWidth();
        const int winH = GetScreenHeight();
        const Layout layout = ComputeLayout(winW, winH);

        if (screen == Screen::Title) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                break;   // quit from the title, as before
            }
            if (IsKeyPressed(KEY_UP))   title_selected = MoveTitleSelection(title_selected, -1);
            if (IsKeyPressed(KEY_DOWN)) title_selected = MoveTitleSelection(title_selected, +1);

            // Hovering a button moves the cursor onto it.
            const std::optional<TitleButton> hovered =
                TitleButtonAt(winW, winH, GetMousePosition());
            if (hovered) title_selected = *hovered;
            const bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

            if (IsKeyPressed(KEY_ENTER) || clicked) {
                switch (title_selected) {
                    case TitleButton::Start:
                        play.emplace(db);
                        screen = Screen::Run;
                        break;
                    case TitleButton::Practice:
                        play.emplace(db, SelectMode::Practice);
                        screen = Screen::Run;
                        break;
                    case TitleButton::Settings:
                        settings = open_settings(controls);
                        screen = Screen::Settings;
                        break;
                }
            }
        } else if (screen == Screen::Settings && settings) {
            // Drain the key queue every frame, so a key pressed before capture
            // starts cannot be taken as the new binding later.
            const int key = GetKeyPressed();

            const SettingsResult r = settings_update(
                *settings,
                settings->capturing ? key : 0,
                IsKeyPressed(KEY_UP),
                IsKeyPressed(KEY_DOWN),
                IsKeyPressed(KEY_ENTER),
                IsKeyPressed(KEY_ESCAPE));

            if (r == SettingsResult::Close) {
                try {
                    save_controls(settings->working, kControlsPath);
                    controls = settings->working;   // gameplay now uses the new bindings
                    settings.reset();
                    screen = Screen::Title;
                } catch (const DataError& e) {
                    // Stay in the menu so the player can retry. Nothing has changed yet.
                    settings->message = std::string("Could not save: ") + e.what();
                }
            }
        } else if (screen == Screen::Run && play) {
            switch (play->step) {
                case RunStep::Stage:
                {
                    if (play->dialog == Dialog::ConfirmContinue) {
                        continue_prompt_input(*play, IsKeyPressed(KEY_ENTER), IsKeyPressed(KEY_ESCAPE));
                    } else if (play->paused) {
                        if (IsKeyPressed(KEY_ESCAPE)) {
                            play->paused = false;
                        } else if (auto move = read_cursor_move();
                                   move && (*move == CursorMove::Up || *move == CursorMove::Down)) {
                            play->pause_option = play->pause_option == PauseOption::Resume
                                                     ? PauseOption::ReturnToTitle
                                                     : PauseOption::Resume;
                        } else if (IsKeyPressed(KEY_ENTER)) {
                            if (play->pause_option == PauseOption::ReturnToTitle) {
                                play->step = RunStep::Over;
                            }
                            play->paused = false;
                        }
                    } else if (IsKeyPressed(KEY_ESCAPE)) {
                        play->paused = true;
                        play->pause_option = PauseOption::Resume;
                    } else {
                        PlayerInput input;
                        const Direction dir = read_direction(controls);
                        input.dx = dir.dx;
                        input.dy = dir.dy;
                        input.moving_diagonally = dir.moving_diagonally;
                        input.slow_mode = dir.slow_mode;
                        input.fire_held = controls.down(Action::Fire);

                        update_stage(*play, input, dt);
                    }
                    break;
                }
                case RunStep::StageSelect:
                    stage_select_input(*play,
                                       read_cursor_move(),
                                       IsKeyPressed(KEY_ENTER),
                                       IsKeyPressed(KEY_ESCAPE));
                    break;
                case RunStep::Results:
                    if (IsKeyPressed(KEY_ENTER)) {
                        confirm(*play);
                    }
                    break;
                case RunStep::Shop:
                    update_shop(*play, read_shop_keys());
                    break;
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
            DrawTitle(winW, winH, title_selected);
        } else if (screen == Screen::Settings && settings) {
            draw_settings(*settings, winW, winH);
        } else if (screen == Screen::Run && play) {
            switch (play->step) {
                case RunStep::Stage:
                    DrawPlayfieldFrame(layout);
                    DrawHudFrame(layout);
                    draw_player(play->player, layout);
                    draw_bullets(play->player_tracker, layout, db.palette);
                    draw_bullets(play->enemy_tracker, layout, db.palette);
                    if (play->stage && !play->stage->wave_ended()) {
                        const EnemyPool& pool = play->boss ? play->boss_pool : play->stage->enemies();
                        draw_enemies(pool, layout);
                    }
                    if (play->dialog == Dialog::ConfirmContinue) {
                        draw_continue_prompt(layout);
                    }
                    if (play->paused) {
                        draw_pause_menu(layout, play->pause_option);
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
                    results_render::draw_results(play->run.ledger(), play->player,
                                                 play->player.get_lives_lost_total(), winW, winH);
                    break;
                case RunStep::Shop:
                    if (play->shop) {
                        draw_shop(*play->shop, play->run, play->shop_screen, layout, db.palette);
                    }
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
