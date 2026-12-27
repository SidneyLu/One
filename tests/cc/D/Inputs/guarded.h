#ifndef GUARDED_H
#define GUARDED_H
/* A second inclusion would redefine struct guarded_s. */
struct guarded_s {
    int a;
};
#define GUARDED_INIT 7
#endif
