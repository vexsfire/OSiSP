#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/time.h>
#include <time.h>
#include <sys/stat.h>
#include <dirent.h>
#include <limits.h>
#include <errno.h>

// Страховка на случай, если limits.h не подтянул PATH_MAX
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

// Тип для хранения информации о клиенте
typedef struct client_info_s {
    int sock;
    char ip[INET_ADDRSTRLEN];
} client_info_t;

// Глобальные переменные для сервера
pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;
char *g_root_dir = NULL;

// Прототипы функций
int main(int argc, char *argv[]);
void *client_handler(void *arg);
void log_event(const char *event);
void build_prompt(const char *virtual_cwd, char *prompt, size_t size);
void handle_list(int sock, const char *virtual_cwd);
void handle_cd(char *virtual_cwd, const char *arg);
void send_to_client(int sock, const char *text, const char *prompt);

// Функция main() должна быть первой
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Использование: %s <root_dir> <port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Получаем абсолютный путь к корневому каталогу сервера
    g_root_dir = realpath(argv[1], NULL);
    if (!g_root_dir) {
        perror("Ошибка получения корневого каталога");
        exit(EXIT_FAILURE);
    }

    int port = atoi(argv[2]);
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("Ошибка создания сокета");
        free(g_root_dir);
        exit(EXIT_FAILURE);
    }

    // Позволяем переиспользовать адрес
    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in server_addr = {0};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);

    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Ошибка привязки сокета (bind)");
        close(server_sock);
        free(g_root_dir);
        exit(EXIT_FAILURE);
    }

    if (listen(server_sock, 10) < 0) {
        perror("Ошибка прослушивания (listen)");
        close(server_sock);
        free(g_root_dir);
        exit(EXIT_FAILURE);
    }

    printf("Готов.\n");

    // Основной цикл приема подключений
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &client_len);

        if (client_sock < 0) {
            perror("Ошибка приема подключения (accept)");
            continue;
        }

        // Выделяем память под структуру с инфой о клиенте
        client_info_t *cinfo = malloc(sizeof(client_info_t));
        if (!cinfo) {
            close(client_sock);
            continue;
        }
        cinfo->sock = client_sock;
        inet_ntop(AF_INET, &client_addr.sin_addr, cinfo->ip, INET_ADDRSTRLEN);

        pthread_t tid;
        if (pthread_create(&tid, NULL, client_handler, cinfo) != 0) {
            perror("Ошибка создания потока");
            close(client_sock);
            free(cinfo);
        } else {
            pthread_detach(tid);
        }
    }

    close(server_sock);
    free(g_root_dir);
    return 0;
}

// Потоковая функция обработки запросов клиента
void *client_handler(void *arg) {
    client_info_t *cinfo = (client_info_t *)arg;
    int sock = cinfo->sock;
    
    char log_buf[512];
    snprintf(log_buf, sizeof(log_buf), "Подключен клиент: %s", cinfo->ip);
    log_event(log_buf);

    char virtual_cwd[PATH_MAX];
    strcpy(virtual_cwd, "/");

    char prompt[256];
    build_prompt(virtual_cwd, prompt, sizeof(prompt));

    // Отправляем приветственное сообщение при подключении
    const char *welcome = "Вас приветствует учебный сервер 'myserver'\n";
    send_to_client(sock, welcome, prompt);

    char buffer[1024];
    while (1) {
        memset(buffer, 0, sizeof(buffer));
        ssize_t bytes_read = read(sock, buffer, sizeof(buffer) - 1);
        if (bytes_read <= 0) break;

        // Убираем символы переноса строки
        buffer[strcspn(buffer, "\r\n")] = 0;

        snprintf(log_buf, sizeof(log_buf), "Запрос от %s: %s", cinfo->ip, buffer);
        log_event(log_buf);

        if (strncmp(buffer, "ECHO ", 5) == 0) {
            char response[1024];
            snprintf(response, sizeof(response), "%s\n", buffer + 5);
            send_to_client(sock, response, prompt);
        } 
        else if (strcmp(buffer, "QUIT") == 0) {
            send_to_client(sock, "BYE\n", "");
            break;
        } 
        else if (strcmp(buffer, "INFO") == 0) {
            send_to_client(sock, welcome, prompt);
        } 
        else if (strncmp(buffer, "CD ", 3) == 0) {
            handle_cd(virtual_cwd, buffer + 3);
            build_prompt(virtual_cwd, prompt, sizeof(prompt));
            send_to_client(sock, "", prompt); // Пустой ответ, только обновленный промпт
        } 
        else if (strcmp(buffer, "LIST") == 0) {
            handle_list(sock, virtual_cwd);
            send_to_client(sock, "", prompt);
        } 
        else {
            send_to_client(sock, "Неизвестная команда\n", prompt);
        }
    }

    snprintf(log_buf, sizeof(log_buf), "Клиент отключен: %s", cinfo->ip);
    log_event(log_buf);

    close(sock);
    free(cinfo);
    return NULL;
}

