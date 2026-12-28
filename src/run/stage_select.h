#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "content/stage_def.h"
#include "data/content_database.h"
#include "run/progression.h"

enum class SelectMode { Run, Practice };

// Run mode uses the first four values. Practice mode uses Practice only.
enum class FrameStatus { Selectable, Replay, NotEnoughLives, Locked, Practice };

enum class CursorMove { Left, Right, Up, Down };

// The clear that just happened. Its frame is where the line on screen starts.
struct LastClear {
    std::string stage_id;
    Difficulty played;
};

struct StageFrame {
    std::string stage_id;
    Difficulty difficulty;    // the variant this frame stands for
    FrameStatus status;
    std::string reason;       // shown in the status box when blocked; empty otherwise
    std::size_t column;       // 0 is the start stage
    bool is_start;
    bool is_final;

    // Start and final stages have one large frame. Other stages have two.
    bool is_large() const { return is_start || is_final; }

    bool enterable() const {
        return status == FrameStatus::Selectable || status == FrameStatus::Replay ||
               status == FrameStatus::Practice;
    }
};

struct StageSelectState {
    std::vector<StageFrame> frames;      // column by column; within a column, hard above easy
    std::size_t column_count = 0;
    std::size_t cursor = 0;              // index into frames
    std::optional<LastClear> last_clear;
    std::optional<std::size_t> from;     // frame of last_clear; empty when nothing is cleared
};

// Practice: every frame is Practice and no checks apply.
// Run: frames follow the progression. hard_locked applies the continue lock on top.
// Pass nullopt for last_clear when nothing has been cleared, and in Practice.
// Throws std::logic_error if the chain is broken or last_clear is not on it.
//bool hard_locked is always false and should no longer be used
StageSelectState build_stage_select(const ContentDatabase& db,
                                    const Progression& progression,
                                    SelectMode mode,
                                    int lives,
                                    bool hard_locked,
                                    const std::optional<LastClear>& last_clear);

// Left and Right move to the neighbouring column, keeping the difficulty row when possible.
// Up and Down switch between hard and easy in the same column. Large frames ignore Up and Down.
void move_cursor(StageSelectState& s, CursorMove d);

// Colour of the line from the cleared frame to the cursor frame.
// The cursor frame's difficulty decides the colour, except on the final stage,
// where it is the difficulty played before it. Empty when no line is drawn.
std::optional<Difficulty> line_difficulty(const StageSelectState& s);

// Text for the status box: the cursor frame's reason if blocked, otherwise "Stage unlocked".
std::string status_text(const StageSelectState& s);
