#include "gameplay/bullet_tags.h"
#include "data/json_loader.h"

namespace {
// Add tags to this table. Each entry is a name, its parameters, and its hooks. Example:
//   { "timeout", { {"frames", 240, 1, 1e9} }, nullptr, on_update_timeout },
const std::vector<BulletTagSpec>& registry_table() {
    static const std::vector<BulletTagSpec> specs;   // empty until the first tag is added
    return specs;
}
} // namespace

const std::vector<BulletTagSpec>& bullet_tag_registry() {
    return registry_table();
}

const BulletTagSpec* find_bullet_tag(const std::string& name) {
    for (const BulletTagSpec& spec : registry_table()) {
        if (spec.name == name) return &spec;
    }
    return nullptr;
}

std::map<std::string, double> resolve_bullet_tag_params(
    const BulletTagSpec& spec,
    const std::map<std::string, double>& given,
    const std::string& where) {
    std::map<std::string, double> out;
    for (const BulletTagParam& p : spec.params) {
        out[p.name] = p.default_value;
    }

    for (const auto& [key, value] : given) {
        const BulletTagParam* param = nullptr;
        for (const BulletTagParam& p : spec.params) {
            if (p.name == key) param = &p;
        }
        if (param == nullptr) {
            throw DataError(where + ": tag '" + spec.name + "' has no parameter '" + key + "'");
        }
        if (value < param->min || value > param->max) {
            throw DataError(where + ": tag '" + spec.name + "' parameter '" + key +
                            "' must be between " + std::to_string(param->min) +
                            " and " + std::to_string(param->max));
        }
        out[key] = value;
    }
    return out;
}
