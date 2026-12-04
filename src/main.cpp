// main.cpp
#include "raylib.h"
#include "data/content_database.h"
#include "gameplay/player.h"
#include "platform/input.h"
#include "render/player_render.h"
#include "render/layout.h"
#include "render/bullet_render.h"
#include "gameplay/enemy.h"
#include "gameplay/wave_runner.h"
#include "render/enemy_render.h"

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
//Helper functions group various function calls from other system
//Resolves damage to enemies done by player weapons
void resolve_player_hits(BulletTracker& tracker, std::vector<Enemy>& enemies) {
    std::vector<Circle> hitboxes;
    hitboxes.reserve(enemies.size());
    for (const Enemy& e : enemies) {
        // Assumed: circular hitbox with radius = half the enemy's width.
        hitboxes.push_back({e.x(), e.y(), e.width() / 2.0f});
    }

    for (const BulletHit& hit : tracker.collide(hitboxes)) {
        // Bomb damage is not involved here, so from_bomb is false.
        // Dead enemies are removed by update_enemies on the next tick.
        enemies[hit.target].take_damage(static_cast<int>(hit.damage), false);
    }
}



//Main gameloop, define all functions above it
int main() {
    InitWindow(858, 721, "Bullet-Hell Roguelike");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetTargetFPS(60);

    Screen screen = Screen::Title;
    //Initialise data and player object
  ContentDatabase db = load_content_database("Data");
  BulletTracker player_tracker(2048, kPlayW, kPlayH);
  //Later, hardcoded fighter_jet will be replaced by variable storing type of ship
  Player player(db.ships.at("fighter_jet"), db.tuning.max_lives, player_tracker);
  //Gives the player their ship's starting weapon
    const ShipDef& ship = db.ships.at(player.id());
    player.add_weapon(ship.starting_weapon, db);
    //Sets up wave runner
    const WaveDef& wave = db.waves.at("placeholder"); //
    WaveRunner runner(wave, db);
    while (!WindowShouldClose()) {
        const float dt = std::min(GetFrameTime(), 0.05f);
        const int winW = GetScreenWidth();
        const int winH = GetScreenHeight();
        const Layout layout = ComputeLayout(winW, winH);
        const Rectangle button = StartButtonRect(winW, winH);
        const bool hovered = CheckCollisionPointRec(GetMousePosition(), button);

        if (screen == Screen::Title) {
            bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            if (IsKeyPressed(KEY_ENTER) || clicked) {
                screen = Screen::Playing;
            }
        } else if (screen == Screen::Playing) {
            Direction dir = read_direction();

            player.compute_current_speed(dir.moving_diagonally, dir.slow_mode);
            player.move(dir.dx, dir.dy, dt, 0.0, kPlayW, 0.0, kPlayH);

            player.update_shooting(IsKeyDown(KEY_SPACE));
            //Debug print to check number of bullets
            //DrawText(TextFormat("bullets: %d", (int)player_tracker.size()), 10, 10, 20, WHITE);
            player_tracker.update(dt);
            //Will hold code
            ConditionContext world;  // fill in screen_exit, player_hit, etc.
            runner.tick(world);
            resolve_player_hits(player_tracker, runner.enemies());
            // runner.shots() holds this frame's shots
            if (runner.finished()) { /* Will hold code for moving to next wave */ }
            //Enemy spawning and updating function, depends on as yet unbuilt wave system
            /*
            spawn_due_enemies(wave, wave_frame, db, cursor, enemies);
            update_enemies(enemies, world, shots);
            ++wave_frame;
            */
            
        }

        BeginDrawing();
        ClearBackground(BLACK);
        if (screen == Screen::Title) {
            DrawTitle(winW, winH, button, hovered);
        } else {
            DrawPlayfieldFrame(layout);
            DrawHudFrame(layout);
            draw_player(player, layout);
            draw_bullets(player_tracker, layout, db.palette);
            draw_enemies(runner.enemies(), layout);
        }
        EndDrawing();
    }
    CloseWindow();
    return 0;
}