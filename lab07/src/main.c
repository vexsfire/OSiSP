#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "record.h"

/* * 8) Всем определениям функций предшествуют комментарии
 * Прототипы функций согласно методичке
 */
void display_all(int fd);
void process_record(int fd, int rec_no);
int lock_reg(int fd, int cmd, int type, off_t offset, off_t len);
ssize_t read_record(int fd, int rec_no, record_t *rec);
ssize_t write_record(int fd, int rec_no, const record_t *rec);
int modify_record_data(record_t *rec);

/*
 * Функция: main
 * Назначение: Точка входа. Первая в модуле (требование методички).
 */
int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Использование: %s <имя_файла_бд>\n", argv[0]);
        return EXIT_SUCCESS;
    }

    int fd = open(argv[1], O_RDWR);
    if (fd == -1) {
        perror("Ошибка открытия файла");
        return EXIT_FAILURE;
    }

    char cmd[16];
    int rec_no;

    printf("Лабораторная работа №7. Блокировки OFD.\n");
    while (1) {
        printf("\nКоманды: LST, GET <номер>, QUIT\n> ");
        if (scanf("%15s", cmd) != 1) break;

        if (strcasecmp(cmd, "QUIT") == 0) break;

        if (strcasecmp(cmd, "LST") == 0) {
            display_all(fd);
        } else if (strcasecmp(cmd, "GET") == 0) {
            if (scanf("%d", &rec_no) == 1) {
                process_record(fd, rec_no);
            }
        }
        while (getchar() != '\n'); // Очистка потока
    }

    close(fd);
    return EXIT_SUCCESS;
}

/*
 * Функция: process_record
 * Назначение: Реализация алгоритма по схеме (get -> modify -> lock -> re-get -> compare -> put)
 */
void process_record(int fd, int rec_no) {
    record_t rec, rec_wrk, rec_new;
    off_t offset = (off_t)rec_no * sizeof(record_t);

    // 1. REC <- get(Rec_No)
    // Ставим кратковременную блокировку на чтение
    lock_reg(fd, F_OFD_SETLKW, F_RDLCK, offset, sizeof(record_t));
    if (read_record(fd, rec_no, &rec) <= 0) {
        printf("Ошибка: запись #%d не существует.\n", rec_no);
        lock_reg(fd, F_OFD_SETLKW, F_UNLCK, offset, sizeof(record_t));
        return;
    }
    lock_reg(fd, F_OFD_SETLKW, F_UNLCK, offset, sizeof(record_t));

    again:
    // 2. REC_WRK <- REC
    rec_wrk = rec;

    // 3. modify(REC_WRK)
    if (!modify_record_data(&rec_wrk)) {
        printf("Изменения отменены.\n");
        return;
    }

    // 4. lock(Rec_No, WRLCK)
    printf("Установка блокировки на запись...\n");
    lock_reg(fd, F_OFD_SETLKW, F_WRLCK, offset, sizeof(record_t));

    // 5. REC_NEW <- get(Rec_No)
    read_record(fd, rec_no, &rec_new);

    // 6. if REC_NEW != REC
    if (memcmp(&rec, &rec_new, sizeof(record_t)) != 0) {
        printf("\n[!] КОНФЛИКТ: Запись была изменена другим процессом!\n");
        // Снимаем блокировку перед возвратом к вводу
        lock_reg(fd, F_OFD_SETLKW, F_UNLCK, offset, sizeof(record_t));
        // REC <- REC_NEW
        rec = rec_new;
        // goto Again
        goto again;
    }

    // 7. put(REC_WRK, Rec_No)
    if (write_record(fd, rec_no, &rec_wrk) > 0) {
        printf("Запись #%d успешно сохранена.\n", rec_no);
    }

    // 8. unlock
    lock_reg(fd, F_OFD_SETLKW, F_UNLCK, offset, sizeof(record_t));
}

/* --- Вспомогательные функции --- */

int lock_reg(int fd, int cmd, int type, off_t offset, off_t len) {
    struct flock fl;
    memset(&fl, 0, sizeof(fl));
    fl.l_type = type;
    fl.l_whence = SEEK_SET;
    fl.l_start = offset;
    fl.l_len = len;
    return fcntl(fd, cmd, &fl);
}

ssize_t read_record(int fd, int rec_no, record_t *rec) {
    lseek(fd, (off_t)rec_no * sizeof(record_t), SEEK_SET);
    return read(fd, rec, sizeof(record_t));
}

ssize_t write_record(int fd, int rec_no, const record_t *rec) {
    lseek(fd, (off_t)rec_no * sizeof(record_t), SEEK_SET);
    return write(fd, rec, sizeof(record_t));
}

int modify_record_data(record_t *rec) {
    char buf[80];
    int changed = 0;

    printf("\nТекущие данные: [%s] [%s] [%u]\n", rec->name, rec->address, rec->semester);

    printf("Новое имя (Enter - оставить): ");
    getchar(); // очистка буфера после scanf
    if (fgets(buf, 80, stdin) && buf[0] != '\n') {
        buf[strcspn(buf, "\n")] = 0;
        strncpy(rec->name, buf, 79);
        changed = 1;
    }

    printf("Новый адрес (Enter - оставить): ");
    if (fgets(buf, 80, stdin) && buf[0] != '\n') {
        buf[strcspn(buf, "\n")] = 0;
        strncpy(rec->address, buf, 79);
        changed = 1;
    }

    printf("Новый семестр (0 - оставить): ");
    int sem;
    if (scanf("%d", &sem) == 1 && sem != 0) {
        rec->semester = (uint8_t)sem;
        changed = 1;
    }

    return changed;
}

void display_all(int fd) {
    record_t r;
    int i = 0;
    lseek(fd, 0, SEEK_SET);
    printf("\n%-3s | %-15s | %-15s | %-3s\n", "№", "Имя", "Адрес", "Сем");
    printf("--------------------------------------------------\n");
    while (read(fd, &r, sizeof(record_t)) == sizeof(record_t)) {
        printf("%-3d | %-15s | %-15s | %-3u\n", i++, r.name, r.address, r.semester);
    }
}
