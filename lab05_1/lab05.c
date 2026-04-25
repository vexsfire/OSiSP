#define _DEFAULT_SOURCE // Возвращает видимость функции usleep
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <stdint.h>
#include <time.h>

#define MAX_THREADS 256
#define INITIAL_CAPACITY 8

// Структура сообщения
#pragma pack(push, 1)
typedef struct message_s {
    uint8_t type;
    uint16_t hash;
    uint8_t size;
    uint8_t data[256];
} message_t;
#pragma pack(pop)

typedef struct queue_s {
    message_t **buffer;
    int head;
    int tail;
    int count;
    int capacity;
    
    pthread_mutex_t mutex;
    sem_t sem_free;  // Семафор свободных мест
    sem_t sem_items; // Семафор готовых сообщений
} queue_t;

queue_t q;

static void unlock_mutex(void *arg) {
    pthread_mutex_unlock((pthread_mutex_t *)arg);
}

uint16_t calc_hash(message_t *msg) {
    uint16_t hash = 0;
    uint16_t old_hash = msg->hash;
    msg->hash = 0;
    uint8_t *ptr = (uint8_t *)msg;
    int len = 4 + msg->size; 
    for (int i = 0; i < len; i++) hash += ptr[i];
    msg->hash = old_hash;
    return hash;
}

void queue_init(queue_t *queue, int capacity) {
    queue->buffer = (message_t **)malloc(sizeof(message_t *) * capacity);
    queue->head = queue->tail = queue->count = 0;
    queue->capacity = capacity;
    
    pthread_mutex_init(&queue->mutex, NULL);
    sem_init(&queue->sem_free, 0, capacity);
    sem_init(&queue->sem_items, 0, 0);
}

// Изменение размера очереди
void queue_resize(int delta) {
    pthread_mutex_lock(&q.mutex);
    
    int new_cap = q.capacity + delta;

    if (delta > 0) {
        // Увеличение: пересобираем массив, чтобы head стал 0
        message_t **new_buf = (message_t **)malloc(sizeof(message_t *) * new_cap);
        for (int i = 0; i < q.count; i++) {
            new_buf[i] = q.buffer[(q.head + i) % q.capacity];
        }
        free(q.buffer);
        q.buffer = new_buf;
        q.head = 0;
        q.tail = q.count % new_cap;
        q.capacity = new_cap;
        
        sem_post(&q.sem_free); // Добавляем одно свободное место
        printf("\n[SYS] Размер увеличен до %d\n", q.capacity);
    } 
    else if (delta < 0 && q.capacity > 1) {
        // Уменьшение с потерей сообщений, если очередь переполнена для нового размера
        while (q.count > new_cap) {
            // Находим индекс последнего добавленного сообщения
            int last_idx = (q.tail - 1 + q.capacity) % q.capacity;
            printf("\n[SYS] Внимание! Лимит уменьшен. Последнее сообщение (hash: %u) потеряно!\n", q.buffer[last_idx]->hash);
            
            free(q.buffer[last_idx]); // Удаляем само сообщение
            q.tail = last_idx;        // Сдвигаем хвост назад
            q.count--;
            
            // Пытаемся забрать один токен готового сообщения (т.к. мы его удалили)
            sem_trywait(&q.sem_items);
        }
        
        // Если очередь не была полна на момент сужения, забираем одно "свободное место"
        if (q.count < q.capacity) {
            sem_trywait(&q.sem_free);
        }

        // Пересобираем массив под новый размер
        message_t **new_buf = (message_t **)malloc(sizeof(message_t *) * new_cap);
        for (int i = 0; i < q.count; i++) {
            new_buf[i] = q.buffer[(q.head + i) % q.capacity];
        }
        free(q.buffer);
        q.buffer = new_buf;
        q.head = 0;
        q.tail = q.count % new_cap;
        q.capacity = new_cap;
        printf("\n[SYS] Размер уменьшен до %d\n", q.capacity);
    }
    
    pthread_mutex_unlock(&q.mutex);
}

