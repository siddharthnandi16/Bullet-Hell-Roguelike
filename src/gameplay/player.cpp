#include "gameplay/player.h"
#include "data/content_database.h"
#include "content/ships.h"
#include <cmath>
#include <string>
#include <algorithm>

//Constructor for player class
namespace {
constexpr double PI = 3.14159265358979;
constexpr double DEG2RAD = PI / 180.0;
}

Player::Player(const ShipDef& ship, int max_lives, BulletTracker& tracker)
    : x_pos(192),
      y_pos(224),
      id_(ship.id),
      width(ship.width),
      height(ship.height),
      max_speed(ship.speed),
      current_speed(max_speed),
      starting_bombs(ship.starting_bombs),
      max_lives(max_lives),
      current_lives(max_lives),
      bomb_type(ship.bomb_type),
      starting_weapon(ship.starting_weapon),
      slow_mode(false),
      continue_used(false),
      diagonal_movement(false),
      tracker_(tracker)  
       // keep this in declaration order to avoid a warning
{
}

void Player::add_weapon(const std::string& weapon_id, const ContentDatabase& db) {
    const WeaponDef& def = db.weapons.at(weapon_id);
    const BulletTypeDef& bullet = db.bullet_types.at(def.bullet_type);

    int max_level = static_cast<int>(def.levels.size());
    int level = std::min(std::max(def.starting_level, 1), max_level);

    weapons_.push_back(WeaponSlot{&def, &bullet, level, 0});
}

void Player::update_shooting(bool fire_held, BulletWorld& world) {
    for (WeaponSlot& slot : weapons_) {
        if (slot.cooldown > 0) --slot.cooldown;
        if (fire_held && slot.cooldown == 0) {
            fire(*slot.def, *slot.bullet, slot.level, world);
            slot.cooldown = slot.def->fire_interval_frames;
        }
    }
}

void Player::fire(const WeaponDef& weapon, const BulletTypeDef& bullet, int level,
                  BulletWorld& world) {
    const WeaponLevel& lv = weapon.levels[level - 1];
    const int n = lv.bullet_count;
    const double spread = lv.angle_deg;

    // Bullets start at the ship's nose and are spread evenly across the arc,
    // centred on the aim direction.
    const double muzzle = get_height() * 0.5;

    for (int i = 0; i < n; ++i) {
        const double t = (n == 1) ? 0.0 : (static_cast<double>(i) / (n - 1)) - 0.5;  // -0.5 .. 0.5
        const double angle = aim_deg_ + t * spread;
        const double rad = angle * DEG2RAD;
        const double dx = std::cos(rad);
        const double dy = std::sin(rad);

        // Player bullets are generation 0. make_bullet sets the angle and runs the spawn tags.
        tracker_.add(make_bullet(bullet,
                                 x_pos + dx * muzzle, y_pos + dy * muzzle,
                                 dx * bullet.base_speed, dy * bullet.base_speed,
                                 world, 0));
    }
}

//Function to move player based on input received
void Player::move(double dx, double dy, double dt,
                  double min_x, double max_x, double min_y, double max_y) {
    double new_x = x_pos + dx * current_speed * dt;
    double new_y = y_pos + dy * current_speed * dt;
    //Prevents out of bounds movement
    double half_w = get_width()  * 0.5;
    double half_h = get_height() * 0.5;
    if (new_x - half_w >= min_x && new_x + half_w <= max_x &&
        new_y - half_h >= min_y && new_y + half_h <= max_y) {
        x_pos = new_x;
        y_pos = new_y;
    }
}
//Functions get x and y coordinates of the player
double Player::x() const {
    return x_pos;
}

double Player::y() const {
    return y_pos;
}
//Function to calculate current player speed as a function of max speed and all speed modifers
void Player::compute_current_speed(bool diagonal, bool slow_mode) {
    // Divide by sqrt(2) so diagonal movement isn't ~1.414x faster
    double diagonal_modifier = diagonal ? 1.0 / std::sqrt(2.0) : 1.0;
    double slow_modifier = slow_mode ? 0.5 : 1.0;

    this->slow_mode = slow_mode;
    current_speed = max_speed * diagonal_modifier * slow_modifier;
}
//Width and height getters
int Player::get_width() const {
    return width;
}

int Player::get_height() const {
    return height;
}

int Player::get_current_lives() const{
return current_lives;
}
int Player::get_lives_lost_total() const{
    return lives_lost_total;
}
//Function to add upgrades, currently incomplete
void Player::add_upgrade(const UpgradeDef& upgrade, const ContentDatabase& db) {
    for (const UpgradeEffect& effect : upgrade.effects) {
        switch (effect.type) {
        case EffectType::GrantWeapon:
            add_weapon(effect.target, db);
            break;
        // TODO: stat_change, grant_special, raise_main_weapon_level and grant_life
        // are not applied yet. Player has no stat, special, or life handling.
        default:
            break;
        }
    }
}

void Player::raise_main_weapon_level(int amount) {
    if (weapons_.empty() || amount <= 0) return;    
    WeaponSlot& main = weapons_.front();              // main weapon = the starting slot
    const int max_level = static_cast<int>(main.def->levels.size());
    main.level = std::min(main.level + amount, max_level);
}

void Player::set_main_weapon_level(int level) {
    if (weapons_.empty()) return;
    WeaponSlot& main = weapons_.front();
    const int max_level = static_cast<int>(main.def->levels.size());
    main.level = std::clamp(level, 1, max_level);
}

int Player::main_weapon_starting_level() const {
    return weapons_.empty() ? 1 : weapons_.front().def->starting_level;
}