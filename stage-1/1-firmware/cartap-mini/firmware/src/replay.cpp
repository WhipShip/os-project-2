#include "replay.hpp"
static void hex_pair(char* out, uint8_t value) {
    const char digits[] = "0123456789ABCDEF";
    out[0] = digits[value >> 4];
    out[1] = digits[value & 0x0F];
}
bool encode_record(const uint8_t record[14], char line[35]) {
    if ((record[0] != 'F' && record[0] != 'E') || record[5] > 8) return false;
    uint32_t id = 0;
    for (int i = 1; i <= 4; ++i) id = (id << 8) | record[i];
    if (id > (record[0] == 'F' ? 0x7FFu : 0x1FFFFFFFu)) return false;
    for (int i = record[5]; i < 8; ++i) if (record[6 + i] != 0) return false;
    line[0] = '$'; line[1] = static_cast<char>(record[0]); line[2] = ',';
    line[11] = line[13] = line[30] = ',';
    for (int i = 0; i < 4; ++i) hex_pair(line + 3 + 2 * i, record[1 + i]);
    line[12] = static_cast<char>('0' + record[5]);
    for (int i = 0; i < 8; ++i) hex_pair(line + 14 + 2 * i, record[6 + i]);
    uint8_t checksum = 0;
    for (int i = 1; i <= 29; ++i) checksum ^= static_cast<uint8_t>(line[i]);
    hex_pair(line + 31, checksum);
    line[33] = '\n';
    line[34] = '\0';
    return true;
}