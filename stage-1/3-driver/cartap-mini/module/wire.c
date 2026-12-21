#include "wire.h"

#ifdef __KERNEL__
#include <linux/string.h>
#else
#include <string.h>
#endif

static int digit(unsigned char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static int hex_byte(const unsigned char *pair)
{
    int high = digit(pair[0]);
    int low = digit(pair[1]);

    if (high < 0 || low < 0)
        return -1;
    return (high << 4) | low;
}

/* The buffer holds the 33 characters before LF, without a NUL terminator. */
static bool parse_line(const unsigned char *b,
                       unsigned int n,
                       struct can_frame *out)
{
    struct can_frame frame = {0};
    unsigned int id = 0;
    unsigned char checksum = 0;

    if (n != 33)
        return false;
    if (b[0] != '$' || (b[1] != 'F' && b[1] != 'E'))
        return false;
    if (b[2] != ',' || b[11] != ',' || b[13] != ',' || b[30] != ',')
        return false;

    for (unsigned int i = 3; i <= 10; ++i) {
        int d = digit(b[i]);

        if (d < 0)
            return false;
        id = (id << 4) | (unsigned int)d;
    }

    /* An extended frame can have an ID that fits in 11 bits. */
    if (b[1] == 'F') {
        if (id > CAN_SFF_MASK)
            return false;
        frame.can_id = id;
    } else {
        if (id > CAN_EFF_MASK)
            return false;
        frame.can_id = id | CAN_EFF_FLAG;
    }

    if (b[12] < '0' || b[12] > '8')
        return false;
    frame.len = b[12] - '0';

    /* Validate all eight pairs, leaving bytes beyond the DLC zeroed. */
    for (unsigned int i = 0; i < 8; ++i) {
        int value = hex_byte(&b[14 + 2 * i]);

        if (value < 0)
            return false;
        if (i < frame.len)
            frame.data[i] = (unsigned char)value;
    }

    /* XOR the original ASCII from the frame type through the last data digit. */
    for (unsigned int i = 1; i <= 29; ++i)
        checksum ^= b[i];

    if (hex_byte(&b[31]) != checksum)
        return false;

    *out = frame;
    return true;
}

/* Keep one state per port across callbacks. Only a clean LF can release a frame. */
bool feed_byte(struct line_state *s,
               unsigned char byte,
               bool serial_error,
               struct can_frame *out)
{
    /* A flagged LF is unreliable, so discard through the next clean LF. */
    if (serial_error) {
        s->used = 0;
        s->discard = true;
        return false;
    }

    if (byte == '\n') {
        bool valid = false;

        if (!s->discard && s->used == sizeof s->bytes)
            valid = parse_line(s->bytes, s->used, out);

        s->used = 0;
        s->discard = false;
        return valid;
    }

    if (s->discard)
        return false;

    /* Once the buffer is full, any byte other than LF invalidates the line. */
    if (s->used >= sizeof s->bytes) {
        s->discard = true;
        return false;
    }

    s->bytes[s->used] = byte;
    s->used++;

    return false;
}
