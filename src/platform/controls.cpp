#include "platform/controls.h"
#include "raylib.h"
#include "data/json_loader.h"   // DataError, thrown by write_text_atomic
#include "run/save.h"           // write_text_atomic
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

struct KeyName { const char* name; int key; };

// One name per key. The name is what appears in the bindings file.
const KeyName kKeyNames[] = {
    // Letters
    {"A", KEY_A}, {"B", KEY_B}, {"C", KEY_C}, {"D", KEY_D}, {"E", KEY_E},
    {"F", KEY_F}, {"G", KEY_G}, {"H", KEY_H}, {"I", KEY_I}, {"J", KEY_J},
    {"K", KEY_K}, {"L", KEY_L}, {"M", KEY_M}, {"N", KEY_N}, {"O", KEY_O},
    {"P", KEY_P}, {"Q", KEY_Q}, {"R", KEY_R}, {"S", KEY_S}, {"T", KEY_T},
    {"U", KEY_U}, {"V", KEY_V}, {"W", KEY_W}, {"X", KEY_X}, {"Y", KEY_Y},
    {"Z", KEY_Z},

    // Digit row
    {"0", KEY_ZERO}, {"1", KEY_ONE}, {"2", KEY_TWO}, {"3", KEY_THREE},
    {"4", KEY_FOUR}, {"5", KEY_FIVE}, {"6", KEY_SIX}, {"7", KEY_SEVEN},
    {"8", KEY_EIGHT}, {"9", KEY_NINE},

    // Punctuation and symbols
    {"APOSTROPHE", KEY_APOSTROPHE}, {"COMMA", KEY_COMMA}, {"MINUS", KEY_MINUS},
    {"PERIOD", KEY_PERIOD}, {"SLASH", KEY_SLASH}, {"SEMICOLON", KEY_SEMICOLON},
    {"EQUAL", KEY_EQUAL}, {"LBRACKET", KEY_LEFT_BRACKET},
    {"BACKSLASH", KEY_BACKSLASH}, {"RBRACKET", KEY_RIGHT_BRACKET},
    {"GRAVE", KEY_GRAVE},

    // Whitespace and editing
    {"SPACE", KEY_SPACE}, {"ENTER", KEY_ENTER}, {"TAB", KEY_TAB},
    {"BACKSPACE", KEY_BACKSPACE}, {"INSERT", KEY_INSERT}, {"DELETE", KEY_DELETE},

    // Arrows and navigation
    {"UP", KEY_UP}, {"DOWN", KEY_DOWN}, {"LEFT", KEY_LEFT}, {"RIGHT", KEY_RIGHT},
    {"HOME", KEY_HOME}, {"END", KEY_END},
    {"PAGEUP", KEY_PAGE_UP}, {"PAGEDOWN", KEY_PAGE_DOWN},

    // Escape and system keys
    {"ESCAPE", KEY_ESCAPE}, {"PRINTSCREEN", KEY_PRINT_SCREEN},
    {"PAUSE", KEY_PAUSE}, {"CAPSLOCK", KEY_CAPS_LOCK},
    {"SCROLLLOCK", KEY_SCROLL_LOCK}, {"NUMLOCK", KEY_NUM_LOCK},
    {"MENU", KEY_KB_MENU},

    // Function keys
    {"F1", KEY_F1}, {"F2", KEY_F2}, {"F3", KEY_F3}, {"F4", KEY_F4},
    {"F5", KEY_F5}, {"F6", KEY_F6}, {"F7", KEY_F7}, {"F8", KEY_F8},
    {"F9", KEY_F9}, {"F10", KEY_F10}, {"F11", KEY_F11}, {"F12", KEY_F12},

    // Modifiers
    {"LSHIFT", KEY_LEFT_SHIFT}, {"LCTRL", KEY_LEFT_CONTROL},
    {"LALT", KEY_LEFT_ALT}, {"LSUPER", KEY_LEFT_SUPER},
    {"RSHIFT", KEY_RIGHT_SHIFT}, {"RCTRL", KEY_RIGHT_CONTROL},
    {"RALT", KEY_RIGHT_ALT}, {"RSUPER", KEY_RIGHT_SUPER},

    // Keypad
    {"KP0", KEY_KP_0}, {"KP1", KEY_KP_1}, {"KP2", KEY_KP_2}, {"KP3", KEY_KP_3},
    {"KP4", KEY_KP_4}, {"KP5", KEY_KP_5}, {"KP6", KEY_KP_6}, {"KP7", KEY_KP_7},
    {"KP8", KEY_KP_8}, {"KP9", KEY_KP_9},
    {"KPDECIMAL", KEY_KP_DECIMAL}, {"KPDIVIDE", KEY_KP_DIVIDE},
    {"KPMULTIPLY", KEY_KP_MULTIPLY}, {"KPSUBTRACT", KEY_KP_SUBTRACT},
    {"KPADD", KEY_KP_ADD}, {"KPENTER", KEY_KP_ENTER}, {"KPEQUAL", KEY_KP_EQUAL},
};

