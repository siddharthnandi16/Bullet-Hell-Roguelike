#pragma once
#include "data/content_database.h"
#include "bullets.h"
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <limits>

struct RectBullet;
struct BulletWorld;

// One numeric parameter a tag accepts. Values outside [min, max] are rejected at load.
struct BulletTagParam {
    std::string name;
    double default_value;
    double min;
    double max;
};

// A registered tag: its name, its parameters, and the C++ behaviour it adds.
// Each hook is optional. Leave it null if the tag only acts at one point.
// Hooks receive the resolved tag, so every declared parameter is present in tag.params.
struct BulletTagSpec {
    std::string name;
    std::vector<BulletTagParam> params;
    void (*on_spawn)(RectBullet& b, const BulletTag& tag, BulletWorld& world) = nullptr;
    void (*on_update)(RectBullet& b, const BulletTag& tag, BulletWorld& world) = nullptr;
};

// All registered tags. Empty until a tag is added in bullet_tags.cpp.
const std::vector<BulletTagSpec>& bullet_tag_registry();

// Returns the spec for a tag name, or nullptr if no tag has that name.
const BulletTagSpec* find_bullet_tag(const std::string& name);

// Checks the parameters written in JSON against the spec and fills in defaults.
// Throws DataError, prefixed with where, for an unknown parameter or a value out of range.
// The result has every declared parameter.
std::map<std::string, double> resolve_bullet_tag_params(
    const BulletTagSpec& spec,
    const std::map<std::string, double>& given,
    const std::string& where);
