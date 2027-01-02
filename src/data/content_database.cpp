#include "data/content_database.h"
#include "data/json_loader.h"
#include "gameplay/patterns.h"
#include "gameplay/bullet_script.h"
#include "gameplay/bullet_tags.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdio>

namespace fs = std::filesystem;

namespace {

void ensure(bool ok, const JsonNode& at, const std::string& message) {
    if (!ok) throw DataError(at.where() + ": " + message);
}

template <typename T>
void require_ref(const std::map<std::string, T>& table, const JsonNode& at,
                 const std::string& name, const char* kind) {
    if (!table.count(name))
        throw DataError(at.where() + ": unknown " + kind + " '" + name + "'");
}

template <typename T>
void add_unique(std::map<std::string, T>& table, T def, const std::string& where) {
    if (table.count(def.id))
        throw DataError(where + ": duplicate id '" + def.id + "'");
    std::string key = def.id;
    table.emplace(std::move(key), std::move(def));
}

std::vector<std::string> optional_strings(const JsonNode& n, const char* key) {
    if (!n.has(key)) return {};
    return n.get_strings(key);
}

void check_aim(const std::string& aim, const JsonNode& at) {
    ensure(aim == "fixed" || aim == "at_target" || aim == "tracking", at,
           "aim must be fixed, at_target, or tracking");
}

Offset parse_offset(const JsonNode& n) {
    n.require_only({"offset_x", "offset_y"});
    return Offset{n.get_int("offset_x"), n.get_int("offset_y")};
}

std::vector<std::string> parse_glyph(const JsonNode& g) {
    std::vector<std::string> rows;
    for (const JsonNode& r : g.items()) rows.push_back(r.as_string());
    ensure(!rows.empty(), g, "glyph needs at least one row");

    const std::size_t cols = rows.front().size();
    ensure(cols > 0, g, "glyph rows cannot be empty");

    for (const std::string& row : rows) {
        ensure(row.size() == cols, g, "every glyph row must be the same length");
        for (char ch : row)
            ensure(ch >= 0x20 && ch <= 0x7E, g,
                   "each glyph cell must be one printable ASCII character");
    }
    return rows;
}

TuningDef parse_tuning(const JsonNode& n) {
    n.require_only({"continues", "bombs_start", "bombs_max", "lives_penalty",
                    "multiplier_min", "multiplier_max", "shop_size",
                    "max_bullets", "speed_floor_ratio", "max_lives",
                    "max_pattern_levels"});
    TuningDef t;
    t.continues = n.get_int("continues");
    t.bombs_start = n.get_int("bombs_start");
    t.bombs_max = n.get_int("bombs_max");
    t.lives_penalty = n.get_number("lives_penalty");
    t.multiplier_min = n.get_number("multiplier_min");
    t.multiplier_max = n.get_number("multiplier_max");
    t.shop_size = n.get_int("shop_size");
    t.max_bullets = n.get_int("max_bullets");
    t.speed_floor_ratio = n.get_number("speed_floor_ratio");
    t.max_lives = n.get_int("max_lives");
    t.max_pattern_levels = n.get_int("max_pattern_levels");

    ensure(t.continues >= 0, n.child("continues"), "must be 0 or more");
    ensure(t.bombs_start >= 0 && t.bombs_start <= t.bombs_max, n,
           "bombs_start must be between 0 and bombs_max");
    ensure(t.lives_penalty >= 0.0, n.child("lives_penalty"), "must be 0 or more");
    ensure(t.multiplier_min > 0.0 && t.multiplier_min <= t.multiplier_max, n,
           "multiplier_min must be positive and no greater than multiplier_max");
    ensure(t.shop_size >= 1, n.child("shop_size"), "must be at least 1");
    ensure(t.max_bullets >= 1, n.child("max_bullets"), "must be at least 1");
    ensure(t.speed_floor_ratio > 1.0, n.child("speed_floor_ratio"),
           "must be greater than 1.0, so the floor comes after par");
    ensure(t.max_pattern_levels >= 1, n.child("max_pattern_levels"), "must be at least 1");
    return t;
}

std::map<std::string, Rgba> parse_palette(const JsonNode& n) {
    std::map<std::string, Rgba> out;
    for (const auto& [role, value] : n.members()) {
        const std::vector<JsonNode> parts = value.items();
        ensure(parts.size() == 3 || parts.size() == 4, value,
               "color must be [r, g, b] or [r, g, b, a]");
        std::uint8_t channels[4] = {0, 0, 0, 255};
        for (std::size_t i = 0; i < parts.size(); ++i) {
            const int v = parts[i].as_int();
            ensure(v >= 0 && v <= 255, parts[i], "channel must be 0 to 255");
            channels[i] = static_cast<std::uint8_t>(v);
        }
        out[role] = Rgba{channels[0], channels[1], channels[2], channels[3]};
    }
    return out;
}


std::vector<BulletTag> parse_bullet_tags(const JsonNode& n) {
    std::vector<BulletTag> out;
    if (!n.has("tags")) return out;
    for (const JsonNode& t : n.get_array("tags")) {
        BulletTag tag;
        tag.name = t.get_string("name");
        const BulletTagSpec* spec = find_bullet_tag(tag.name);
        ensure(spec != nullptr, t, "unknown bullet tag '" + tag.name + "'");

        std::map<std::string, double> given;
        for (const auto& [key, value] : t.members()) {
            if (key == "name") continue;
            given[key] = value.as_number();
        }
        tag.params = resolve_bullet_tag_params(*spec, given, t.where());
        out.push_back(std::move(tag));
    }
    return out;
}

BulletTypeDef parse_bullet_type(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "width", "height", "base_speed", "damage",
                    "color", "tags", "children", "script", "shape"});
    BulletTypeDef b;
    b.id = n.get_string("id");
    b.width = n.get_int("width");
    b.height = n.get_int("height");
    ensure(b.width >= 1 && b.height >= 1, n, "width and height must be at least 1");
    b.base_speed = n.get_number("base_speed");
    ensure(b.base_speed > 0.0, n.child("base_speed"), "must be positive");
    b.damage = n.get_int("damage");
    ensure(b.damage >= 0, n.child("damage"), "must be 0 or more");
    b.color = n.get_string("color");
    require_ref(db.palette, n, b.color, "palette color");
    b.shape = n.get_string("shape");
    b.tags = parse_bullet_tags(n);
    b.children = optional_strings(n, "children");
    // Children must already be set: action child names are checked against them here.
    if (n.has("script")) b.rules = parse_bullet_script(n.child("script"), b.children);
    return b;
}

