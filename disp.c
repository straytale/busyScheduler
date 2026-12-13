#include "conf.h"

/*
 * DISP is the coordinator task.  It is an ordinary registry entry
 * (see TASK_REGISTRY in conf.h) with no special scheduler privileges;
 * its job is to kick off the other tasks and check on them:
 *
 *   cycle 1: request taskA (wakes it from SLEEPING), then sleep
 *            4 ticks on a timer
 *   cycle 2: report the state of every task, request taskC, then
 *            park in SLEEPING (finished)
 *
 * disp_task_request() below is the request router used by every
 * task; it dispatches through the registry instead of a switch.
 */

static U32 disp_cycle;

U8 task_disp_main_func(void)
{
    char buffer[160];

    disp_cycle++;
    info_log("== task_disp_main_func");

    if (disp_cycle == 1)
    {
        info_log("==> Send a task req to A");
        disp_task_request(taskA);

        /* Sleep on a timer; the scheduler wakes DISP at tick+4. */
        task_sleep_ticks(4);
        return SLEEPING;
    }

    /* Coordination check: report every task's state, then start C. */
    for (U32 i = 0; i < task_registry_count; i++)
    {
        if (i == (U32)DISP)
        {
            continue;
        }
        snprintf(buffer, sizeof(buffer), "==> DISP check: %s is %s",
                 task_registry[i].name, state_name(sched_task_state((U8)i)));
        info_log(buffer);
    }
    info_log("==> Send a task req to C");
    disp_task_request(taskC);

    info_log("==> DISP done, parking");
    return SLEEPING; /* no timer: parked/finished */
}

U8 task_disp_request_func(void)
{
    info_log("== task_disp_request_func");
    return 0;
}

void task_disp_init_func(Task *task)
{
    (void)task; /* name/ID/functions/state come from the registry */
    disp_cycle = 0;
}

/*
 * Route a wakeup request to a task's request_func, looked up in the
 * registry.  Requesting task X runs X's request_func, which wakes X
 * itself (see taskA.c etc.).  A task without a request_func is woken
 * directly.  There is no switch to keep in sync: new registry rows
 * are routable immediately.
 */
void disp_task_request(U8 taskID)
{
    char buffer[160];

    if (taskID >= NUM_OF_TASK)
    {
        snprintf(buffer, sizeof(buffer),
                 ">> WARNING: disp_task_request ignored invalid taskID %u", taskID);
        info_log(buffer);
        return;
    }

    const TaskRegEntry *entry = &task_registry[taskID];
    if (entry->request_func == NULL)
    {
        exec_task(taskID);
        return;
    }

    U8 result = entry->request_func();
    if (result != 0)
    {
        snprintf(buffer, sizeof(buffer),
                 ">> WARNING: request_func for taskID %u returned %u", taskID, result);
        info_log(buffer);
    }
}
