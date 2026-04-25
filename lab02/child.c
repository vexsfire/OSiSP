#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

int main(int argc, char *argv[], char *envp[]) {
    if (argc < 2) return 1;

    // Вывод согласно заданию: имя, pid, ppid
    printf("\n--- CHILD START ---\n");
    printf("Имя: %s\n", argv[0]);
    printf("PID: %d, PPID: %d\n", getpid(), getppid());

    // Вывод среды в зависимости от символа
    if (strcmp(argv[1], "+") == 0) {
        printf("Доступ к среде через 'environ':\n");
        for (char **env = environ; *env != NULL; env++) {
            printf("%s\n", *env);
        }
    } else if (strcmp(argv[1], "*") == 0) {
        printf("Доступ к среде через 3-й параметр main (envp):\n");
        for (char **env = envp; *env != NULL; env++) {
            printf("%s\n", *env);
        }
    }

    printf("--- CHILD SLEEPING 15s ---\n");
    sleep(15); 

    return 0;
}