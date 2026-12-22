#include "save.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t out[14];

    struct can_frame standard = {
        .can_id = 0x247,
        .len = 5,
        .data = {0x0C, 0x17, 0x32, 0, 0, 0xAA, 0xAA, 0xAA}
    };

    const uint8_t expected_standard[14] = {
        0x46, 0x00, 0x00, 0x02, 0x47, 0x05,
        0x0C, 0x17, 0x32, 0, 0, 0, 0, 0
    };

    if (!pack_frame(&standard, out) ||
        memcmp(out, expected_standard, 14) != 0)
        return 1;

    struct can_frame extended = {
        .can_id = CAN_EFF_FLAG | 0x1C4,
        .len = 0
    };

    const uint8_t expected_extended[14] = {
        0x45, 0x00, 0x00, 0x01, 0xC4, 0x00,
        0, 0, 0, 0, 0, 0, 0, 0
    };

    if (!pack_frame(&extended, out) ||
        memcmp(out, expected_extended, 14) != 0)
        return 1;

    // A full 29-bit ID uses all four ID bytes.
    struct can_frame wide = {
        .can_id = CAN_EFF_FLAG | 0x18DAF110,
        .len = 0
    };

    const uint8_t expected_wide[14] = {
        0x45, 0x18, 0xDA, 0xF1, 0x10, 0x00,
        0, 0, 0, 0, 0, 0, 0, 0
    };

    if (!pack_frame(&wide, out) ||
        memcmp(out, expected_wide, 14) != 0)
        return 1;

    struct can_frame maximum = {
        .can_id = 0x7FF,
        .len = 0
    };

    if (!pack_frame(&maximum, out) || out[3] != 0x07 || out[4] != 0xFF)
        return 1;

    // One more than the largest standard ID.
    maximum.can_id = 0x800;
    if (pack_frame(&maximum, out))
        return 1;

    struct can_frame invalid = {.can_id = 0x247, .len = 9};
    if (pack_frame(&invalid, out))
        return 1;

    invalid.len = 0;
    invalid.can_id = 0x247 | CAN_ERR_FLAG;
    if (pack_frame(&invalid, out))
        return 1;

    invalid.can_id = 0x247 | CAN_RTR_FLAG;
    if (pack_frame(&invalid, out))
        return 1;

    puts("PASS: frame packing tests");
    return 0;
}
