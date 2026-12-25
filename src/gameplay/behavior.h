#pragma once
#include "data/content_database.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// Facts a condition can read this frame.
struct ConditionContext {
    int frame_in_action = 0;
    int lifetime_frames = 0;
    float x = 0.0f;
    float y = 0.0f;
    bool wall_hit = false;
    bool screen_exit = false;
    bool player_hit = false;
    bool bullet_collided = false;
    float health_fraction = 1.0f;
    float playfield_bottom = 0.0f;   // y past which an enemy counts as off screen
    float playfield_left = 0.0f;
    float playfield_right = 0.0f;
    float playfield_top = 0.0f;
    float player_x = 0.0f;           // player position, used by aimed shots
    float player_y = 0.0f;
};

// One shot requested by a script. aim_deg uses the convention 0 = right, 90 = down.
struct FireRequest {
    std::string weapon;
    float aim_deg = 90.0f;
};

// A pattern requested by a script. The owner's position and handle are attached
// by the enemy when it collects the request, so the step only names the pattern.
// rotation_deg turns the whole pattern. 0 leaves it as authored; aimed patterns
// use the angle from the enemy to the player, so the pattern's 0-degree axis points at the player.
struct PatternRequest {
    const PatternDef* def = nullptr;   // owned by ContentDatabase
    float rotation_deg = 0.0f;
};

// What a step may read and change. Steps record requests here and never spawn anything.
struct ActionContext {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float speed = 0.0f;          // cells per second / 60, set by set_speed
    std::string type_name;
    std::string sprite;

    std::vector<FireRequest> fire_requests;        // shots requested this frame
    std::vector<PatternRequest> pattern_requests;  // patterns requested this frame
    bool despawn_requested = false;
};

// One step of a script, such as move(left, 1) or shoot(blaster).
class ScriptStep {
public:
    virtual ~ScriptStep() = default;

    // Applies this step's effect for one frame.
    virtual void apply(ActionContext& actx, const ConditionContext& cond) = 0;

    // True when the step has finished and the runner should advance.
    virtual bool finished(const ActionContext& actx, const ConditionContext& cond) const = 0;

    // False for steps that finish immediately, such as set_speed and shoot.
    virtual bool takes_time() const { return true; }
};

// Moves down until the enemy leaves the screen. Added to every script with the exit end behavior.
std::unique_ptr<ScriptStep> make_exit_step();

// A parsed command such as "move_and_shoot(left, blaster, 2)".
struct Command {
    std::string name;
    std::vector<std::string> args;
    std::string source;
    std::size_t owner_index = 0;
};

// Builds one step from a parsed command. Validates arguments against the database.
using StepBuilder = std::unique_ptr<ScriptStep> (*)(const Command&, const ContentDatabase&);

struct CommandSpec {
    std::string name;
    std::size_t min_args;
    std::size_t max_args;
    StepBuilder build;
};

// Splits "name(a, b)" into a Command. Throws DataError on bad syntax.
Command parse_command(const std::string& text, std::size_t owner_index);

// Every command a script may use. Adding a command means one row here,
// one ScriptStep subclass, and one builder in behavior.cpp.
const std::vector<CommandSpec>& command_registry();

// Parses a command, checks its name and argument count, and builds its step.
std::unique_ptr<ScriptStep> make_step(const std::string& text, std::size_t owner_index,
                                      const ContentDatabase& db);
