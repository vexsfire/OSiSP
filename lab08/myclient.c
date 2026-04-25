#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
// Прототипы функций
int main(int argc, char *argv[]);

// Функция main() должна быть первой
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Использование: %s <server_ip> <port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int port = atoi(argv[2]);
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("Ошибка создания сокета");
        exit(EXIT_FAILURE);
    }

    struct hostent *host = gethostbyname(argv[1]);
    if (!host) {
        fprintf(stderr, "Неизвестный хост: %s\n", argv[1]);
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in server_addr = {0};
    server_addr.sin_family = AF_INET;
    memcpy(&server_addr.sin_addr.s_addr, host->h_addr, host->h_length);
    server_addr.sin_port = htons(port);

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Ошибка подключения");
        close(sock);
        exit(EXIT_FAILURE);
    }

    FILE *input_stream = stdin;
    char buffer[4096];

    // Читаем начальное приветствие от сервера до \0
    memset(buffer, 0, sizeof(buffer));
    while (read(sock, buffer, sizeof(buffer) - 1) > 0) {
        printf("%s", buffer);
        fflush(stdout);
        // Если пришел нулевой байт, значит сервер закончил ответ
        if (strchr(buffer, '\0') != NULL) break;
    }

    char input_line[512];
    while (1) {
        if (!fgets(input_line, sizeof(input_line), input_stream)) {
            // Если закончился файл, возвращаемся к stdin
            if (input_stream != stdin) {
                fclose(input_stream);
                input_stream = stdin;
                continue;
            } else {
                break;
            }
        }

        input_line[strcspn(input_line, "\r\n")] = 0; // Очищаем \n

        // Игнорируем пустой ввод
        if (strlen(input_line) == 0) continue;

        // Если читаем из файла, дублируем команду на экран (как в примере)
        if (input_stream != stdin) {
            printf("%s\n", input_line);
        }

        // Обработка запроса на выполнение файла
        if (input_line[0] == '@') {
            const char *filename = input_line + 1;
            FILE *f = fopen(filename, "r");
            if (f) {
                input_stream = f;
            } else {
                perror("Ошибка открытия файла");
            }
            continue; // Прыжок в начало цикла для чтения первой строки файла
        }

        // Отправка команды на сервер
        strncat(input_line, "\n", sizeof(input_line) - strlen(input_line) - 1);
        if (write(sock, input_line, strlen(input_line)) < 0) {
            perror("Ошибка записи в сокет");
            break;
        }

        if (strncmp(input_line, "QUIT", 4) == 0) {
            // Ожидаем ответ "BYE"
            memset(buffer, 0, sizeof(buffer));
            read(sock, buffer, sizeof(buffer) - 1);
            printf("%s", buffer);
            break;
        }

        // Читаем ответ сервера, пока не встретим нулевой байт (индикатор конца ответа)
        while (1) {
            memset(buffer, 0, sizeof(buffer));
            ssize_t n = read(sock, buffer, sizeof(buffer) - 1);
            if (n <= 0) goto end_session;
            
            printf("%s", buffer);
            fflush(stdout);

            // Ищем признак конца пакета от сервера
            int null_found = 0;
            for (ssize_t i = 0; i < n; i++) {
                if (buffer[i] == '\0') {
                    null_found = 1;
                    break;
                }
            }
            if (null_found) break;
        }
    }

end_session:
    if (input_stream != stdin) fclose(input_stream);
    close(sock);
    return 0;
}