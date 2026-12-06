#include "gameplay/pattern_runtime.h"

#include <utility>

#include "gameplay/pattern_spawn.h"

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

// Emits the spawns due on `frame` for a list of nodes.
// ox, oy is the world position of the parent, including the pattern origin.
// scratch is reused across calls to avoid an allocation per primitive.
void emit_nodes(const std::vector<EmitNode>& nodes, int frame, double ox, double oy,
                BulletTracker& tracker, std::vector<SpawnRequest>& scratch) {
    for (const EmitNode& node : nodes) {
        const PatternLayer& layer = *node.layer;

        const int since_start = frame - layer.start_delay_frames;
        if (since_start < 0) continue;

        const int unit = unit_length(layer);
        const double lx = ox + layer.origin.x;
        const double ly = oy + layer.origin.y;

        // Each repeat starts interval_frames after the previous one.
        for (int k = 0; k < layer.repeat; ++k) {
            const int local = since_start - k * layer.interval_frames;
            if (local < 0 || local >= unit) continue;

            if (node.prim) {
                scratch.clear();
                node.prim->emit(*node.params, local, scratch);
                if (!scratch.empty()) {
                    spawn_pattern_bullets(tracker, scratch, lx, ly, *node.bullet_type);
                }
            } else {
                emit_nodes(node.children, local, lx, ly, tracker, scratch);
            }
        }
    }
}

}  // namespace

PatternRuntime::PatternRuntime(std::size_t max_instances) : cap_(max_instances) {
    instances_.reserve(cap_);
}

bool PatternRuntime::start(const PatternDef& def, const ContentDatabase& db,
                           double x, double y, EnemyHandle owner) {
    if (instances_.size() >= cap_) {
        ++failed_starts_;
        return false;
    }

    PatternInstance inst;
    inst.def = &def;
    inst.x = x + def.origin.x;
    inst.y = y + def.origin.y;
    inst.owner = owner;
    inst.layers.reserve(def.layers.size());
    for (const PatternLayer& layer : def.layers) {
        inst.layers.push_back(build_node(layer, db));
    }

    instances_.push_back(std::move(inst));
    return true;
}

void PatternRuntime::update(BulletTracker& tracker,
                            const std::function<bool(EnemyHandle)>& owner_alive) {
    std::vector<SpawnRequest> scratch;

    std::size_t i = 0;
    while (i < instances_.size()) {
        PatternInstance& inst = instances_[i];

        if (!owner_alive(inst.owner) || inst.frame >= inst.def->duration_frames) {
            remove_at(i);      // the instance swapped into slot i has not been checked yet
            continue;
        }

        emit_nodes(inst.layers, inst.frame, inst.x, inst.y, tracker, scratch);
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
