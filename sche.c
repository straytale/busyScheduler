
#include "conf.h"

/* Scheduler state is only used inside this file. */
static Scheduler sche;

/*
 * Move a task into the RUNNING list.
 *
 * WAITING tasks can be woken through this path as well (previously only
 * SLEEPING tasks could move, so a task that returned WAITING was stuck
 * forever).  Note there is still no timer or event source that wakes a
 * WAITING task automatically; something must call exec_task() (directly
 * or via the dispatcher request chain).  See README "安全與限制".
 */
void exec_task(U8 taskID)
{
    if (taskID >= NUM_OF_TASK)
    {
        char buffer[64];
        snprintf(buffer, sizeof(buffer),
                 ">> WARNING: exec_task ignored invalid taskID %u", taskID);
        info_log(buffer);
        return;
    }

    if (search_list(&sche.lists[SLEEPING], taskID))
    {
        remove_list(&sche.lists[SLEEPING], taskID);
        push_list(&sche.lists[RUNNING], taskID);
        sche.tasks[taskID].state = RUNNING;
    }
    else if (search_list(&sche.lists[WAITING], taskID))
    {
        remove_list(&sche.lists[WAITING], taskID);
        push_list(&sche.lists[RUNNING], taskID);
        sche.tasks[taskID].state = RUNNING;
    }
}

void run(void)
{
    sche.start_timer = current_time();
    info_log(">> Scheduler start");

    // init all the lists
    info_log(">> Init SLEEPING, RUNNING, WAITING list");
    init_list(&sche.lists[SLEEPING], "SLEEPING LIST");
    init_list(&sche.lists[RUNNING], "RUNNING LIST");
    init_list(&sche.lists[WAITING], "WAITING LIST");

    // init all the tasks
    info_log(">> Init All tasks");
    task_disp_init_func(&sche.tasks[DISP]);
    task_A_init_func(&sche.tasks[taskA]);
    task_B_init_func(&sche.tasks[taskB]);
    task_C_init_func(&sche.tasks[taskC]);
    /* newtask */
    push_list(&sche.lists[RUNNING], DISP);
    push_list(&sche.lists[RUNNING], taskA);
    push_list(&sche.lists[RUNNING], taskB);
    push_list(&sche.lists[RUNNING], taskC);
    /* newtask */
    for (int i = 0; i < NUM_OF_TASK; i++)
    {
        sche.tasks[i].state = RUNNING;
    }

    /*
     * The original code called exec_task(DISP) here, but DISP was
     * already in the RUNNING list, so the call did nothing.  Removed.
     */

    // while(TRUE)
    for (int i = 0; i < MAX_TICKS; i++)
    {
        /*
         * Pick a task from the RUNNING list.
         *
         * pop_list() returns U32 (verified in list.h, 2026-12-13) and
         * returns NOTHING (-1, i.e. UINT32_MAX as U32) when the list is
         * empty.  The result must not be stored in a U8: the old code
         * did that, so the empty check compared 0xFF against 0xFFFF
         * and never matched.  Comparing the U32 result against
         * NUM_OF_TASK treats every out-of-range value (-1/UINT32_MAX,
         * 0xFF, 0xFFFF alike) as "no runnable task", with no
         * implementation-defined signed conversion.
         */
        U32 popped = pop_list(&sche.lists[RUNNING]);
        if (popped >= (U32)NUM_OF_TASK)
        {
            continue;
        }
        U8 taskID = (U8)popped;

        /* 128: the invalid-state warning below needs ~70 bytes
         * (fixed text + taskName up to TASK_NAME_MAX-1 + %u). */
        char buffer[128];
        snprintf(buffer, sizeof(buffer), ">> Executing %s", sche.tasks[taskID].taskName);
        info_log(buffer);

        if (sche.tasks[taskID].main_func == NULL)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s has no main_func, parking in SLEEPING",
                     sche.tasks[taskID].taskName);
            info_log(buffer);
            push_list(&sche.lists[SLEEPING], taskID);
            sche.tasks[taskID].state = SLEEPING;
            continue;
        }

        // run the task
        U8 result = sche.tasks[taskID].main_func();

        /*
         * Bounds-check the returned state.  A task may return any U8
         * value; indexing sche.lists[] with a value >= NUM_OF_STATE
         * would be an out-of-bounds access.  Invalid results are
         * treated as errors: warn and park the task in SLEEPING.
         */
        if (result >= NUM_OF_STATE)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s returned invalid state %u, parking in SLEEPING",
                     sche.tasks[taskID].taskName, result);
            info_log(buffer);
            result = SLEEPING;
        }
        push_list(&sche.lists[result], taskID);
        sche.tasks[taskID].state = result;
    }

    /*
     * Report tasks still stuck in WAITING instead of unconditionally
     * claiming success.  (DISP returns RUNNING forever by design, so
     * remaining in RUNNING at the tick bound is expected; WAITING is
     * the state with no automatic wakeup source.)
     */
    int waiting = 0;
    for (int i = 0; i < NUM_OF_TASK; i++)
    {
        if (search_list(&sche.lists[WAITING], (U8)i))
        {
            char buffer[64];
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s is still WAITING (no wakeup source)",
                     sche.tasks[i].taskName);
            info_log(buffer);
            waiting++;
        }
    }
    if (waiting == 0)
    {
        info_log(" MISSION COMPLETE!");
    }
    else
    {
        info_log(" MISSION INCOMPLETE: some tasks never woke up.");
    }
}

int main(void)
{
    run();
    return 0;
}
