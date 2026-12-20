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

// Member 2. Never overwrite an existing capture or format storage on error.
enum class LoadResult { missing, valid, error };
LoadResult load_once(const char *key, Batch &out);
bool save_new(const char *key, const Batch &in);
bool replay_once(const Batch &in);
}
