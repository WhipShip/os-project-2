#include <Arduino.h>
#include "replay.hpp"

extern const uint8_t first[] asm("_binary_clip_bin_start");
extern const uint8_t limit[] asm("_binary_clip_bin_end");

static size_t clip_size = 0;
static size_t offset = 0;
static bool ready = false;

void setup() {
	Serial.begin(921600);
	clip_size = limit - first;
        if (clip_size != 49 * 14) return;
	char line[35];
	for (size_t i = 0; i < clip_size; i += 14) {
		if (!encode_record(first + i, line)) return;
	}
	ready = true;
}

void loop() {
	if (!ready) { delay(100); return; }
	char line[35];
	if (!encode_record(first + offset, line)) {
		ready = false;
		return;
	}
	size_t written = Serial.write(reinterpret_cast<const uint8_t *>(line), 34);
	if (written != 34) {
		ready = false;
		return;
	}
	offset += 14;
	if (offset == clip_size) offset = 0;
	delay(100);
}
