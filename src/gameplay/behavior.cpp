#include "behavior.h"
#include "data/json_loader.h"  // DataError

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

constexpr float kFps = 60.0f;
constexpr float kPi = 3.14159265f;

// Straight down on screen. Angles use 0 = right, 90 = down (screen y grows downward).
constexpr float kDownDeg = 90.0f;

// Used when the script never set a speed, so the enemy still leaves the screen.
constexpr float kExitCellsPerSecond = 4.0f;

struct Dir {
    float x;
    float y;
};

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string where(const Command& cmd, const std::string& msg) {
    return "enemy " + std::to_string(cmd.owner_index) + " script \"" + cmd.source + "\": " + msg;
}

int seconds_to_frames(float seconds) {
    return std::max(1, static_cast<int>(std::lround(seconds * kFps)));
}

float parse_number(const Command& cmd, const std::string& text) {
    char* end = nullptr;
    const float v = std::strtof(text.c_str(), &end);
    if (text.empty() || end != text.c_str() + text.size()) {
        throw DataError(where(cmd, "'" + text + "' is not a number"));
    }
    return v;
}

float parse_positive(const Command& cmd, const std::string& text) {
    const float v = parse_number(cmd, text);
    if (v <= 0.0f) {
        throw DataError(where(cmd, "'" + text + "' must be greater than zero"));
    }
    return v;
}

// Cardinal words map to unit vectors. Anything else is an angle in degrees
// using the same convention as aimed shots: 0 = right, 90 = down.
Dir parse_direction(const Command& cmd, const std::string& text) {
    if (text == "up")    return {0.0f, -1.0f};
    if (text == "down")  return {0.0f, 1.0f};
    if (text == "left")  return {-1.0f, 0.0f};
    if (text == "right") return {1.0f, 0.0f};
    const float rad = parse_number(cmd, text) * kPi / 180.0f;
    return {std::cos(rad), std::sin(rad)};
}

void require_weapon(const Command& cmd, const ContentDatabase& db, const std::string& name) {
    if (db.weapons.find(name) == db.weapons.end()) {
        throw DataError(where(cmd, "unknown weapon '" + name + "'"));
    }
}

// ---- Steps ----

class SetSpeedStep : public ScriptStep {
public:
    explicit SetSpeedStep(float cells_per_frame) : cells_per_frame_(cells_per_frame) {}

    void apply(ActionContext& a, const ConditionContext&) override {
        a.speed = cells_per_frame_;
    }
    bool finished(const ActionContext&, const ConditionContext&) const override {
        return true;
    }
    bool takes_time() const override { return false; }

private:
    float cells_per_frame_;
};

class MoveStep : public ScriptStep {
public:
    MoveStep(Dir dir, int frames) : dir_(dir), frames_(frames) {}

    void apply(ActionContext& a, const ConditionContext&) override {
        a.vx = dir_.x * a.speed;
        a.vy = dir_.y * a.speed;
        a.x += a.vx;
        a.y += a.vy;
    }
    bool finished(const ActionContext&, const ConditionContext& c) const override {
        return c.frame_in_action + 1 >= frames_;
    }

protected:
    Dir dir_;
    int frames_;
};

class WaitStep : public ScriptStep {
public:
    explicit WaitStep(int frames) : frames_(frames) {}

    void apply(ActionContext&, const ConditionContext&) override {}
    bool finished(const ActionContext&, const ConditionContext& c) const override {
        return c.frame_in_action + 1 >= frames_;
    }

private:
    int frames_;
};

// Fires once, straight down.
class ShootStep : public ScriptStep {
public:
    explicit ShootStep(std::string weapon) : weapon_(std::move(weapon)) {}

    void apply(ActionContext& a, const ConditionContext&) override {
        a.fire_requests.push_back(FireRequest{weapon_, kDownDeg});
    }
    bool finished(const ActionContext&, const ConditionContext&) const override {
        return true;
    }
    bool takes_time() const override { return false; }

private:
    std::string weapon_;
};

