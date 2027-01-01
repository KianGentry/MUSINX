#ifndef TASK_H
#define TASK_H

#include "trap.h"

#define TASK_COUNT 2

void task_init(void (*second_entry)(void));
void task_yield(struct trap_frame *frame);
int task_stop(struct trap_frame *frame);

#endif
