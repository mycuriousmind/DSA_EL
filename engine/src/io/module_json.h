#ifndef OSIM_MODULE_JSON_H
#define OSIM_MODULE_JSON_H

#include "json_in.h"
#include "json_out.h"
#include "trace.h"

typedef struct { json_writer_t *writer; int steps; } module_trace_t;

bool module_read_vector(const json_document_t *, int, int *, int, int, int, int *);
void module_vector(json_writer_t *, const int *, int, bool);
void module_step(module_trace_t *, trace_event_t, const char *);
const char *module_error(const char **, const char *, const char *);

const char *memory_json(const json_document_t *, int, int, int, json_writer_t *, const char **);
const char *deadlock_json(const json_document_t *, int, int, json_writer_t *, const char **);
const char *showdown_json(const json_document_t *, int, int, json_writer_t *, const char **);

#endif
