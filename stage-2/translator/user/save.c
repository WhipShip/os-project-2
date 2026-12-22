#include "save.h"
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// Convert one classic CAN frame into the fixed 14-byte export format.
bool pack_frame(const struct can_frame *f, uint8_t out[14])
{
    if (f == NULL || out == NULL || f->len > 8)
        return false;

    if (f->can_id & (CAN_ERR_FLAG | CAN_RTR_FLAG))
        return false;

    bool extended = (f->can_id & CAN_EFF_FLAG) != 0;
    uint32_t id;

    if (extended) {
        if (f->can_id & ~(CAN_EFF_FLAG | CAN_EFF_MASK))
            return false;
        id = f->can_id & CAN_EFF_MASK;
    } else {
        if (f->can_id & ~CAN_SFF_MASK)
            return false;
        id = f->can_id;
    }

    // Clear unused payload bytes so every record is deterministic.
    memset(out, 0, 14);
    out[0] = extended ? 'E' : 'F';
    out[1] = (id >> 24) & 0xFF;
    out[2] = (id >> 16) & 0xFF;
    out[3] = (id >> 8) & 0xFF;
    out[4] = id & 0xFF;
    out[5] = f->len;
    memcpy(&out[6], f->data, f->len);

    return true;
}

// Save exactly 128 valid frames; never overwrite an existing file.
int save_frames(int fd, const char *path)
{
    FILE *file = fopen(path, "wbx");
    if (file == NULL) {
        perror("fopen");
        return 1;
    }

    fprintf(stderr, "READY: waiting for 128 frames\n");

    size_t saved = 0;
    int status = 0;

    while (saved < 128) {
        struct pollfd pfd = {
            .fd = fd,
            .events = POLLIN
        };

        // Allow 30 seconds for the first frame, then 3 seconds between frames.
        int timeout = saved == 0 ? 30000 : 3000;
        int ready;

        do {
            ready = poll(&pfd, 1, timeout);
        } while (ready < 0 && errno == EINTR);

        if (ready == 0) {
            fprintf(stderr, "Export timed out\n");
            status = 1;
            break;
        }

        if (ready < 0) {
            perror("poll");
            status = 1;
            break;
        }

        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "CAN socket error\n");
            status = 1;
            break;
        }

        struct can_frame frame;
        ssize_t n;

        do {
            n = read(fd, &frame, sizeof frame);
        } while (n < 0 && errno == EINTR);

        if (n != (ssize_t)sizeof frame) {
            fprintf(stderr, "Incomplete CAN frame\n");
            status = 1;
            break;
        }

        uint8_t record[14];

        if (!pack_frame(&frame, record)) {
            fprintf(stderr, "Invalid CAN frame\n");
            status = 1;
            break;
        }

        if (fwrite(record, 1, sizeof record, file) != sizeof record) {
            perror("fwrite");
            status = 1;
            break;
        }

        saved++;
    }

    if (fclose(file) != 0) {
        perror("fclose");
        status = 1;
    }

    if (status != 0) {
        unlink(path);
        fprintf(stderr, "Export failed: %zu of 128 frames saved\n", saved);
        return 1;
    }

    fprintf(stderr, "Saved %zu frames (%zu bytes)\n", saved, saved * 14);
    return 0;
}
