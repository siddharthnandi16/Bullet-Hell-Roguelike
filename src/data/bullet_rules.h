#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Compiled bullet script data. The loader fills these from the "script" key of a
// bullet type. gameplay/bullet_script.cpp runs them. Plain data only, no gameplay types.

enum class RuleCondition { Lifetime, Every };
enum class RuleMode { Once, Repeat };
enum class ActionKind { SetSpeed, SetDirection, Despawn, SpawnBullets };

struct BulletAction {
    ActionKind kind = ActionKind::Despawn;
    double speed = 0.0;           // SetSpeed, logic units per second
    double angle_deg = 0.0;       // SetDirection, 0 = right, 90 = down
    std::size_t child_index = 0;  // SpawnBullets: index into BulletTypeDef::child_types
    int count = 1;                // SpawnBullets
    double spread_deg = 0.0;      // SpawnBullets, 0 to 360
};

struct BulletRule {
    RuleCondition condition = RuleCondition::Lifetime;
    int frames = 1;               // at least 1
    RuleMode mode = RuleMode::Once;
    std::uint8_t index = 0;       // position in the type's rule list; bit in RectBullet::fired_mask
    std::vector<BulletAction> actions;
};

// A type can have at most this many rules, because each rule needs one bit of fired_mask.
constexpr std::size_t kMaxBulletRules = 32;
