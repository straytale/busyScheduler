#include "conf.h"

/*
 * Demo task B: event waiter (WAITING) plus one timer sleep.
 *
 *   cycle 1: return WAITING (waiting for task A's signal)
 *   cycle 2: signal received: work, sleep 2 ticks
 *   cycle 3: work, park in SLEEPING (finished)
 *
 * B starts in RUNNING, so it reaches WAITING on its first run; A's
 * request in A's cycle 2 wakes it through exec_task()'s WAITING
 * path.  WAITING has no timer: only that explicit wakeup moves B.
 * The workload below is duplicated across taskA/B/C.c on purpose
 * (simulated busywork; see taskA.c).
 */

static U32 b_cycle;

static void do_workload(void)
{
    info_log("Initializing process...");
    /* unsigned: the shifts/xors below would be UB on signed overflow. */
    volatile unsigned int sum = 0;
    info_log("Progress: [0%] Loading...");
    delay_ms(100);
    info_log("Progress: [20%] Loading...");
    delay_ms(100);
    info_log("Progress: [40%] Loading...");
    delay_ms(100);
    info_log("Progress: [60%] Loading...");
    delay_ms(100);
    info_log("Progress: [80%] Loading...");
    delay_ms(100);
    info_log("Progress: [100%] Complete.");

    info_log("Running data aggregation algorithm...");
    for (int i = 0; i < 1000; ++i)
    {
        sum += (unsigned int)i * 42u;
    }

    info_log("Validating data integrity...");
    sum ^= 0xCAFEBABEu;
    delay_ms(50);

    info_log("Computing predictive model...");
    for (int i = 0; i < 800; ++i)
    {
        sum += (unsigned int)((i % 11) * (i % 13));
    }
    delay_ms(50);

    info_log("Finalizing results...");
    sum = (sum << 2) ^ (sum >> 3);
    delay_ms(100);

    info_log("Operation complete, dispatching next task...");
}

U8 task_B_main_func(void)
{
    char buffer[160];

    b_cycle++;
    snprintf(buffer, sizeof(buffer), "== task_B_main_func cycle %u", b_cycle);
    info_log(buffer);

    if (b_cycle == 1)
    {
        info_log("== Task B waiting for signal from Task A");
        return WAITING;
    }

    if (b_cycle == 2)
    {
        info_log("== Task B received signal from Task A");
        do_workload();
        task_sleep_ticks(2);
        return SLEEPING;
    }

    do_workload();
    info_log("== Task B done, parking");
    return SLEEPING; /* no timer: parked/finished */
}

/*
 * Wakeup handler for task B: requesting B wakes B itself.  In this
 * demo B is in WAITING when A requests it, so this exercises
 * exec_task()'s WAITING wakeup path.
 */
U8 task_B_request_func(void)
{
    info_log("== task_B_request_func");
    info_log("== wakeup task B");
    exec_task(taskB);
    return 0;
}

void task_B_init_func(Task *task)
{
    (void)task; /* name/ID/functions/state come from the registry */
    b_cycle = 0;
}
