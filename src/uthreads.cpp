#include "uthreads.h"

#include <csetjmp>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <list>
#include <map>
#include <queue>
#include <vector>
#include <sys/time.h>

#if !defined(__linux__)
#error "uthreads is intended for Linux"
#endif
#if !defined(__x86_64__)
#error "uthreads currently supports Linux x86_64 only"
#endif

#define JB_SP 6
#define JB_PC 7

using namespace std;

using tid_type = unsigned long;
using address_t = unsigned long;

struct thread
{
    sigjmp_buf env{};
    int state = 0;                 // 0 = ready, 1 = running, 2 = blocked/sleeping
    bool blocked = false;          // true only for explicit blocking
    unsigned int sleep_counter = 0;
    int quantums_passed = 0;
    char *stack_start = nullptr;
};

struct tid_min_cmp
{
    bool operator()(tid_type left, tid_type right) const
    {
        return left > right;
    }
};

static map<tid_type, thread> thread_map;
static priority_queue<tid_type, vector<tid_type>, tid_min_cmp> tid_min_heap;
static list<tid_type> ready_list;
static tid_type greatest_tid = 0;
static tid_type running_thread = 0;
static int total_quantums = 0;

static struct itimerval timer;
static struct itimerval timer_backup;
static struct itimerval zero_timer = {{0, 0}, {0, 0}};

namespace
{
    address_t translate_address(address_t addr)
    {
        address_t ret;
        asm volatile("xor    %%fs:0x30,%0\n"
                     "rol    $0x11,%0\n"
                     : "=g" (ret)
                     : "0" (addr));
        return ret;
    }

    void timer_reset()
    {
        ++total_quantums;
        if (setitimer(ITIMER_VIRTUAL, &timer, nullptr) < 0)
        {
            printf("System error: setitimer error\n");
        }
    }

    void timer_on()
    {
        if (setitimer(ITIMER_VIRTUAL, &timer_backup, nullptr) < 0)
        {
            printf("System error: setitimer error\n");
        }
    }

    void timer_pause()
    {
        if (getitimer(ITIMER_VIRTUAL, &timer_backup) < 0)
        {
            printf("System error: getitimer error\n");
        }
        if (setitimer(ITIMER_VIRTUAL, &zero_timer, nullptr) < 0)
        {
            printf("System error: setitimer error\n");
        }
    }

    void update_sleepers()
    {
        for (auto &entry : thread_map)
        {
            thread &th = entry.second;
            if (th.sleep_counter > 0)
            {
                --th.sleep_counter;
                if (th.sleep_counter == 0 && th.state == 2 && !th.blocked)
                {
                    ready_list.push_back(entry.first);
                    th.state = 0;
                }
            }
        }
    }

    void scheduler(bool to_ready = false)
    {
        timer_pause();
        update_sleepers();

        tid_type previous_thread = running_thread;

        if (to_ready && thread_map.find(previous_thread) != thread_map.end())
        {
            ready_list.push_back(previous_thread);
            thread_map[previous_thread].state = 0;
        }

        if (ready_list.empty())
        {
            printf("System error: no READY thread available\n");
            exit(1);
        }

        tid_type next_thread = ready_list.front();
        ready_list.pop_front();
        thread_map[next_thread].state = 1;
        ++thread_map[next_thread].quantums_passed;
        running_thread = next_thread;

        timer_reset();

        if (thread_map.find(previous_thread) != thread_map.end())
        {
            if (sigsetjmp(thread_map[previous_thread].env, 1) == 0)
            {
                siglongjmp(thread_map[next_thread].env, 1);
            }
        }
        else
        {
            siglongjmp(thread_map[next_thread].env, 1);
        }
    }

    void time_handler(int)
    {
        scheduler(true);
    }

    void init_timer(int quantum_usecs)
    {
        struct sigaction sa {};
        sa.sa_handler = time_handler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;

        if (sigaction(SIGVTALRM, &sa, nullptr) < 0)
        {
            printf("System error: sigaction error\n");
        }

        timer.it_value.tv_sec = quantum_usecs / 1000000;
        timer.it_value.tv_usec = quantum_usecs % 1000000;
        timer.it_interval.tv_sec = quantum_usecs / 1000000;
        timer.it_interval.tv_usec = quantum_usecs % 1000000;

        if (setitimer(ITIMER_VIRTUAL, &timer, nullptr) < 0)
        {
            printf("System error: setitimer error\n");
        }

        scheduler();
    }

    tid_type generate_tid()
    {
        if (tid_min_heap.empty())
        {
            return ++greatest_tid;
        }

        tid_type min_tid = tid_min_heap.top();
        tid_min_heap.pop();
        return min_tid;
    }

    void terminate_program()
    {
        for (auto &entry : thread_map)
        {
            delete[] entry.second.stack_start;
        }
        thread_map.clear();
        ready_list.clear();
        while (!tid_min_heap.empty())
        {
            tid_min_heap.pop();
        }
        exit(0);
    }
}

