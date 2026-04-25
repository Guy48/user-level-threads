#include <stdio.h>
#include <setjmp.h>
#include <signal.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/time.h>

#if defined(__x86_64__)
typedef unsigned long address_t;
#define JB_SP 6
#define JB_PC 7

static address_t translate_address(address_t addr)
{
    address_t ret;
    asm volatile("xor    %%fs:0x30,%0\n"
                 "rol    $0x11,%0\n"
                 : "=g" (ret)
                 : "0" (addr));
    return ret;
}
#else
#error "demo_jmp.c currently supports Linux x86_64 only"
#endif

#define SECOND 1000000
#define STACK_SIZE 4096

typedef void (*thread_entry_point)(void);

static char stack0[STACK_SIZE];
static char stack1[STACK_SIZE];
static sigjmp_buf env[2];
static int current_thread = -1;

static void jump_to_thread(int tid)
{
    current_thread = tid;
    siglongjmp(env[tid], 1);
}

static void yield(void)
{
    int ret_val = sigsetjmp(env[current_thread], 1);
    printf("yield: ret_val=%d\n", ret_val);
    if (ret_val == 0)
    {
        jump_to_thread(1 - current_thread);
    }
}

static void thread0(void)
{
    int i = 0;
    while (1)
    {
        ++i;
        printf("in thread0 (%d)\n", i);
        if (i % 3 == 0)
        {
            printf("thread0: yielding\n");
            yield();
        }
        usleep(SECOND);
    }
}

static void thread1(void)
{
    int i = 0;
    while (1)
    {
        ++i;
        printf("in thread1 (%d)\n", i);
        if (i % 5 == 0)
        {
            printf("thread1: yielding\n");
            yield();
        }
        usleep(SECOND);
    }
}

static void setup_thread(int tid, char *stack, thread_entry_point entry_point)
{
    address_t sp = (address_t)stack + STACK_SIZE - sizeof(address_t);
    address_t pc = (address_t)entry_point;
    sigsetjmp(env[tid], 1);
    (env[tid]->__jmpbuf)[JB_SP] = translate_address(sp);
    (env[tid]->__jmpbuf)[JB_PC] = translate_address(pc);
    sigemptyset(&env[tid]->__saved_mask);
}

static void setup(void)
{
    setup_thread(0, stack0, thread0);
    setup_thread(1, stack1, thread1);
}

int main(void)
{
    setup();
    jump_to_thread(0);
    return 0;
}
