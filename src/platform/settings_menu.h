#pragma once
#include "platform/controls.h"
#include <cstddef>
#include <string>

// Rows: one per action, then "Reset to defaults", then "Back".
inline constexpr std::size_t kSettingsRowCount = kActionCount + 2;

struct SettingsState {
    Controls working;          // edits apply here until the menu closes
    std::size_t cursor = 0;
    bool capturing = false;    // waiting for a key for the selected action
    std::string message;       // status line shown at the bottom
};

enum class SettingsResult { Stay, Close };

SettingsState open_settings(const Controls& current);

// pressed_key: the first key pressed this frame, or 0. Read only while capturing.
// up, down, enter, escape: menu keys pressed this frame. Ignored while capturing.
SettingsResult settings_update(SettingsState& s, int pressed_key,
                               bool up, bool down, bool enter, bool escape);