WeaponDef parse_weapon(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "display_name", "bullet_type", "fire_interval_frames",
                    "starting_level", "tags", "levels"});
    WeaponDef w;
    w.id = n.get_string("id");
    w.display_name = n.get_string("display_name");
    w.bullet_type = n.get_string("bullet_type");
    require_ref(db.bullet_types, n, w.bullet_type, "bullet type");
    w.fire_interval_frames = n.get_int("fire_interval_frames");
    ensure(w.fire_interval_frames > 0, n.child("fire_interval_frames"), "must be positive");
    w.starting_level = n.get_int("starting_level");
    w.tags = optional_strings(n, "tags");

    for (const JsonNode& l : n.get_array("levels")) {
        l.require_only({"bullet_count", "angle_deg"});
        WeaponLevel lv;
        lv.bullet_count = l.get_int("bullet_count");
        lv.angle_deg = l.get_number("angle_deg");
        ensure(lv.bullet_count >= 1, l.child("bullet_count"), "must be at least 1");
        w.levels.push_back(lv);
    }
    ensure(!w.levels.empty(), n.child("levels"), "needs at least one level");
    ensure(w.starting_level >= 1 && static_cast<std::size_t>(w.starting_level) <= w.levels.size(),
           n.child("starting_level"), "must be a valid level index, counting from 1");
    return w;
}

// ---- Pattern call syntax ----

struct ParsedCall {
    std::string name;
    bool has_args = false;                     // true if written with parentheses
    std::map<std::string, float> keywords;     // "10radius" -> radius = 10
    std::optional<double> duration_seconds;    // "5s duration"
    std::vector<std::string> bare;             // identifiers with no number
};

[[noreturn]] void call_error(const JsonNode& at, const std::string& message) {
    throw DataError(at.where() + ": " + message);
}

