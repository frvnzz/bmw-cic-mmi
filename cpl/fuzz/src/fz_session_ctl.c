/* ap_session.c with threads not started, so its control thread can run in the fuzzer's. */
#include "fz_session_env.h"
#define pthread_create fz_pthread_create
#define pthread_join fz_pthread_join
#include "ap_session.c"

void fz_control_run(struct ap_session *s) { control_main(s); }
