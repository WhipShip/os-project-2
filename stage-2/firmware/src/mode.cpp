#include "button.hpp"
#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace cartap {

// Pure decision: which action does one completed press request?
Action on_release(Mode stable, unsigned long held_ms)
{
    switch (stable) {
    case Mode::replay:
        return Action::replay;
    case Mode::record:
        return Action::record;
    case Mode::manual:
        if (held_ms < 1000)
            return Action::replay;
        if (held_ms >= 3000)
            return Action::record;
        return Action::none;      // 1000-2999 ms: deliberately nothing
    case Mode::idle:
        return Action::none;
    }
    return Action::none;          // any value outside the enum
}

// Start or restart: treat the button as held until a stable release.
void button_begin(Button &b, unsigned long now)
{
    b = Button{};
    b.raw_last = true;
    b.stable_pressed = true;
    b.press_mode = Mode::idle;
    b.raw_since = now;
}

Action button_update(Button &b, bool raw_pressed, Mode mode,
                     unsigned long now)
{
    // Any raw change restarts the stability timer.
    if (raw_pressed != b.raw_last) {
        b.raw_last = raw_pressed;
        b.raw_since = now;
        return Action::none;
    }
    // Unsigned subtraction stays correct when millis() wraps around.
    if (now - b.raw_since < DEBOUNCE_MS)
        return Action::none;

    if (raw_pressed == b.stable_pressed) {
        // No new edge. While held, any mode change cancels the press.
        if (b.in_press && mode != b.press_mode)
            b.cancelled = true;
        return Action::none;
    }

    b.stable_pressed = raw_pressed;     // a debounced edge

    if (raw_pressed) {                  // press edge
        if (!b.armed)
            return Action::none;
        b.in_press = true;
        b.cancelled = false;
        b.press_mode = mode;
        b.press_start = b.raw_since;
        return Action::none;
    }

    // Release edge.
    if (!b.armed) {                     // held through reset or a batch
        b.armed = true;
        return Action::none;
    }
    if (!b.in_press)
        return Action::none;
    b.in_press = false;
    if (b.cancelled || mode != b.press_mode)
        return Action::none;
    return on_release(b.press_mode, b.raw_since - b.press_start);
}

#ifdef ARDUINO
// Field mode policy. Exactly one verified policy may be chosen at build time.
// Without one, the field build stays idle: no capture and no replay.
Mode read_mode()
{
#if defined(CARTAP_MANUAL_POLICY)
    return Mode::manual;    // short press = replay, hold >= 3 s = record
#else
    return Mode::idle;      // no verified divider or switch yet
#endif
}
#endif
}