bool starts_ident(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
bool continues_ident(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }
bool starts_number(char c) { return std::isdigit(static_cast<unsigned char>(c)) || c == '-' || c == '.'; }

ParsedCall parse_call(const std::string& text, const JsonNode& at) {
    ParsedCall call;
    std::size_t i = 0;
    const std::size_t end = text.size();

    auto skip_spaces = [&] { while (i < end && text[i] == ' ') ++i; };
    auto read_ident = [&]() {
        const std::size_t start = i;
        if (i < end && starts_ident(text[i])) {
            ++i;
            while (i < end && continues_ident(text[i])) ++i;
        }
        return text.substr(start, i - start);
    };

    skip_spaces();
    call.name = read_ident();
    if (call.name.empty()) call_error(at, "call needs a shape or pattern name");
    skip_spaces();
    if (i == end) return call;

    if (text[i] != '(') call_error(at, "expected '(' after '" + call.name + "'");
    ++i;
    call.has_args = true;

    skip_spaces();
    while (i < end && text[i] != ')') {
        if (starts_number(text[i])) {
            const std::size_t start = i;
            if (text[i] == '-') ++i;
            while (i < end && (std::isdigit(static_cast<unsigned char>(text[i])) || text[i] == '.')) ++i;
            double value = 0.0;
            try {
                value = std::stod(text.substr(start, i - start));
            } catch (const std::logic_error&) {
                call_error(at, "bad number in call");
            }

            skip_spaces();
            std::string keyword = read_ident();
            bool seconds = false;
            if (keyword == "s") {
                seconds = true;
                skip_spaces();
                keyword = read_ident();
            }
            if (keyword.empty())
                call_error(at, "a number needs a parameter name, e.g. 10radius or 5s duration");

            if (keyword == "duration") {
                if (!seconds) call_error(at, "duration needs seconds, e.g. 5s duration");
                if (call.duration_seconds) call_error(at, "duration given twice");
                call.duration_seconds = value;
            } else {
                if (seconds) call_error(at, "only duration takes seconds");
                if (call.keywords.count(keyword))
                    call_error(at, "parameter '" + keyword + "' given twice");
                call.keywords[keyword] = static_cast<float>(value);
            }
        } else if (starts_ident(text[i])) {
            call.bare.push_back(read_ident());
        } else {
            call_error(at, "expected a number or a name in call");
        }

        skip_spaces();
        if (i < end && text[i] == ',') {
            ++i;
            skip_spaces();
            if (i < end && text[i] == ')') call_error(at, "trailing comma in call");
        } else if (!(i < end && text[i] == ')')) {
            call_error(at, "expected ',' or ')' in call");
        }
    }

    if (i == end) call_error(at, "missing ')' in call");
    ++i;  // consume ')'
    skip_spaces();
    if (i != end) call_error(at, "unexpected text after call");
    return call;
}
// Like ensure, but names the key without looking it up unless the check fails.
void ensure_key(bool ok, const JsonNode& parent, const char* key, const std::string& message) {
    if (!ok) throw DataError(parent.where() + "." + key + ": " + message);
}

PatternLayer parse_layer(const JsonNode& l, const ContentDatabase& db) {
    l.require_only({"call", "start_delay_frames", "origin", "aim", "rotate_deg",
                    "mirror_x", "mirror_y", "speed_scale", "repeat", "interval_frames"});
    PatternLayer layer;

    const JsonNode call_node = l.child("call");
    const ParsedCall call = parse_call(l.get_string("call"), call_node);
    layer.name = call.name;

    if (call.duration_seconds) {
        const long frames = std::lround(*call.duration_seconds * 60.0);
        if (frames < 1) call_error(call_node, "duration must be at least one frame");
        layer.duration_frames = static_cast<int>(frames);
    }

    if (const Primitive* prim = find_primitive(call.name)) {
        if (!call.has_args)
            call_error(call_node, "shape '" + call.name +
                       "' needs arguments, e.g. ring(10radius, basic_pellet)");
        if (prim->requires_duration() && !call.duration_seconds)
            call_error(call_node, "shape '" + call.name + "' needs a duration, e.g. 5s duration");
        if (call.bare.size() != 1)
            call_error(call_node, "a shape needs exactly one bullet type");

        layer.bullet_type = call.bare.front();
        require_ref(db.bullet_types, call_node, layer.bullet_type, "bullet type");
        layer.overrides = call.keywords;
        try {
            resolve_params(*prim, layer.overrides);   // checks parameter names and ranges
        } catch (const DataError& e) {
            call_error(call_node, e.what());
        }
    } else {
        layer.is_pattern_ref = true;   // checked after all patterns are loaded
        if (call.has_args || !call.bare.empty() || !call.keywords.empty() || call.duration_seconds)
            call_error(call_node,
                       "'" + call.name + "' is a pattern and takes no arguments or duration");
    }

    layer.start_delay_frames = l.has("start_delay_frames") ? l.get_int("start_delay_frames") : 0;
    ensure_key(layer.start_delay_frames >= 0, l, "start_delay_frames", "must be 0 or more");

    layer.origin = l.has("origin") ? parse_offset(l.child("origin")) : Offset{};

    if (l.has("aim")) {
        layer.aim = l.get_string("aim");
        check_aim(*layer.aim, l.child("aim"));
    }

    layer.rotate_deg = l.has("rotate_deg") ? l.get_number("rotate_deg") : 0.0;
    layer.mirror_x = l.has("mirror_x") ? l.get_bool("mirror_x") : false;
    layer.mirror_y = l.has("mirror_y") ? l.get_bool("mirror_y") : false;

    layer.speed_scale = l.has("speed_scale") ? l.get_number("speed_scale") : 1.0;
    ensure_key(layer.speed_scale > 0.0, l, "speed_scale", "must be positive");

    layer.repeat = l.has("repeat") ? l.get_int("repeat") : 1;
    ensure_key(layer.repeat >= 1, l, "repeat", "must be at least 1");

    layer.interval_frames = l.has("interval_frames") ? l.get_int("interval_frames") : 0;
    ensure_key(layer.interval_frames >= 0, l, "interval_frames", "must be 0 or more");
    ensure(layer.repeat == 1 || layer.interval_frames > 0, l,
           "a layer that repeats needs interval_frames above 0");

    return layer;
}

const std::set<std::string>& known_pattern_tags() {
    static const std::set<std::string> tags;   // empty until tag behaviours are implemented
    return tags;
}

PatternDef parse_pattern(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "origin", "aim", "tags", "layers"});
    PatternDef p;
    p.id = n.get_string("id");
    p.where = n.where();
    p.origin = n.has("origin") ? parse_offset(n.child("origin")) : Offset{};

    if (n.has("aim")) {
        p.aim = n.get_string("aim");
        check_aim(p.aim, n.child("aim"));
    }

    p.tags = optional_strings(n, "tags");
    for (const std::string& tag : p.tags)
        ensure(known_pattern_tags().count(tag) > 0, n, "unknown tag '" + tag + "'");

    for (const JsonNode& l : n.get_array("layers")) p.layers.push_back(parse_layer(l, db));
    ensure(!p.layers.empty(), n.child("layers"), "needs at least one layer");
    return p;
}

