#ifndef SRC_PLATFORM_INPUT_H_
#define SRC_PLATFORM_INPUT_H_

#include "raylib.h"
#include "controls.h"

struct Direction{
    int dx;
    int dy;
    bool moving_diagonally;
    bool slow_mode;
};
Direction read_direction(const Controls& c);



#endif  // SRC_PLATFORM_INPUT_H_
