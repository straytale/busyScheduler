#ifndef CONF_H
#define CONF_H

/* localtime_r() and nanosleep() are POSIX; expose them under -std=c11. */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include "list.h"
#include "common.h"

/* ------------------------------------------------------------------ */
/* Task states                                                         */
/* ------------------------------------------------------------------ */

#define SLEEPING (0)
#define RUNNING (1)
#define WAITING (2)
#define NUM_OF_STATE (3)

/* ------------------------------------------------------------------ */
/* Task registry: the single place that defines every task.            */
/*                                                                     */
/* Each row is:                                                        */
/*   X(task_id, "name", init_func, main_func, request_func, state)     */
/*                                                                     */
/*   task_id       identifier used as the task's ID constant           */
/*                 (e.g. disp_task_request(taskB))                     */
/*   "name"        display name, at most TASK_NAME_MAX-1 characters    */
/*   init_func     void f(Task *): resets task-private state; the      */
/*                 scheduler fills name/ID/functions/state from this   */
/*                 table, so init_func only handles private data       */
/*   main_func     U8 f(void): task body; the return value is the      */
/*                 task's new state (SLEEPING/RUNNING/WAITING)         */
/*   request_func  U8 f(void): wakeup handler run by                   */
/*                 disp_task_request(); returns 0 on success           */
/*   state         initial state (SLEEPING/RUNNING/WAITING)            */
/*                                                                     */
/* To add a task: add ONE row below and write its three functions in   */
/* a new .c file (the Makefile compiles every .c file in this          */
/* directory).  The ID enum, the function declarations and the         */
/* registry array in tasks.c are all generated from this list, and     */
/* sche.c/disp.c iterate the registry instead of naming tasks, so      */
/* nothing else needs editing.                                         */
/* ------------------------------------------------------------------ */

#define TASK_REGISTRY(X)                                                    \
    X(DISP,  "DISP",  task_disp_init_func, task_disp_main_func,             \
      task_disp_request_func, RUNNING)                                      \
    X(taskA, "taskA", task_A_init_func, task_A_main_func,                   \
      task_A_request_func, SLEEPING)                                        \
    X(taskB, "taskB", task_B_init_func, task_B_main_func,                   \
      task_B_request_func, RUNNING)                                         \
    X(taskC, "taskC", task_C_init_func, task_C_main_func,                   \
      task_C_request_func, SLEEPING)                                        \
    /* newtask: add one X(...) row here */                                  \

/* Task IDs, generated from the registry.  NUM_OF_TASK is the count. */
#define TASK_ID_X(id, name, init_func, main_func, request_func, state) id,
enum
{
    TASK_REGISTRY(TASK_ID_X)
    NUM_OF_TASK
};
#undef TASK_ID_X

/*
 * Upper bound on scheduler ticks so a misbehaving task set cannot
 * loop forever.  The demo finishes on its own (quiescence) long
 * before this bound; the bound only matters for tasks that keep
 * returning RUNNING or sleep past it.  Overridable at build time
 * (-DMAX_TICKS=...) so tests can exercise the bound path.
 */
#ifndef MAX_TICKS
#define MAX_TICKS (100)
#endif

/* Capacity of Task.taskName, including the terminating NUL. */
#define TASK_NAME_MAX (10)

typedef struct
{
    char taskName[TASK_NAME_MAX];
    U8 taskID;
    U8 state;
    U8 (*request_func)(void);
    U8 (*main_func)(void);
    /*
     * Timer wakeup: when wake_tick_valid is TRUE the scheduler moves
     * the task from SLEEPING to RUNNING at the first tick >=
     * wake_tick.  SLEEPING with wake_tick_valid == FALSE means
     * "parked": no timer, only an explicit wakeup (exec_task() via a
     * request) can move it.  WAITING never has a timer.
     */
    U64 wake_tick;
    U8 wake_tick_valid;
    U32 run_count;   /* how many times main_func ran */
    U32 wake_count;  /* how many times the timer woke this task */
} Task;