// ---- Pattern reference resolution (runs after all patterns are parsed) ----

void resolve_pattern(const std::string& id, std::map<std::string, PatternDef>& pats,
                     std::set<std::string>& done, std::vector<std::string>& path,
                     int max_levels) {
    if (done.count(id)) return;
    if (std::find(path.begin(), path.end(), id) != path.end())
        throw DataError(pats.at(id).where + ": pattern '" + id + "' refers back to itself");

    path.push_back(id);
    PatternDef& p = pats.at(id);
    int duration = 0;
    int levels = 1;

    for (PatternLayer& layer : p.layers) {
        int unit = 0;
        if (layer.is_pattern_ref) {
            auto child = pats.find(layer.name);
            if (child == pats.end())
                throw DataError(p.where + ": unknown shape or pattern '" + layer.name + "'");
            resolve_pattern(layer.name, pats, done, path, max_levels);
            unit = child->second.duration_frames;
            levels = std::max(levels, 1 + child->second.nesting_levels);
        } else {
            // Shapes that require a duration were checked in parse_layer.
            // Instant shapes are 1 frame long unless the layer gives a duration.
            unit = layer.duration_frames ? *layer.duration_frames : 1;
        }

        layer.length_frames = (layer.repeat - 1) * layer.interval_frames + unit;
        duration = std::max(duration, layer.start_delay_frames + layer.length_frames);
    }

    if (levels > max_levels)
        throw DataError(p.where + ": pattern '" + id + "' nests " + std::to_string(levels) +
                        " levels; the limit is " + std::to_string(max_levels));

    p.duration_frames = duration;
    p.nesting_levels = levels;
    path.pop_back();
    done.insert(id);
}

EnemyDef parse_enemy(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "width", "height", "max_health", "weapons", "glyph",
                    "color", "contact_damage", "bomb_immune", "required_to_clear", "tags"});
    EnemyDef e;
    e.id = n.get_string("id");
    e.width = n.get_int("width");
    e.height = n.get_int("height");
    ensure(e.width >= 1 && e.height >= 1, n, "width and height must be at least 1");
    e.max_health = n.get_int("max_health");
    ensure(e.max_health > 0, n.child("max_health"), "must be positive");
    e.weapons = n.get_strings("weapons");
    for (const std::string& w : e.weapons) require_ref(db.weapons, n, w, "weapon");
    e.glyph = parse_glyph(n.child("glyph"));
    e.color = n.get_string("color");
    require_ref(db.palette, n, e.color, "palette color");
    e.contact_damage = n.get_int("contact_damage");
    ensure(e.contact_damage >= 0, n.child("contact_damage"), "must be 0 or more");
    e.bomb_immune = n.get_bool("bomb_immune");
    e.required_to_clear = n.get_bool("required_to_clear");
    e.tags = optional_strings(n, "tags");
    return e;
}

ShipDef parse_ship(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "width", "height", "speed", "starting_bombs",
                    "bomb_type", "special_rules", "starting_weapon"});
    ShipDef s;
    s.id = n.get_string("id");
    s.width = n.get_int("width");
    s.height = n.get_int("height");
    ensure(s.width >= 1 && s.height >= 1, n, "width and height must be at least 1");
    s.speed = n.get_number("speed");
    ensure(s.speed > 0.0, n.child("speed"), "must be positive");
    s.starting_bombs = n.get_int("starting_bombs");
    ensure(s.starting_bombs >= 0 && s.starting_bombs <= db.tuning.bombs_max,
           n.child("starting_bombs"), "must be between 0 and bombs_max in tuning");
    s.bomb_type = n.get_string("bomb_type");
    s.special_rules = n.get_string("special_rules");
    s.starting_weapon = n.get_string("starting_weapon");
    require_ref(db.weapons, n, s.starting_weapon, "weapon");
    return s;
}

