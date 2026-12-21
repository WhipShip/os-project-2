#include <string.h>
#include <nvs.h>
#include "storage.hpp"
#include "replay.hpp"
#ifdef ARDUINO
#include <Arduino.h>
#include <Preferences.h>
#endif

namespace cartap {

// Pure check, also used by the laptop test: every record must encode.
bool batch_valid(const Batch &in)
{
    char line[35];

    for (unsigned i = 0; i < RECORD_COUNT; ++i)
        if (!encode_record(in.bytes + i * RECORD_BYTES, line))
            return false;
    return true;
}

// ---- Field storage: two slots and a one-byte selector -------------------
// Uses ESP-IDF's nvs.h directly, because only its error codes can tell
// "key absent" (ESP_ERR_NVS_NOT_FOUND) apart from "flash read failed".

#ifndef CARTAP_FIELD_NS
#define CARTAP_FIELD_NS "cartap"        // a desk test build may use "ct_test"
#endif
static const char *const FIELD_NS = CARTAP_FIELD_NS;
static const char *const ACTIVE = "active";
static const char *const SLOT_KEY[] = {nullptr, "cap_a", "cap_b"};
static Batch scratch{};

enum class Key { absent, present, error };

// Exists with the expected type, definitely absent, or anything else.
static Key find_key(nvs_handle_t h, const char *key, nvs_type_t want)
{
    nvs_type_t type;
    esp_err_t e = nvs_find_key(h, key, &type);

    if (e == ESP_ERR_NVS_NOT_FOUND)
        return Key::absent;
    if (e != ESP_OK || type != want)
        return Key::error;
    return Key::present;
}

// Read the selector. Slot::empty with true means fresh or verified 0.
static bool read_selector(nvs_handle_t h, Slot &selected)
{
    uint8_t value;

    switch (find_key(h, ACTIVE, NVS_TYPE_U8)) {
    case Key::absent:                   // fresh only if no slot exists either
        selected = Slot::empty;
        return find_key(h, SLOT_KEY[1], NVS_TYPE_BLOB) == Key::absent &&
               find_key(h, SLOT_KEY[2], NVS_TYPE_BLOB) == Key::absent;
    case Key::error:
        return false;
    case Key::present:
        break;
    }
    if (nvs_get_u8(h, ACTIVE, &value) != ESP_OK || value > 2)
        return false;
    selected = static_cast<Slot>(value);
    return true;
}

// Read one slot completely and check every record.
static bool read_slot(nvs_handle_t h, Slot slot, Batch &out)
{
    const char *key = SLOT_KEY[static_cast<unsigned>(slot)];
    size_t len = 0;

    if (find_key(h, key, NVS_TYPE_BLOB) != Key::present)
        return false;
    if (nvs_get_blob(h, key, nullptr, &len) != ESP_OK || len != BATCH_BYTES)
        return false;
    if (nvs_get_blob(h, key, out.bytes, &len) != ESP_OK || len != BATCH_BYTES)
        return false;
    return batch_valid(out);
}

// Read-only: never creates the namespace or any key.
LoadResult load_active(Batch &out, Slot &selected)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open(FIELD_NS, NVS_READONLY, &h);

    selected = Slot::empty;
    if (e == ESP_ERR_NVS_NOT_FOUND)     // namespace never created: fresh
        return LoadResult::missing;
    if (e != ESP_OK)
        return LoadResult::error;

    LoadResult result = LoadResult::error;
    if (read_selector(h, selected)) {
        if (selected == Slot::empty)
            result = LoadResult::missing;
        else if (read_slot(h, selected, out))
            result = LoadResult::valid;
    }
    nvs_close(h);
    return result;
}

