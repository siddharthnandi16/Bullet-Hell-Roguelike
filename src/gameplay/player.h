#ifndef SRC_GAMEPLAY_PLAYER_H_
#define SRC_GAMEPLAY_PLAYER_H_

#include <string>
#include <vector>

#include "content/ships.h"
#include "data/content_database.h"
#include "bullets.h"   
#include <vector>

// Runtime state for one equipped weapon. The pointers refer to entries in
// ContentDatabase, which must outlive the player.
struct WeaponSlot {
    const WeaponDef* def;         // static data from weapons.json
    const BulletTypeDef* bullet;  // resolved once in add_weapon
    int level;                    // 1-based, indexes def->levels[level - 1]
    int cooldown = 0;             // frames until this weapon can fire again
};
class Player{
    public:
 explicit Player(const ShipDef& ship, int max_lives, BulletTracker& tracker);

    // Looks up the weapon and its bullet type by id, then adds a slot for it.
    void add_weapon(const std::string& weapon_id, const ContentDatabase& db);
    // Applies an upgrade's effects to this player. Only add_weapon is handled so far.
    void add_upgrade(const UpgradeDef& upgrade, const ContentDatabase& db);

    // Call once per frame. Every weapon whose cooldown is ready fires.
    void update_shooting(bool fire_held, BulletWorld& world);

    void set_aim(double deg) { aim_deg_ = deg; }
void move(double dx, double dy, double dt, double min_x, double max_x, double min_y, double max_y);
double x() const;
double y() const;
int get_width() const;
int get_height() const;
int get_current_lives() const;
void compute_current_speed(bool diagonal, bool slow_mode);
const std::string& id() const { return id_; }
void take_hit() {
        if (current_lives > 0) {
            --current_lives;
        }
        if(current_lives < 0) current_lives = 0;
        lives_lost_total++;
    }
    float hitbox_radius() const { return hitbox_radius_; };
    bool is_dead() const { return current_lives <= 0; };
    int get_lives_lost_total() const;
    void set_lives(int lives){
        current_lives = lives;
    }
    void raise_main_weapon_level(int amount);
    void set_main_weapon_level(int level);
int main_weapon_starting_level() const;
    private:
    void fire(const WeaponDef& weapon, const BulletTypeDef& bullet, int level,
                  BulletWorld& world);
double x_pos;
double y_pos;
std::string id_;
int width;
int height;
double max_speed;
double current_speed;
int starting_bombs;
int current_bombs;
int max_lives;
int current_lives;
std::string bomb_type;
std::string starting_weapon;
bool slow_mode; //Halves movement speed when active, activated by holding down shift
bool continue_used;
bool diagonal_movement;
double rank; //Function of score, lives_lost_total and continue_used. Gates access to certain stages
int score;
int lives_lost_total; //Measures lives lost across a whole run
int lives_lost_stage; //Measures lives lost in the current stage
int lives_lost_wave; //Measures lives lost in the current wave
std::string special_rules;
  std::vector<WeaponSlot> weapons_;
    BulletTracker& tracker_;
    double aim_deg_ = -90.0;   // forward = up, 0 = right
    float hitbox_radius_ = 0.5f;
};
#endif  // SRC_GAMEPLAY_PLAYER_H_
