#include <Arduino.h>
#include <string.h>
#include "../../shared/batch.hpp"
#include "button.hpp"
#include "storage.hpp"

#if defined(CARTAP_PRACTICE) == defined(CARTAP_FIELD)
#error "Build exactly one of CARTAP_PRACTICE or CARTAP_FIELD"
#endif

using namespace cartap;

// ---- Pins and indicator lights ------------------------------------------
static const uint8_t BUTTON_PIN = 0;    // BOOT, reads LOW while pressed
static const uint8_t LED_MODE = 26;     // what a press would do
static const uint8_t LED_SAVE = 27;     // verified save
#ifdef CARTAP_LED_ACTIVE_LOW
static const uint8_t LED_ON = LOW, LED_OFF = HIGH;
#else
static const uint8_t LED_ON = HIGH, LED_OFF = LOW;
#endif

static void led(uint8_t pin, bool on) { digitalWrite(pin, on ? LED_ON : LED_OFF); }

// True for the first `on_ms` of every `period_ms`.
static bool blink(unsigned long period_ms, unsigned long on_ms)
{
    return millis() % period_ms < on_ms;
}

static Batch batch{};           // the recording being replayed
static Button button;
static bool storage_error = false;      // unreadable or invalid: do nothing

// Both lights blink fast: storage error. Nothing else is allowed.
static void show_error()
{
    bool on = blink(200, 100);
    led(LED_MODE, on);
    led(LED_SAVE, on);
}

// ---- Practice build: desk only, USB power ---------------------------------
#ifdef CARTAP_PRACTICE
extern const uint8_t practice_start[] asm("_binary_practice_bin_start");
extern const uint8_t practice_end[] asm("_binary_practice_bin_end");

// First boot seeds the key once. Later boots only read it.
static bool start_practice()
{
    LoadResult r = load_practice(batch);

    if (r == LoadResult::valid)
        return true;
    if (r != LoadResult::missing)
        return false;                   // broken storage: never overwrite
    if (static_cast<size_t>(practice_end - practice_start) != BATCH_BYTES)
        return false;
    memcpy(batch.bytes, practice_start, BATCH_BYTES);
    return seed_practice(batch);
}

static void start() { storage_error = !start_practice(); }

static Mode current_mode() { return Mode::replay; }    // every press replays

static void show_status(Mode) { led(LED_MODE, blink(1000, 500)); led(LED_SAVE, false); }

static void act(Action action)
{
    if (action != Action::replay)
        return;
    // Reload from flash every time, so each replay proves persistence.
    if (load_practice(batch) != LoadResult::valid || !replay_once(batch))
        storage_error = true;
}
#endif

// ---- Field build: one image for the car and the desk ----------------------
#ifdef CARTAP_FIELD
// Member 1's capture.cpp provides the real collect(). Until it is linked,
// this weak stand-in makes every record request fail safely.
__attribute__((weak)) bool cartap::collect(Batch &) { return false; }

// Short blocking signal after an action, e.g. "nothing to replay".
static void flash(uint8_t pin, int times)
{
    for (int i = 0; i < times; ++i) {
        led(pin, true);
        delay(150);
        led(pin, false);
        delay(150);
    }
}

static Batch candidate{};       // new capture, separate from the replay batch
static bool saved = false;      // a verified save happened since boot
static bool writes_blocked = false;     // uncertain commit: restart first

static void start()
{
    Slot slot;
    storage_error = load_active(batch, slot) == LoadResult::error;
}

static Mode current_mode() { return read_mode(); }

// Light 26: off idle, slow blink replay, steady record, short flash manual.
static void show_status(Mode mode)
{
    bool on = false;

    switch (mode) {
    case Mode::idle:   on = false; break;
    case Mode::replay: on = blink(1000, 500); break;
    case Mode::record: on = true; break;
    case Mode::manual: on = blink(1000, 100); break;
    }
    led(LED_MODE, on);
    led(LED_SAVE, saved);
}

static bool record_allowed()
{
#ifdef CARTAP_TX_LOCK_VERIFIED          // set only after the physical check
    return !writes_blocked;
#else
    return false;
#endif
}

static void record()
{
    Slot slot;

    if (!record_allowed() || load_active(batch, slot) == LoadResult::error) {
        flash(LED_SAVE, 3);             // refused: nothing started
        return;
    }
    led(LED_MODE, true);                // recording in progress
    led(LED_SAVE, false);
    if (!collect(candidate)) {
        flash(LED_SAVE, 6);             // no full batch: storage untouched
        return;
    }
    switch (replace_verified(candidate)) {
    case SaveResult::saved:
        saved = true;
        break;
    case SaveResult::failed:
        flash(LED_SAVE, 6);             // old recording still selected
        break;
    case SaveResult::uncertain:
        writes_blocked = true;          // restart, then trust what flash says
        storage_error = true;
        break;
    }
}

static void replay()
{
    Slot slot;

    // Always reload: never replay a partial capture left in RAM.
    switch (load_active(batch, slot)) {
    case LoadResult::valid:
        if (!replay_once(batch))
            flash(LED_SAVE, 6);
        break;
    case LoadResult::missing:
        flash(LED_MODE, 3);             // nothing recorded yet
        break;
    case LoadResult::error:
        storage_error = true;
        break;
    }
}

static void act(Action action)
{
    if (action == Action::record)
        record();
    else if (action == Action::replay)
        replay();
}
#endif

// ---- Shared startup and main loop ----------------------------------------
void setup()
{
    Serial.begin(921600);               // frames only, never text
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    pinMode(LED_MODE, OUTPUT);
    pinMode(LED_SAVE, OUTPUT);
    start();
    button_begin(button, millis());
}

void loop()
{
    if (storage_error) {                // preserve storage, ignore the button
        show_error();
        delay(1);
        return;
    }
    Mode mode = current_mode();
    show_status(mode);

    bool pressed = digitalRead(BUTTON_PIN) == LOW;
    Action action = button_update(button, pressed, mode, millis());
    if (action != Action::none) {
        act(action);
        button_begin(button, millis()); // ignore presses made during the batch
    }
    delay(1);
}
