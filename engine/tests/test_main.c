#include <stdio.h>

#include "io/trace.h"
#include "test_harness.h"

int test_failures = 0;
int test_count = 0;

int main(void) {
    TEST_ASSERT(trace_event_name(TRACE_DISPATCH) != NULL);
    TEST_ASSERT(trace_event_name(TRACE_DISPATCH)[0] == 'D');
    (void)printf("%d assertions, %d failures\n", test_count, test_failures);
    return test_failures == 0 ? 0 : 1;
}
