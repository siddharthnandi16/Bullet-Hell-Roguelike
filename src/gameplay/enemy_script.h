#pragma once
#include <cstddef>
#include <string>
#include <vector>
#include <cmath>
#include <memory>

// Holds one enemy's script text: comma-separated commands such as
// "move(left), shoot". owner_index identifies the enemy that runs it.
class EnemyScriptText {
public:
    EnemyScriptText(std::string source, std::size_t owner_index);

    const std::string& source() const { return source_; }
    std::size_t owner_index() const { return owner_index_; }

    // Commands in order, trimmed. Commas inside parentheses do not split commands.
    // Empty or whitespace-only source gives zero commands.
    const std::vector<std::string>& commands() const { return commands_; }

private:
    std::string source_;
    std::size_t owner_index_;
    std::vector<std::string> commands_;
};

// Holds one enemy's script: a comma-separated list of commands such as
// "move(left), shoot". owner_index is the index of the enemy that runs it.
class EnemyScript {
public:
    EnemyScript(std::string source, std::size_t owner_index);

    const std::string& source() const { return source_; }
    std::size_t owner_index() const { return owner_index_; }

    // Commands in order, trimmed of surrounding whitespace.
    // Commas inside parentheses do not split commands.
    const std::vector<std::string>& commands() const { return commands_; }

private:
    std::string source_;
    std::size_t owner_index_;
    std::vector<std::string> commands_;
};

// Facts a condition can read this frame. The owner fills these in before its script runs.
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
};

// What an action may read and change. Actions record requests here and do not spawn anything.
struct ActionContext {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    std::string type_name;
    std::string sprite;

    std::vector<std::string> fire_requests;  // weapon names fired this frame
    bool despawn_requested = false;
};

inline float speed_of(const ActionContext& a) {
    return std::sqrt(a.vx * a.vx + a.vy * a.vy);
}

// One step of an enemy script, such as move(left) or shoot.
class ScriptStep {
public:
    virtual ~ScriptStep() = default;

    // Applies this step's effect for one frame.
    virtual void apply(ActionContext& actx, const ConditionContext& cond) = 0;

    // True when the step has finished and the runner should advance.
    virtual bool finished(const ActionContext& actx, const ConditionContext& cond) const = 0;
};

// Runs steps in order. When the last step finishes, the script is finished.
class EnemyScriptRunner {
public:
    explicit EnemyScriptRunner(std::vector<std::unique_ptr<ScriptStep>> steps)
        : steps_(std::move(steps)) {}

    void tick(ActionContext& actx, const ConditionContext& cond) {
        if (finished()) {
            return;
        }
        ConditionContext c = cond;
        c.frame_in_action = frame_in_step_;

        steps_[index_]->apply(actx, c);
        ++frame_in_step_;

        if (steps_[index_]->finished(actx, c)) {
            ++index_;
            frame_in_step_ = 0;
        }
    }

    bool finished() const { return index_ >= steps_.size(); }

private:
    std::vector<std::unique_ptr<ScriptStep>> steps_;
    std::size_t index_ = 0;
    int frame_in_step_ = 0;
};

EnemyScriptRunner build_runner(const EnemyScriptText& text);
