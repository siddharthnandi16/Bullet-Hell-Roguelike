#pragma once
#include <array>
#include <string>
#include <vector>

enum class Action { Up, Down, Left, Right, Fire, Slow, Bomb, Count };

class Controls {
public:
    bool down(Action a) const;      // held this frame, any bound key
    bool pressed(Action a) const;   // went down this frame, any bound key

    std::vector<int>& keys(Action a) { return keys_[index(a)]; }
    const std::vector<int>& keys(Action a) const { return keys_[index(a)]; }

    // Gives `key` to `a` and removes it from every other action.
    void bind(Action a, int key);

private:
    static std::size_t index(Action a) { return static_cast<std::size_t>(a); }
    std::array<std::vector<int>, static_cast<std::size_t>(Action::Count)> keys_;
};

Controls default_controls();
Controls load_controls(const std::string& path);   // missing file -> defaults
void save_controls(const Controls& c, const std::string& path);

inline constexpr std::size_t kActionCount = static_cast<std::size_t>(Action::Count);

const char* action_name(Action a);
const char* key_name(int key);   // nullptr if the key is not in the table