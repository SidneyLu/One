#ifndef _ONE_ASSERT_H
#define _ONE_ASSERT_H

#include <stdio.h>
#include <stdlib.h>

#ifdef NDEBUG
#define assert(expr) ((void)0)
#else
#define assert(expr) \
    ((expr) ? (void)0 : (fprintf(stderr, "%s:%d: Assertion '%s' failed.\n", __FILE__, __LINE__, #expr), abort()))
#endif

#endif
