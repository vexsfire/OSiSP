#define _POSIX_C_SOURCE 200112L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <pthread.h>
#include "utility.h"

// Прототипы функций
void *sort_worker(void *arg);
int compare_idx(const void *a, const void *b);
void merge(struct index_s *base, size_t n1, size_t n2);

// Контекст для потоков
struct thread_arg_s {
    int id;
    int threads_count;
    int blocks_count;
    size_t block_size;
    struct index_s *data;
};

pthread_barrier_t barrier;

int main(int argc, char *argv[]) {
    // Убрали аргумент <memsize>, так как программа сама должна понимать размер из файла
    if (argc != 4) {
        printf("Использование: %s <blocks> <threads> <file>\n", argv[0]);
        return 0;
    }

    int blocks = atoi(argv[1]);
    int threads = atoi(argv[2]);
    char *filename = argv[3];

    // Критически важная проверка: алгоритм сдваивания работает только со степенями двойки
    if (blocks <= 0 || (blocks & (blocks - 1)) != 0) {
        fprintf(stderr, "Ошибка: количество блоков должно быть степенью двойки (1, 2, 4, 8...)\n");
        return 1;
    }

    int fd = open(filename, O_RDWR);
    if (fd < 0) { perror("open"); return 1; }

    // Определяем реальный размер файла
    off_t filesize = lseek(fd, 0, SEEK_END);
    if (filesize == -1) { perror("lseek"); close(fd); return 1; }

    // Отображаем файл целиком
    void *ptr = mmap(NULL, filesize, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) { perror("mmap"); close(fd); return 1; }

    struct index_hdr_s *hdr = (struct index_hdr_s *)ptr;
    
    // Берем количество записей напрямую из заголовка (надежнее всего)
    uint64_t total_records = hdr->records;

    if (total_records % blocks != 0) {
        fprintf(stderr, "Ошибка: количество записей (%llu) должно нацело делиться на количество блоков (%d)\n", 
               (unsigned long long)total_records, blocks);
        munmap(ptr, filesize);
        close(fd);
        return 1;
    }

    pthread_barrier_init(&barrier, NULL, threads);

    pthread_t *tids = malloc(threads * sizeof(pthread_t));
    struct thread_arg_s *args = malloc(threads * sizeof(struct thread_arg_s));

    size_t block_size = total_records / blocks;

    for (int i = 0; i < threads; i++) {
        args[i].id = i;
        args[i].threads_count = threads;
        args[i].blocks_count = blocks;
        args[i].block_size = block_size;
        args[i].data = hdr->idx;
        pthread_create(&tids[i], NULL, sort_worker, &args[i]);
    }

    for (int i = 0; i < threads; i++) pthread_join(tids[i], NULL);

    pthread_barrier_destroy(&barrier);
    munmap(ptr, filesize);
    close(fd);
    free(tids); free(args);
    
    printf("Успешно отсортировано записей: %llu\n", (unsigned long long)total_records);
    return 0;
}

// РАБОЧИЙ ПОТОК (Логика: Сортировка блоков -> Барьер -> Слияние)
void *sort_worker(void *arg) {
    struct thread_arg_s *a = (struct thread_arg_s *)arg;

    // Шаг 1: Каждый поток берет свои блоки
    for (int i = a->id; i < a->blocks_count; i += a->threads_count) {
        qsort(&a->data[i * a->block_size], a->block_size, sizeof(struct index_s), compare_idx);
    }

    // Шаг 2: Барьерная синхронизация
    pthread_barrier_wait(&barrier);

    // Шаг 3: Попарное слияние блоков
    for (int step = 1; step < a->blocks_count; step *= 2) {
        int pairs = a->blocks_count / (step * 2);
        for (int j = a->id; j < pairs; j += a->threads_count) {
            merge(&a->data[j * 2 * step * a->block_size], 
                  step * a->block_size, step * a->block_size);
        }
        pthread_barrier_wait(&barrier);
    }

    return NULL;
}

int compare_idx(const void *a, const void *b) {
    double t1 = ((struct index_s*)a)->time_mark;
    double t2 = ((struct index_s*)b)->time_mark;
    return (t1 > t2) - (t1 < t2);
}

void merge(struct index_s *base, size_t n1, size_t n2) {
    size_t res_n = n1 + n2;
    struct index_s *res = malloc(res_n * sizeof(struct index_s));
    size_t i = 0, j = n1, k = 0;

    while (i < n1 && j < res_n) {
        if (base[i].time_mark <= base[j].time_mark) res[k++] = base[i++];
        else res[k++] = base[j++];
    }
    while (i < n1) res[k++] = base[i++];
    while (j < res_n) res[k++] = base[j++];

    memcpy(base, res, res_n * sizeof(struct index_s));
    free(res);
}