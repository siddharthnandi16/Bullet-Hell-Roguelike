#include "content/stage_def.h"

const StageVariant* StageDef::variant(Difficulty d) const {
    for (const StageVariant& v : variants) {
        if (v.difficulty == d) return &v;
    }
    return nullptr;
}

Ending select_ending(Difficulty source_difficulty, bool one_credit) {
    if (source_difficulty == Difficulty::Hard && one_credit)
        return Ending::Secret;
    return Ending::Bad;
}