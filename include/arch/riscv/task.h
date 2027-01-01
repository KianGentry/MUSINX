#ifndef TASK_H
#define TASK_H

#include "trap.h"

#define TASK_COUNT 3
#define CAP_COUNT 4

#define CAP_TYPE_EMPTY 0
#define CAP_TYPE_ENDPOINT 1
#define CAP_TYPE_TASK 2
#define CAP_RIGHT_SEND 1
#define CAP_RIGHT_RECEIVE 2
#define CAP_RIGHT_DELEGATE 4
#define CAP_RIGHT_CONTROL 8
#define CAP_RIGHT_FAULT 16

void task_init(void (*second_entry)(void), void (*third_entry)(void));
void task_yield(struct trap_frame *frame);
int task_stop(struct trap_frame *frame);
int task_send(struct trap_frame *frame, unsigned int slot, unsigned long message);
int task_receive(struct trap_frame *frame, unsigned int slot);
int task_delegate(unsigned int source, unsigned int destination_capability,
    unsigned int destination_slot, unsigned int rights);
int task_revoke(unsigned int task_capability, unsigned int slot);
int task_fault(struct trap_frame *frame);
int task_receive_fault(struct trap_frame *frame, unsigned int slot);

#endif
