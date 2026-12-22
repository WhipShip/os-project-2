#include "show.h"
#include <stdio.h>

// Big-endian signals put the more significant byte first.
static unsigned int big16(const unsigned char *p)
{
    return ((unsigned int)p[0] << 8) | p[1];
}

void show(const struct can_frame *f, bool toyota)
{
    if (f->len > CAN_MAX_DLEN || (f->can_id & (CAN_ERR_FLAG | CAN_RTR_FLAG)))
        return;

    bool extended = (f->can_id & CAN_EFF_FLAG) != 0;
    unsigned int id = f->can_id & (extended ? CAN_EFF_MASK : CAN_SFF_MASK);
    printf(extended ? "EXT %08X" : "STD %03X", id);
    printf(" [%u]", (unsigned int)f->len);
    for (unsigned int i = 0; i < f->len; ++i)
        printf(" %02X", (unsigned int)f->data[i]);

    // The example map only defines standard eight-byte messages.
    if (toyota && !extended && f->len == 8) {
        if (id == 0x1C4) {
            int raw = (int)big16(f->data);
            if (raw >= 32768)
                raw -= 65536;  // Interpret as signed 16-bit.
            if (raw < 0)
                printf(" | Toyota example: implausible RPM (raw %d)", raw);
            else
                printf(" | Toyota example: %.2f RPM", raw * 0.78125);
        } else if (id == 0x0B4) {
            printf(" | Toyota example: %.2f km/h", big16(&f->data[5]) * 0.01);
        }
    }
    putchar('\n');
}
