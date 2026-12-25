#include "boss_loader.h"

#include <set>
#include <stdexcept>
#include <vector>

#include "data/content_database.h"
#include "data/json_loader.h"
#include "gameplay/behavior.h"       // make_step
#include "gameplay/enemy_script.h"   // EnemyScriptText, build_runner, EndBehavior

namespace {

const std::string kLoop = "loop";
const std::string kHold = "hold";

void validate_script(const std::string& script, const std::string& end_behavior,
                     const JsonNode& where, const ContentDatabase& db) {
    try {
        EnemyScriptText text(script, 0);
        for (const std::string& cmd : text.commands())
            make_step(cmd, 0, db);
        // Loop scripts must contain a timed command, which build_runner checks.
        if (end_behavior == kLoop)
            build_runner(EnemyScriptText(script, 0), db, EndBehavior::Loop);
    } catch (const std::invalid_argument& e) {
        where.fail(e.what());
    }
}

TransitionDef parse_transition(const JsonNode& n) {
    n.require_only({"when", "at_or_below", "frames", "to"});

    TransitionDef t;
    t.to = n.get_string("to");
    if (t.to.empty()) n.fail("transition target 'to' must not be empty");

    const std::string when = n.get_string("when");
    if (when == "health") {
        if (!n.has("at_or_below")) n.fail("health transition needs at_or_below");
        if (n.has("frames")) n.fail("health transition cannot have frames");
        t.when = TransitionWhen::Health;
        t.at_or_below = static_cast<float>(n.get_number("at_or_below"));
        if (t.at_or_below < 0.0f || t.at_or_below > 1.0f)
            n.fail("at_or_below must be between 0 and 1");
    } else if (when == "timer") {
        if (!n.has("frames")) n.fail("timer transition needs frames");
        if (n.has("at_or_below")) n.fail("timer transition cannot have at_or_below");
        t.when = TransitionWhen::Timer;
        t.frames = n.get_int("frames");
        if (t.frames <= 0) n.fail("frames must be positive");
    } else {
        n.fail("when must be 'health' or 'timer', got '" + when + "'");
    }
    return t;
}

StateDef parse_state(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "kind", "end_behavior", "script", "capture_bonus", "transitions"});

    StateDef s;
    s.id = n.get_string("id");
    if (s.id.empty()) n.fail("state id must not be empty");
    if (s.id == kFightEnd) n.fail("'end' is reserved and cannot be a state id");

    const std::string kind = n.get_string("kind");
    if (kind == "plain") {
        s.kind = BossStateKind::Plain;
        if (n.has("capture_bonus")) n.fail("plain state '" + s.id + "' cannot have capture_bonus");
    } else if (kind == "spell") {
        s.kind = BossStateKind::Spell;
        if (!n.has("capture_bonus")) n.fail("spell state '" + s.id + "' needs capture_bonus");
        const int bonus = n.get_int("capture_bonus");
        if (bonus < 0) n.fail("capture_bonus must be 0 or more");
        s.capture_bonus = bonus;
    } else {
        n.fail("kind must be 'plain' or 'spell', got '" + kind + "'");
    }

    s.end_behavior = n.get_string("end_behavior");
    if (s.end_behavior != kLoop && s.end_behavior != kHold)
        n.fail("end_behavior must be 'loop' or 'hold'");

    s.script = n.get_string("script");
    validate_script(s.script, s.end_behavior, n, db);

    for (const JsonNode& t : n.child("transitions").items())
        s.transitions.push_back(parse_transition(t));

    return s;
}

void check_reachable(const BossDef& b, const JsonNode& root) {
    std::set<std::string> seen{b.start_state};
    std::vector<std::string> stack{b.start_state};
    while (!stack.empty()) {
        const std::string cur = stack.back();
        stack.pop_back();
        for (const TransitionDef& t : b.states[b.state_index(cur)].transitions) {
            if (t.to == kFightEnd) continue;
            if (seen.insert(t.to).second) stack.push_back(t.to);
        }
    }
    for (const StateDef& s : b.states)
        if (!seen.count(s.id))
            root.fail("state '" + s.id + "' is unreachable from start_state");
}

void validate_boss(const BossDef& b, const JsonNode& root) {
    if (b.id.empty()) root.fail("boss id must not be empty");
    if (b.max_health <= 0) root.fail("max_health must be positive");
    if (b.clear_bonus < 0) root.fail("clear_bonus must be 0 or more");
    if (b.states.empty()) root.fail("a boss needs at least one state");

    std::set<std::string> ids;
    for (const StateDef& s : b.states)
        if (!ids.insert(s.id).second)
            root.fail("duplicate state id '" + s.id + "'");

    if (!ids.count(b.start_state))
        root.fail("start_state '" + b.start_state + "' is not a state");

    if (b.states.back().kind != BossStateKind::Spell)
        root.fail("last state '" + b.states.back().id + "' must be a spell");

    for (std::size_t i = 0; i < b.states.size(); ++i) {
        const StateDef& s = b.states[i];
        const bool is_last = (i + 1 == b.states.size());
        for (const TransitionDef& t : s.transitions) {
            if (t.to == kFightEnd) {
                if (!is_last)
                    root.fail("state '" + s.id + "' can only end the fight if it is the last state");
                continue;
            }
            if (!ids.count(t.to))
                root.fail("state '" + s.id + "' transitions to unknown state '" + t.to + "'");
        }
    }

    check_reachable(b, root);
}



}  // namespace
BossDef parse_boss(const JsonNode& root, const ContentDatabase& db) {
    root.require_only({"id", "concept", "portrait", "max_health", "clear_bonus",
                       "start_state", "states", "body_enemy", "start_x", "start_y"});

    BossDef b;
    b.id = root.get_string("id");
    b.concept_text = root.get_string("concept");
    b.portrait = root.get_string("portrait");
    b.max_health = root.get_int("max_health");
    b.clear_bonus = root.get_int("clear_bonus");
    b.start_state = root.get_string("start_state");
    b.body_enemy = root.get_string("body_enemy");
    b.start_x = root.get_int("start_x");
    b.start_y = root.get_int("start_y");

    if (b.body_enemy.empty())
        root.fail("body_enemy must not be empty");
    if (!db.enemies.count(b.body_enemy))
        root.fail("body_enemy '" + b.body_enemy + "' is not an enemy in enemies.json");

    for (const JsonNode& n : root.child("states").items())
        b.states.push_back(parse_state(n, db));

    validate_boss(b, root);
    return b;
}
std::size_t BossDef::state_index(const std::string& state_id) const {
    for (std::size_t i = 0; i < states.size(); ++i)
        if (states[i].id == state_id) return i;
    throw std::out_of_range("boss '" + id + "' has no state '" + state_id + "'");
}

BossDef load_boss(const std::string& path, const ContentDatabase& db) {
    BossDef boss;
    with_json_file(path, [&](const JsonNode& root) {
        boss = parse_boss(root, db);
    });
    return boss;
}