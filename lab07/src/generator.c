#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include "record.h"

/*
 * Функция main
 * Назначение: генерация бинарного файла с 10 записями для тестирования
 * Принимает: аргументы командной строки
 * Возвращает: код возврата (EXIT_SUCCESS или EXIT_FAILURE)
 */
int main(int argc, char *argv[]) {
    // 2) При запуске без параметров программа выводит подсказку
    if (argc != 2) {
        fprintf(stderr, "Использование: %s <имя_файла>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int fd = open(argv[1], O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd == -1) {
        perror("Ошибка создания файла");
        return EXIT_FAILURE;
    }

    record_t records[10] = {
        {"Иванов И.И.", "г. Минск, ул. Коласа 1", 1},
        {"Петров П.П.", "г. Гомель, ул. Советская 5", 3},
        {"Сидоров С.С.", "г. Брест, пр. Машерова 10", 5},
        {"Смирнов А.А.", "г. Гродно, ул. Ожешко 2", 2},
        {"Кузнецов В.В.", "г. Витебск, пр. Фрунзе 7", 4},
        {"Попов Д.Д.", "г. Могилев, ул. Ленинская 3", 6},
        {"Соколов Е.Е.", "г. Пинск, ул. Первомайская 4", 7},
        {"Лебедев Ж.Ж.", "г. Полоцк, ул. Скорины 8", 8},
        {"Козлов З.З.", "г. Орша, ул. Мира 9", 2},
        {"Новиков К.К.", "г. Барановичи, ул. Ленина 12", 1}
    };

    for (int i = 0; i < 10; i++) {
        if (write(fd, &records[i], sizeof(record_t)) != sizeof(record_t)) {
            perror("Ошибка записи");
            close(fd);
            return EXIT_FAILURE;
        }
    }

    printf("Файл '%s' успешно сгенерирован (10 записей).\n", argv[1]);
    close(fd);
    
    return EXIT_SUCCESS;
}