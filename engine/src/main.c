#include <stdio.h>

int main(void) {
    (void)printf("{\"ok\":false,\"result\":null,\"metrics\":null,\"steps\":[],"
                 "\"error\":{\"code\":\"INVALID_INPUT\","
                 "\"message\":\"engine actions are introduced in Phase 3\"}}\n");
    return 0;
}