// Write one key and commit, in one open/close.
static bool write_blob(Slot slot, const Batch &in)
{
    nvs_handle_t h;

    if (nvs_open(FIELD_NS, NVS_READWRITE, &h) != ESP_OK)
        return false;
    bool ok = nvs_set_blob(h, SLOT_KEY[static_cast<unsigned>(slot)],
                           in.bytes, BATCH_BYTES) == ESP_OK &&
              nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

static bool write_selector(uint8_t value)
{
    nvs_handle_t h;

    if (nvs_open(FIELD_NS, NVS_READWRITE, &h) != ESP_OK)
        return false;
    bool ok = nvs_set_u8(h, ACTIVE, value) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

// Reopen read-only and confirm the selector really holds `value`.
static bool selector_is(uint8_t value)
{
    nvs_handle_t h;
    uint8_t stored;

    if (nvs_open(FIELD_NS, NVS_READONLY, &h) != ESP_OK)
        return false;
    bool ok = find_key(h, ACTIVE, NVS_TYPE_U8) == Key::present &&
              nvs_get_u8(h, ACTIVE, &stored) == ESP_OK && stored == value;
    nvs_close(h);
    return ok;
}

SaveResult replace_verified(const Batch &candidate)
{
    Slot current;

    // 1. The candidate must be complete and the store healthy.
    if (!batch_valid(candidate))
        return SaveResult::failed;
    if (load_active(scratch, current) == LoadResult::error)
        return SaveResult::failed;

    // 2. Fresh store: create and confirm selector 0 before any slot write.
    if (current == Slot::empty && !selector_is(0))
        if (!write_selector(0) || !selector_is(0))
            return SaveResult::failed;

    // 3. Write the slot that is NOT selected. The current one stays intact.
    Slot target = current == Slot::a ? Slot::b : Slot::a;
    if (!write_blob(target, candidate))
        return SaveResult::failed;

    // 4. Reopen, read all 1792 bytes back, compare and revalidate.
    nvs_handle_t h;
    if (nvs_open(FIELD_NS, NVS_READONLY, &h) != ESP_OK)
        return SaveResult::failed;
    bool same = read_slot(h, target, scratch) &&
                memcmp(scratch.bytes, candidate.bytes, BATCH_BYTES) == 0;
    nvs_close(h);
    if (!same)
        return SaveResult::failed;

    // 5. Commit point: switch the selector, then confirm it from flash.
    uint8_t next = static_cast<uint8_t>(target);
    write_selector(next);       // its result alone cannot prove anything
    return selector_is(next) ? SaveResult::saved : SaveResult::uncertain;
}

#ifdef ARDUINO
static const char *const NS = "cartap";
static const char *const PRACTICE = "practice";
static Batch readback{};

// Called only with the namespace open, so the caller closes it once.
static LoadResult read_practice(Preferences &store, Batch &out)
{
    if (!store.isKey(PRACTICE))
        return LoadResult::missing;
    if (store.getBytesLength(PRACTICE) != BATCH_BYTES)
        return LoadResult::error;
    if (store.getBytes(PRACTICE, out.bytes, BATCH_BYTES) != BATCH_BYTES)
        return LoadResult::error;
    return batch_valid(out) ? LoadResult::valid : LoadResult::error;
}

LoadResult load_practice(Batch &out)
{
    Preferences store;

    if (!store.begin(NS, false))
        return LoadResult::error;
    LoadResult result = read_practice(store, out);
    store.end();
    return result;
}

bool seed_practice(const Batch &in)
{
    Preferences store;

    if (!batch_valid(in) || !store.begin(NS, false))
        return false;
    bool absent = !store.isKey(PRACTICE);       // never overwrite
    size_t written = absent ? store.putBytes(PRACTICE, in.bytes, BATCH_BYTES) : 0;
    store.end();
    if (written != BATCH_BYTES)
        return false;

    // Reopen and compare every byte before calling it saved.
    return load_practice(readback) == LoadResult::valid &&
           memcmp(in.bytes, readback.bytes, BATCH_BYTES) == 0;
}

bool replay_once(const Batch &in)
{
    char line[35];

    if (!batch_valid(in))                       // check all before sending any
        return false;
    for (unsigned i = 0; i < RECORD_COUNT; ++i) {
        if (i > 0)
            delay(100);
        if (!encode_record(in.bytes + i * RECORD_BYTES, line))
            return false;
        if (Serial.write(reinterpret_cast<const uint8_t *>(line), 34) != 34)
            return false;
    }
    Serial.flush();                             // wait until the last byte leaves
    return true;
}
#endif
}
