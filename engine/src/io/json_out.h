#ifndef OSIM_JSON_OUT_H
#define OSIM_JSON_OUT_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *data;
    size_t length, capacity;
    bool failed;
} json_writer_t;

void json_write(json_writer_t *writer, const char *format, ...);
void json_string(json_writer_t *writer, const char *value);
void json_nullable_int(json_writer_t *writer, int value);

#endif
