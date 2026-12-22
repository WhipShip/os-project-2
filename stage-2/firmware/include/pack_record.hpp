#pragma once

#include <cstdint>
#include "../../shared/batch.hpp"

namespace cartap {

// Turn one received CAN data frame into the 14-byte record in contract.md:
//   byte 0      'F' standard ID, 'E' extended ID
//   bytes 1-4   ID, most significant byte first (big-endian)
//   byte 5      payload length, 0-8
//   bytes 6-13  payload, unused positions zero
// Returns false, leaving `out` unchanged, if any input is invalid.
// Plain C++ with no hardware calls, so a laptop test can run it.
inline bool pack_record(bool extended, std::uint32_t id, unsigned length,
                        const unsigned char *data,
                        unsigned char out[RECORD_BYTES])
{
    const unsigned ID_AT = 1, LENGTH_AT = 5, PAYLOAD_AT = 6;
    const unsigned PAYLOAD_MAX = RECORD_BYTES - PAYLOAD_AT;     // 8
    const std::uint32_t id_max = extended ? 0x1FFFFFFF : 0x7FF; // 29 or 11 bits

    // Check everything before the first write. Reject, never mask or clamp:
    // a changed ID or length would look like a real frame that never existed.
    if (out == nullptr || id > id_max || length > PAYLOAD_MAX)
        return false;
    if (data == nullptr && length > 0)
        return false;

    // The caller's flag decides the format. A small ID can still be extended.
    out[0] = extended ? 'E' : 'F';

    // Shift the wanted byte down to the bottom (24, 16, 8, then 0 bits) and
    // keep only those eight bits. This works the same on any processor.
    for (unsigned i = 0; i < 4; ++i)
        out[ID_AT + i] = static_cast<unsigned char>((id >> (24 - 8 * i)) & 0xFF);

    out[LENGTH_AT] = static_cast<unsigned char>(length);

    // Read data[i] only while i < length, and zero the remaining positions.
    for (unsigned i = 0; i < PAYLOAD_MAX; ++i)
        out[PAYLOAD_AT + i] = i < length ? data[i] : 0;
    return true;
}

}
