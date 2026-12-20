#include <stdio.h>
#include <assert.h>
#include "wire.h"
#include <string.h>

/* Set error_at to the byte index to flag, or -1 for a clean line. */
static bool send_line(struct line_state *s,
                      const char *line,
                      int error_at,
                      struct can_frame *f)
{
    bool ready = false;

    for (int i = 0; line[i] != '\0'; i++) {
        ready = feed_byte(s, line[i], i == error_at, f);
        assert(s->used <= sizeof s->bytes);
        if (line[i] != '\n' || i == error_at)
            assert(!ready);
    }

    return ready;
}

static void check_boundaries(const char *good)
{
    struct line_state s = {0};
    struct can_frame f = {0};

    assert(send_line(&s,
        "$F,000007FF,0,0000000000000000,5D\n",
        -1, &f));
    assert(f.can_id == CAN_SFF_MASK);
    assert(f.len == 0);

    assert(send_line(&s,
        "$E,1FFFFFFF,8,FFFFFFFFFFFFFFFF,26\n",
        -1, &f));
    assert(f.can_id == (CAN_EFF_FLAG | CAN_EFF_MASK));
    assert(f.len == 8);
    for (int i = 0; i < 8; i++)
        assert(f.data[i] == 0xFF);

    /* Check the extended flag and that old payload bytes are cleared. */
    assert(send_line(&s,
        "$E,000001C4,0,0000000000000000,2F\n",
        -1, &f));
    assert(f.can_id == (CAN_EFF_FLAG | 0x1C4));
    assert(f.len == 0);
    for (int i = 0; i < 8; i++)
        assert(f.data[i] == 0);

    /* These malformed frames have valid checksums to isolate the format checks. */
    const char *invalid[] = {
        "$F,00000800,0,0000000000000000,52\n",
        "$E,20000000,0,0000000000000000,5B\n",
        "$F,000001C4,9,0676000000000049,2F\n",
        "$F,000001c4,8,0676000000000049,0E\n"
    };

    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; i++) {
        assert(!send_line(&s, invalid[i], -1, &f));
        assert(send_line(&s, good, -1, &f));
    }

    puts("Boundary checks passed");
}

static void check_recording(void)
{
    FILE *text = fopen("../../shared/expected.txt", "rb");
    FILE *clip = fopen("../../shared/clip.bin", "rb");
    assert(text && clip);

    struct line_state s = {0};
    struct can_frame f = {0};
    int frames = 0;
    int payload = 0;
    int marker = 0;
    int rpm = 0;
    int speed = 0;
    int c;

    while ((c = fgetc(text)) != EOF) {
        bool ready = feed_byte(&s, (unsigned char)c, false, &f);

        assert(s.used <= sizeof s.bytes);
        assert(ready == (c == '\n'));
        if (!ready)
            continue;

        /* Each record holds a tag, big-endian ID, DLC and eight data bytes. */
        unsigned char record[14];
        assert(fread(record, 1, sizeof record, clip) == 14);
        assert(record[0] == 'F');

        unsigned int id = 0;
        for (int i = 1; i <= 4; i++)
            id = (id << 8) | record[i];

        assert(f.can_id == id);
        assert(f.len == record[5]);
        assert(memcmp(f.data, record + 6, 8) == 0);

        frames++;
        payload += f.len;

        if (id == 0x247)
            marker++;
        if (id == 0x1C4)
            rpm++;
        if (id == 0x0B4)
            speed++;
    }

    assert(feof(text) && !ferror(text));
    assert(fgetc(clip) == EOF && feof(clip) && !ferror(clip));
    assert(s.used == 0);
    assert(!s.discard);
    assert(frames == 49);
    assert(payload == 389);
    assert(marker == 1);
    assert(rpm == 24);
    assert(speed == 24);

    fclose(text);
    fclose(clip);

    printf("Recording test passed!\n");
    printf("Total frames: %d\n", frames);
    printf("Payload bytes: %d\n", payload);
    printf("Marker frames: %d\n", marker);
    printf("RPM frames: %d\n", rpm);
    printf("Speed frames: %d\n", speed);
}

int main(void)
{
    struct line_state s = {0};
    struct can_frame f = {0};
    const char message[] =
        "$F,000001C4,8,0676000000000049,2E\n";

    /* Split the line across two callbacks and keep the same parser state. */
    for (int i = 0; i < 7; i++) {
        assert(!feed_byte(&s, message[i], false, &f));
    }

    printf("First chunk received\n");
    printf("Stored bytes: %u\n", s.used);
    assert(s.used == 7);

    for (int i = 7; i < 34; i++) {
        bool ready = feed_byte(&s, message[i], false, &f);
        assert(ready == (i == 33));

        if (ready) {
            printf("Valid frame received!\n");
            printf("ID: %X\n", f.can_id);
            printf("Length: %d\n", f.len);

            printf("Data: ");
            for (int j = 0; j < f.len; j++)
                printf("%02X ", f.data[j]);

            printf("\n");
        }
    }

    assert(s.used == 0);
    assert(!s.discard);
    printf("Parser state reset successfully!\n");

    const char bad[] = "$F,000001C4,8,0676000000000049,2F\n";
    assert(!send_line(&s, bad, -1, &f));
    assert(send_line(&s, message, -1, &f));
    puts("Checksum recovery passed");

    for (int i = 0; i < 100; i++) {
        assert(!feed_byte(&s, 'X', false, &f));
        assert(s.used <= sizeof s.bytes);
    }
    assert(s.discard);
    assert(!feed_byte(&s, '\n', false, &f));
    assert(send_line(&s, message, -1, &f));
    puts("Overflow recovery passed");

    assert(!send_line(&s, message, 15, &f));
    assert(send_line(&s, message, -1, &f));
    puts("Serial error recovery passed");

    /* The first clean LF after a damaged LF only restores the boundary. */
    assert(!send_line(&s, message, 33, &f));
    assert(s.discard);
    assert(!send_line(&s, message, -1, &f));
    assert(!s.discard && s.used == 0);
    assert(send_line(&s, message, -1, &f));
    puts("Damaged newline recovery passed");

    check_boundaries(message);
    check_recording();

    return 0;
}
