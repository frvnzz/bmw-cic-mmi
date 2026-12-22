/* QNX has pthread_condattr_setclock, macOS does not. The fuzzers never wait on these condition variables. */
#ifdef __APPLE__
#include <pthread.h>
#include <time.h>
static inline int pthread_condattr_setclock(pthread_condattr_t *a, clockid_t c) { (void)a; (void)c; return 0; }
#endif
