#include "show.h"

int main(void)
{
    const struct can_frame engine = {
        .can_id = 0x1C4, .len = 8, .data = {0x06, 0x76, 0, 0, 0, 0, 0, 0x49}
    };
    const struct can_frame speed = {
        .can_id = 0x0B4, .len = 8, .data = {0, 0, 0, 0, 0xA9, 0x0B, 0xC0, 0x30}
    };
    const struct can_frame marker = {
        .can_id = 0x247, .len = 5, .data = {0x0C, 0x17, 0x32, 0, 0}
    };
    show(&marker, true);
    show(&engine, true);
    show(&speed, true);
    show(&engine, false);
    struct can_frame f = engine;
    f.can_id |= CAN_EFF_FLAG;
    show(&f, true);
    f = engine;
    f.len = 1;
    show(&f, true);
    f.len = 0;
    show(&f, true);
    f = engine;
    f.data[0] = f.data[1] = 0xFF;
    show(&f, true);

    // None of these should produce output.
    f = engine;
    f.len = 9;
    show(&f, true);
    f = engine;
    f.can_id |= CAN_ERR_FLAG;
    show(&f, true);
    f = engine;
    f.can_id |= CAN_RTR_FLAG;
    show(&f, true);
    return 0;
}
