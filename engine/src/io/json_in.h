#ifndef OSIM_JSON_IN_H
#define OSIM_JSON_IN_H

#include <stdbool.h>
#include <stddef.h>

typedef enum { JSON_OBJECT, JSON_ARRAY, JSON_STRING, JSON_NUMBER,
               JSON_TRUE, JSON_FALSE, JSON_NULL } json_kind_t;

typedef struct {
    size_t start, end;
    int next, count;
    json_kind_t kind;
} json_token_t;

typedef struct {
    const char *text;
    json_token_t *tokens;
    int count, capacity;
    bool oom;
} json_document_t;

bool json_parse(json_document_t *doc, const char *text, size_t length);
int json_field(const json_document_t *doc, int object, const char *key);
bool json_is(const json_document_t *doc, int token, json_kind_t kind);
bool json_equals(const json_document_t *doc, int token, const char *value);
bool json_int(const json_document_t *doc, int token, int minimum, int maximum, int *out);

#endif
