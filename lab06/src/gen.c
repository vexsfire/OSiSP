#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "utility.h"

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: %s <records> <file>\n", argv[0]);
        return 0;
    }
    uint64_t count = strtoull(argv[1], NULL, 10);
    FILE *f = fopen(argv[2], "wb");
    fwrite(&count, sizeof(uint64_t), 1, f);
    srand(time(NULL));
    for (uint64_t i = 0; i < count; i++) {
        struct index_s rec = { .time_mark = (double)rand()/RAND_MAX * 50000, .recno = i };
        fwrite(&rec, sizeof(struct index_s), 1, f);
    }
    fclose(f);
    return 0;
}