#include "gameplay/patterns.h"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "data/json_loader.h"

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kFramesPerSecond = 60.0f;

void check(bool ok, const std::string& primitive, const std::string& message) {
    if (!ok) {
        throw DataError("primitive '" + primitive + "': " + message);
    }
}

// Spawn at (x, y) moving at speed along angle_deg (0 = right).
SpawnRequest aimed(float x, float y, float angle_deg, float speed) {
    const float rad = angle_deg * kPi / 180.0f;
    return SpawnRequest{x, y, speed * std::cos(rad), speed * std::sin(rad)};
}

// Base for shapes that emit everything on local frame 0 and then have nothing more to do.
class InstantPrimitive : public Primitive {
public:
    void emit(const ResolvedParams& p, int local_frame,
              std::vector<SpawnRequest>& out) const override {
        if (local_frame == 0) {
            emit_burst(p, out);
        }
    }

protected:
    virtual void emit_burst(const ResolvedParams& p,
                            std::vector<SpawnRequest>& out) const = 0;
};

// Evenly spaced bullets on a circle, all fired outward.
class RingPrimitive final : public InstantPrimitive {
public:
    std::string name() const override { return "ring"; }

    std::vector<ParamSpec> params() const override {
        return {{"count", 12.0f}, {"speed", 120.0f}, {"phase_deg", 0.0f}};
    }

    void validate(const ResolvedParams& p) const override {
        check(p.get_int("count") >= 1, name(), "count must be at least 1");
        check(p.get("speed") >= 0.0f, name(), "speed must not be negative");
    }

protected:
    void emit_burst(const ResolvedParams& p,
                    std::vector<SpawnRequest>& out) const override {
        const int n = p.get_int("count");
        const float phase = p.get("phase_deg");
        const float speed = p.get("speed");
        for (int i = 0; i < n; ++i) {
            const float angle = phase + 360.0f * static_cast<float>(i) / static_cast<float>(n);
            out.push_back(aimed(0.0f, 0.0f, angle, speed));
        }
    }
};

// A fan of bullets from the origin, spread evenly from start_deg to end_deg.
// A span of 360 or more is treated as a full circle, with no duplicate at the end.
class SectorPrimitive final : public InstantPrimitive {
public:
    std::string name() const override { return "sector"; }

    std::vector<ParamSpec> params() const override {
        return {{"count", 5.0f},
                {"speed", 120.0f},
                {"start_deg", -30.0f},
                {"end_deg", 30.0f}};
    }

    void validate(const ResolvedParams& p) const override {
        check(p.get_int("count") >= 1, name(), "count must be at least 1");
        check(p.get("speed") >= 0.0f, name(), "speed must not be negative");
    }

protected:
    void emit_burst(const ResolvedParams& p,
                    std::vector<SpawnRequest>& out) const override {
        const int n = p.get_int("count");
        const float start = p.get("start_deg");
        const float span = p.get("end_deg") - start;
        const float speed = p.get("speed");

        if (n == 1) {
            out.push_back(aimed(0.0f, 0.0f, start, speed));
            return;
        }
        const float step = (std::fabs(span) >= 360.0f)
                               ? span / static_cast<float>(n)
                               : span / static_cast<float>(n - 1);
        for (int i = 0; i < n; ++i) {
            out.push_back(aimed(0.0f, 0.0f, start + step * static_cast<float>(i), speed));
        }
    }
};

// Bullets spaced evenly around the perimeter of a square, each fired outward from the center.
class SquarePrimitive final : public InstantPrimitive {
public:
    std::string name() const override { return "square"; }

    std::vector<ParamSpec> params() const override {
        return {{"count", 16.0f},
                {"half_size", 40.0f},
                {"speed", 120.0f},
                {"rotation_deg", 0.0f}};
    }

