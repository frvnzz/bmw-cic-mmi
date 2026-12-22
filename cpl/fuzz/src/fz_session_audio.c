/* ap_audio.c with threads not started, so its data thread can run in the fuzzer's. */
#include "fz_session_env.h"
#define pthread_create fz_pthread_create
#define pthread_join fz_pthread_join
#include "ap_audio.c"

void fz_audio_run(struct ap_audio *a)
{
    fz.data_fd = a->data_fd;
    fz.control_fd = a->resend ? a->control_fd : -1;
    data_main(a);
}
