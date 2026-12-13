
#include "conf.h"

U8 task_disp_main_func(void)
{
    // do someting
    info_log("== task_disp_main_func");
    info_log("==> Send a task req to A");
    disp_task_request(taskA);

    // stay in RUNNING list
    return RUNNING;
}

U8 task_disp_request_func(void)
{
    // dp someting
    info_log("== task_disp_request_func");
    return 0;
}

void task_disp_init_func(Task *task)
{
    if (task == NULL)
    {
        return;
    }
    /* snprintf always NUL-terminates; strncpy with sizeof-1 did not. */
    snprintf(task->taskName, sizeof(task->taskName), "%s", "DISP");
    task->taskID = DISP;
    task->state = SLEEPING;
    task->request_func = task_disp_request_func;
    task->main_func = task_disp_main_func;
}

/*
 * Route a wakeup request to a task's request_func.
 *
 * Semantics: requesting task X runs X's request_func, which wakes X
 * itself (see taskA.c etc.).  The chain is DISP -> A -> B -> C -> A:
 * each task's main_func requests the next task when it finishes.
 */
void disp_task_request(U8 taskID)
{
    if (taskID >= NUM_OF_TASK)
    {
        char buffer[64];
        snprintf(buffer, sizeof(buffer),
                 ">> WARNING: disp_task_request ignored invalid taskID %u", taskID);
        info_log(buffer);
        return;
    }

    U8 result = 0;
    // search taskID table
    switch (taskID)
    {
    case DISP:
        result = task_disp_request_func();
        break;
    case taskA:
        result = task_A_request_func();
        break;
    case taskB:
        result = task_B_request_func();
        break;
    case taskC:
        result = task_C_request_func();
        break;
        /* newtask */

    default:
        break;
    }

    if (result != 0)
    {
        char buffer[64];
        snprintf(buffer, sizeof(buffer),
                 ">> WARNING: request_func for taskID %u returned %u", taskID, result);
        info_log(buffer);
    }
}
