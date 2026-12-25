#pragma once
#include "behavior.h"
#include "data/content_database.h"

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// What happens when the last command finishes.
//   Exit: the exit step (added by build_runner) moves the enemy off screen, then it despawns.
//   Loop: the script restarts from its first command and never despawns on its own.
enum class EndBehavior { Exit, Loop, Hold, SelfDestruct };

// Holds one enemy's script text: comma-separated commands such as
// "move(left, 1), shoot(blaster)". owner_index identifies the enemy that runs it.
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

// Runs steps in order. With Exit, the script is finished after its last step.
// With Loop, it wraps back to the first step instead.
class EnemyScriptRunner {
public:
    EnemyScriptRunner(std::vector<std::unique_ptr<ScriptStep>> steps, EndBehavior end)
        : steps_(std::move(steps)), loop_(end == EndBehavior::Loop) {}

    void tick(ActionContext& actx, const ConditionContext& cond) {
    if (finished()) {
        return;
    }

    ConditionContext c = cond;
    c.frame_in_action = frame_in_step_;

    steps_[index_]->apply(actx, c);
    ++frame_in_step_;

    if (!steps_[index_]->finished(actx, c)) {
        return;
    }

    const bool last = (index_ + 1 == steps_.size());

    if (!last) {
        ++index_;
        frame_in_step_ = 0;
        return;
    }

    switch (end_) {
        case EndBehavior::Exit:
            index_ = steps_.size();   // one past the end, so finished() is true
            break;
        case EndBehavior::Loop:
            index_ = 0;
            frame_in_step_ = 0;
            break;
        case EndBehavior::Hold:
            // Stay on the last step. Its apply() keeps running each frame,
            // and finished() stays false.
            break;
        case EndBehavior::SelfDestruct:
    index_ = steps_.size();   // finished() becomes true; Enemy::tick then despawns it
    break;
    }
}

    bool finished() const { return index_ >= steps_.size(); }

private:
    EndBehavior end_;
    std::vector<std::unique_ptr<ScriptStep>> steps_;
    bool loop_;
    std::size_t index_ = 0;
    int frame_in_step_ = 0;
};

// Parses every command, appends the exit step for Exit, and checks that a Loop
// script has a timed command. Throws DataError on any problem.
EnemyScriptRunner build_runner(const EnemyScriptText& text, const ContentDatabase& db,
                               EndBehavior end);
