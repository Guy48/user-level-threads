#include <stdio.h>
#include <signal.h>
#include <sys/time.h>

static volatile sig_atomic_t gotit = 0;

static void timer_handler(int sig)
{
    (void)sig;
    gotit = 1;
    printf("Timer expired\n");
}

int main(void)
{
    struct sigaction sa = {0};
    struct itimerval timer;

    sa.sa_handler = timer_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGVTALRM, &sa, NULL) < 0)
    {
        printf("sigaction error.\n");
        return 1;
    }

    timer.it_value.tv_sec = 1;
    timer.it_value.tv_usec = 0;
    timer.it_interval.tv_sec = 3;
    timer.it_interval.tv_usec = 0;

    if (setitimer(ITIMER_VIRTUAL, &timer, NULL) < 0)
    {
        printf("setitimer error.\n");
        return 1;
    }

    for (;;)
    {
        if (gotit)
        {
            printf("Got it!\n");
            gotit = 0;
        }
    }
}
