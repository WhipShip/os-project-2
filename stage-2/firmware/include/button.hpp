#pragma once
#include "../../shared/batch.hpp"

// Member 2 only. Turns raw BOOT samples into at most one Action per press.
namespace cartap {
constexpr unsigned long DEBOUNCE_MS = 50;

struct Button {
    bool armed;             // false until a stable release is seen
    bool raw_last;          // last raw sample, true = pressed
    bool stable_pressed;    // debounced level
    bool in_press;          // a counted press is in progress
    bool cancelled;         // the mode changed during this press
    Mode press_mode;        // mode qualified when the press began
    unsigned long raw_since;    // when raw_last last changed
    unsigned long press_start;  // when the counted press began
};

void button_begin(Button &b, unsigned long now);
Action button_update(Button &b, bool raw_pressed, Mode mode,
                     unsigned long now);
}
