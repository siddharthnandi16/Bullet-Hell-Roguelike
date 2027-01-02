#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "data/json_loader.h"
#include "data/bullet_rules.h"

struct RectBullet;
struct BulletTypeDef;
struct BulletWorld;

// Reads a "script" object: { "rules": [ ... ] }.
// child_names is the type's "children" list, in the same order as its child_types.
// Throws DataError with the file and key on any problem.
std::vector<BulletRule> parse_bullet_script(const JsonNode& script,
                                            const std::vector<std::string>& child_names);

// Runs a type's rules against one bullet. Called once per frame by BulletTracker::update,
// after the update tags and before movement.
void run_bullet_rules(RectBullet& b, const BulletTypeDef& type, BulletWorld& world);