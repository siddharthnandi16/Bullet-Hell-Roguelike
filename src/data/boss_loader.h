#pragma once
#include "json_loader.h"
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

struct ContentDatabase;

enum class BossStateKind { Plain, Spell };
enum class TransitionWhen { Health, Timer };

// Reserved transition target. Valid only from the last state.
inline constexpr const char* kFightEnd = "end";

struct TransitionDef {
    TransitionWhen when = TransitionWhen::Health;
    float at_or_below = 0.0f;   // Health: boss health fraction, 0 to 1
    int frames = 0;             // Timer: frames since the state was entered
    std::string to;             // state id, or kFightEnd
};

struct StateDef {
    std::string id;
    BossStateKind kind = BossStateKind::Plain;
    std::string end_behavior;                 // "loop" or "hold"
    std::string script;
    std::optional<int> capture_bonus;         // spell states only
    std::vector<TransitionDef> transitions;   // checked in order, first match wins
};

struct BossDef {
    std::string id;
    std::string body_enemy;
    std::string concept_text;                 // JSON key "concept"
    std::string portrait;
    int max_health = 0;
    int start_x = 0;
    int start_y = 0;
    int clear_bonus = 0;
    std::string start_state;
    std::vector<StateDef> states;             // the last entry is the final state
    std::size_t state_index(const std::string& state_id) const;  // throws std::out_of_range
};

BossDef load_boss(const std::string& path, const ContentDatabase& db);
BossDef parse_boss(const JsonNode& root, const ContentDatabase& db);