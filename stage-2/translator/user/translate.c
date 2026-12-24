#include "show.h"
#include "save.h"
#include <errno.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    // Select one of the three supported modes.
    bool toyota = argc == 3 &&
                  strcmp(argv[2], "--toyota-example") == 0;

    bool saving = argc == 5 &&
                  strcmp(argv[2], "--save") == 0 &&
                  strcmp(argv[3], "128") == 0;

    if (argc != 2 && !toyota && !saving) {
        fprintf(stderr,
                "Usage: %s <interface> [--toyota-example | --save 128 <file>]\n",
                argv[0]);
        return 1;
    }

    unsigned int index = if_nametoindex(argv[1]);
    if (index == 0) {
        perror("if_nametoindex");
        return 1;
    }

    int fd = socket(AF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0) {
        perror("socket");
        return 1;
    }

    struct sockaddr_can address = {
        .can_family = AF_CAN,
        .can_ifindex = (int)index
    };

    if (bind(fd, (struct sockaddr *)&address, sizeof address) < 0) {
        perror("bind");
        close(fd);
        return 1;
    }

    // Export mode exits after exactly 128 frames.
    if (saving) {
        int status = save_frames(fd, argv[4]);
        close(fd);
        return status;
    }

    int status = 0;

    // Display mode keeps reading until the socket closes or an error occurs.
    for (;;) {
        struct can_frame frame;
        ssize_t n = read(fd, &frame, sizeof frame);

        if (n < 0) {
            if (errno == EINTR)
                continue;
            perror("read");
            status = 1;
            break;
        }

        if (n == 0)
            break;

        if (n != (ssize_t)sizeof frame) {
            fprintf(stderr, "Skipping incomplete CAN frame\n");
            continue;
        }

        show(&frame, toyota);

        if (fflush(stdout) == EOF) {
            perror("stdout");
            status = 1;
            break;
        }
    }

    close(fd);
    return status;
}
