#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <linux/can.h>

bool pack_frame(const struct can_frame *f, uint8_t out[14]);
int save_frames(int fd, const char *path);
