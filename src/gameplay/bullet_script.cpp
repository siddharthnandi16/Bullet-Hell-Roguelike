#include "gameplay/bullet_script.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "data/content_database.h"
#include "gameplay/bullets.h"

namespace {

constexpr double kDegToRad = 3.14159265358979323846 / 180.0;

// ---------- parsing ----------

RuleCondition parse_condition(const std::string& name, const JsonNode& n) {
    if (name == "lifetime") return RuleCondition::Lifetime;
    if (name == "every") return RuleCondition::Every;
    n.fail("unknown condition '" + name + "' (expected 'lifetime' or 'every')");
    return RuleCondition::Lifetime;   // not reached; fail() throws
}

BulletAction parse_action(const JsonNode& n, const std::vector<std::string>& child_names) {
    BulletAction act;
    const std::string name = n.get_string("action");

    if (name == "set_speed") {
        n.require_only({"action", "speed"});
        act.kind = ActionKind::SetSpeed;
        act.speed = n.get_number("speed");
        if (act.speed < 0.0) n.fail("speed must be 0 or more");
    } else if (name == "set_direction") {
        n.require_only({"action", "angle_deg"});
        act.kind = ActionKind::SetDirection;
        act.angle_deg = n.get_number("angle_deg");
    } else if (name == "despawn") {
        n.require_only({"action"});
        act.kind = ActionKind::Despawn;
    } else if (name == "spawn_bullets") {
        n.require_only({"action", "child", "count", "spread_deg"});
        act.kind = ActionKind::SpawnBullets;

        const std::string child = n.get_string("child");
        const auto it = std::find(child_names.begin(), child_names.end(), child);
        if (it == child_names.end()) {
            n.fail("child '" + child + "' is not listed in this type's children");
        }
        act.child_index = static_cast<std::size_t>(it - child_names.begin());

        act.count = n.has("count") ? n.get_int("count") : 1;
        if (act.count < 1) n.fail("count must be at least 1");

        act.spread_deg = n.has("spread_deg") ? n.get_number("spread_deg") : 0.0;
        if (act.spread_deg < 0.0 || act.spread_deg > 360.0) {
            n.fail("spread_deg must be between 0 and 360");
        }
    } else {
        n.fail("unknown action '" + name + "'");
    }
    return act;
}

BulletRule parse_rule(const JsonNode& n, std::uint8_t index,
                      const std::vector<std::string>& child_names) {
    n.require_only({"when", "mode", "actions"});

    BulletRule rule;
    rule.index = index;

    const JsonNode when = n.child("when");
    when.require_only({"condition", "frames"});
    rule.condition = parse_condition(when.get_string("condition"), when);
    rule.frames = when.get_int("frames");
    if (rule.frames < 1) when.fail("frames must be at least 1");

    const std::string mode = n.get_string("mode");
    if (mode == "once") {
        rule.mode = RuleMode::Once;
    } else if (mode == "repeat") {
        rule.mode = RuleMode::Repeat;
    } else {
        n.fail("mode must be 'once' or 'repeat'");
    }

    if (rule.condition == RuleCondition::Lifetime && rule.mode == RuleMode::Repeat) {
        n.fail("a 'lifetime' rule must use mode 'once'");
    }

    for (const JsonNode& a : n.child("actions").items()) {
        rule.actions.push_back(parse_action(a, child_names));
    }
    if (rule.actions.empty()) n.fail("a rule needs at least one action");

    return rule;
}

// ---------- runtime ----------

bool condition_holds(const BulletRule& rule, int age) {
    switch (rule.condition) {
    case RuleCondition::Lifetime:
        return age >= rule.frames;
    case RuleCondition::Every:
        return age > 0 && age % rule.frames == 0;
    }
    return false;
}

void spawn_bullets(RectBullet& b, const BulletTypeDef& type,
                   const BulletAction& a, BulletWorld& world) {
    if (a.child_index >= type.child_types.size()) {
        throw std::logic_error("spawn_bullets: child index out of range for '" + type.id + "'");
    }
    const BulletTypeDef& child = *type.child_types[a.child_index];
    const double speed = child.base_speed;

    for (int i = 0; i < a.count; ++i) {
        double offset = 0.0;
        if (a.count > 1) {
            if (a.spread_deg >= 360.0) {
                // Full ring: no doubled bullet at the seam.
                offset = a.spread_deg * i / a.count;
            } else {
                // Partial spread: first and last bullets sit at the two edges.
                offset = -a.spread_deg / 2.0 + a.spread_deg * i / (a.count - 1);
            }
        }
        const double r = (b.angle_deg + offset) * kDegToRad;
        spawn_child(b, child, speed * std::cos(r), speed * std::sin(r), world);
    }
}

void apply_action(RectBullet& b, const BulletTypeDef& type,
                  const BulletAction& a, BulletWorld& world) {
    switch (a.kind) {
    case ActionKind::SetSpeed: {
        const double r = b.angle_deg * kDegToRad;
        set_velocity(b, a.speed * std::cos(r), a.speed * std::sin(r));
        break;
    }
    case ActionKind::SetDirection: {
        const double speed = std::hypot(b.vx, b.vy);
        const double r = a.angle_deg * kDegToRad;
        set_velocity(b, speed * std::cos(r), speed * std::sin(r));
        break;
    }
    case ActionKind::Despawn:
        b.despawn_requested = true;
        break;
    case ActionKind::SpawnBullets:
        spawn_bullets(b, type, a, world);
        break;
    }
}

}  // namespace

std::vector<BulletRule> parse_bullet_script(const JsonNode& script,
                                            const std::vector<std::string>& child_names) {
    script.require_only({"rules"});

    std::vector<BulletRule> rules;
    for (const JsonNode& r : script.child("rules").items()) {
        if (rules.size() >= kMaxBulletRules) {
            r.fail("too many rules; the limit is 32 per bullet type");
        }
        rules.push_back(parse_rule(r, static_cast<std::uint8_t>(rules.size()), child_names));
    }
    return rules;
}

void run_bullet_rules(RectBullet& b, const BulletTypeDef& type, BulletWorld& world) {
    for (const BulletRule& rule : type.rules) {
        const std::uint32_t bit = 1u << rule.index;

        if (rule.mode == RuleMode::Once && (b.fired_mask & bit) != 0) continue;
        if (!condition_holds(rule, b.age_frames)) continue;

        if (rule.mode == RuleMode::Once) b.fired_mask |= bit;

        for (const BulletAction& a : rule.actions) {
            apply_action(b, type, a, world);
            if (b.despawn_requested) return;   // nothing runs after a despawn
        }
    }
}