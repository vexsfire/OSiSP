#ifndef RECORD_H
#define RECORD_H

#include <stdint.h>

#pragma pack(push, 1)
typedef struct record_s {
    char name[80];       // Ф.И.О.
    char address[80];    // Адрес
    uint8_t semester;    // Семестр
} record_t;
#pragma pack(pop)

#endif