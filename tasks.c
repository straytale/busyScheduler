#include "conf.h"

/*
 * The task registry array, generated from TASK_REGISTRY in conf.h.
 *
 * This file is mechanical: adding a task never requires editing it.
 * Add one X(...) row to TASK_REGISTRY in conf.h and write the task's
 * init/main/request functions in a new .c file; the array below, the
 * task ID enum and the function declarations all follow from that
 * single row.
 */

#define TASK_ENTRY_X(id, name, init_func, main_func, request_func, state)   \
    { name, init_func, main_func, request_func, state },

const TaskRegEntry task_registry[NUM_OF_TASK] = {
    TASK_REGISTRY(TASK_ENTRY_X)
};

#undef TASK_ENTRY_X

const U32 task_registry_count = NUM_OF_TASK;

/* The enum count and the array size come from the same list, so this
 * can only fail if someone edits one of them by hand. */
_Static_assert(sizeof(task_registry) / sizeof(task_registry[0]) == NUM_OF_TASK,
               "task_registry size must match NUM_OF_TASK");