// Потокобезопасное логирование событий на сервере
void log_event(const char *event) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm *tm_info = localtime(&tv.tv_sec);
    
    char time_str[32];
    strftime(time_str, sizeof(time_str), "%Y.%m.%d-%H:%M:%S", tm_info);

    pthread_mutex_lock(&g_log_mutex);
    printf("%s.%03ld %s\n", time_str, tv.tv_usec / 1000, event);
    pthread_mutex_unlock(&g_log_mutex);
}

// Формирование строки приглашения (prompt)
void build_prompt(const char *virtual_cwd, char *prompt, size_t size) {
    if (strcmp(virtual_cwd, "/") == 0) {
        snprintf(prompt, size, "> ");
    } else {
        const char *base = strrchr(virtual_cwd, '/');
        if (base && *(base + 1) != '\0') {
            snprintf(prompt, size, "%s> ", base + 1);
        } else {
            snprintf(prompt, size, "%s> ", virtual_cwd);
        }
    }
}

// Обработка запроса CD
void handle_cd(char *virtual_cwd, const char *arg) {
    char temp_path[PATH_MAX];
    
    // Формируем промежуточный путь
    if (arg[0] == '/') {
        snprintf(temp_path, sizeof(temp_path), "%s%s", g_root_dir, arg);
    } else {
        snprintf(temp_path, sizeof(temp_path), "%s%s/%s", g_root_dir, 
                 strcmp(virtual_cwd, "/") == 0 ? "" : virtual_cwd, arg);
    }

    char resolved_path[PATH_MAX];
    if (realpath(temp_path, resolved_path) != NULL) {
        // Проверяем, что не вышли за пределы корневого каталога
        if (strncmp(resolved_path, g_root_dir, strlen(g_root_dir)) == 0) {
            const char *new_v_cwd = resolved_path + strlen(g_root_dir);
            if (strlen(new_v_cwd) == 0) {
                strcpy(virtual_cwd, "/");
            } else {
                strcpy(virtual_cwd, new_v_cwd);
            }
        }
    }
    // Ошибки перехода (например, нет такого каталога или попытка выхода за root) безмолвно игнорируются
}

// Обработка запроса LIST
void handle_list(int sock, const char *virtual_cwd) {
    char phys_dir[PATH_MAX];
    snprintf(phys_dir, sizeof(phys_dir), "%s%s", g_root_dir, 
             strcmp(virtual_cwd, "/") == 0 ? "" : virtual_cwd);

    DIR *dir = opendir(phys_dir);
    if (!dir) return;

    char response[4096] = {0};
    struct dirent *ent;

    while ((ent = readdir(dir)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }

        char full_path[PATH_MAX];
        snprintf(full_path, sizeof(full_path), "%s/%s", phys_dir, ent->d_name);

        struct stat st;
        if (lstat(full_path, &st) < 0) continue;

        char line[512];
        if (S_ISDIR(st.st_mode)) {
            snprintf(line, sizeof(line), "%s/\n", ent->d_name);
        } else if (S_ISLNK(st.st_mode)) {
            char target[PATH_MAX];
            ssize_t len = readlink(full_path, target, sizeof(target) - 1);
            if (len > 0) {
                target[len] = '\0';
                
                // Проверяем, является ли цель симлинка также симлинком
                char target_full[PATH_MAX];
                if (target[0] == '/') snprintf(target_full, sizeof(target_full), "%s", target);
                else snprintf(target_full, sizeof(target_full), "%s/%s", phys_dir, target);

                struct stat tgt_st;
                if (lstat(target_full, &tgt_st) == 0 && S_ISLNK(tgt_st.st_mode)) {
                    snprintf(line, sizeof(line), "%s -->> %s\n", ent->d_name, target);
                } else {
                    snprintf(line, sizeof(line), "%s --> %s\n", ent->d_name, target);
                }
            }
        } else {
            snprintf(line, sizeof(line), "%s\n", ent->d_name);
        }

        strncat(response, line, sizeof(response) - strlen(response) - 1);
    }
    closedir(dir);
    
    // Пишем данные клиенту
    write(sock, response, strlen(response));
}

// Отправка ответа и промпта клиенту с завершающим \0
void send_to_client(int sock, const char *text, const char *prompt) {
    char buffer[2048];
    snprintf(buffer, sizeof(buffer), "%s%s", text, prompt);
    write(sock, buffer, strlen(buffer) + 1); // +1 для отправки \0
}