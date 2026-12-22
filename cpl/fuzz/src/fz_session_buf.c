/* ap_buffered.c with threads not started, so its receive thread can run in the fuzzer's. */
#include "fz_session_env.h"
#define pthread_create fz_pthread_create
#define pthread_join fz_pthread_join
#include "ap_buffered.c"

void fz_buffered_run(struct ap_buffered *b) { rx_main(b); }
