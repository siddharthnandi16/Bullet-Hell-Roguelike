#pragma once

#include "render/layout.h"

// Draws the continue prompt over the playfield. Call after the stage has been
// drawn, while play->dialog == Dialog::ConfirmContinue. Draws only; it reads no state.
void draw_continue_prompt(const Layout& layout);