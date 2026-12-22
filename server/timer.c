#include "timer.h"
#include "booking.h"
#include "types.h"
#include "waitlist.h"

#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static void *timer_thread(void *arg)
{
    (void)arg;
    while (1)
    {
        sleep(1);
        pthread_mutex_lock(&g_lock);
        expire_holds(time(NULL));
        expire_waits(time(NULL));
        pthread_mutex_unlock(&g_lock);
    }
    return NULL;
}

int timer_start(void)
{
    pthread_t tid;
    if (pthread_create(&tid, NULL, timer_thread, NULL) != 0)
    {
        printf("Không tạo được luồng hẹn giờ\n");
        return -1;
    }
    pthread_detach(tid);
    return 0;
}
