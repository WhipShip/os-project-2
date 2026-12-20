// Converts a binary recording on stdin to serial text lines on stdout.
#include <cstdio>

#include "replay.hpp"

int main() {
    uint8_t rec[14];
    char line[35];
    int count = 0;

    while (true) {
        const std::size_t got = std::fread(rec, 1, sizeof rec, stdin);
        if (std::ferror(stdin)) {
            std::fprintf(stderr, "read error after %d records\n", count);
            return 1;
        }
        if (got == 0) break;  // clean end of file at a record boundary
        if (got != sizeof rec) {
            std::fprintf(stderr, "record %d is incomplete\n", count + 1);
            return 1;
        }
        if (!encode_record(rec, line)) {
            std::fprintf(stderr, "record %d is invalid\n", count + 1);
            return 1;
        }
        // Send 34 bytes only: line[34] is a local null terminator.
        if (std::fwrite(line, 1, 34, stdout) != 34) {
            std::fprintf(stderr, "write error at record %d\n", count + 1);
            return 1;
        }
        ++count;
    }

    // Output is buffered, so some write errors only appear on flush.
    if (std::fflush(stdout) != 0) {
        std::fprintf(stderr, "write error on flush\n");
        return 1;
    }
    if (count != 49) {
        std::fprintf(stderr, "expected 49 records, got %d\n", count);
        return 1;
    }
    return 0;
}
