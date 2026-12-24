// Laptop test for include/pack_record.hpp. No board needed.
// Usage: pack <practice.bin> <practice.txt>
#ifdef NDEBUG
#error "Build without NDEBUG, otherwise assert() checks nothing"
#endif

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../include/pack_record.hpp"
#include "replay.hpp"

using cartap::pack_record;
using cartap::BATCH_BYTES;
using cartap::RECORD_BYTES;
using cartap::RECORD_COUNT;

static const unsigned LINE_BYTES = 34;      // one serial line with its LF
static const unsigned char PAYLOAD[8] = {0x11, 0x22, 0x33, 0x44,
                                         0x55, 0x66, 0x77, 0x88};

// Pack into a buffer full of 0xFF, then compare all 14 bytes.
static void expect(bool extended, std::uint32_t id, unsigned length,
                   const unsigned char *data,
                   const unsigned char (&expected)[RECORD_BYTES])
{
    unsigned char out[RECORD_BYTES];

    std::memset(out, 0xFF, sizeof out);
    assert(pack_record(extended, id, length, data, out));
    assert(std::memcmp(out, expected, RECORD_BYTES) == 0);
}

// The call must fail and leave a recognizable pattern untouched.
static void expect_reject(bool extended, std::uint32_t id, unsigned length,
                          const unsigned char *data)
{
    unsigned char out[RECORD_BYTES];

    std::memset(out, 0xA5, sizeof out);
    assert(!pack_record(extended, id, length, data, out));
    for (unsigned i = 0; i < RECORD_BYTES; ++i)
        assert(out[i] == 0xA5);
}

