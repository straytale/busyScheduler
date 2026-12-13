
#include "conf.h"

/* Scheduler state is only used inside this file. */
static Scheduler sche;

U64 sched_tick(void)
{
    return sche.tick;
}

U8 sched_task_state(U8 taskID)
{
    if (taskID >= NUM_OF_TASK)
    {
        return NUM_OF_STATE;
    }
    return sche.tasks[taskID].state;
}

/*
 * Record a timer wakeup for the currently executing task.
 *
 * The request only takes effect if the task then returns SLEEPING;
 * run() consumes or discards it after main_func() returns.  Calling
 * this twice in one run keeps the last request.
 */
void task_sleep_ticks(U32 ticks)
{
    char buffer[160];

    if (!sche.current_valid)
    {
        info_log(">> WARNING: task_sleep_ticks called outside a task, ignored");
        return;
    }

    Task *task = &sche.tasks[sche.current_task];
    task->wake_tick = sche.tick + (U64)ticks;
    task->wake_tick_valid = TRUE;

    snprintf(buffer, sizeof(buffer),
             ">> tick %llu: %s requests sleep for %u ticks (wake at tick %llu)",
             (unsigned long long)sche.tick, task->taskName, ticks,
             (unsigned long long)task->wake_tick);
    info_log(buffer);
}

/*
 * Move a task into the RUNNING list (explicit wakeup).
 *
 * Both SLEEPING and WAITING tasks can be woken this way.  Waking a
 * SLEEPING task that has a timer pending cancels the timer.  WAITING
 * tasks have no timer and no automatic wakeup source: something must
 * call exec_task() (directly or via the dispatcher request chain),
 * which is exactly the event WAITING means "waiting for".
 */
void exec_task(U8 taskID)
{
    char buffer[160];

    if (taskID >= NUM_OF_TASK)
    {
        snprintf(buffer, sizeof(buffer),
                 ">> WARNING: exec_task ignored invalid taskID %u", taskID);
        info_log(buffer);
        return;
    }

    Task *task = &sche.tasks[taskID];

    if (search_list(&sche.lists[SLEEPING], taskID))
    {
        U8 had_timer = task->wake_tick_valid;
        remove_list(&sche.lists[SLEEPING], taskID);
        push_list(&sche.lists[RUNNING], taskID);
        task->state = RUNNING;
        task->wake_tick_valid = FALSE;
        snprintf(buffer, sizeof(buffer),
                 ">> tick %llu: waking %s via request (was SLEEPING%s)",
                 (unsigned long long)sche.tick, task->taskName,
                 had_timer ? ", timer cancelled" : "");
        info_log(buffer);
    }
    else if (search_list(&sche.lists[WAITING], taskID))
    {
        remove_list(&sche.lists[WAITING], taskID);
        push_list(&sche.lists[RUNNING], taskID);
        task->state = RUNNING;
        snprintf(buffer, sizeof(buffer),
                 ">> tick %llu: waking %s via request (was WAITING)",
                 (unsigned long long)sche.tick, task->taskName);
        info_log(buffer);
    }
    else
    {
        snprintf(buffer, sizeof(buffer),
                 ">> tick %llu: wake request for %s ignored (already RUNNING)",
                 (unsigned long long)sche.tick, task->taskName);
        info_log(buffer);
    }
}

/*
 * Timer wakeup pass, run at the start of every tick: every SLEEPING
 * task whose wake_tick has been reached moves to RUNNING.  Tasks are
 * scanned in ID order so simultaneous wakeups queue deterministically.
 */
static void wake_expired_sleepers(void)
{
    char buffer[160];

    for (int i = 0; i < NUM_OF_TASK; i++)
    {
        Task *task = &sche.tasks[i];
        if (task->state == SLEEPING && task->wake_tick_valid &&
            task->wake_tick <= sche.tick)
        {
            remove_list(&sche.lists[SLEEPING], (U8)i);
            push_list(&sche.lists[RUNNING], (U8)i);
            task->state = RUNNING;
            task->wake_tick_valid = FALSE;
            task->wake_count++;
            snprintf(buffer, sizeof(buffer),
                     ">> tick %llu: waking %s (timer expired, wake_tick=%llu)",
                     (unsigned long long)sche.tick, task->taskName,
                     (unsigned long long)task->wake_tick);
            info_log(buffer);
        }
    }
}

