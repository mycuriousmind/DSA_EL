#ifndef OSIM_TEST_HARNESS_H
#define OSIM_TEST_HARNESS_H

#include <stdio.h>

extern int test_failures;
extern int test_count;

#define TEST_ASSERT(condition) do { \
    test_count++; \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        test_failures++; \
    } \
} while (0)

#endif
