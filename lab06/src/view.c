#include <stdio.h>
#include <stdlib.h>
#include "utility.h"

/*
 * Назначение: Чтение и вывод содержимого индексного файла.
 */
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Использование: %s <filename>\n", argv[0]); // [cite: 401]
        return EXIT_FAILURE;
    }

    FILE *f = fopen(argv[1], "rb");
    if (!f) {
        perror("fopen");
        return EXIT_FAILURE;
    }

    uint64_t records;
    if (fread(&records, sizeof(uint64_t), 1, f) != 1) {
        perror("fread");
        fclose(f);
        return EXIT_FAILURE;
    }

    printf("Количество записей: %llu\n", (unsigned long long)records);
    for (uint64_t i = 0; i < records; ++i) {
        struct index_s rec;
        if (fread(&rec, sizeof(struct index_s), 1, f) != 1) break;
        printf("[%llu] time_mark: %f, recno: %llu\n", 
               (unsigned long long)i, rec.time_mark, (unsigned long long)rec.recno);
    }

    fclose(f);
    return EXIT_SUCCESS;
}