#include "gameplay/pattern_runtime.h"

#include <cmath>
#include <utility>

#include "gameplay/pattern_spawn.h"
#include "bullets.h"

namespace {

EmitNode build_node(const PatternLayer& layer, const ContentDatabase& db) {
    EmitNode node;
    node.layer = &layer;

    if (layer.is_pattern_ref) {
        const PatternDef& child = db.patterns.at(layer.name);
        node.children.reserve(child.layers.size());
        for (const PatternLayer& c : child.layers) {
            node.children.push_back(build_node(c, db));
        }
    } else {
        node.prim = find_primitive(layer.name);
        node.params = resolve_params(*node.prim, layer.overrides);
        node.bullet_type = &db.bullet_types.at(layer.bullet_type);
    }
    return node;
}

// Frames that one repeat of a layer is active. length_frames includes all repeats.
int unit_length(const PatternLayer& layer) {
    return layer.length_frames - (layer.repeat - 1) * layer.interval_frames;
}

// Rotates each request's offset and velocity by the pattern's rotation (cos, sin).
void rotate_requests(std::vector<SpawnRequest>& requests, double c, double s) {
    for (SpawnRequest& r : requests) {
        const double x = r.x;
        const double y = r.y;
        r.x = static_cast<float>(c * x - s * y);
        r.y = static_cast<float>(s * x + c * y);
        const double vx = r.vx;
        const double vy = r.vy;
        r.vx = static_cast<float>(c * vx - s * vy);
        r.vy = static_cast<float>(s * vx + c * vy);
    }
}

// Emits the spawns due on `frame` for a list of nodes.
// ox, oy is the world position of the parent, including the pattern origin.
// scratch is reused across calls to avoid an allocation per primitive.
void emit_nodes(const std::vector<EmitNode>& nodes, int frame, double ox, double oy,
                double rc, double rs, BulletTracker& tracker, BulletWorld& world,
                std::vector<SpawnRequest>& scratch) {
    for (const EmitNode& node : nodes) {
        const PatternLayer& layer = *node.layer;

        const int since_start = frame - layer.start_delay_frames;
        if (since_start < 0) continue;

        const int unit = unit_length(layer);
        const double lx = ox + rc * layer.origin.x - rs * layer.origin.y;
        const double ly = oy + rs * layer.origin.x + rc * layer.origin.y;

        // Each repeat starts interval_frames after the previous one.
        for (int k = 0; k < layer.repeat; ++k) {
            const int local = since_start - k * layer.interval_frames;
            if (local < 0 || local >= unit) continue;

            if (node.prim) {
                scratch.clear();
                node.prim->emit(*node.params, local, scratch);
                if (!scratch.empty()) {
                    rotate_requests(scratch, rc, rs);
                    spawn_pattern_bullets(tracker, scratch, lx, ly, *node.bullet_type, world);
                }
            } else {
                emit_nodes(node.children, local, lx, ly, rc, rs, tracker, world, scratch);
            }
        }
    }
}

}  // namespace

PatternRuntime::PatternRuntime(std::size_t max_instances) : cap_(max_instances) {
    instances_.reserve(cap_);
}

bool PatternRuntime::start(const PatternDef& def, const ContentDatabase& db,
                           double x, double y, EnemyHandle owner, double rotation_deg) {
    if (instances_.size() >= cap_) {
        ++failed_starts_;
        return false;
    }

    PatternInstance inst;
    inst.def = &def;
    const double rad = rotation_deg * 3.14159265358979323846 / 180.0;
    inst.rot_cos = std::cos(rad);
    inst.rot_sin = std::sin(rad);
    inst.x = x + inst.rot_cos * def.origin.x - inst.rot_sin * def.origin.y;
    inst.y = y + inst.rot_sin * def.origin.x + inst.rot_cos * def.origin.y;
    inst.owner = owner;
    inst.layers.reserve(def.layers.size());
    for (const PatternLayer& layer : def.layers) {
        inst.layers.push_back(build_node(layer, db));
    }

    instances_.push_back(std::move(inst));
    return true;
}

void PatternRuntime::update(BulletTracker& tracker, BulletWorld& world,
                            const std::function<bool(EnemyHandle)>& owner_alive) {
    std::vector<SpawnRequest> scratch;

    std::size_t i = 0;
    while (i < instances_.size()) {
        PatternInstance& inst = instances_[i];

        if (!owner_alive(inst.owner) || inst.frame >= inst.def->duration_frames) {
            remove_at(i);      // the instance swapped into slot i has not been checked yet
            continue;
        }

        emit_nodes(inst.layers, inst.frame, inst.x, inst.y,
                   inst.rot_cos, inst.rot_sin, tracker, world, scratch);
        ++inst.frame;
        ++i;
    }
}

void PatternRuntime::remove_at(std::size_t i) {
    if (i + 1 != instances_.size()) {
        instances_[i] = std::move(instances_.back());
    }
    instances_.pop_back();
}
//Stops every pattern instance started by a given enemy
void PatternRuntime::cancel_owner(EnemyHandle owner) {
    std::size_t i = 0;
    while (i < instances_.size()) {
        if (instances_[i].owner == owner) {
            remove_at(i);   // swap with last, so don't advance i
        } else {
            ++i;
        }
    }
}
