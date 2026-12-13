#include "conf.h"

/*
 * Demo task A: periodic timer sleeper and signal source.
 *
 *   cycle 1: work, sleep 3 ticks
 *   cycle 2: work, signal taskB (wakes it from WAITING), sleep 3 ticks
 *   cycle 3: work, park in SLEEPING (finished)
 *
 * A starts in SLEEPING; DISP's request wakes it the first time.
 * The workload below (progress logs, delays, arithmetic loops) is
 * intentionally duplicated across taskA/B/C.c so each task file can
 * be read standalone; it is simulated busywork, not real computation.
 * See README "安全與限制".
 */

static U32 a_cycle;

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

U8 task_A_main_func(void)
{
    char buffer[160];

    a_cycle++;
    snprintf(buffer, sizeof(buffer), "== task_A_main_func cycle %u", a_cycle);
    info_log(buffer);

    do_workload();

    if (a_cycle == 1)
    {
        task_sleep_ticks(3);
        return SLEEPING;
    }
    if (a_cycle == 2)
    {
        info_log("== Task A say I will wakeup Task B");
        disp_task_request(taskB);
        task_sleep_ticks(3);
        return SLEEPING;
    }

    info_log("== Task A done, parking");
    return SLEEPING; /* no timer: parked/finished */
}

/*
 * Wakeup handler for task A: requesting A wakes A itself
 * (from SLEEPING here; exec_task also handles WAITING).
 */
U8 task_A_request_func(void)
{
    info_log("== task_A_request_func");
    info_log("== wakeup task A");
    exec_task(taskA);
    return 0;
}

void task_A_init_func(Task *task)
{
    (void)task; /* name/ID/functions/state come from the registry */
    a_cycle = 0;
}
