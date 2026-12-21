#pragma once

// One shared declaration for the ESP32 build. No implementation here.
namespace cartap {
constexpr unsigned RECORD_BYTES = 14;
constexpr unsigned RECORD_COUNT = 128;
constexpr unsigned BATCH_BYTES = RECORD_BYTES * RECORD_COUNT;
struct Batch {
    unsigned char bytes[BATCH_BYTES];
};
static_assert(sizeof(Batch) == 1792, "Unexpected batch layout");

// Member 1. True means every record is valid and the receiver is stopped.
bool collect(Batch &out);

// Member 2. No enabled field input by default. Act on release only.
enum class Mode { idle, record, replay, manual };
enum class Action { none, record, replay };
Mode read_mode();
Action on_release(Mode stable, unsigned long held_ms);

// Persistent selector values. Do not serialize enum object layouts.
enum class Slot : unsigned char { empty = 0, a = 1, b = 2 };
enum class LoadResult { missing, valid, error };
enum class SaveResult { saved, failed, uncertain };

// load_active: missing means a fresh store or verified empty selector.
LoadResult load_active(Batch &out, Slot &selected);
SaveResult replace_verified(const Batch &candidate);
LoadResult load_practice(Batch &out);
bool replay_once(const Batch &in);
}
