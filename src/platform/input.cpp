#include "input.h"

Direction read_direction(const Controls& c) {
    Direction d{0, 0, false, false};
    if (c.down(Action::Left))  d.dx -= 1;
    if (c.down(Action::Right)) d.dx += 1;
    if (c.down(Action::Up))    d.dy -= 1;
    if (c.down(Action::Down))  d.dy += 1;
    d.moving_diagonally = (d.dx != 0 && d.dy != 0);
    d.slow_mode = c.down(Action::Slow);
    return d;
}