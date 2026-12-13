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

// task's name
#define DISP (0)
#define taskA (1)
#define taskB (2)
#define taskC (3)
#define NUM_OF_TASK (4)

// task's state
#define SLEEPING (0)
#define RUNNING (1)
#define WAITING (2)
#define NUM_OF_STATE (3)

/* Upper bound on scheduler iterations so the demo always terminates. */
#define MAX_TICKS (100)

/* Capacity of Task.taskName, including the terminating NUL. */
#define TASK_NAME_MAX (10)

typedef struct
{
    char taskName[TASK_NAME_MAX];
    U8 taskID;
    U8 state;
    U8 (*request_func)(void);
    U8 (*main_func)(void);
} Task;

typedef struct
{
    Task tasks[NUM_OF_TASK];
    List lists[NUM_OF_STATE];
    /* U64 to match current_time(); the old U32 silently truncated. */
    U64 start_timer;
} Scheduler;

static inline U64 current_time(void)
{
    return (U64)time(NULL);
}

static inline void delay_ms(int ms)
{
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

// task's init func
void task_disp_init_func(Task *task);
void task_A_init_func(Task *task);
void task_B_init_func(Task *task);
void task_C_init_func(Task *task);
/* newtask */

// task's req func
U8 task_A_request_func(void);
U8 task_B_request_func(void);
U8 task_C_request_func(void);
/* newtask */

// disp's req func: TODO job
void disp_task_request(U8 taskID);

// scheduler
void exec_task(U8 taskID);

#endif