// Fires once, at the player's current position.
class ShootAimedStep : public ScriptStep {
public:
    explicit ShootAimedStep(std::string weapon) : weapon_(std::move(weapon)) {}

    void apply(ActionContext& a, const ConditionContext& c) override {
        const float dx = c.player_x - a.x;
        const float dy = c.player_y - a.y;
        const float aim_deg = std::atan2(dy, dx) * 180.0f / kPi;
        a.fire_requests.push_back(FireRequest{weapon_, aim_deg});
    }
    bool finished(const ActionContext&, const ConditionContext&) const override {
        return true;
    }
    bool takes_time() const override { return false; }

private:
    std::string weapon_;
};

// Moves for its whole duration and fires its weapon every fire_interval frames,
// starting on its first frame.
class MoveAndShootStep : public MoveStep {
public:
    MoveAndShootStep(Dir dir, int frames, std::string weapon, int interval)
        : MoveStep(dir, frames), weapon_(std::move(weapon)), interval_(interval) {}

    void apply(ActionContext& a, const ConditionContext& c) override {
        MoveStep::apply(a, c);
        if (c.frame_in_action % interval_ == 0) {
            a.fire_requests.push_back(FireRequest{weapon_, kDownDeg});
        }
    }

private:
    std::string weapon_;
    int interval_;
};

// Moves down until the screen exit flag is set. Uses the current speed if one was set.
class ExitStep : public ScriptStep {
public:
    void apply(ActionContext& a, const ConditionContext&) override {
        const float speed = a.speed > 0.0f ? a.speed : kExitCellsPerSecond / kFps;
        a.vx = 0.0f;
        a.vy = speed;
        a.y += a.vy;
    }
    bool finished(const ActionContext&, const ConditionContext& c) const override {
        return c.screen_exit;
    }
};

// ---- Builders ----

std::unique_ptr<ScriptStep> build_set_speed(const Command& cmd, const ContentDatabase&) {
    const float cells_per_second = parse_positive(cmd, cmd.args[0]);
    return std::make_unique<SetSpeedStep>(cells_per_second / kFps);
}

std::unique_ptr<ScriptStep> build_move(const Command& cmd, const ContentDatabase&) {
    const Dir dir = parse_direction(cmd, cmd.args[0]);
    const int frames = seconds_to_frames(parse_positive(cmd, cmd.args[1]));
    return std::make_unique<MoveStep>(dir, frames);
}

std::unique_ptr<ScriptStep> build_wait(const Command& cmd, const ContentDatabase&) {
    return std::make_unique<WaitStep>(seconds_to_frames(parse_positive(cmd, cmd.args[0])));
}

std::unique_ptr<ScriptStep> build_shoot(const Command& cmd, const ContentDatabase& db) {
    require_weapon(cmd, db, cmd.args[0]);
    return std::make_unique<ShootStep>(cmd.args[0]);
}

std::unique_ptr<ScriptStep> build_shoot_aimed(const Command& cmd, const ContentDatabase& db) {
    require_weapon(cmd, db, cmd.args[0]);
    return std::make_unique<ShootAimedStep>(cmd.args[0]);
}

std::unique_ptr<ScriptStep> build_move_and_shoot(const Command& cmd, const ContentDatabase& db) {
    const Dir dir = parse_direction(cmd, cmd.args[0]);
    require_weapon(cmd, db, cmd.args[1]);

    const WeaponDef& weapon = db.weapons.at(cmd.args[1]);
    if (weapon.fire_interval_frames <= 0) {
        throw DataError(where(cmd, "weapon '" + cmd.args[1] +
                                   "' needs a fire_interval_frames greater than zero"));
    }
    const int frames = seconds_to_frames(parse_positive(cmd, cmd.args[2]));
    return std::make_unique<MoveAndShootStep>(dir, frames, cmd.args[1],
                                              weapon.fire_interval_frames);
}
// Starts a pattern. Only records the request. Spawning happens in the frame update.
class FirePatternStep : public ScriptStep {
public:
    explicit FirePatternStep(const PatternDef* def) : def_(def) {}

