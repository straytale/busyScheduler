#ifndef LIST_H
#define LIST_H

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"

/*
 * FIFO queue of task IDs, implemented as a singly linked list.
 *
 * push_list() appends at the rear and pop_list() removes from the
 * front, so tasks run in the order they were queued.  This header is
 * self-contained: it includes the standard headers it uses instead of
 * relying on the includer having included them first.
 *
 * Verified against the original list.h (2026-12-13): the public
 * signatures and FIFO semantics are unchanged.  Fixes versus the
 * original: Node.data and List.size widened to U32 (the int/U32 mix
 * triggered -Wsign-compare and U8 size overflowed at 255 pushes),
 * malloc result checked, init_list() name copy always NUL-terminates
 * (snprintf instead of strncpy), NULL guards on every entry point,
 * and comments rewritten in UTF-8 (the originals were Big5 bytes
 * that rendered as mojibake).
 */

typedef struct Node
{
    U32 data;
    struct Node *next;
} Node;

typedef struct List
{
    Node *front;
    Node *rear;
    char name[20];
    U32 size;
} List;

static inline void init_list(List *l, const char *name)
{
    if (l == NULL)
    {
        return;
    }
    l->front = NULL;
    l->rear = NULL;
    l->size = 0;
    /* snprintf always NUL-terminates; strncpy with sizeof() did not. */
    snprintf(l->name, sizeof(l->name), "%s", name != NULL ? name : "");
}

static inline void push_list(List *l, U32 data)
{
    if (l == NULL)
    {
        return;
    }

    Node *newNode = (Node *)malloc(sizeof(Node));
    if (newNode == NULL)
    {
        /* Out of memory: drop the push instead of dereferencing NULL. */
        return;
    }
    newNode->data = data;
    newNode->next = NULL;

    if (l->rear == NULL)
    {
        l->front = l->rear = newNode;
    }
    else
    {
        l->rear->next = newNode;
        l->rear = newNode;
    }
    l->size++;
}

/*
 * Remove and return the front element (FIFO).
 *
 * Returns NOTHING when the list is empty.  The return type is U32, so
 * NOTHING (-1) materializes as UINT32_MAX; callers must treat any
 * value >= NUM_OF_TASK as "no task" (see sche.c).  An empty pop does
 * not change size.
 */
static inline U32 pop_list(List *l)
{
    if (l == NULL || l->front == NULL)
    {
        return NOTHING;
    }

    Node *temp = l->front;
    U32 value = temp->data;

    l->front = l->front->next;
    if (l->front == NULL)
    {
        l->rear = NULL;
    }

    free(temp);
    l->size--;
    return value;
}

static inline U8 isEmpty(List *l)
{
    if (l == NULL)
    {
        return TRUE;
    }
    return l->size == 0;
}

/* Remove the first node matching data; no-op if absent or empty. */
static inline void remove_list(List *l, U32 data)
{
    if (l == NULL || isEmpty(l))
    {
        return;
    }

    Node *current = l->front;
    Node *prev = NULL;

    while (current != NULL)
    {
        if (current->data == data)
        {
            if (prev == NULL)
            {
                /* Removing the front node. */
                l->front = current->next;
                if (l->front == NULL)
                {
                    l->rear = NULL; /* list is now empty */
                }
            }
            else
            {
                prev->next = current->next;

                /* Removing the rear node. */
                if (current == l->rear)
                {
                    l->rear = prev;
                }
            }

            free(current);
            l->size--;
            return; /* only the first match is removed */
        }

        prev = current;
        current = current->next;
    }
}

static inline void free_list(List *l)
{
    if (l == NULL)
    {
        return;
    }
    while (!isEmpty(l))
    {
        pop_list(l);
    }
}

/* TRUE if data is present in the list, FALSE otherwise. */
static inline U8 search_list(List *l, U32 data)
{
    if (l == NULL)
    {
        return FALSE;
    }

    Node *current = l->front;
    while (current != NULL)
    {
        if (current->data == data)
        {
            return TRUE;
        }
        current = current->next;
    }
    return FALSE;
}

#endif