    void validate(const ResolvedParams& p) const override {
        check(p.get_int("count") >= 1, name(), "count must be at least 1");
        check(p.get("half_size") > 0.0f, name(), "half_size must be positive");
        check(p.get("speed") >= 0.0f, name(), "speed must not be negative");
    }

protected:
    void emit_burst(const ResolvedParams& p,
                    std::vector<SpawnRequest>& out) const override {
        const int n = p.get_int("count");
        const float h = p.get("half_size");
        const float speed = p.get("speed");
        const float rot = p.get("rotation_deg") * kPi / 180.0f;
        const float cos_r = std::cos(rot);
        const float sin_r = std::sin(rot);
        const float perimeter = 8.0f * h;

        for (int i = 0; i < n; ++i) {
            const float d = perimeter * static_cast<float>(i) / static_cast<float>(n);
            float px = 0.0f;
            float py = 0.0f;
            perimeter_point(d, h, px, py);

            // Rotate the point around the center.
            const float rx = px * cos_r - py * sin_r;
            const float ry = px * sin_r + py * cos_r;

            // Fire outward from the center. A point at the center is not fired.
            const float len = std::sqrt(rx * rx + ry * ry);
            float vx = 0.0f;
            float vy = 0.0f;
            if (len > 0.0f) {
                vx = speed * rx / len;
                vy = speed * ry / len;
            }
            out.push_back(SpawnRequest{rx, ry, vx, vy});
        }
    }

private:
    // Walks the perimeter starting at the bottom-left corner, going clockwise on screen.
    static void perimeter_point(float d, float h, float& x, float& y) {
        const float side = 2.0f * h;
        int idx = static_cast<int>(std::floor(d / side));
        if (idx > 3) idx = 3;  // guards against float rounding at the end
        const float s = d - static_cast<float>(idx) * side;
        switch (idx) {
            case 0:  x = -h + s; y = -h;     break;
            case 1:  x = h;      y = -h + s; break;
            case 2:  x = h - s;  y = h;      break;
            default: x = -h;     y = h - s;  break;
        }
    }
};

// A grid of bullets that all fire in one direction, like a wall.
class RectanglePrimitive final : public InstantPrimitive {
public:
    std::string name() const override { return "rectangle"; }

    std::vector<ParamSpec> params() const override {
        return {{"columns", 8.0f},
                {"rows", 3.0f},
                {"width", 200.0f},
                {"height", 40.0f},
                {"angle_deg", 90.0f},
                {"speed", 120.0f}};
    }

    void validate(const ResolvedParams& p) const override {
        check(p.get_int("columns") >= 1, name(), "columns must be at least 1");
        check(p.get_int("rows") >= 1, name(), "rows must be at least 1");
        check(p.get("width") >= 0.0f, name(), "width must not be negative");
        check(p.get("height") >= 0.0f, name(), "height must not be negative");
        check(p.get("speed") >= 0.0f, name(), "speed must not be negative");
    }

protected:
    void emit_burst(const ResolvedParams& p,
                    std::vector<SpawnRequest>& out) const override {
        const int cols = p.get_int("columns");
        const int rows = p.get_int("rows");
        const float w = p.get("width");
        const float h = p.get("height");
        const float angle = p.get("angle_deg");
        const float speed = p.get("speed");

        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const float x = (cols == 1) ? 0.0f
                    : -w / 2.0f + w * static_cast<float>(c) / static_cast<float>(cols - 1);
                const float y = (rows == 1) ? 0.0f
                    : -h / 2.0f + h * static_cast<float>(r) / static_cast<float>(rows - 1);
                out.push_back(aimed(x, y, angle, speed));
            }
        }
    }
};

// Bullets evenly spaced along a line segment centered on the origin.
// The line's orientation (angle_deg) and the fire direction (fire_deg) are separate.
class LinePrimitive final : public InstantPrimitive {
public:
    std::string name() const override { return "line"; }

    std::vector<ParamSpec> params() const override {
        return {{"count", 9.0f},
                {"length", 200.0f},
                {"angle_deg", 0.0f},
                {"fire_deg", 90.0f},
                {"speed", 120.0f}};
    }

