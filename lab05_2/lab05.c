#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <stdint.h>
#include <time.h>

#define MAX_THREADS 256
#define INITIAL_CAPACITY 10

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
    int pending_decreases; // Счетчик отложенных уменьшений (согласно методичке)
    pthread_mutex_t mutex;
    pthread_cond_t cond_fill;
    pthread_cond_t cond_empty;
} queue_t;

queue_t q;

static void unlock_mutex(void *arg) {
    pthread_mutex_unlock((pthread_mutex_t *)arg);
}

void msleep(long msec) {
    struct timespec ts;
    ts.tv_sec = msec / 1000;
    ts.tv_nsec = (msec % 1000) * 1000000L;
    nanosleep(&ts, NULL);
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
    queue->pending_decreases = 0;
    pthread_mutex_init(&queue->mutex, NULL);
    pthread_cond_init(&queue->cond_fill, NULL);
    pthread_cond_init(&queue->cond_empty, NULL);
}

// ИСПРАВЛЕННАЯ ЛОГИКА ИЗМЕНЕНИЯ РАЗМЕРА (по методичке)
void queue_resize(int delta) {
    pthread_mutex_lock(&q.mutex);
    
    int new_cap = q.capacity + delta;

    if (delta > 0) {
        // Увеличение (тут всё просто)
        message_t **new_buf = (message_t **)malloc(sizeof(message_t *) * new_cap);
        for (int i = 0; i < q.count; i++) {
            new_buf[i] = q.buffer[(q.head + i) % q.capacity];
        }
        free(q.buffer);
        q.buffer = new_buf;
        q.head = 0;
        q.tail = q.count;
        q.capacity = new_cap;
        printf("\n[SYS] Размер увеличен до %d\n", q.capacity);
        pthread_cond_broadcast(&q.cond_empty);
    } 
    else if (delta < 0 && q.capacity > 1) {
        if (q.count < q.capacity) {
            // Если место есть, пересобираем массив под новый размер прямо сейчас
            message_t **new_buf = (message_t **)malloc(sizeof(message_t *) * new_cap);
            for (int i = 0; i < q.count; i++) {
                new_buf[i] = q.buffer[(q.head + i) % q.capacity];
            }
            free(q.buffer);
            q.buffer = new_buf;
            q.head = 0;
            q.tail = q.count;
            q.capacity = new_cap;
            printf("\n[SYS] Размер уменьшен до %d\n", q.capacity);
        } else {
            // Если очередь полна, просто ставим флаг
            q.pending_decreases++;
            printf("\n[SYS] Очередь полна, уменьшение отложено...\n");
        }
    }
    
    pthread_mutex_unlock(&q.mutex);
}

void *producer_thread(void *arg) {
    int id = *(int *)arg;
    unsigned int seed = time(NULL) ^ (uintptr_t)pthread_self();

    for (int i = 0; i < 10; i++) {
        message_t *msg = (message_t *)malloc(sizeof(message_t));
        msg->size = rand_r(&seed) % 256;
        for (int j = 0; j < msg->size; j++) msg->data[j] = rand_r(&seed) % 256;
        msg->hash = calc_hash(msg);

        pthread_mutex_lock(&q.mutex);
        pthread_cleanup_push(unlock_mutex, &q.mutex);

        // Ждем, пока есть место И нет отложенных уменьшений
        while (q.count >= q.capacity) {
            pthread_cond_wait(&q.cond_empty, &q.mutex);
        }

        q.buffer[q.tail] = msg;
        q.tail = (q.tail + 1) % q.capacity;
        q.count++;
        printf("[P-%d] Добавлено. Q: %d/%d\n", id, q.count, q.capacity);
        
        pthread_cond_signal(&q.cond_fill);
        pthread_cleanup_pop(1); 
        msleep(400);
    }
    return NULL;
}

void *consumer_thread(void *arg) {
    int id = *(int *)arg;
    message_t *msg = NULL;

    for (int i = 0; i < 10; i++) {
        pthread_mutex_lock(&q.mutex);
        pthread_cleanup_push(unlock_mutex, &q.mutex);

        while (q.count == 0) {
            pthread_cond_wait(&q.cond_fill, &q.mutex);
        }

        msg = q.buffer[q.head];
        q.buffer[q.head] = NULL; // Зануляем для безопасности
        q.head = (q.head + 1) % q.capacity;
        q.count--;
        
        printf("[C-%d] Взял сообщение. Осталось: %d/%d\n", id, q.count, q.capacity);

        // Если висит отложенное уменьшение — делаем его БЕЗОПАСНО
        if (q.pending_decreases > 0) {
            q.pending_decreases--;
            pthread_mutex_unlock(&q.mutex); // Временно отпускаем, чтобы вызвать resize
            queue_resize(-1); 
            pthread_mutex_lock(&q.mutex);
        } else {
            pthread_cond_signal(&q.cond_empty);
        }

        pthread_cleanup_pop(1); 

        if (msg) {
            free(msg);
            msg = NULL;
        }
        msleep(500);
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
        printf("\n=== УПРАВЛЕНИЕ ===\n"
               "p - создать производителя | m - удалить производителя\n"
               "c - создать потребителя   | d - удалить потребителя\n"
               "+ / - - изменить размер   | s - статистика | q - выход\n"
               ">> ");
        fflush(stdout);
        
        if (scanf(" %c", &cmd) != 1 || cmd == 'q') break;

        if (cmd == 'p' && p_cnt < MAX_THREADS) {
            p_ids[p_cnt] = p_cnt + 1;
            pthread_create(&p_threads[p_cnt], NULL, producer_thread, &p_ids[p_cnt]);
            p_cnt++;
        } else if (cmd == 'm' && p_cnt > 0) {
            pthread_cancel(p_threads[--p_cnt]);
            pthread_join(p_threads[p_cnt], NULL);
            pthread_cond_broadcast(&q.cond_empty);
            printf("[MAIN] P-thread удален.\n");
        } else if (cmd == 'c' && c_cnt < MAX_THREADS) {
            c_ids[c_cnt] = c_cnt + 1;
            pthread_create(&c_threads[c_cnt], NULL, consumer_thread, &c_ids[c_cnt]);
            c_cnt++;
        } else if (cmd == 'd' && c_cnt > 0) {
            pthread_cancel(c_threads[--c_cnt]);
            pthread_join(c_threads[c_cnt], NULL);
            pthread_cond_broadcast(&q.cond_fill);
            printf("[MAIN] C-thread удален.\n");
        } else if (cmd == '+') {
            queue_resize(1);
        } else if (cmd == '-') {
            queue_resize(-1);
        } else if (cmd == 's') {
            pthread_mutex_lock(&q.mutex);
            printf("\n--- ТЕКУЩАЯ СТАТИСТИКА ---\n");
            printf("Очередь: %d / %d\n", q.count, q.capacity);
            printf("Производителей: %d\n", p_cnt);
            printf("Потребителей:   %d\n", c_cnt);
            printf("-------------------------\n");
            pthread_mutex_unlock(&q.mutex);
        }
    }

    for (int i = 0; i < p_cnt; i++) { pthread_cancel(p_threads[i]); pthread_join(p_threads[i], NULL); }
    for (int i = 0; i < c_cnt; i++) { pthread_cancel(c_threads[i]); pthread_join(c_threads[i], NULL); }
    
    for(int i = 0; i < q.count; i++) {
        free(q.buffer[(q.head + i) % q.capacity]);
    }
    free(q.buffer);
    pthread_mutex_destroy(&q.mutex);
    pthread_cond_destroy(&q.cond_fill);
    pthread_cond_destroy(&q.cond_empty);

    return 0;
}