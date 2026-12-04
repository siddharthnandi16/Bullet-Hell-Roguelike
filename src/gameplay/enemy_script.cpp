#include "enemy_script.h"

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

EnemyScript::EnemyScript(std::string source, std::size_t owner_index)
    : source_(std::move(source)), owner_index_(owner_index) {
    int depth = 0;
    std::string current;

    auto flush = [&]() {
        std::string cmd = trim(current);
        if (cmd.empty()) {
            throw std::invalid_argument("enemy script has an empty command: \"" + source_ + "\"");
        }
        commands_.push_back(std::move(cmd));
        current.clear();
    };

    for (char c : source_) {
        if (c == '(') {
            ++depth;
        } else if (c == ')') {
            if (depth == 0) {
                throw std::invalid_argument("enemy script has an unmatched ')': \"" + source_ + "\"");
            }
            --depth;
        } else if (c == ',' && depth == 0) {
            flush();
            continue;
        }
        current += c;
    }

    if (depth != 0) {
        throw std::invalid_argument("enemy script has an unclosed '(': \"" + source_ + "\"");
    }
    flush();
}

std::unique_ptr<ScriptStep> make_step(const std::string& command) {
    throw std::invalid_argument("unknown enemy command: \"" + command + "\"");
}

EnemyScriptRunner build_runner(const EnemyScriptText& text) {
    std::vector<std::unique_ptr<ScriptStep>> steps;
    for (const auto& cmd : text.commands()) {
        steps.push_back(make_step(cmd));
    }
    return EnemyScriptRunner(std::move(steps));
}