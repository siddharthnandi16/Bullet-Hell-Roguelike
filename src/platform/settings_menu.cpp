#include "platform/settings_menu.h"
#include "raylib.h"
#include <optional>

namespace {

Action action_at(std::size_t row) {
    return static_cast<Action>(row);
}

// Returns the action that would be left with no keys if `key` moved to `target`.
std::optional<Action> action_losing_its_last_key(const Controls& c,
                                                 Action target, int key) {
    for (std::size_t i = 0; i < kActionCount; ++i) {
        Action other = static_cast<Action>(i);
        if (other == target) continue;
        const auto& keys = c.keys(other);
        if (keys.size() == 1 && keys.front() == key) return other;
    }
    return std::nullopt;
}

void capture(SettingsState& s, int key) {
    Action a = action_at(s.cursor);

    if (key == KEY_ENTER || key == KEY_KP_ENTER) {
        s.message = "Enter is reserved for menus.";
        return;
    }
    if (!key_name(key)) {
        s.message = "That key cannot be bound.";
        return;
    }
    if (auto other = action_losing_its_last_key(s.working, a, key)) {
        s.message = std::string(action_name(*other)) +
                    " would have no keys. Pick another key.";
        return;
    }

    // Binding replaces the action's keys. bind() also removes the key from
    // any other action that held it.
    s.working.keys(a).clear();
    s.working.bind(a, key);
    s.capturing = false;
    s.message = std::string(action_name(a)) + " = " + key_name(key);
}

SettingsResult activate(SettingsState& s) {
    if (s.cursor < kActionCount) {
        s.capturing = true;
        s.message = "Press a key. Escape cancels.";
        return SettingsResult::Stay;
    }
    if (s.cursor == kActionCount) {
        s.working = default_controls();
        s.message = "Reset to defaults. Back saves.";
        return SettingsResult::Stay;
    }
    return SettingsResult::Close;   // Back row
}

} // namespace

SettingsState open_settings(const Controls& current) {
    SettingsState s;
    s.working = current;
    return s;
}

SettingsResult settings_update(SettingsState& s, int pressed_key,
                               bool up, bool down, bool enter, bool escape) {
    if (s.capturing) {
        if (pressed_key == 0) return SettingsResult::Stay;
        if (pressed_key == KEY_ESCAPE) {
            s.capturing = false;
            s.message = "Cancelled.";
            return SettingsResult::Stay;
        }
        capture(s, pressed_key);
        return SettingsResult::Stay;
    }

    if (up)   s.cursor = (s.cursor + kSettingsRowCount - 1) % kSettingsRowCount;
    if (down) s.cursor = (s.cursor + 1) % kSettingsRowCount;

    if (escape) return SettingsResult::Close;
    if (enter)  return activate(s);
    return SettingsResult::Stay;
}