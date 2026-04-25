#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/wait.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include "queue.h"

// Индексы семафоров [cite: 638]
#define SEM_MUTEX 0 // Для монопольного доступа
#define SEM_EMPTY 1 // Счетчик свободных мест
#define SEM_FULL  2 // Счетчик заполненных мест

int shmid, semid;
shared_queue_t *queue;
pid_t producers[100], consumers[100];
int prod_count = 0, cons_count = 0;

// Функция для расчета контрольных данных (алгоритм на выбор) [cite: 642]
uint16_t calculate_hash(const message_t *msg) {
    uint16_t hash = 0;
    int len = msg->size + 1; // Учитываем поле size + данные [cite: 641]
    for (int i = 0; i < len; i++) {
        hash += msg->data[i];
    }
    return hash;
}

void sem_op(int sem_num, int op) {
    struct sembuf sb = {sem_num, op, 0};
    semop(semid, &sb, 1);
}

// Логика производителя [cite: 636, 639, 644]
void producer_loop() {
    srand(getpid());
    
    // Цикл строго на 10 итераций
    for (int i = 0; i < 10; i++) {
        message_t msg;
        msg.type = 0;
        msg.hash = 0;
        msg.size = rand() % 256;
        for (int j = 0; j < msg.size; j++) msg.data[j] = rand() % 256;
        msg.hash = calculate_hash(&msg);

        sem_op(SEM_EMPTY, -1); // Ждем свободное место
        sem_op(SEM_MUTEX, -1); // Входим в критическую секцию

        queue->buffer[queue->tail] = msg;
        queue->tail = (queue->tail + 1) % queue->max_size;
        queue->added_count++;
        queue->msg_in_queue++;

        printf("Производитель [%d]: добавлено сообщение %d. Всего сообщений: %d\n", 
                getpid(), i + 1, queue->msg_in_queue);

        sem_op(SEM_MUTEX, 1);
        sem_op(SEM_FULL, 1);

        sleep(1); // Чуть быстрее для тестов
    }

    printf("Производитель [%d]: выполнил норму (10 сообщений) и завершил работу.\n", getpid());
    exit(0); // Обязательно выходим, чтобы процесс не вернулся в цикл main
}

// Логика потребителя [cite: 637, 645, 646]
void consumer_loop() {
    // Цикл строго на 10 итераций
    for (int i = 0; i < 10; i++) {
        sem_op(SEM_FULL, -1); // Ждем, пока в очереди появится хотя бы одно сообщение
        sem_op(SEM_MUTEX, -1); // Входим в критическую секцию

        message_t msg = queue->buffer[queue->head];
        queue->head = (queue->head + 1) % queue->max_size;
        queue->extracted_count++;
        queue->msg_in_queue--;

        uint16_t check = calculate_hash(&msg);
        
        printf("Потребитель [%d]: извлечено сообщение %d/10. Хэш %s. (Осталось в очереди: %d)\n", 
                getpid(), i + 1, (check == msg.hash ? "OK" : "ERR"), queue->msg_in_queue);

        sem_op(SEM_MUTEX, 1);  // Выходим из критической секции
        sem_op(SEM_EMPTY, 1);  // Сигнализируем, что освободилось место

        sleep(2); // Задержка, чтобы мы успевали читать вывод в консоли
    }

    printf("Потребитель [%d]: извлек норму (10 сообщений) и завершил работу.\n", getpid());
    exit(0); // Завершаем процесс
}

void cleanup() {
    for (int i = 0; i < prod_count; i++) kill(producers[i], SIGTERM);
    for (int i = 0; i < cons_count; i++) kill(consumers[i], SIGTERM);
    shmdt(queue);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);
}

int main() {
    // Инициализация ресурсов IPC [cite: 643]
    shmid = shmget(IPC_PRIVATE, sizeof(shared_queue_t), IPC_CREAT | 0666);
    queue = shmat(shmid, NULL, 0);
    queue->max_size = 10;
    queue->head = queue->tail = 0;
    queue->added_count = queue->extracted_count = queue->msg_in_queue = 0;

    semid = semget(IPC_PRIVATE, 3, IPC_CREAT | 0666);
    semctl(semid, SEM_MUTEX, SETVAL, 1);
    semctl(semid, SEM_EMPTY, SETVAL, queue->max_size);
    semctl(semid, SEM_FULL, SETVAL, 0);

    printf("Управление: p/P - прод., c/C - потр., s - статус, q - выход\n");

    char cmd;
    while (scanf(" %c", &cmd) && cmd != 'q') {
        if (cmd == 'p') {
            pid_t pid = fork();
            if (pid == 0) producer_loop();
            else producers[prod_count++] = pid;
        } else if (cmd == 'c') {
            pid_t pid = fork();
            if (pid == 0) consumer_loop();
            else consumers[cons_count++] = pid;
        } else if (cmd == 's') { // Просмотр состояния [cite: 650, 652]
            sem_op(SEM_MUTEX, -1);
            printf("Статус: сообщений в очереди: %d, свободно: %d, Прод: %d, Потр: %d\n",
                   queue->msg_in_queue, queue->max_size - queue->msg_in_queue, 
                   prod_count, cons_count);
            sem_op(SEM_MUTEX, 1);
        }
    }

    cleanup(); // [cite: 647]
    return 0;
}