EffectType effect_type_from(const std::string& name) {
    if (name == "stat_change") return EffectType::StatChange;
    if (name == "grant_special") return EffectType::GrantSpecial;
    if (name == "grant_weapon") return EffectType::GrantWeapon;
    if (name == "raise_main_weapon_level") return EffectType::RaiseMainWeaponLevel;
    if (name == "grant_life") return EffectType::GrantLife;
    throw DataError("unknown effect type '" + name + "'");
}

UpgradeEffect parse_effect(const JsonNode& e, const ContentDatabase& db) {
    const std::string type = e.get_string("type");
    switch (effect_type_from(type)) {
    case EffectType::StatChange:
        e.require_only({"type", "stat", "amount"});
        return {EffectType::StatChange, e.get_string("stat"), e.get_number("amount")};
    case EffectType::GrantSpecial:
        e.require_only({"type", "special"});
        return {EffectType::GrantSpecial, e.get_string("special"), 0.0};
    case EffectType::GrantWeapon: {
        e.require_only({"type", "weapon"});
        const std::string weapon = e.get_string("weapon");
        require_ref(db.weapons, e, weapon, "weapon");
        return {EffectType::GrantWeapon, weapon, 0.0};
    }
    case EffectType::RaiseMainWeaponLevel:
        e.require_only({"type", "amount"});
        return {EffectType::RaiseMainWeaponLevel, "", static_cast<double>(e.get_int("amount"))};
    case EffectType::GrantLife:
        e.require_only({"type", "amount"});
        return {EffectType::GrantLife, "", static_cast<double>(e.get_int("amount"))};
    }
    e.fail("unreachable effect type");
}

UpgradeKind parse_kind(const JsonNode& n) {
    const std::string k = n.get_string("kind");
    if (k == "stat") return UpgradeKind::Stat;
    if (k == "special") return UpgradeKind::Special;
    if (k == "weapon") return UpgradeKind::Weapon;
    if (k == "life") return UpgradeKind::Life;
    n.child("kind").fail("kind must be stat, special, weapon, or life");
}

UpgradeDef parse_upgrade(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "display_name", "description", "kind", "price",
                    "max_purchases", "cooldown_frames", "effects", "rules"});
    UpgradeDef u;
    u.id = n.get_string("id");
    u.display_name = n.get_string("display_name");
    u.description = n.get_string("description");
    u.kind = parse_kind(n);
    u.price = n.get_int("price");
    ensure(u.price >= 0, n.child("price"), "must be 0 or more");
    u.max_purchases = n.has("max_purchases") ? n.get_int("max_purchases") : 1;
    ensure(u.max_purchases >= 1, n.child("max_purchases"), "must be at least 1");

    if (n.has("cooldown_frames")) {
        ensure(u.kind == UpgradeKind::Special, n.child("cooldown_frames"),
               "cooldown_frames is only allowed on special upgrades");
        u.cooldown_frames = n.get_int("cooldown_frames");
        ensure(*u.cooldown_frames > 0, n.child("cooldown_frames"), "must be positive");
    }
    ensure(u.kind != UpgradeKind::Special || u.cooldown_frames.has_value(), n,
           "special upgrades need cooldown_frames");

    for (const JsonNode& e : n.get_array("effects")) u.effects.push_back(parse_effect(e, db));
    ensure(!u.effects.empty(), n.child("effects"), "needs at least one effect");
    u.rules = optional_strings(n, "rules");
    return u;
}

WaveDef parse_wave(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "difficulty", "base_payout", "par_seconds",
                    "timeout_frames", "tags", "spawns"});
    WaveDef w;
    w.id = n.get_string("id");
    w.difficulty = n.get_int("difficulty");
    ensure(w.difficulty >= 1 && w.difficulty <= 5, n.child("difficulty"), "must be 1 to 5");
    w.base_payout = n.get_int("base_payout");
    ensure(w.base_payout >= 0, n.child("base_payout"), "must be 0 or more");
    w.par_seconds = n.get_number("par_seconds");
    ensure(w.par_seconds > 0.0, n.child("par_seconds"), "must be positive");
    w.timeout_frames = n.get_int("timeout_frames");
    ensure(w.timeout_frames > 0, n.child("timeout_frames"), "must be positive");
    w.tags = optional_strings(n, "tags");

    for (const JsonNode& s : n.get_array("spawns")) {
        s.require_only({"enemy", "start_frame", "x", "y", "script", "end_behavior"});
        SpawnDef sp;
        sp.enemy = s.get_string("enemy");
        require_ref(db.enemies, s, sp.enemy, "enemy");
        sp.start_frame = s.get_int("start_frame");
        ensure(sp.start_frame >= 0 && sp.start_frame < w.timeout_frames,
               s.child("start_frame"), "must be at least 0 and below timeout_frames");
        sp.x = s.get_int("x");
        sp.y = s.get_int("y");
        sp.script = s.get_string("script");
        sp.end_behavior = s.get_string("end_behavior");
        w.spawns.push_back(std::move(sp));
    }
    return w;
}