bool action_from_name(const std::string& s, Action& out) {
    for (std::size_t i = 0; i < kActionCount; ++i) {
        Action a = static_cast<Action>(i);
        if (s == action_name(a)) { out = a; return true; }
    }
    return false;
}

bool key_from_name(const std::string& s, int& out) {
    for (const KeyName& k : kKeyNames) {
        if (s == k.name) { out = k.key; return true; }
    }
    return false;
}

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    std::size_t b = s.find_first_not_of(ws);
    if (b == std::string::npos) return "";
    std::size_t e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

std::string to_upper(std::string s) {
    for (char& ch : s)
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return s;
}

void warn(const std::string& path, int line_no, const std::string& msg) {
    std::fprintf(stderr, "controls: %s line %d: %s\n",
                 path.c_str(), line_no, msg.c_str());
}

} // namespace

const char* action_name(Action a) {
    static const char* const names[kActionCount] = {
        "up", "down", "left", "right", "fire", "slow", "bomb"};
    return names[static_cast<std::size_t>(a)];
}

const char* key_name(int key) {
    for (const KeyName& k : kKeyNames)
        if (k.key == key) return k.name;
    return nullptr;
}
Controls load_controls(const std::string& path) {
    std::ifstream in(path);
    if (!in) return default_controls();   // no file yet: first run

    Controls loaded;
    std::string line;
    int line_no = 0;

    while (std::getline(in, line)) {
        ++line_no;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            warn(path, line_no, "expected 'action=KEY,...'");
            continue;
        }

        Action action = Action::Up;
        if (!action_from_name(trim(line.substr(0, eq)), action)) {
            warn(path, line_no, "unknown action");
            continue;
        }

        std::vector<int> keys;
        std::stringstream list(line.substr(eq + 1));
        std::string token;
        while (std::getline(list, token, ',')) {
            token = to_upper(trim(token));
            if (token.empty()) continue;

            int key = 0;
            if (key_from_name(token, key)) keys.push_back(key);
            else warn(path, line_no, "unknown key '" + token + "'");
        }

        loaded.keys(action) = keys;   // a later line for the same action wins
    }

    // Any action that ended up with no keys falls back to its default,
    // so a bad or missing line cannot leave the player without a control.
    Controls defaults = default_controls();
    for (std::size_t i = 0; i < kActionCount; ++i) {
        Action a = static_cast<Action>(i);
        if (loaded.keys(a).empty()) loaded.keys(a) = defaults.keys(a);
    }
    return loaded;
}

void save_controls(const Controls& c, const std::string& path) {
    std::string text = "# Key bindings. One action per line.\n";

    for (std::size_t i = 0; i < kActionCount; ++i) {
        Action a = static_cast<Action>(i);
        text += action_name(a);
        text += '=';

        bool first = true;
        for (int key : c.keys(a)) {
            const char* name = key_name(key);
            if (!name) continue;          // key not in kKeyNames; cannot be saved
            if (!first) text += ',';
            text += name;
            first = false;
        }
        text += '\n';
    }

    // Atomic write: on failure it throws DataError and the old file is kept.
    write_text_atomic(path, text);
}

bool Controls::down(Action a) const {
    for (int k : keys(a)) if (IsKeyDown(k)) return true;
    return false;
}

bool Controls::pressed(Action a) const {
    for (int k : keys(a)) if (IsKeyPressed(k)) return true;
    return false;
}

void Controls::bind(Action a, int key) {
    for (auto& list : keys_)
        list.erase(std::remove(list.begin(), list.end(), key), list.end());
    keys(a).push_back(key);
}

Controls default_controls() {
    Controls c;
    c.keys(Action::Up)    = {KEY_UP,    KEY_W};
    c.keys(Action::Down)  = {KEY_DOWN,  KEY_S};
    c.keys(Action::Left)  = {KEY_LEFT,  KEY_A};
    c.keys(Action::Right) = {KEY_RIGHT, KEY_D};
    c.keys(Action::Fire)  = {KEY_SPACE};
    c.keys(Action::Slow)  = {KEY_LEFT_SHIFT};
    c.keys(Action::Bomb)  = {KEY_X};
    return c;
}