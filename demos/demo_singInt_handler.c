#include <stdio.h>
#include <signal.h>
#include <unistd.h>

static void catch_int(int sigNum)
{
    (void)sigNum;
    printf(" Don't do that!\n");
    fflush(stdout);
}

int main(void)
{
    struct sigaction sa = {0};
    sa.sa_handler = catch_int;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, NULL) < 0)
    {
        printf("sigaction error.\n");
        return 1;
    }

    for (;;)
    {
        pause();
    }
}