// ---- Wave pools ----

std::size_t weighted_count(const WavePool& pool, Difficulty d) {
    std::size_t count = 0;
    for (const WavePoolEntry& e : pool.entries)
        if (e.weight.at(d) > 0) ++count;
    return count;
}

WavePool parse_wave_pool(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "entries"});
    WavePool pool;
    pool.id = n.get_string("id");

    std::set<std::string> seen;
    for (const JsonNode& e : n.get_array("entries")) {
        e.require_only({"wave_id", "weight"});
        WavePoolEntry entry;
        entry.wave_id = e.get_string("wave_id");
        require_ref(db.waves, e, entry.wave_id, "wave");
        ensure(seen.insert(entry.wave_id).second, e,
               "wave '" + entry.wave_id + "' is listed twice in this pool");

        const JsonNode weight = e.child("weight");
        weight.require_only({"easy", "hard"});
        // A missing difficulty means weight 0: the wave is never picked at that difficulty.
        entry.weight[Difficulty::Easy] = weight.has("easy") ? weight.get_int("easy") : 0;
        entry.weight[Difficulty::Hard] = weight.has("hard") ? weight.get_int("hard") : 0;
        ensure(entry.weight[Difficulty::Easy] >= 0 && entry.weight[Difficulty::Hard] >= 0,
               weight, "weights must be 0 or more");
        pool.entries.push_back(std::move(entry));
    }

    // Each difficulty needs two intro waves (difficulty 1), so the first two slots
    // can always be filled.
    for (Difficulty d : {Difficulty::Easy, Difficulty::Hard}) {
        int intro = 0;
        for (const WavePoolEntry& entry : pool.entries)
            if (entry.weight.at(d) > 0 && db.waves.at(entry.wave_id).difficulty == 1) ++intro;
        ensure(intro >= 2, n,
               "needs at least two intro waves (difficulty 1) with weight > 0 on " +
               std::string(d == Difficulty::Easy ? "easy" : "hard"));
    }
    return pool;
}

// ---- Stages ----

Difficulty parse_difficulty(const JsonNode& n) {
    const std::string d = n.as_string();
    if (d == "easy") return Difficulty::Easy;
    if (d == "hard") return Difficulty::Hard;
    n.fail("difficulty must be \"easy\" or \"hard\"");
}

StageVariant parse_variant(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"difficulty", "wave_pool", "boss", "min_waves", "max_waves",
                    "requires_no_continue"});
    StageVariant v;
    v.difficulty = parse_difficulty(n.child("difficulty"));
    v.wave_pool_id = n.get_string("wave_pool");
    require_ref(db.wave_pools, n, v.wave_pool_id, "wave pool");
    v.boss_id = n.get_string("boss");  // checked against db.bosses once bosses load
    v.min_waves = n.get_int("min_waves");
    v.max_waves = n.get_int("max_waves");
    ensure(v.min_waves >= 2, n.child("min_waves"), "must be at least 2 so both intro waves fit");
    ensure(v.max_waves >= v.min_waves, n.child("max_waves"), "must be at least min_waves");

    const WavePool& pool = db.wave_pools.at(v.wave_pool_id);
    ensure(weighted_count(pool, v.difficulty) >= static_cast<std::size_t>(v.max_waves),
           n.child("max_waves"),
           "wave pool '" + v.wave_pool_id + "' has fewer waves with weight > 0 than max_waves");

    v.requires_no_continue = n.get_bool("requires_no_continue");
    ensure(v.requires_no_continue == (v.difficulty == Difficulty::Hard),
           n.child("requires_no_continue"),
           "hard variants must require no continue, easy variants must not");
    return v;
}

