#include "io/sim_json.h"
#include "io/module_json.h"

#include <stdio.h>
#include <stdlib.h>

static const char *dispatch(const json_document_t *d, json_writer_t *w, const char **code) {
    int module = json_field(d, 0, "module");
    int action = json_field(d, 0, "action");
    int config = json_field(d, 0, "config");
    int input = json_field(d, 0, "input");
    if (!json_is(d, module, JSON_STRING) || !json_is(d, action, JSON_STRING) ||
        (config >= 0 && !json_is(d, config, JSON_OBJECT)) || !json_is(d, input, JSON_OBJECT)) {
        return "Expected module and action strings, an input object, and optional config object.";
    }
    bool process = json_equals(d, module, "process");
    if (json_equals(d, module, "memory")) return memory_json(d, action, config, input, w, code);
    if (json_equals(d, module, "deadlock")) return deadlock_json(d, action, input, w, code);
    if (json_equals(d, module, "showdown")) return showdown_json(d, action, input, w, code);
    if (!process && !json_equals(d, module, "scheduling")) {
        *code = "UNKNOWN_MODULE";
        return "This engine build does not support the requested module.";
    }
    return sim_json(d, action, config, input, process, w, code);
}

int main(void) {
    enum { LIMIT = 1024 * 1024 };
    char *input = malloc(LIMIT + 1U);
    json_document_t doc = {0};
    json_writer_t writer = {0};
    const char *code = "INVALID_INPUT";
    const char *error;
    if (input == NULL) {
        code = "OUT_OF_MEMORY";
        error = "Could not allocate request buffer.";
    } else {
        size_t length = fread(input, 1, LIMIT + 1U, stdin);
        if (ferror(stdin) || length > LIMIT) {
            error = "Could not read request or request exceeds 1 MiB.";
        } else if (!json_parse(&doc, input, length)) {
            code = doc.oom ? "OUT_OF_MEMORY" : "INVALID_JSON";
            error = doc.oom ? "Could not allocate parser state." : "Could not parse JSON.";
        } else {
            error = dispatch(&doc, &writer, &code);
        }
    }
    if (error == NULL && writer.failed) {
        code = "OUT_OF_MEMORY";
        error = "Could not allocate response buffer.";
    }
    if (error == NULL) {
        (void)fwrite(writer.data, 1, writer.length, stdout);
    } else {
        (void)printf("{\"ok\":false,\"result\":null,\"metrics\":null,\"steps\":[],"
                     "\"error\":{\"code\":\"%s\",\"message\":\"%s\"}}\n", code, error);
    }
    free(writer.data);
    free(doc.tokens);
    free(input);
    return ferror(stdout) ? 1 : 0;
}