    void validate(const ResolvedParams& p) const override {
        check(p.get_int("count") >= 1, name(), "count must be at least 1");
        check(p.get("length") >= 0.0f, name(), "length must not be negative");
        check(p.get("speed") >= 0.0f, name(), "speed must not be negative");
    }

protected:
    void emit_burst(const ResolvedParams& p,
                    std::vector<SpawnRequest>& out) const override {
        const int n = p.get_int("count");
        const float len = p.get("length");
        const float angle = p.get("angle_deg") * kPi / 180.0f;
        const float fire = p.get("fire_deg");
        const float speed = p.get("speed");

        for (int i = 0; i < n; ++i) {
            const float t = (n == 1) ? 0.0f
                : -len / 2.0f + len * static_cast<float>(i) / static_cast<float>(n - 1);
            const float x = t * std::cos(angle);
            const float y = t * std::sin(angle);
            out.push_back(aimed(x, y, fire, speed));
        }
    }
};

// An emitter moves horizontally and oscillates vertically. It fires bullets
// along fire_deg every fire_interval_frames. The layer's duration sets how long it runs.
// Bullets keep their own velocity and do not inherit the emitter's motion.
class SineWavePrimitive final : public Primitive {
public:
    std::string name() const override { return "sine_wave"; }

    std::vector<ParamSpec> params() const override {
        return {{"amplitude", 40.0f},
                {"period_frames", 120.0f},
                {"emitter_speed", 60.0f},
                {"fire_interval_frames", 6.0f},
                {"fire_deg", 90.0f},
                {"bullet_speed", 120.0f}};
    }

    bool requires_duration() const override { return true; }

    void validate(const ResolvedParams& p) const override {
        check(p.get("amplitude") >= 0.0f, name(), "amplitude must not be negative");
        check(p.get_int("period_frames") >= 1, name(), "period_frames must be at least 1");
        check(p.get_int("fire_interval_frames") >= 1, name(),
              "fire_interval_frames must be at least 1");
        check(p.get("bullet_speed") >= 0.0f, name(), "bullet_speed must not be negative");
    }

    void emit(const ResolvedParams& p, int local_frame,
              std::vector<SpawnRequest>& out) const override {
        if (local_frame % p.get_int("fire_interval_frames") != 0) return;

        const float seconds = static_cast<float>(local_frame) / kFramesPerSecond;
        const float x = p.get("emitter_speed") * seconds;
        const float phase = 2.0f * kPi * static_cast<float>(local_frame)
                            / static_cast<float>(p.get_int("period_frames"));
        const float y = p.get("amplitude") * std::sin(phase);

        out.push_back(aimed(x, y, p.get("fire_deg"), p.get("bullet_speed")));
    }
};

std::vector<std::unique_ptr<Primitive>> make_registry() {
    std::vector<std::unique_ptr<Primitive>> list;
    list.push_back(std::make_unique<RingPrimitive>());
    list.push_back(std::make_unique<SectorPrimitive>());
    list.push_back(std::make_unique<SquarePrimitive>());
    list.push_back(std::make_unique<RectanglePrimitive>());
    list.push_back(std::make_unique<LinePrimitive>());
    list.push_back(std::make_unique<SineWavePrimitive>());
    return list;
}

}  // namespace

// ---- ResolvedParams ----

ResolvedParams::ResolvedParams(std::map<std::string, float> values)
    : values_(std::move(values)) {}

float ResolvedParams::get(const std::string& name) const {
    return values_.at(name);
}

int ResolvedParams::get_int(const std::string& name) const {
    return static_cast<int>(std::lround(values_.at(name)));
}

// ---- Registry and resolution ----

const std::vector<std::unique_ptr<Primitive>>& primitive_registry() {
    static const auto registry = make_registry();
    return registry;
}

const Primitive* find_primitive(const std::string& name) {
    for (const auto& prim : primitive_registry()) {
        if (prim->name() == name) return prim.get();
    }
    return nullptr;
}

ResolvedParams resolve_params(const Primitive& prim,
                              const std::map<std::string, float>& overrides) {
    std::map<std::string, float> values;
    for (const auto& spec : prim.params()) {
        values[spec.name] = spec.default_value;
    }
    for (const auto& [key, value] : overrides) {
        if (values.find(key) == values.end()) {
            throw DataError("primitive '" + prim.name() + "' has no parameter '" + key + "'");
        }
        values[key] = value;
    }
    ResolvedParams resolved(std::move(values));
    prim.validate(resolved);
    return resolved;
}