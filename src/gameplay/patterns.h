#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

// One bullet to spawn. Positions are relative to the layer origin.
// Velocities are in logic units per second.
struct SpawnRequest {
    float x;
    float y;
    float vx;
    float vy;
};

struct ParamSpec {
    std::string name;
    float default_value;
};

// Parameter values after defaults and overrides have been applied and checked.
class ResolvedParams {
public:
    explicit ResolvedParams(std::map<std::string, float> values);

    float get(const std::string& name) const;
    int get_int(const std::string& name) const;  // rounds to nearest

private:
    std::map<std::string, float> values_;
};

// A shape. Given parameters and a local frame, it returns the spawns due on that frame.
// emit() is a pure function of its inputs, so a pattern can be rebuilt from its
// frame number and parameters after a suspend.
class Primitive {
public:
    virtual ~Primitive() = default;

    virtual std::string name() const = 0;
    virtual std::vector<ParamSpec> params() const = 0;

    // True if the shape has no natural length, so the layer must give one ("5s duration").
    virtual bool requires_duration() const { return false; }

    // Appends the spawns due on local_frame (0 is the layer start).
    // The caller only passes frames inside the layer's active length.
    virtual void emit(const ResolvedParams& p, int local_frame,
                      std::vector<SpawnRequest>& out) const = 0;

    // Throws DataError if a value is out of range.
    virtual void validate(const ResolvedParams& p) const = 0;
};

// All primitives known to the engine. Built once.
const std::vector<std::unique_ptr<Primitive>>& primitive_registry();

// Returns nullptr if no primitive has this name.
const Primitive* find_primitive(const std::string& name);

// Applies overrides to a primitive's defaults.
// Throws DataError for an unknown parameter name or an out-of-range value.
ResolvedParams resolve_params(const Primitive& prim,
                              const std::map<std::string, float>& overrides);