typedef struct
{
    Task tasks[NUM_OF_TASK];
    List lists[NUM_OF_STATE];
    /* U64 to match current_time(); the old U32 silently truncated. */
    U64 start_timer;
    /* Virtual tick counter: starts at 0, +1 per scheduler iteration. */
    U64 tick;
    /* Task whose main_func is executing right now (for the sleep API). */
    U8 current_task;
    U8 current_valid;
} Scheduler;

/* One registry row, materialized as an array in tasks.c. */
typedef struct
{
    const char *name;
    void (*init_func)(Task *task);
    U8 (*main_func)(void);
    U8 (*request_func)(void);
    U8 initial_state;
} TaskRegEntry;

/* Task function declarations, generated from the registry. */
#define TASK_DECL_X(id, name, init_func, main_func, request_func, state)    \
    void init_func(Task *task);                                             \
    U8 main_func(void);                                                     \
    U8 request_func(void);
TASK_REGISTRY(TASK_DECL_X)
#undef TASK_DECL_X

/* The registry array (tasks.c); index == task ID. */
extern const TaskRegEntry task_registry[NUM_OF_TASK];
extern const U32 task_registry_count;

/* ------------------------------------------------------------------ */
/* Scheduler / dispatcher API                                          */
/* ------------------------------------------------------------------ */

/* Move a SLEEPING or WAITING task to RUNNING (explicit wakeup). */
void exec_task(U8 taskID);

/*
 * Route a wakeup request to a task through the registry: runs the
 * task's request_func (which normally calls exec_task() on itself).
 */
void disp_task_request(U8 taskID);

/*
 * Ask to sleep for `ticks` ticks.  Call from inside main_func()
 * before returning SLEEPING: the scheduler records
 * wake_tick = current tick + ticks and wakes the task at the first
 * tick >= wake_tick (the wake check runs before task execution in
 * each tick, so sleep_ticks(0) and sleep_ticks(1) both wake at the
 * next tick).  Returning SLEEPING without calling this parks the
 * task indefinitely; calling it and then returning RUNNING or
 * WAITING discards the request with a warning.
 */
void task_sleep_ticks(U32 ticks);

/* Current virtual tick. */
U64 sched_tick(void);

/* Current state of a task (SLEEPING/RUNNING/WAITING), or NUM_OF_STATE
 * for an invalid ID.  Lets coordinator tasks inspect the system. */
U8 sched_task_state(U8 taskID);

static inline const char *state_name(U8 state)
{
    switch (state)
    {
    case SLEEPING:
        return "SLEEPING";
    case RUNNING:
        return "RUNNING";
    case WAITING:
        return "WAITING";
    default:
        return "INVALID";
    }
}

/* ------------------------------------------------------------------ */
/* Time and logging helpers                                            */
/* ------------------------------------------------------------------ */

static inline U64 current_time(void)
{
    return (U64)time(NULL);
}

static inline void delay_ms(int ms)
{
#ifdef BUSY_TEST_MODE
    /* Test builds skip real delays: ticks are virtual, so the
     * schedule is identical and the run finishes instantly. */
    (void)ms;
    return;
#else
    if (ms <= 0)
    {
        return;
    }

    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;

    /* Resume sleeping if interrupted by a signal. */
    while (nanosleep(&ts, &ts) != 0)
    {
        if (errno != EINTR)
        {
            break;
        }
    }
#endif
}

static inline void info_log(const char *msg)
{
    char buffer[20];
    struct tm tm_info;
    time_t now = time(NULL);

    /* localtime_r is thread-safe; localtime() is not. */
    if (localtime_r(&now, &tm_info) == NULL ||
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &tm_info) == 0)
    {
        printf("[---- -- -- --:--:--] %s\n", msg);
        fflush(stdout);
        return;
    }
    printf("[%s] %s\n", buffer, msg);
    /* Flush so the log is visible in real time when stdout is piped
     * (block-buffered) or the run is stopped by a timeout. */
    fflush(stdout);
}

#endif