int uthread_init(int quantum_usecs)
{
    if (quantum_usecs <= 0)
    {
        std::cerr << "Thread library error: invalid quantum_usecs\n";
        return -1;
    }

    thread_map.clear();
    ready_list.clear();
    while (!tid_min_heap.empty())
    {
        tid_min_heap.pop();
    }
    greatest_tid = 0;
    running_thread = 0;
    total_quantums = 0;

    thread main_thread;
    main_thread.state = 0;
    main_thread.blocked = false;
    main_thread.sleep_counter = 0;
    main_thread.quantums_passed = 0;
    main_thread.stack_start = nullptr;

    thread_map[0] = main_thread;
    ready_list.push_back(0);

    init_timer(quantum_usecs);
    return 0;
}

int uthread_spawn(thread_entry_point entry_point)
{
    timer_pause();

    if (!entry_point)
    {
        std::cerr << "Thread library error: entry point is null\n";
        timer_on();
        return -1;
    }

    if (thread_map.size() == MAX_THREAD_NUM)
    {
        std::cerr << "Thread library error: reached max threads\n";
        timer_on();
        return -1;
    }

    thread new_thread;
    new_thread.state = 0;
    new_thread.blocked = false;
    new_thread.sleep_counter = 0;
    new_thread.quantums_passed = 0;
    new_thread.stack_start = new char[STACK_SIZE];

    sigsetjmp(new_thread.env, 1);
    (new_thread.env->__jmpbuf)[JB_SP] = translate_address((address_t)new_thread.stack_start + STACK_SIZE - sizeof(address_t));
    (new_thread.env->__jmpbuf)[JB_PC] = translate_address((address_t)entry_point);
    sigemptyset(&new_thread.env->__saved_mask);

    tid_type new_tid = generate_tid();
    thread_map[new_tid] = new_thread;
    ready_list.push_back(new_tid);

    timer_on();
    return (int)new_tid;
}

int uthread_terminate(int tid)
{
    timer_pause();

    tid_type cur_tid = (tid_type)tid;
    auto found = thread_map.find(cur_tid);
    if (found == thread_map.end())
    {
        std::cerr << "Thread library error: no thread with input tid\n";
        timer_on();
        return -1;
    }

    if (cur_tid == 0)
    {
        terminate_program();
    }

    tid_min_heap.push(cur_tid);
    int cur_state = found->second.state;

    delete[] found->second.stack_start;
    thread_map.erase(found);

    if (cur_state == 0)
    {
        ready_list.remove(cur_tid);
        timer_on();
        return 0;
    }

    if (cur_state == 1)
    {
        scheduler();
    }

    timer_on();
    return 0;
}

int uthread_block(int tid)
{
    timer_pause();

    tid_type cur_tid = (tid_type)tid;
    auto found = thread_map.find(cur_tid);
    if (found == thread_map.end())
    {
        std::cerr << "Thread library error: no thread with input tid\n";
        timer_on();
        return -1;
    }

    if (cur_tid == 0)
    {
        std::cerr << "Thread library error: cannot block main thread\n";
        timer_on();
        return -1;
    }

    if (found->second.state == 0)
    {
        ready_list.remove(cur_tid);
    }

    if (found->second.blocked)
    {
        timer_on();
        return 0;
    }

    found->second.state = 2;
    found->second.blocked = true;

    if (running_thread == cur_tid)
    {
        scheduler();
    }

    timer_on();
    return 0;
}

int uthread_resume(int tid)
{
    timer_pause();

    tid_type cur_tid = (tid_type)tid;
    auto found = thread_map.find(cur_tid);
    if (found == thread_map.end())
    {
        std::cerr << "Thread library error: no thread with input tid\n";
        timer_on();
        return -1;
    }

    if (found->second.blocked)
    {
        found->second.blocked = false;
        found->second.state = 0;
        ready_list.push_back(cur_tid);
    }

    timer_on();
    return 0;
}

int uthread_sleep(int num_quantums)
{
    timer_pause();

    if (num_quantums <= 0)
    {
        std::cerr << "Thread library error: invalid sleep duration\n";
        timer_on();
        return -1;
    }

    if (running_thread == 0)
    {
        std::cerr << "Thread library error: main thread cannot sleep\n";
        timer_on();
        return -1;
    }

    thread_map[running_thread].state = 2;
    thread_map[running_thread].sleep_counter = (unsigned int)num_quantums;
    scheduler();
    return 0;
}

int uthread_get_tid(void)
{
    return (int)running_thread;
}

int uthread_get_total_quantums(void)
{
    return total_quantums;
}

int uthread_get_quantums(int tid)
{
    auto found = thread_map.find((tid_type)tid);
    if (found == thread_map.end())
    {
        std::cerr << "Thread library error: no thread with input tid\n";
        return -1;
    }
    return found->second.quantums_passed;
}
