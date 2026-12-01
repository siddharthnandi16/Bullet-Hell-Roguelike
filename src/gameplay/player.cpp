#include "gameplay/player.h"
#include "data/content_database.h"
#include "content/ships.h"
#include <cmath>
#include <string>

//Constructor for player class
Player::Player(const ShipDef& ship, int max_lives)
    : x_pos(192),
      y_pos(224),
      id(ship.id),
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
      diagonal_movement(false)  
{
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