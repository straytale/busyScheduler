#include "conf.h"

/*
 * Demo task C: timer sleeper with a different period than A.
 *
 *   cycle 1: work, sleep 2 ticks
 *   cycle 2: work, park in SLEEPING (finished)
 *
 * C starts in SLEEPING; DISP's request in DISP cycle 2 wakes it the
 * first time.  The workload below is duplicated across taskA/B/C.c
 * on purpose (simulated busywork; see taskA.c).
 */

static U32 c_cycle;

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

U8 task_C_main_func(void)
{
    char buffer[160];

    c_cycle++;
    snprintf(buffer, sizeof(buffer), "== task_C_main_func cycle %u", c_cycle);
    info_log(buffer);

    do_workload();

    if (c_cycle == 1)
    {
        task_sleep_ticks(2);
        return SLEEPING;
    }

    info_log("== Task C done, parking");
    return SLEEPING; /* no timer: parked/finished */
}

/*
 * Wakeup handler for task C: requesting C wakes C itself
 * (from SLEEPING here; exec_task also handles WAITING).
 */
U8 task_C_request_func(void)
{
    info_log("== task_C_request_func");
    info_log("== wakeup task C");
    exec_task(taskC);
    return 0;
}

void task_C_init_func(Task *task)
{
    (void)task; /* name/ID/functions/state come from the registry */
    c_cycle = 0;
}
