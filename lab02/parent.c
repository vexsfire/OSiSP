#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <locale.h>

extern char **environ;

// Сортировка для вывода среды родителя
int compare_strings(const void *a, const void *b) {
    return strcoll(*(const char **)a, *(const char **)b);
}

void print_sorted_env() {
    int count = 0;
    while (environ[count] != NULL) count++;
    
    char **env_copy = malloc(count * sizeof(char *));
    for (int i = 0; i < count; i++) env_copy[i] = environ[i];

    setlocale(LC_COLLATE, "C");
    qsort(env_copy, count, sizeof(char *), compare_strings);

    printf("\n--- Отсортированное окружение родителя ---\n");
    for (int i = 0; i < count; i++) printf("%s\n", env_copy[i]);
    printf("------------------------------------------\n");
    free(env_copy);
}

// Создание сокращенной среды из файла "env"
char** create_reduced_env() {
    FILE *f = fopen("env", "r");
    if (!f) {
        perror("Ошибка открытия файла 'env'");
        exit(EXIT_FAILURE);
    }

    int capacity = 20, count = 0;
    char **new_env = malloc(capacity * sizeof(char*));
    char line[256];

    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strlen(line) == 0) continue;

        char *val = getenv(line);
        if (val) {
            if (count >= capacity - 1) {
                capacity *= 2;
                new_env = realloc(new_env, capacity * sizeof(char*));
            }
            char *env_str = malloc(strlen(line) + strlen(val) + 2);
            sprintf(env_str, "%s=%s", line, val);
            new_env[count++] = env_str;
        }
    }
    fclose(f);
    new_env[count] = NULL;
    return new_env;
}

int main(void) {
    print_sorted_env();
    char **reduced_env = create_reduced_env();
    int child_num = 0;

    while (1) {
        printf("\nВведите команду (+, *, q): ");
        int c = getchar();
        if (c == EOF || c == 'q') break;
        if (c == '\n') continue;
        while (getchar() != '\n'); // Очистка буфера

        if (c == '+' || c == '*') {
            pid_t pid = fork();
            if (pid == 0) { // Дочерний процесс
                // 1. Получаем путь к каталогу из среды (задание: getenv)
                char *dir = getenv("CHILD_PATH");
                char child_path[512];
                snprintf(child_path, sizeof(child_path), "%s/child", dir ? dir : ".");

                // 2. Формируем argv[0] как child_XX
                char child_name[16];
                snprintf(child_name, sizeof(child_name), "child_%02d", child_num);

                // 3. Формируем аргументы
                char mode_str[2] = {(char)c, '\0'};
                char *child_argv[] = {child_name, mode_str, NULL};

                // 4. Запуск с сокращенной средой (3-й параметр execve)
                execve(child_path, child_argv, reduced_env);
                perror("Ошибка execve");
                exit(EXIT_FAILURE);
            } else if (pid > 0) {
                printf("[PARENT] Запущен %02d (PID: %d)\n", child_num, pid);
                child_num = (child_num + 1) % 100;
            }
        }
    }

    while(wait(NULL) > 0); // Ждем всех перед выходом
    return 0;
}