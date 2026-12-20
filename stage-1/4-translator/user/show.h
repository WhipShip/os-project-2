#pragma once
#include <stdbool.h>
#include <linux/can.h>

void show(const struct can_frame *f, bool toyota);
