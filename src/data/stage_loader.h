#pragma once
#include <set>
#include <string>
#include <vector>
#include "content/stage_def.h"

// Parses one stage file. Throws DataError naming the file and key.
StageDef load_stage(const std::string& path);

// Loads every file in the directory.
std::vector<StageDef> load_all_stages(const std::string& dir);

// Cross-file checks, run after all content is loaded. Throws DataError on:
//  - a wave_pool_id, boss_id, or cutscene_id that does not exist
//  - a cutscene trigger with after_wave outside [1, min_waves]
//  - a variant with min_waves below 2
//  - a hard variant without requires_no_continue
//  - a stage with 2 variants that is marked is_final, or 1 variant that is not
void validate_stage(const StageDef& stage,
                    const std::set<std::string>& wave_pool_ids,
                    const std::set<std::string>& boss_ids,
                    const std::set<std::string>& cutscene_ids);
