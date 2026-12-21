#ifndef CARTAP_WIRE_H
#define CARTAP_WIRE_H
#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdbool.h>
#endif
#include <linux/can.h>

struct line_state {
    unsigned char bytes[33];
    unsigned int used;
    bool discard;
};

bool feed_byte(struct line_state *s, unsigned char byte,
               bool serial_error, struct can_frame *out);
#endif
