#include "json_out.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void json_write(json_writer_t *w, const char *format, ...) {
    if (w->failed) return;
    va_list args;
    va_list copy;
    va_start(args, format);
    va_copy(copy, args);
    size_t available = w->capacity - w->length;
    int n = vsnprintf(available ? w->data + w->length : NULL, available, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= SIZE_MAX - w->length) {
        w->failed = true;
    } else if ((size_t)n >= available) {
        size_t needed = w->length + (size_t)n + 1;
        size_t capacity = w->capacity > 0 ? w->capacity : 256;
        while (capacity < needed && capacity <= SIZE_MAX / 2) capacity *= 2;
        if (capacity < needed) capacity = needed;
        char *data = realloc(w->data, capacity);
        if (data == NULL) {
            w->failed = true;
        } else {
            w->data = data;
            w->capacity = capacity;
            (void)vsnprintf(w->data + w->length, capacity - w->length, format, copy);
        }
    }
    va_end(copy);
    if (!w->failed) w->length += (size_t)n;
}

void json_string(json_writer_t *w, const char *value) {
    json_write(w, "\"");
    for (; *value != '\0'; value++) {
        unsigned char ch = (unsigned char)*value;
        if (ch == '"' || ch == '\\') {
            json_write(w, "\\%c", ch);
        } else if (ch < 32U) {
            json_write(w, "\\u%04x", (unsigned)ch);
        } else {
            json_write(w, "%c", ch);
        }
    }
    json_write(w, "\"");
}

void json_nullable_int(json_writer_t *w, int value) {
    if (value < 0) {
        json_write(w, "null");
    } else {
        json_write(w, "%d", value);
    }
}
