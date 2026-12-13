#include "conf.h"

/*
 * Demo task.  The workload below (progress logs, delays, arithmetic
 * loops) is intentionally duplicated across taskA/B/C.c so each task
 * file can be read standalone; it is simulated busywork, not real
 * computation.  See README "安全與限制".
 */
U8 task_C_main_func(void)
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

    info_log("== task_C_main_func");
    info_log("== Task C say I will wakeup Task A");
    disp_task_request(taskA);
    return SLEEPING;
}

/*
 * Wakeup handler for task C: requesting C wakes C itself.
 * (Previously this woke task A, which made the request chain
 * DISP -> A -> B -> C impossible to follow and left C asleep.)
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
    if (task == NULL)
    {
        return;
    }
    /* snprintf always NUL-terminates; strncpy with sizeof-1 did not. */
    snprintf(task->taskName, sizeof(task->taskName), "%s", "taskC");
    task->taskID = taskC;
    task->state = SLEEPING;
    task->request_func = task_C_request_func;
    task->main_func = task_C_main_func;
}