/* TRUE while at least one SLEEPING task still has a timer pending. */
static U8 any_timer_pending(void)
{
    for (int i = 0; i < NUM_OF_TASK; i++)
    {
        if (sche.tasks[i].state == SLEEPING && sche.tasks[i].wake_tick_valid)
        {
            return TRUE;
        }
    }
    return FALSE;
}

/*
 * Run the scheduler.  Returns 0 when every task finished cleanly
 * (MISSION COMPLETE), 1 otherwise.
 *
 * One tick = one scheduler iteration: wake expired sleepers, then
 * run at most one task from the RUNNING queue.  The loop ends when
 * the system is quiescent (RUNNING empty and no timer pending:
 * nothing can ever run again) or when MAX_TICKS is reached.
 * Quiescence with a task left in WAITING is a deadlock: the event
 * it waits for can no longer arrive.
 */
int run(void)
{
    char buffer[160];

    sche.start_timer = current_time();
    sche.tick = 0;
    sche.current_valid = FALSE;
    info_log(">> Scheduler start");

    // init all the lists
    info_log(">> Init SLEEPING, RUNNING, WAITING list");
    init_list(&sche.lists[SLEEPING], "SLEEPING LIST");
    init_list(&sche.lists[RUNNING], "RUNNING LIST");
    init_list(&sche.lists[WAITING], "WAITING LIST");

    /*
     * Init all tasks from the registry.  The scheduler fills in the
     * name, ID, function pointers and initial state; each task's
     * init_func only resets its private state.  Adding a task to
     * TASK_REGISTRY is enough to have it initialized and queued here.
     */
    info_log(">> Init All tasks");
    for (U32 i = 0; i < task_registry_count; i++)
    {
        const TaskRegEntry *entry = &task_registry[i];
        Task *task = &sche.tasks[i];

        /* snprintf always NUL-terminates; strncpy with sizeof-1 did not. */
        snprintf(task->taskName, sizeof(task->taskName), "%s", entry->name);
        task->taskID = (U8)i;
        task->main_func = entry->main_func;
        task->request_func = entry->request_func;
        task->wake_tick = 0;
        task->wake_tick_valid = FALSE;
        task->run_count = 0;
        task->wake_count = 0;

        U8 initial = entry->initial_state;
        if (initial >= NUM_OF_STATE)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s has invalid initial state %u, parking in SLEEPING",
                     task->taskName, initial);
            info_log(buffer);
            initial = SLEEPING;
        }
        task->state = initial;

        if (entry->init_func != NULL)
        {
            entry->init_func(task);
        }
        push_list(&sche.lists[initial], (U8)i);

        snprintf(buffer, sizeof(buffer), ">> Init task %s (initial state %s)",
                 task->taskName, state_name(initial));
        info_log(buffer);
    }

    int quiescent = 0;
    for (sche.tick = 0; sche.tick < (U64)MAX_TICKS; sche.tick++)
    {
        wake_expired_sleepers();

        if (isEmpty(&sche.lists[RUNNING]))
        {
            if (any_timer_pending())
            {
                /* Virtual time still advances: the next tick may
                 * wake a sleeper.  No real waiting is involved. */
                snprintf(buffer, sizeof(buffer),
                         ">> tick %llu: idle (no runnable task; timers pending)",
                         (unsigned long long)sche.tick);
                info_log(buffer);
                continue;
            }
            quiescent = 1;
            break;
        }

        /*
         * Pick a task from the RUNNING list.
         *
         * pop_list() returns U32 and returns NOTHING (-1, i.e.
         * UINT32_MAX as U32) when the list is empty.  Comparing the
         * U32 result against NUM_OF_TASK treats every out-of-range
         * value (-1/UINT32_MAX, 0xFF, 0xFFFF alike) as "no runnable
         * task", with no implementation-defined signed conversion.
         * (The list was just checked non-empty, so this is a guard.)
         */
        U32 popped = pop_list(&sche.lists[RUNNING]);
        if (popped >= (U32)NUM_OF_TASK)
        {
            continue;
        }
        U8 taskID = (U8)popped;
        Task *task = &sche.tasks[taskID];

        snprintf(buffer, sizeof(buffer), ">> tick %llu: Executing %s",
                 (unsigned long long)sche.tick, task->taskName);
        info_log(buffer);

        if (task->main_func == NULL)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s has no main_func, parking in SLEEPING",
                     task->taskName);
            info_log(buffer);
            task->wake_tick_valid = FALSE;
            push_list(&sche.lists[SLEEPING], taskID);
            task->state = SLEEPING;
            continue;
        }

        // run the task
        sche.current_task = taskID;
        sche.current_valid = TRUE;
        U8 result = task->main_func();
        sche.current_valid = FALSE;
        task->run_count++;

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
                     task->taskName, result);
            info_log(buffer);
            result = SLEEPING;
            task->wake_tick_valid = FALSE;
        }
        else if (result == SLEEPING && task->wake_tick_valid)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> tick %llu: %s sleeping until tick %llu",
                     (unsigned long long)sche.tick, task->taskName,
                     (unsigned long long)task->wake_tick);
            info_log(buffer);
        }
        else if (result != SLEEPING && task->wake_tick_valid)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s requested sleep but returned %s, sleep request discarded",
                     task->taskName, state_name(result));
            info_log(buffer);
            task->wake_tick_valid = FALSE;
        }
        else if (result == WAITING)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> tick %llu: %s waiting for event (WAITING)",
                     (unsigned long long)sche.tick, task->taskName);
            info_log(buffer);
        }

        push_list(&sche.lists[result], taskID);
        task->state = result;
    }

    snprintf(buffer, sizeof(buffer),
             ">> Scheduler finished at tick %llu (%s)",
             (unsigned long long)sche.tick,
             quiescent ? "quiescent" : "MAX_TICKS reached");
    info_log(buffer);
    snprintf(buffer, sizeof(buffer), ">> elapsed wall time: %llu s",
             (unsigned long long)(current_time() - sche.start_timer));
    info_log(buffer);

    /*
     * Final report.  The mission is complete only if no task is left
     * in WAITING (its event never arrived), no timer is still
     * pending past the tick bound, and no task is still RUNNING at
     * the bound.  SLEEPING without a timer is "parked/finished" and
     * is not an error by itself.
     */
    int incomplete = 0;
    for (int i = 0; i < NUM_OF_TASK; i++)
    {
        Task *task = &sche.tasks[i];

        if (task->state == SLEEPING && task->wake_tick_valid)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> final: %s state=SLEEPING timer=pending@%llu runs=%u timer_wakes=%u",
                     task->taskName, (unsigned long long)task->wake_tick,
                     task->run_count, task->wake_count);
        }
        else
        {
            snprintf(buffer, sizeof(buffer),
                     ">> final: %s state=%s timer=none runs=%u timer_wakes=%u",
                     task->taskName, state_name(task->state),
                     task->run_count, task->wake_count);
        }
        info_log(buffer);

        if (task->state == WAITING)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s is still WAITING (no wakeup source)",
                     task->taskName);
            info_log(buffer);
            incomplete++;
        }
        else if (task->state == SLEEPING && task->wake_tick_valid)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s still has a pending timer (wake at tick %llu)",
                     task->taskName, (unsigned long long)task->wake_tick);
            info_log(buffer);
            incomplete++;
        }
        else if (task->state == RUNNING)
        {
            snprintf(buffer, sizeof(buffer),
                     ">> WARNING: task %s is still RUNNING at the tick bound",
                     task->taskName);
            info_log(buffer);
            incomplete++;
        }
    }

    if (incomplete == 0)
    {
        info_log(" MISSION COMPLETE!");
        return 0;
    }
    info_log(" MISSION INCOMPLETE: some tasks never finished.");
    return 1;
}

int main(void)
{
    return run();
}