void *producer_thread(void *arg) {
    int id = *(int *)arg;
    unsigned int seed = time(NULL) ^ (uintptr_t)pthread_self();

    // Делаем ровно 10 итераций
    for (int i = 0; i < 10; i++) {
        message_t *msg = malloc(sizeof(message_t));
        msg->size = rand_r(&seed) % 256;
        for (int j = 0; j < msg->size; j++) msg->data[j] = rand_r(&seed) % 256;
        msg->hash = calc_hash(msg);

        // Ждем свободное место
        sem_wait(&q.sem_free);

        pthread_mutex_lock(&q.mutex);
        pthread_cleanup_push(unlock_mutex, &q.mutex);

        q.buffer[q.tail] = msg;
        q.tail = (q.tail + 1) % q.capacity;
        q.count++;
        
        // Пишем хеш при создании
        printf("[P-%d] Добавлено (hash: %u). Очередь: %d/%d\n", id, msg->hash, q.count, q.capacity);

        pthread_cleanup_pop(1); 
        sem_post(&q.sem_items); // Будим потребителя
        
        usleep(400000); 
    }

    // Трюк: чтобы поток не завершался ("не пропадал") после 10 сообщений
    while (1) {
        sleep(1000); 
    }
    
    return NULL;
}

void *consumer_thread(void *arg) {
    int id = *(int *)arg;

    // Ограничиваем цикл 10 итерациями
    for (int i = 0; i < 10; i++) {
        // Ждем, пока в очереди появится сообщение
        sem_wait(&q.sem_items);

        message_t *msg = NULL;

        pthread_mutex_lock(&q.mutex);
        pthread_cleanup_push(unlock_mutex, &q.mutex);

        msg = q.buffer[q.head];
        if (msg != NULL) { // Защита на случай, если сообщение было удалено при resize
            q.buffer[q.head] = NULL; 
            q.head = (q.head + 1) % q.capacity;
            q.count--;

            uint16_t check = calc_hash(msg);
            printf("[C-%d] Взято (сообщение %d/10, hash: %u). Q: %d/%d\n", 
                    id, i + 1, check, q.count, q.capacity);
        }

        pthread_cleanup_pop(1); // Разблокировка мутекса

        // Возвращаем свободное место
        sem_post(&q.sem_free);
        
        if (msg) free(msg);
        usleep(500000); // Имитация долгой обработки
    }

    printf("[C-%d] Завершил обработку 10 сообщений и уходит в режим ожидания.\n", id);

    while (1) {
        sleep(1000);
    }

    return NULL;
}

int main() {
    queue_init(&q, INITIAL_CAPACITY);
    pthread_t p_threads[MAX_THREADS], c_threads[MAX_THREADS];
    int p_ids[MAX_THREADS], c_ids[MAX_THREADS];
    int p_cnt = 0, c_cnt = 0;
    char cmd;

    while (1) {
        printf("\n(5.1 SEM) p/m - прод, c/d - потр, +/- - размер, s - стат, q - выход >> ");
        
        fflush(stdout);
        if (scanf(" %c", &cmd) != 1 || cmd == 'q') break;

        if (cmd == 'p' && p_cnt < MAX_THREADS) {
            p_ids[p_cnt] = p_cnt + 1;
            pthread_create(&p_threads[p_cnt], NULL, producer_thread, &p_ids[p_cnt]);
            p_cnt++;
        } else if (cmd == 'm' && p_cnt > 0) {
            pthread_cancel(p_threads[--p_cnt]);
            pthread_join(p_threads[p_cnt], NULL);
        } else if (cmd == 'c' && c_cnt < MAX_THREADS) {
            c_ids[c_cnt] = c_cnt + 1;
            pthread_create(&c_threads[c_cnt], NULL, consumer_thread, &c_ids[c_cnt]);
            c_cnt++;
        } else if (cmd == 'd' && c_cnt > 0) {
            pthread_cancel(c_threads[--c_cnt]);
            pthread_join(c_threads[c_cnt], NULL);
        } else if (cmd == '+') {
            queue_resize(1);
        } else if (cmd == '-') {
            queue_resize(-1);
        } else if (cmd == 's') {
            // Вывод статистики по запросу
            pthread_mutex_lock(&q.mutex);
            int cur_count = q.count;
            int cur_cap = q.capacity;
            pthread_mutex_unlock(&q.mutex);

            printf("\n======= СТАТИСТИКА =======");
            printf("\nПроизводителей : %d", p_cnt);
            printf("\nПотребителей   : %d", c_cnt);
            printf("\nОчередь        : %d / %d", cur_count, cur_cap);
            printf("\n=============================\n");
        }
    }

    // Очистка при выходе
    for (int i = 0; i < p_cnt; i++) { pthread_cancel(p_threads[i]); pthread_join(p_threads[i], NULL); }
    for (int i = 0; i < c_cnt; i++) { pthread_cancel(c_threads[i]); pthread_join(c_threads[i], NULL); }
    
    sem_destroy(&q.sem_free);
    sem_destroy(&q.sem_items);
    pthread_mutex_destroy(&q.mutex);
    free(q.buffer);

    return 0;
}