#include "gameplay/bullet_tags.h"
#include "data/json_loader.h"

namespace {
// Add tags to this table. Each entry is a name, its parameters, and its hooks. Example:
//   { "timeout", { {"frames", 240, 1, 1e9} }, nullptr, on_update_timeout },
constexpr double kPi = 3.14159265358979323846;
constexpr double kDegToRad = kPi / 180.0;
constexpr double kRadToDeg = 180.0 / kPi;

// Rotates the velocity by deg, keeping its speed.
void rotate_velocity(RectBullet& b, double deg) {
    const double r = deg * kDegToRad;
    const double c = std::cos(r);
    const double s = std::sin(r);
    set_velocity(b, b.vx * c - b.vy * s, b.vx * s + b.vy * c);
}

// Smallest signed turn from one angle to another, in degrees, in [-180, 180).
double turn_between(double from_deg, double to_deg) {
    return std::fmod(to_deg - from_deg + 540.0, 360.0) - 180.0;
}

// timeout: removes the bullet once it has lived `frames` frames.
void timeout_update(RectBullet& b, const BulletTag& tag, BulletWorld&) {
    if (static_cast<double>(b.age_frames) >= tag.params.at("frames")) {
        b.despawn_requested = true;
    }
}

// homing: turns the velocity toward the target by at most turn_rate_deg per second.
// target 0 = the player, 1 = the nearest enemy. With no enemy list, or no enemies,
// nothing is steered.
void homing_update(RectBullet& b, const BulletTag& tag, BulletWorld& world) {
    const double rate = tag.params.at("turn_rate_deg");
    if (rate <= 0.0) return;

    double tx = 0.0;
    double ty = 0.0;
    if (world.enemies == nullptr) {
        tx = world.player_x;
        ty = world.player_y;
    } else {
        if (world.enemies->empty()) return;
        double best = std::numeric_limits<double>::max();
        for (const Point& p : *world.enemies) {
            const double dx = p.x - b.x;
            const double dy = p.y - b.y;
            const double d2 = dx * dx + dy * dy;
            if (d2 < best) {
                best = d2;
                tx = p.x;
                ty = p.y;
            }
        }
    }

    const double speed = std::hypot(b.vx, b.vy);
    if (speed <= 0.0) return;

    const double current = std::atan2(b.vy, b.vx) * kRadToDeg;
    const double wanted = std::atan2(ty - b.y, tx - b.x) * kRadToDeg;
    const double max_step = rate * world.dt;
    const double step = std::clamp(turn_between(current, wanted), -max_step, max_step);

    const double r = (current + step) * kDegToRad;
    set_velocity(b, speed * std::cos(r), speed * std::sin(r));
}

// jitter: every interval_frames frames, picks a new random angle offset in
// [-amplitude_deg, amplitude_deg]. The offset is applied as a change from the last
// one, in registers[0], so other turning (homing, scripts) still applies.
void jitter_update(RectBullet& b, const BulletTag& tag, BulletWorld& world) {
    const double amp = tag.params.at("amplitude_deg");
    const int interval = static_cast<int>(tag.params.at("interval_frames"));
    if (amp <= 0.0 || world.rng == nullptr) return;
    if (b.age_frames <= 0 || b.age_frames % interval != 0) return;

    const double next = world.rng->uniform_real(-amp, amp);
    rotate_velocity(b, next - b.registers[0]);
    b.registers[0] = next;
}

const std::vector<BulletTagSpec>& registry_table() {
    static const std::vector<BulletTagSpec> specs = {
        { "timeout",
          { { "frames", 300.0, 1.0, 1e9 } },
          nullptr, timeout_update },
 { "homing",
          { { "turn_rate_deg", 0.0, 0.0, 3600.0 } },
          nullptr, homing_update },
        { "jitter",
          { { "amplitude_deg", 0.0, 0.0, 180.0 },
            { "interval_frames", 1.0, 1.0, 1e9 } },
          nullptr, jitter_update },
    };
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