StageDef parse_stage(const JsonNode& n, const ContentDatabase& db) {
    n.require_only({"id", "name", "background", "is_start", "is_final",
                    "variants", "cutscene_triggers", "next_stage", "image"});
    StageDef s;
    s.id = n.get_string("id");
    s.name = n.get_string("name");
    s.background = n.get_string("background");
    s.image = n.has("image") ? n.get_string("image") : std::string();
    s.is_start = n.get_bool("is_start");
    s.is_final = n.get_bool("is_final");
    ensure(!(s.is_start && s.is_final), n, "a stage cannot be both start and final");
        const JsonNode next = n.child("next_stage");
    if (next.as_raw() == "null") {
        ensure(s.is_final, next, "only the final stage may have next_stage null");
    } else {
        ensure(!s.is_final, next, "the final stage must have next_stage null");
        s.next_stage = next.as_string();
        ensure(!s.next_stage.empty(), next, "next_stage must not be empty");
    }

    for (const JsonNode& v : n.get_array("variants"))
        s.variants.push_back(parse_variant(v, db));

    // Start and final stages have one variant. Every other stage has one easy and one hard.
    const std::size_t expected = (s.is_start || s.is_final) ? 1 : 2;
    ensure(s.variants.size() == expected, n.child("variants"),
           expected == 1 ? "start and final stages need exactly 1 variant"
                         : "this stage needs exactly 2 variants, one easy and one hard");
    if (expected == 2)
        ensure(s.variants[0].difficulty != s.variants[1].difficulty, n.child("variants"),
               "the two variants must differ in difficulty");

    // A trigger must fire in every variant, so it has to come no later than the
    // shortest variant's min_waves.
    int shortest = s.variants.front().min_waves;
    for (const StageVariant& v : s.variants) shortest = std::min(shortest, v.min_waves);

    for (const JsonNode& t : n.get_array("cutscene_triggers")) {
        t.require_only({"after_wave", "cutscene"});
        CutsceneTrigger trig;
        trig.after_wave = t.get_int("after_wave");
        trig.cutscene_id = t.get_string("cutscene");  // checked against db.cutscenes once they load
        ensure(trig.after_wave >= 1 && trig.after_wave <= shortest, t.child("after_wave"),
               "must be between 1 and the shortest variant's min_waves");
        s.cutscene_triggers.push_back(std::move(trig));
    }
    return s;
}

void check_start_and_final(const std::map<std::string, StageDef>& stages) {
    int starts = 0;
    int finals = 0;
    for (const auto& [id, s] : stages) {
        if (s.is_start) ++starts;
        if (s.is_final) ++finals;
    }
    if (starts != 1)
        throw DataError("stages folder: expected exactly one start stage, found " +
                        std::to_string(starts));
    if (finals != 1)
        throw DataError("stages folder: expected exactly one final stage, found " +
                        std::to_string(finals));
}
//Throws error on invalid stage order data, warns for unreachable stages but does not error
void check_progression(const std::map<std::string, StageDef>& stages) {
    // Every next_stage must name a real stage. Run this first, so the walks below can use stages.at().
    for (const auto& [id, s] : stages) {
        if (!s.next_stage.empty() && stages.count(s.next_stage) == 0)
            throw DataError("stage '" + id + "': next_stage '" + s.next_stage +
                            "' does not name a stage");
    }

    // Each stage has at most one outgoing edge, so a walk from any stage either
    // reaches the final stage or enters a cycle. Check every stage, not only the main path.
    // 0 = unseen, 1 = on the current walk, 2 = finished.
    std::map<std::string, int> state;
    for (const auto& [id, s] : stages) {
        if (state[id] != 0) continue;
        std::vector<std::string> walk;
        const StageDef* cur = &s;
        while (cur != nullptr && state[cur->id] == 0) {
            state[cur->id] = 1;
            walk.push_back(cur->id);
            cur = cur->is_final ? nullptr : &stages.at(cur->next_stage);
        }
        if (cur != nullptr && state[cur->id] == 1)
            throw DataError("stages: progression loops back to '" + cur->id + "'");
        for (const std::string& w : walk) state[w] = 2;
    }

    // The cycle check passed, so this walk from the start stage must reach the final stage.
    const StageDef* start = nullptr;
    for (const auto& [id, s] : stages) if (s.is_start) start = &s;

    std::set<std::string> on_path;
    for (const StageDef* cur = start; cur != nullptr;
         cur = cur->is_final ? nullptr : &stages.at(cur->next_stage)) {
        on_path.insert(cur->id);
    }

    // Stages off the progression can never be unlocked. Warn, but keep loading.
    for (const auto& [id, s] : stages) {
        if (on_path.count(id) == 0)
            std::fprintf(stderr,
                         "warning: stage '%s' is not on the progression from the start stage and can never be unlocked\n",
                         id.c_str());
    }
}

// Fills child_types from the child names. Pointers into db.bullet_types stay valid,
// because std::map nodes do not move and the database is returned by move.
void resolve_bullet_children(ContentDatabase& db) {
    for (auto& [id, bullet] : db.bullet_types) {
        bullet.child_types.clear();
        for (const std::string& child : bullet.children) {
            auto it = db.bullet_types.find(child);
            if (it == db.bullet_types.end())
                throw DataError("bullet_types.json: bullet '" + id +
                                "' has unknown child '" + child + "'");
            bullet.child_types.push_back(&it->second);
        }
    }
}

