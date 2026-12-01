// main.cpp
#include "raylib.h"
#include "data/content_database.h"
#include "gameplay/player.h"
#include "platform/input.h"
#include "render/player_render.h"
#include "render/layout.h"

enum class Screen { Title, Playing, Shop, Paused, Map_Screen };

// Button is laid out in screen space, centered on the window.
Rectangle StartButtonRect(int winW, int winH) {
    const float w = 240.0f, h = 56.0f;
    return { (winW - w) / 2.0f, winH * 0.6f, w, h };
}

void DrawTitle(int winW, int winH, Rectangle button, bool hovered) {
    ClearBackground(BLACK);

    const char* title = "BULLET-HELL ROGUELIKE";
    int titleSize = 40;
    DrawText(title, (winW - MeasureText(title, titleSize)) / 2, winH * 0.3f,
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
    DrawRectangleRec(l.play, { 0, 0, 0, 255 });          // playfield background
    DrawRectangleLinesEx(l.play, 2.0f, { 80, 200, 255, 255 }); // border
}

void DrawHudFrame(const Layout& l) {
    DrawRectangleRec(l.hud, { 20, 20, 30, 255 });            // HUD background, empty for now
    DrawLine((int)l.hud.x, 0, (int)l.hud.x, (int)l.hud.height,
             { 80, 200, 255, 255 });                         // separator
}

//Main gameloop, define all functions above it
int main() {
    InitWindow(858, 721, "Bullet-Hell Roguelike");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetTargetFPS(60);

    Screen screen = Screen::Title;
    //Initialise data and player object
  ContentDatabase db = load_content_database("Data");
  Player player(db.ships.at("fighter_jet"), db.tuning.max_lives);
  //Main gameloop
    while (!WindowShouldClose()) {
        int winW = GetScreenWidth();
        int winH = GetScreenHeight();
        Rectangle button = StartButtonRect(winW, winH);
        bool hovered = CheckCollisionPointRec(GetMousePosition(), button);

        // Title screen function calls go here
        if (screen == Screen::Title) {
            bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            if (IsKeyPressed(KEY_ENTER) || clicked) {
                screen = Screen::Playing;
            }
        }
    //Game logic function calls go here
    
        Direction dir = read_direction();
        player.move(dir.dx, dir.dy, std::min(GetFrameTime(), 0.05f), 0, kPlayW,0,kPlayH);
        player.compute_current_speed(dir.moving_diagonally, dir.slow_mode);
    //Drawing function calls go here
        BeginDrawing();
        if (screen == Screen::Title) {
            DrawTitle(winW, winH, button, hovered);
        } else {
            Layout l = ComputeLayout(winW, winH);
            ClearBackground(BLACK);
            DrawPlayfieldFrame(l);
            DrawHudFrame(l);
            draw_player(player, l);
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}