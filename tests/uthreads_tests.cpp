#include "uthreads.h"

#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

namespace
{
    #define REQUIRE(cond) do { \
        if (!(cond)) { \
            std::cerr << "FAIL: " << #cond << " at line " << __LINE__ << std::endl; \
            std::exit(1); \
        } \
    } while (0)

    static volatile sig_atomic_t g_flag_a = 0;
    static volatile sig_atomic_t g_flag_b = 0;
    static volatile sig_atomic_t g_flag_c = 0;
    static volatile sig_atomic_t g_sleep_before = 0;
    static volatile sig_atomic_t g_sleep_after = 0;
    static volatile sig_atomic_t g_quantum_before_sleep = 0;
    static volatile sig_atomic_t g_quantum_after_sleep = 0;

    static void cpu_burn(int rounds)
    {
        volatile unsigned long sink = 0;
        for (int i = 0; i < rounds; ++i)
        {
            for (int j = 0; j < 10000; ++j)
            {
                sink += static_cast<unsigned long>(i + j);
            }
        }
        (void)sink;
    }

    static void wait_for_flag(volatile sig_atomic_t &flag, int timeout_quantums = 50)
    {
        const int start = uthread_get_total_quantums();
        while (!flag)
        {
            cpu_burn(5);
            if (uthread_get_total_quantums() - start > timeout_quantums)
            {
                std::cerr << "Timed out while waiting for a thread event" << std::endl;
                std::exit(1);
            }
        }
    }

    static void wait_for_quantums(int target_total_quantums)
    {
        while (uthread_get_total_quantums() < target_total_quantums)
        {
            cpu_burn(5);
        }
    }

    static void simple_thread()
    {
        g_flag_a = 1;
        while (true)
        {
            cpu_burn(1);
        }
    }

    static void blocking_thread()
    {
        g_flag_b = 1;
        while (true)
        {
            cpu_burn(1);
        }
    }

    static void sleeping_thread()
    {
        g_sleep_before = 1;
        g_quantum_before_sleep = uthread_get_total_quantums();
        uthread_sleep(2);
        g_quantum_after_sleep = uthread_get_total_quantums();
        g_sleep_after = 1;
        while (true)
        {
            cpu_burn(1);
        }
    }

    static void terminate_me_thread()
    {
        g_flag_c = 1;
        while (true)
        {
            cpu_burn(1);
        }
    }

    static void scenario_init_and_basic_queries()
    {
        REQUIRE(uthread_init(10000) == 0);
        REQUIRE(uthread_get_tid() == 0);
        REQUIRE(uthread_get_total_quantums() == 1);
        REQUIRE(uthread_get_quantums(0) == 1);
        REQUIRE(uthread_spawn(nullptr) == -1);
        REQUIRE(uthread_get_quantums(12345) == -1);
    }

    static void scenario_spawn_and_first_run()
    {
        REQUIRE(uthread_init(10000) == 0);
        int tid = uthread_spawn(simple_thread);
        REQUIRE(tid >= 1);
        wait_for_flag(g_flag_a);
        REQUIRE(uthread_get_quantums(tid) >= 1);
    }

    static void scenario_block_and_resume()
    {
        REQUIRE(uthread_init(10000) == 0);
        int tid = uthread_spawn(blocking_thread);
        REQUIRE(tid >= 1);

        REQUIRE(uthread_block(tid) == 0);
        wait_for_quantums(uthread_get_total_quantums() + 3);
        REQUIRE(g_flag_b == 0);

        REQUIRE(uthread_resume(tid) == 0);
        wait_for_flag(g_flag_b);
        REQUIRE(g_flag_b == 1);
    }

    static void scenario_sleep_semantics()
    {
        REQUIRE(uthread_init(10000) == 0);
        int tid = uthread_spawn(sleeping_thread);
        REQUIRE(tid >= 1);

        wait_for_flag(g_sleep_before);
        wait_for_flag(g_sleep_after);
        REQUIRE(g_quantum_before_sleep > 0);
        REQUIRE(g_quantum_after_sleep >= g_quantum_before_sleep + 2);
    }

    static void scenario_terminate_and_tid_reuse()
    {
        REQUIRE(uthread_init(10000) == 0);
        int tid1 = uthread_spawn(simple_thread);
        int tid2 = uthread_spawn(terminate_me_thread);
        REQUIRE(tid1 == 1);
        REQUIRE(tid2 == 2);

        REQUIRE(uthread_terminate(tid2) == 0);
        REQUIRE(uthread_get_quantums(tid2) == -1);

        int tid3 = uthread_spawn(simple_thread);
        REQUIRE(tid3 == tid2);
    }

    using scenario_fn = void (*)();

    struct scenario
    {
        const char *name;
        scenario_fn fn;
    };

    static int run_scenario(const scenario &s)
    {
        pid_t pid = fork();
        if (pid < 0)
        {
            std::cerr << "fork failed: " << std::strerror(errno) << std::endl;
            return 1;
        }

        if (pid == 0)
        {
            s.fn();
            _exit(0);
        }

        int status = 0;
        if (waitpid(pid, &status, 0) < 0)
        {
            std::cerr << "waitpid failed: " << std::strerror(errno) << std::endl;
            return 1;
        }

        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        {
            std::cerr << "Scenario failed: " << s.name << std::endl;
            return 1;
        }

        std::cout << "[PASS] " << s.name << std::endl;
        return 0;
    }
}

int main()
{
    const scenario scenarios[] = {
        {"basic init and queries", scenario_init_and_basic_queries},
        {"spawn and first run", scenario_spawn_and_first_run},
        {"block and resume", scenario_block_and_resume},
        {"sleep semantics", scenario_sleep_semantics},
        {"terminate and tid reuse", scenario_terminate_and_tid_reuse},
    };

    for (const auto &s : scenarios)
    {
        if (run_scenario(s) != 0)
        {
            return 1;
        }
    }

    std::cout << "All tests passed" << std::endl;
    return 0;
}
