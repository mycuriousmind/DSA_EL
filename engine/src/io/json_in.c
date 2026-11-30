#include "json_in.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    json_document_t *doc;
    size_t position, length;
} parser_t;

static char peek(const parser_t *p) {
    return p->position < p->length ? p->doc->text[p->position] : '\0';
}

static bool take(parser_t *p, char ch) {
    if (peek(p) != ch || p->position >= p->length) {
        return false;
    }
    p->position++;
    return true;
}

static void spaces(parser_t *p) {
    while (peek(p) != '\0' && strchr(" \t\r\n", peek(p)) != NULL) {
        p->position++;
    }
}

static int hex(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static bool string(parser_t *p) {
    while (p->position < p->length) {
        unsigned char ch = (unsigned char)peek(p);
        p->position++;
        if (ch == '"') return true;
        if (ch < 32U) return false;
        if (ch == '\\') {
            char escape = peek(p);
            if (escape == '\0' || strchr("\"\\/bfnrtu", escape) == NULL) return false;
            p->position++;
            if (escape == 'u') {
                for (int i = 0; i < 4; i++) {
                    if (hex(peek(p)) < 0) return false;
                    p->position++;
                }
            }
        } else if (ch >= 128U) {
            int extra;
            unsigned codepoint;
            if (ch >= 194U && ch <= 223U) {
                extra = 1;
                codepoint = ch & 31U;
            } else if (ch >= 224U && ch <= 239U) {
                extra = 2;
                codepoint = ch & 15U;
            } else if (ch >= 240U && ch <= 244U) {
                extra = 3;
                codepoint = ch & 7U;
            } else {
                return false;
            }
            for (int i = 0; i < extra; i++) {
                unsigned char continuation = (unsigned char)peek(p);
                if ((continuation & 192U) != 128U) return false;
                p->position++;
                codepoint = (codepoint << 6U) | (continuation & 63U);
            }
            if ((extra == 2 && codepoint < 2048U) || (extra == 3 && codepoint < 65536U) ||
                (codepoint >= 55296U && codepoint <= 57343U) || codepoint > 1114111U) {
                return false;
            }
        }
    }
    return false;
}

static bool digits(parser_t *p) {
    size_t start = p->position;
    while (peek(p) >= '0' && peek(p) <= '9') {
        p->position++;
    }
    return p->position != start;
}

static bool number(parser_t *p) {
    (void)take(p, '-');
    if (!take(p, '0') && !digits(p)) return false;
    if (take(p, '.') && !digits(p)) return false;
    if (take(p, 'e') || take(p, 'E')) {
        if (!take(p, '+')) (void)take(p, '-');
        return digits(p);
    }
    return true;
}

static bool literal(parser_t *p, const char *value) {
    for (; *value != '\0'; value++) {
        if (!take(p, *value)) return false;
    }
    return true;
}

static bool value(parser_t *p, int depth);

static bool container(parser_t *p, int token, bool object, int depth) {
    char end = object ? '}' : ']';
    spaces(p);
    if (take(p, end)) return true;
    do {
        spaces(p);
        if (object) {
            if (peek(p) != '"' || !value(p, depth + 1)) return false;
            spaces(p);
            if (!take(p, ':')) return false;
        }
        if (!value(p, depth + 1)) return false;
        p->doc->tokens[token].count++;
        spaces(p);
    } while (take(p, ','));
    return take(p, end);
}

static bool value(parser_t *p, int depth) {
    json_document_t *doc = p->doc;
    if (depth > 64) return false;
    spaces(p);
    if (doc->count == doc->capacity) {
        int capacity = doc->capacity == 0 ? 128 : doc->capacity * 2;
        json_token_t *tokens = realloc(doc->tokens, (size_t)capacity * sizeof(*tokens));
        if (tokens == NULL) {
            doc->oom = true;
            return false;
        }
        doc->tokens = tokens;
        doc->capacity = capacity;
    }
    int index = doc->count++;
    size_t start = p->position;
    doc->tokens[index] = (json_token_t){.start = start};
    json_kind_t kind;
    bool ok;
    switch (peek(p)) {
    case '{': p->position++; kind = JSON_OBJECT; ok = container(p, index, true, depth); break;
    case '[': p->position++; kind = JSON_ARRAY; ok = container(p, index, false, depth); break;
    case '"': p->position++; kind = JSON_STRING; ok = string(p); break;
    case 't': kind = JSON_TRUE; ok = literal(p, "true"); break;
    case 'f': kind = JSON_FALSE; ok = literal(p, "false"); break;
    case 'n': kind = JSON_NULL; ok = literal(p, "null"); break;
    default: kind = JSON_NUMBER; ok = number(p); break;
    }
    doc->tokens[index].kind = kind;
    doc->tokens[index].end = p->position;
    doc->tokens[index].next = doc->count;
    return ok;
}

bool json_parse(json_document_t *doc, const char *text, size_t length) {
    *doc = (json_document_t){.text = text};
    parser_t parser = {doc, 0, length};
    if (!value(&parser, 0)) return false;
    spaces(&parser);
    return parser.position == parser.length;
}

bool json_is(const json_document_t *doc, int token, json_kind_t kind) {
    return token >= 0 && token < doc->count && doc->tokens[token].kind == kind;
}

bool json_equals(const json_document_t *doc, int token, const char *value) {
    if (!json_is(doc, token, JSON_STRING)) return false;
    const json_token_t *entry = &doc->tokens[token];
    for (size_t i = entry->start + 1; i < entry->end - 1; i++) {
        unsigned ch = (unsigned char)doc->text[i];
        if (ch == '\\') {
            ch = (unsigned char)doc->text[++i];
            if (ch == 'u') {
                ch = 0;
                for (int digit = 0; digit < 4; digit++) {
                    ch = ch * 16U + (unsigned)hex(doc->text[++i]);
                }
            } else if (ch != '"' && ch != '\\' && ch != '/') {
                return false;
            }
        }
        if (*value == '\0' || ch != (unsigned char)*value++) return false;
    }
    return *value == '\0';
}

int json_field(const json_document_t *doc, int object, const char *key) {
    if (!json_is(doc, object, JSON_OBJECT)) return -1;
    for (int i = object + 1; i < doc->tokens[object].next; i = doc->tokens[i + 1].next) {
        if (json_equals(doc, i, key)) return i + 1;
    }
    return -1;
}

bool json_int(const json_document_t *doc, int token, int minimum, int maximum, int *out) {
    if (!json_is(doc, token, JSON_NUMBER)) return false;
    const json_token_t *entry = &doc->tokens[token];
    size_t i = entry->start;
    bool negative = doc->text[i] == '-';
    if (negative) i++;
    long long result = 0;
    for (; i < entry->end; i++) {
        char ch = doc->text[i];
        if (ch < '0' || ch > '9') return false;
        result = result * 10 + (ch - '0');
        if ((!negative && result > maximum) || (negative && -result < minimum)) return false;
    }
    if (negative) result = -result;
    if (result < minimum || result > maximum) return false;
    *out = (int)result;
    return true;
}
