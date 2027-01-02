#pragma once
#include "content/stage_def.h"
#include "content/wave_pool.h"
#include "boss_loader.h"
#include "bullet_rules.h"
#include <optional>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct TuningDef {
    int continues = 0;
    int bombs_start = 0;
    int bombs_max = 0;
    double lives_penalty = 0.0;
    double multiplier_min = 0.0;
    double multiplier_max = 0.0;
    int shop_size = 0;
    int max_bullets = 0;
    double speed_floor_ratio = 0.0;
    int max_lives =8;
    int max_pattern_levels = 8;
};

struct Rgba {
    std::uint8_t r = 255, g = 255, b = 255, a = 255;
};

struct ShipDef {
    std::string id;
    int width = 0;
    int height = 0;
    double speed = 0.0;
    int starting_bombs = 0;
    std::string bomb_type;
    std::string special_rules;
    std::string starting_weapon;
};

struct EnemyDef {
    std::string id;
    int width = 0;
    int height = 0;
    int max_health = 0;
    std::vector<std::string> weapons;
    std::vector<std::string> glyph;
    std::string texture_path = "";
    std::string color;
    int contact_damage = 0;
    bool bomb_immune = false;
    bool required_to_clear = false;
    std::vector<std::string> tags;
};

struct SpawnDef {
    std::string enemy;
    int start_frame = 0;
    int x = 0;
    int y = 0;
    std::string script;  // parsed later by the behavior loader
    std::string end_behavior = "exit";
};

struct WaveDef {
    std::string id;
    int difficulty = 0;
    int base_payout = 0;
    double par_seconds = 0.0;
    int timeout_frames = 0;
    std::vector<std::string> tags;
    std::vector<SpawnDef> spawns;
};

// A tag written in JSON as { "name": "timeout", "frames": 240 }.
// Every key other than "name" is a numeric parameter.
struct BulletTag {
    std::string name;
    std::map<std::string, double> params;
};

struct BulletTypeDef {
    std::string id;
    int width = 0;
    int height = 0;
    double base_speed = 0.0;
    int damage = 0;
    std::vector<std::string> glyph;
    BulletTypeDef* type;                      // not read by the loader; remove once confirmed unused
    std::vector<BulletTag> tags;
    std::vector<std::string> children;        // names, as written in JSON
    std::vector<const BulletTypeDef*> child_types;  // resolved from children after all types load
    int max_generation = 4;                   // a bullet at this generation spawns no children
    std::vector<BulletRule> rules;            // compiled from "script"; empty if none
    std::string color;
    std::string shape;
};

struct WeaponLevel {
    int bullet_count = 0;
    double angle_deg = 0.0;
};

struct WeaponDef{
    std::string id;
    std::string display_name;
    std::string bullet_type;
    int fire_interval_frames = 0;
    int starting_level = 1;
    std::vector<std::string> tags;
    std::vector<WeaponLevel> levels;
};

struct Offset {
    int x = 0;
    int y = 0;
};

struct PatternLayer {
    std::string name;                           // shape or pattern name
    bool is_pattern_ref = false;
    std::string bullet_type;                    // shapes only
    std::map<std::string, float> overrides;     // shapes only
    std::optional<int> duration_frames;         // from "5s duration"
    int start_delay_frames = 0;
    Offset origin{};
    std::optional<std::string> aim;             // empty = inherit the pattern's aim
    double rotate_deg = 0.0;
    bool mirror_x = false;
    bool mirror_y = false;
    double speed_scale = 1.0;
    int repeat = 1;
    int interval_frames = 0;
    int length_frames = 0;                      // computed by resolve_patterns
};

struct PatternDef {
    std::string id;
    std::string where;
    Offset origin{};
    std::string aim = "fixed";
    std::vector<std::string> tags;
    std::vector<PatternLayer> layers;
    int duration_frames = 0;                    // computed by resolve_patterns
    int nesting_levels = 0;                     // computed by resolve_patterns
};

enum class UpgradeKind { Stat, Special, Weapon, Life };
enum class EffectType { StatChange, GrantSpecial, GrantWeapon, RaiseMainWeaponLevel, GrantLife };

struct UpgradeEffect {
    EffectType type;
    std::string target;  // stat, special, or weapon name, empty if unused
    double amount = 0.0;
};

struct UpgradeDef {
    std::string id;
    std::string display_name;
    std::string description;
    UpgradeKind kind = UpgradeKind::Stat;
    int price = 0;
    int max_purchases = 1;
    std::optional<int> cooldown_frames;  // specials only
    std::vector<UpgradeEffect> effects;
    std::vector<std::string> rules;
};

// All loaded content. Maps are keyed by id and built once at startup.
struct ContentDatabase {
    TuningDef tuning;
    std::map<std::string, Rgba> palette;
    std::map<std::string, BulletTypeDef> bullet_types;
    std::map<std::string, WeaponDef> weapons;
    std::map<std::string, PatternDef> patterns;
    std::map<std::string, EnemyDef> enemies;
    std::map<std::string, ShipDef> ships;
    std::map<std::string, UpgradeDef> upgrades;
    std::map<std::string, WaveDef> waves;
     std::map<std::string, WavePool> wave_pools;
     std::map<std::string, BossDef> bosses;
    std::map<std::string, StageDef> stages;
};

// Loads every file under dir (for example "Data"). Throws DataError on the first problem.
ContentDatabase load_content_database(const std::string& dir);
