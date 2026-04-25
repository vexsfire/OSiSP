#ifndef QUEUE_H
#define QUEUE_H

#include <stdint.h>
#include <sys/types.h>

// Формат сообщения согласно заданию [cite: 639]
typedef struct {
    uint8_t type;
    uint16_t hash;
    uint8_t size;
    uint8_t data[256]; // Данные, кратные 4 байтам (макс 256) [cite: 641]
} message_t;

// Структура кольцевого буфера в разделяемой памяти [cite: 634, 635]
typedef struct {
    int head;
    int tail;
    int max_size;
    int added_count;
    int extracted_count;
    int msg_in_queue;
    message_t buffer[100]; // Кольцевой буфер сообщений
} shared_queue_t;

uint16_t calculate_hash(const message_t *msg);

#endif