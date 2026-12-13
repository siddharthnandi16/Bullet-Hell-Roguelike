#include "run/stage_select.h"

#include <set>
#include <stdexcept>
#include <utility>

namespace {

constexpr const char* kNotReached = "Not reached yet";
constexpr const char* kContinueUsed = "Continue used this run";
constexpr const char* kNotEnoughLives = "Not enough lives";
constexpr const char* kUnlocked = "Stage unlocked";

// Follows next_stage from the start stage to the final stage.
// check_progression rejects loops and unknown ids at load. These checks are a second line of defence.
std::vector<const StageDef*> chain_from_start(const ContentDatabase& db) {
    const StageDef* cur = nullptr;
    for (const auto& entry : db.stages) {
        if (entry.second.is_start) cur = &entry.second;
    }
    if (cur == nullptr)
        throw std::logic_error("stage select: no start stage in the database");

    std::vector<const StageDef*> chain;
    std::set<std::string> seen;
    while (true) {
        if (!seen.insert(cur->id).second)
            throw std::logic_error("stage select: progression loops at '" + cur->id + "'");
        chain.push_back(cur);

        if (cur->next_stage.empty()) break;

        auto it = db.stages.find(cur->next_stage);
        if (it == db.stages.end())
            throw std::logic_error("stage select: unknown next_stage '" + cur->next_stage + "'");
        cur = &it->second;
    }
    return chain;
}

// Run status: reach first, then the continue lock, then lives, then replay.
void apply_run_status(StageFrame& f, const Progression& progression, int lives,
                      bool hard_locked, bool requires_no_continue) {
    const StageStatus base = progression.stage_status(f.stage_id, lives);

    if (base == StageStatus::Locked) {
        f.status = FrameStatus::Locked;
        f.reason = kNotReached;
        return;
    }
    if (requires_no_continue && hard_locked) {
        f.status = FrameStatus::Locked;
        f.reason = kContinueUsed;
        return;
    }
    if (base == StageStatus::NotEnoughLives) {
        f.status = FrameStatus::NotEnoughLives;
        f.reason = kNotEnoughLives;
        return;
    }
    f.status = (base == StageStatus::Replay) ? FrameStatus::Replay : FrameStatus::Selectable;
}

std::optional<std::size_t> find_frame(const StageSelectState& s, std::size_t column, Difficulty d) {
    for (std::size_t i = 0; i < s.frames.size(); ++i) {
        if (s.frames[i].column == column && s.frames[i].difficulty == d) return i;
    }
    return std::nullopt;
}

std::optional<std::size_t> first_in_column(const StageSelectState& s, std::size_t column) {
    for (std::size_t i = 0; i < s.frames.size(); ++i) {
        if (s.frames[i].column == column) return i;
    }
    return std::nullopt;
}

std::optional<std::size_t> find_clear_frame(const StageSelectState& s, const LastClear& c) {
    for (std::size_t i = 0; i < s.frames.size(); ++i) {
        const StageFrame& f = s.frames[i];
        if (f.stage_id != c.stage_id) continue;
        if (f.is_large() || f.difficulty == c.played) return i;
    }
    return std::nullopt;
}

}  // namespace

StageSelectState build_stage_select(const ContentDatabase& db,
                                    const Progression& progression,
                                    SelectMode mode,
                                    int lives,
                                    bool hard_locked,
                                    const std::optional<LastClear>& last_clear) {
    StageSelectState s;
    const std::vector<const StageDef*> chain = chain_from_start(db);
    s.column_count = chain.size();

    auto add = [&](const StageDef& stage, const StageVariant& v, std::size_t column) {
        StageFrame f;
        f.stage_id = stage.id;
        f.difficulty = v.difficulty;
        f.column = column;
        f.is_start = stage.is_start;
        f.is_final = stage.is_final;

        if (mode == SelectMode::Practice) {
            f.status = FrameStatus::Practice;
        } else {
            apply_run_status(f, progression, lives, hard_locked, v.requires_no_continue);
        }
        s.frames.push_back(std::move(f));
    };

    for (std::size_t column = 0; column < chain.size(); ++column) {
        const StageDef& stage = *chain[column];

        if (stage.is_start || stage.is_final) {
            if (stage.variants.empty())
                throw std::logic_error("stage select: '" + stage.id + "' has no variant");
            add(stage, stage.variants.front(), column);
            continue;
        }

        // Hard on top, easy below.
        for (Difficulty d : {Difficulty::Hard, Difficulty::Easy}) {
            const StageVariant* v = stage.variant(d);
            if (v == nullptr)
                throw std::logic_error("stage select: '" + stage.id + "' is missing a variant");
            add(stage, *v, column);
        }
    }

    if (last_clear) {
        const std::optional<std::size_t> idx = find_clear_frame(s, *last_clear);
        if (!idx)
            throw std::logic_error("stage select: cleared stage '" + last_clear->stage_id +
                                   "' is not on the chain");
        s.last_clear = last_clear;
        s.from = idx;
    }

    // Start on the first frame the player can enter, or the first frame if none.
    s.cursor = 0;
    for (std::size_t i = 0; i < s.frames.size(); ++i) {
        if (s.frames[i].status == FrameStatus::Selectable ||
            s.frames[i].status == FrameStatus::Practice) {
            s.cursor = i;
            break;
        }
    }

    return s;
}

void move_cursor(StageSelectState& s, CursorMove d) {
    if (s.frames.empty()) return;

    const StageFrame& cur = s.frames[s.cursor];
    std::optional<std::size_t> next;

    switch (d) {
        case CursorMove::Left:
        case CursorMove::Right: {
            if (d == CursorMove::Left && cur.column == 0) return;
            if (d == CursorMove::Right && cur.column + 1 >= s.column_count) return;

            const std::size_t target = (d == CursorMove::Left) ? cur.column - 1 : cur.column + 1;
            next = find_frame(s, target, cur.difficulty);
            if (!next) next = first_in_column(s, target);
            break;
        }
        case CursorMove::Up:
        case CursorMove::Down: {
            if (cur.is_large()) return;
            const Difficulty row = (d == CursorMove::Up) ? Difficulty::Hard : Difficulty::Easy;
            next = find_frame(s, cur.column, row);
            break;
        }
    }

    if (next) s.cursor = *next;
}

std::optional<Difficulty> line_difficulty(const StageSelectState& s) {
    if (!s.from || !s.last_clear || s.frames.empty()) return std::nullopt;

    const StageFrame& cur = s.frames[s.cursor];
    if (cur.is_final) return s.last_clear->played;
    return cur.difficulty;
}

std::string status_text(const StageSelectState& s) {
    if (s.frames.empty()) return kUnlocked;

    const StageFrame& cur = s.frames[s.cursor];
    return cur.reason.empty() ? std::string(kUnlocked) : cur.reason;
}
