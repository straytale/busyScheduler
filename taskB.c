#include "conf.h"

/*
 * Demo task.  The workload below (progress logs, delays, arithmetic
 * loops) is intentionally duplicated across taskA/B/C.c so each task
 * file can be read standalone; it is simulated busywork, not real
 * computation.  See README "安全與限制".
 */
U8 task_B_main_func(void)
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

    info_log("== task_B_main_func");
    info_log("== Task B say I will wakeup Task C");
    disp_task_request(taskC);
    return SLEEPING;
}

/*
 * Wakeup handler for task B: requesting B wakes B itself.
 * (Previously this woke task C, which made the request chain
 * DISP -> A -> B -> C impossible to follow and left B asleep.)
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
    if (task == NULL)
    {
        return;
    }
    /* snprintf always NUL-terminates; strncpy with sizeof-1 did not. */
    snprintf(task->taskName, sizeof(task->taskName), "%s", "taskB");
    task->taskID = taskB;
    task->state = SLEEPING;
    task->request_func = task_B_request_func;
    task->main_func = task_B_main_func;
}
