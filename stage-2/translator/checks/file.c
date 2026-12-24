#include "save.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *path = "checks/existing.bin";

    FILE *file = fopen(path, "wb");
    if (!file)
        return 1;

    fputs("KEEP", file);
    fclose(file);

    if (save_frames(-1, path) == 0)
        return 1;

    char content[5] = {0};
    file = fopen(path, "rb");
    if (!file)
        return 1;

    if (fread(content, 1, 4, file) != 4) { fclose(file); return 1; }
    fclose(file);

    if (strcmp(content, "KEEP") != 0)
        return 1;

    puts("PASS: existing file was preserved");
    return 0;
}
