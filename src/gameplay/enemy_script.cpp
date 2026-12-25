#include "enemy_script.h"
#include "data/json_loader.h"  // DataError

#include <stdexcept>
#include <utility>

namespace {

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

// Trims one raw command and rejects empty ones such as "a,,b" or a trailing comma.
std::string finish_command(const std::string& raw, std::size_t owner_index,
                           const std::string& source) {
    std::string cmd = trim(raw);
    if (cmd.empty()) {
        throw std::invalid_argument("enemy " + std::to_string(owner_index) +
                                    " script has an empty command: \"" + source + "\"");
    }
    return cmd;
}
class SelfDestructStep final : public ScriptStep {
public:
    void apply(ActionContext& actx, const ConditionContext&) override {
        actx.despawn_requested = true;
    }
    bool finished(const ActionContext&, const ConditionContext&) const override {
        return true;
    }
    bool takes_time() const override { return false; }
};

}  // namespace

EnemyScriptText::EnemyScriptText(std::string source, std::size_t owner_index)
    : source_(std::move(source)), owner_index_(owner_index) {
    if (trim(source_).empty()) {
        return;  // no commands is a valid, empty script
    }

    int depth = 0;
    std::string current;

    for (char c : source_) {
        if (c == '(') {
            ++depth;
        } else if (c == ')') {
            if (depth == 0) {
                throw std::invalid_argument("enemy " + std::to_string(owner_index_) +
                                            " script has an unmatched ')': \"" + source_ + "\"");
            }
            --depth;
        } else if (c == ',' && depth == 0) {
            commands_.push_back(finish_command(current, owner_index_, source_));
            current.clear();
            continue;
        }
        current += c;
    }

    if (depth != 0) {
        throw std::invalid_argument("enemy " + std::to_string(owner_index_) +
                                    " script has an unclosed '(': \"" + source_ + "\"");
    }
    commands_.push_back(finish_command(current, owner_index_, source_));
}

EnemyScriptRunner build_runner(const EnemyScriptText& text, const ContentDatabase& db,
                               EndBehavior end) {
    std::vector<std::unique_ptr<ScriptStep>> steps;
    steps.reserve(text.commands().size() + 1);

    bool any_timed = false;
    for (const auto& cmd : text.commands()) {
        steps.push_back(make_step(cmd, text.owner_index(), db));
        any_timed = any_timed || steps.back()->takes_time();
    }

    switch (end) {
        case EndBehavior::Exit:
            steps.push_back(make_exit_step());
            break;
        case EndBehavior::Loop:
            if (!any_timed)
                throw DataError("loop script needs a timed command");
            break;
        case EndBehavior::Hold:
            // Nothing added. The runner stops at the last step.
            break;
        case EndBehavior::SelfDestruct:
        steps.push_back(std::make_unique<SelfDestructStep>());
    break;
        
    }

    return EnemyScriptRunner(std::move(steps), end);
}