// Tests 1-5: every expected byte is written by hand.
static void test_known_frames()
{
    // 1. Standard frame from the team guide.
    const unsigned char guide_data[5] = {0x0C, 0x17, 0x32, 0x00, 0x00};
    expect(false, 0x247, 5, guide_data,
           {0x46, 0x00, 0x00, 0x02, 0x47, 0x05,
            0x0C, 0x17, 0x32, 0x00, 0x00, 0x00, 0x00, 0x00});

    // 2. Extended frame with a small ID and no payload.
    expect(true, 0x1C4, 0, nullptr,
           {0x45, 0x00, 0x00, 0x01, 0xC4, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});

    // 3. Largest standard ID.
    expect(false, 0x7FF, 8, PAYLOAD,
           {0x46, 0x00, 0x00, 0x07, 0xFF, 0x08,
            0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88});

    // 4. Largest extended ID.
    expect(true, 0x1FFFFFFF, 8, PAYLOAD,
           {0x45, 0x1F, 0xFF, 0xFF, 0xFF, 0x08,
            0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88});

    // Four different ID bytes: any wrong byte order shows up here.
    expect(true, 0x12345678, 1, PAYLOAD,
           {0x45, 0x12, 0x34, 0x56, 0x78, 0x01,
            0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});

    // 5. ID zero in both formats.
    expect(false, 0, 0, nullptr,
           {0x46, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    expect(true, 0, 0, nullptr,
           {0x45, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
}

// Tests 6-8, 12 and 15. expect_reject also checks output preservation.
static void test_rejected_inputs()
{
    expect_reject(false, 0x800, 8, PAYLOAD);            // 6
    expect_reject(true, 0x20000000, 8, PAYLOAD);        // 7
    expect_reject(false, 0x123, 9, PAYLOAD);            // 8
    expect_reject(true, 0x123, 9, PAYLOAD);

    expect_reject(false, 0xFFFFFFFF, 0, nullptr);       // 15
    expect_reject(true, 0xFFFFFFFF, 0, nullptr);
    expect_reject(false, 0x123, 0xFFFFFFFF, PAYLOAD);
    expect_reject(false, 0x123, 256, PAYLOAD);  // would be 0 if cut to a byte
}

// Tests 9 and 14: lengths 0-8. The source bytes after `length` are nonzero
// and the output starts as 0xFF, so a missing zero fill cannot hide.
static void test_all_lengths()
{
    for (unsigned length = 0; length <= 8; ++length) {
        unsigned char out[RECORD_BYTES];

        std::memset(out, 0xFF, sizeof out);
        assert(pack_record(false, 0x123, length, PAYLOAD, out));
        assert(out[5] == length);
        for (unsigned i = 0; i < 8; ++i) {
            if (i < length)
                assert(out[6 + i] == PAYLOAD[i]);
            else
                assert(out[6 + i] == 0);
        }
    }
}

// Test 10: same frame in both formats, only byte 0 may differ.
static void test_format_byte()
{
    unsigned char standard[RECORD_BYTES], extended[RECORD_BYTES];

    assert(pack_record(false, 0x123, 8, PAYLOAD, standard));
    assert(pack_record(true, 0x123, 8, PAYLOAD, extended));
    assert(standard[0] == 'F' && extended[0] == 'E');
    assert(std::memcmp(standard + 1, extended + 1, RECORD_BYTES - 1) == 0);
}

// Test 11: null data is fine only when there is nothing to copy.
static void test_null_pointers()
{
    unsigned char out[RECORD_BYTES];

    assert(pack_record(false, 0x123, 0, nullptr, out));
    expect_reject(false, 0x123, 1, nullptr);
    expect_reject(true, 0x123, 8, nullptr);
    assert(!pack_record(false, 0x123, 8, PAYLOAD, nullptr));
    assert(!pack_record(false, 0x123, 0, nullptr, nullptr));
}

// Test 13: the bytes just before and after the record must survive.
static void test_buffer_boundaries()
{
    unsigned char area[1 + RECORD_BYTES + 1];

    std::memset(area, 0x5A, sizeof area);
    assert(pack_record(true, 0x1FFFFFFF, 8, PAYLOAD, area + 1));
    assert(area[0] == 0x5A && area[1 + RECORD_BYTES] == 0x5A);
}

// Read a whole file in binary mode. It must have exactly `size` bytes.
static void read_file(const char *path, unsigned char *buffer, std::size_t size)
{
    std::FILE *file = std::fopen(path, "rb");

    if (file == nullptr) {
        std::perror(path);
        assert(!"reference file could not be opened");
    }
    assert(std::fread(buffer, 1, size, file) == size);  // nothing missing
    assert(std::fgetc(file) == EOF && !std::ferror(file));  // nothing extra
    std::fclose(file);
}

// Team data: unpack each record, pack it again, then encode it for serial.
static void test_practice_data(const char *bin_path, const char *text_path)
{
    static unsigned char records[BATCH_BYTES];
    static unsigned char lines[RECORD_COUNT * LINE_BYTES];
    unsigned record_bytes = 0, serial_bytes = 0, extended_count = 0;

    read_file(bin_path, records, sizeof records);
    read_file(text_path, lines, sizeof lines);

    for (unsigned n = 0; n < RECORD_COUNT; ++n) {
        const unsigned char *original = records + n * RECORD_BYTES;
        unsigned char packed[RECORD_BYTES];
        char line[LINE_BYTES + 1];

        assert(original[0] == 'F' || original[0] == 'E');
        const bool extended = original[0] == 'E';
        const std::uint32_t id = original[1] * 0x1000000u +
                                 original[2] * 0x10000u +
                                 original[3] * 0x100u + original[4];

        std::memset(packed, 0xFF, sizeof packed);
        assert(pack_record(extended, id, original[5], original + 6, packed));
        assert(std::memcmp(packed, original, RECORD_BYTES) == 0);
        record_bytes += RECORD_BYTES;

        assert(encode_record(packed, line));
        assert(std::memcmp(line, lines + n * LINE_BYTES, LINE_BYTES) == 0);
        serial_bytes += LINE_BYTES;
        extended_count += extended;
    }
    std::printf("PASS practice data: %u records (%u extended), "
                "%u record bytes, %u serial bytes\n",
                RECORD_COUNT, extended_count, record_bytes, serial_bytes);
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        std::fprintf(stderr, "usage: pack <practice.bin> <practice.txt>\n");
        return 2;
    }
    test_known_frames();
    std::puts("PASS known frames (tests 1-5)");
    test_rejected_inputs();
    std::puts("PASS rejected inputs, output unchanged (tests 6-8, 12, 15)");
    test_all_lengths();
    std::puts("PASS lengths 0-8, stale bytes cleared (tests 9, 14)");
    test_format_byte();
    std::puts("PASS standard and extended differ in byte 0 only (test 10)");
    test_null_pointers();
    std::puts("PASS null pointers (test 11)");
    test_buffer_boundaries();
    std::puts("PASS buffer boundaries (test 13)");
    test_practice_data(argv[1], argv[2]);
    std::puts("ALL PASS");
    return 0;
}