// Depth-first walk over the child graph. 0 = unseen, 1 = on the current walk, 2 = finished.
void check_child_cycles(const std::string& id, const std::map<std::string, BulletTypeDef>& types,
                        std::map<std::string, int>& state) {
    int& s = state[id];
    if (s == 2) return;
    if (s == 1)
        throw DataError("bullet_types.json: bullet '" + id + "' is part of a child cycle");
    s = 1;
    for (const BulletTypeDef* child : types.at(id).child_types)
        check_child_cycles(child->id, types, state);
    state[id] = 2;
}

void check_bullet_children(const ContentDatabase& db) {
    std::map<std::string, int> state;
    for (const auto& [id, bullet] : db.bullet_types)
        check_child_cycles(id, db.bullet_types, state);
}

// Must match the shapes handled in draw_shape (bullet_render.cpp).
const std::set<std::string>& allowed_bullet_shapes() {
    static const std::set<std::string> shapes = {
        "rect", "circle", "ring", "triangle", "hexagon", "ellipse", "line"
    };
    return shapes;
}

bool is_allowed_bullet_shape(const std::string& shape) {
    return allowed_bullet_shapes().count(shape) > 0;
}

void validate_bullet_shapes(const std::map<std::string, BulletTypeDef>& types) {
    for (const auto& [id, type] : types) {
        if (!is_allowed_bullet_shape(type.shape)) {
            throw DataError("bullet_types.json: bullet '" + id +
                            "' has unknown shape '" + type.shape + "'");
        }
    }
}

}  // namespace

template <typename T, typename Parse>
void load_table(const std::string& path, const char* key,
                std::map<std::string, T>& table, Parse parse) {
    with_json_file(path, [&](const JsonNode& root) {
        for (const JsonNode& entry : root.get_array(key))
            add_unique(table, parse(entry), entry.where());
    });
}

namespace {

std::vector<fs::path> json_files_in(const std::string& dir, const char* folder) {
    const fs::path sub = fs::path(dir) / folder;
    if (!fs::is_directory(sub))
        throw DataError(sub.string() + ": missing " + folder + " folder");

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(sub))
        if (entry.path().extension() == ".json") files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    return files;
}

}  // namespace

void resolve_patterns(ContentDatabase& db) {
    std::set<std::string> done;
    for (const auto& entry : db.patterns) {
        std::vector<std::string> path;
        resolve_pattern(entry.first, db.patterns, done, path, db.tuning.max_pattern_levels);
    }
}

ContentDatabase load_content_database(const std::string& dir) {
    ContentDatabase db;

    // Load order follows references: each file only refers to files loaded before it.
    with_json_file(dir + "/tuning.json", [&](const JsonNode& n) { db.tuning = parse_tuning(n); });
    with_json_file(dir + "/palette.json", [&](const JsonNode& n) { db.palette = parse_palette(n); });

    load_table(dir + "/bullet_types.json", "bullets", db.bullet_types,
               [&](const JsonNode& n) { return parse_bullet_type(n, db); });
    validate_bullet_shapes(db.bullet_types);
    resolve_bullet_children(db);
    check_bullet_children(db);

    load_table(dir + "/weapons.json", "weapons", db.weapons,
               [&](const JsonNode& n) { return parse_weapon(n, db); });
    load_table(dir + "/patterns.json", "patterns", db.patterns,
               [&](const JsonNode& n) { return parse_pattern(n, db); });
    resolve_patterns(db);
    load_table(dir + "/enemies.json", "enemies", db.enemies,
               [&](const JsonNode& n) { return parse_enemy(n, db); });
    load_table(dir + "/ships.json", "ships", db.ships,
               [&](const JsonNode& n) { return parse_ship(n, db); });
    load_table(dir + "/upgrades.json", "upgrades", db.upgrades,
               [&](const JsonNode& n) { return parse_upgrade(n, db); });

    // Bosses refer to patterns, weapons, and palette entries, all loaded above.
    // Stages refer to bosses, so this must load before the stages block.
    for (const fs::path& file : json_files_in(dir, "bosses")) {
        with_json_file(file.string(), [&](const JsonNode& n) {
            add_unique(db.bosses, parse_boss(n, db), n.where());
        });
    }

    for (const fs::path& file : json_files_in(dir, "waves")) {
        with_json_file(file.string(), [&](const JsonNode& n) {
            add_unique(db.waves, parse_wave(n, db), n.where());
        });
    }

    // Pools refer to waves, and stages refer to pools and bosses, so they load in that order.
    for (const fs::path& file : json_files_in(dir, "wave_pools")) {
        with_json_file(file.string(), [&](const JsonNode& n) {
            add_unique(db.wave_pools, parse_wave_pool(n, db), n.where());
        });
    }

    for (const fs::path& file : json_files_in(dir, "stages")) {
        with_json_file(file.string(), [&](const JsonNode& n) {
            add_unique(db.stages, parse_stage(n, db), n.where());
        });
    }
    check_start_and_final(db.stages);
    check_progression(db.stages);

    return db;
}