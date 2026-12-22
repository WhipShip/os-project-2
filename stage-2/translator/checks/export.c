#include "save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    int sockets[2];

    if (socketpair(AF_UNIX, SOCK_DGRAM, 0, sockets) != 0)
        return 1;

    struct can_frame frame = {0};
    frame.can_id = 0x247;
    frame.len = 3;
    frame.data[0] = 0x0C;
    frame.data[1] = 0x17;
    frame.data[2] = 0x32;

    for (int i = 0; i < 128; i++) {
        if (send(sockets[0], &frame, sizeof frame, 0) != sizeof frame)
            return 1;
    }

    char path[100];
    snprintf(path, sizeof path, "checks/export-test-%ld.bin", (long)getpid());

    if (save_frames(sockets[1], path) != 0)
        return 1;

    struct stat info;
    if (stat(path, &info) != 0 || info.st_size != 1792)
        return 1;

    const unsigned char expected[14] = {
        0x46, 0x00, 0x00, 0x02, 0x47, 0x03,
        0x0C, 0x17, 0x32, 0x00, 0x00, 0x00, 0x00, 0x00
    };

    FILE *file = fopen(path, "rb");
    if (!file)
        return 1;

    unsigned char record[14];
    for (int i = 0; i < 128; i++) {
        if (fread(record, 1, 14, file) != 14 ||
            memcmp(record, expected, 14) != 0) {
            fclose(file);
            unlink(path);
            return 1;
        }
    }

    fclose(file);
    unlink(path);
    close(sockets[0]);
    close(sockets[1]);

    puts("PASS: 128-frame export (1792 bytes)");

    // A remote request in the middle fails the attempt and removes the file,
    // even when 128 valid frames arrive around it.
    if (socketpair(AF_UNIX, SOCK_DGRAM, 0, sockets) != 0)
        return 1;
    for (int i = 0; i < 129; i++) {
        frame.can_id = i == 60 ? 0x247 | CAN_RTR_FLAG : 0x247;
        if (send(sockets[0], &frame, sizeof frame, 0) != sizeof frame)
            return 1;
    }
    if (save_frames(sockets[1], path) == 0 || stat(path, &info) == 0)
        return 1;

    puts("PASS: rejected frame fails the export and leaves no file");
    return 0;
}