    void apply(ActionContext& a, const ConditionContext&) override {
        a.pattern_requests.push_back(PatternRequest{def_});
    }
    bool finished(const ActionContext&, const ConditionContext&) const override {
        return true;
    }
    bool takes_time() const override { return false; }

private:
    const PatternDef* def_;
};

std::unique_ptr<ScriptStep> build_fire_pattern(const Command& cmd, const ContentDatabase& db) {
    auto it = db.patterns.find(cmd.args[0]);
    if (it == db.patterns.end()) {
        throw DataError(where(cmd, "unknown pattern '" + cmd.args[0] + "'"));
    }
    return std::make_unique<FirePatternStep>(&it->second);
}
// Starts a pattern rotated so its 0-degree axis points at the player.
class FirePatternAimedStep : public ScriptStep {
public:
    explicit FirePatternAimedStep(const PatternDef* def) : def_(def) {}

    void apply(ActionContext& a, const ConditionContext& c) override {
        const float dx = c.player_x - a.x;
        const float dy = c.player_y - a.y;
        const float aim_deg = std::atan2(dy, dx) * 180.0f / 3.14159265f;
        a.pattern_requests.push_back(PatternRequest{def_, aim_deg});
    }
    bool finished(const ActionContext&, const ConditionContext&) const override {
        return true;
    }
    bool takes_time() const override { return false; }

private:
    const PatternDef* def_;
};

std::unique_ptr<ScriptStep> build_fire_pattern_aimed(const Command& cmd, const ContentDatabase& db) {
    auto it = db.patterns.find(cmd.args[0]);
    if (it == db.patterns.end()) {
        throw DataError(where(cmd, "unknown pattern '" + cmd.args[0] + "'"));
    }
    
    return std::make_unique<FirePatternAimedStep>(&it->second);
}
}  // namespace

std::unique_ptr<ScriptStep> make_exit_step() {
    return std::make_unique<ExitStep>();
}

Command parse_command(const std::string& text, std::size_t owner_index) {
    Command cmd;
    cmd.source = text;
    cmd.owner_index = owner_index;

    const std::string t = trim(text);
    const auto open = t.find('(');
    if (open == std::string::npos) {
        cmd.name = t;
    } else {
        if (t.back() != ')') {
            throw DataError(where(cmd, "missing ')'"));
        }
        cmd.name = trim(t.substr(0, open));
        const std::string inside = t.substr(open + 1, t.size() - open - 2);
        if (!trim(inside).empty()) {
            std::string piece;
            for (char c : inside + ",") {
                if (c == ',') {
                    const std::string arg = trim(piece);
                    if (arg.empty()) {
                        throw DataError(where(cmd, "empty argument"));
                    }
                    cmd.args.push_back(arg);
                    piece.clear();
                } else {
                    piece += c;
                }
            }
        }
    }

    if (cmd.name.empty()) {
        throw DataError(where(cmd, "missing command name"));
    }
    return cmd;
}

const std::vector<CommandSpec>& command_registry() {
    static const std::vector<CommandSpec> table = {
        {"set_speed",      1, 1, build_set_speed},
        {"move",           2, 2, build_move},
        {"wait",           1, 1, build_wait},
        {"shoot",          1, 1, build_shoot},
        {"shoot_aimed",    1, 1, build_shoot_aimed},
        {"move_and_shoot", 3, 3, build_move_and_shoot},
        {"fire_pattern", 1, 1, build_fire_pattern},
        {"fire_pattern_aimed", 1, 1, build_fire_pattern_aimed}
    };
    return table;
}

std::unique_ptr<ScriptStep> make_step(const std::string& text, std::size_t owner_index,
                                      const ContentDatabase& db) {
    const Command cmd = parse_command(text, owner_index);
    for (const auto& spec : command_registry()) {
        if (spec.name == cmd.name) {
            if (cmd.args.size() < spec.min_args || cmd.args.size() > spec.max_args) {
                throw DataError(where(cmd, "wrong number of arguments for '" + cmd.name + "'"));
            }
            return spec.build(cmd, db);
        }
    }
    throw DataError(where(cmd, "unknown command '" + cmd.name + "'"));
}
