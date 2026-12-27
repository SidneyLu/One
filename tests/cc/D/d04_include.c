/* #include "..." (searched next to the including file first) and <...> (through -I),
 * nested includes, #pragma once, include guards.
 * ONETEST-CFLAGS: -I%S/Inputs/include
 */
#include "Inputs/local.h"
#include <onetest/config.h>
#include "Inputs/once.h"
#include "Inputs/once.h"
#include "Inputs/guarded.h"
#include "Inputs/guarded.h"
#include "rt.h"

int main(void) {
    struct guarded_s g = {GUARDED_INIT};
    printf("local %d nested %d\n", LOCAL_VALUE, NESTED_VALUE);
    printf("config %s version %d.%d\n", CONFIG_NAME, ONETEST_VERSION_MAJOR, ONETEST_VERSION_MINOR);
    printf("once %d guarded %d\n", once_counter, g.a);
    printf("from header: %d\n", local_helper(20));
    return 0;
}
