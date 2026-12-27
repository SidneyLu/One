#ifndef _ONE_SYS_RANDOM_H
#define _ONE_SYS_RANDOM_H

#include <sys/types.h>

ssize_t getrandom(void *buf, size_t buflen, unsigned int flags);

#endif
