#include "arch/riscv/task.h"
#include "arch/riscv/paging.h"

static struct trap_frame tasks[TASK_COUNT];
static unsigned int current_task;
static unsigned int runnable = (1U << TASK_COUNT) - 1;
static unsigned int sending;
static unsigned int receiving;
static unsigned long messages[TASK_COUNT];

static __attribute__((noinline)) void task_save(struct trap_frame *frame) {
    for (unsigned int i = 1; i < 32; i++) {
        tasks[current_task].registers[i] = frame->registers[i];
    }
    tasks[current_task].sepc = frame->sepc;
}

static __attribute__((noinline)) int task_next(struct trap_frame *frame) {
    for (unsigned int i = 0; i < TASK_COUNT; i++) {
        current_task = (current_task + 1) % TASK_COUNT;
        if (!(runnable & (1U << current_task))) {
            continue;
        }
        for (unsigned int register_index = 1; register_index < 32; register_index++) {
            frame->registers[register_index] = tasks[current_task].registers[register_index];
        }
        frame->sepc = tasks[current_task].sepc;
        paging_activate(current_task);
        return 1;
    }
    return 0;
}

void task_init(void (*second_entry)(void)) {
    extern char __user_stack_top[];

    tasks[1].registers[2] = (unsigned long)__user_stack_top;
    tasks[1].sepc = (unsigned long)second_entry;
}

void task_yield(struct trap_frame *frame) {
    task_save(frame);
    (void)task_next(frame);
}

int task_stop(struct trap_frame *frame) {
    runnable &= ~(1U << current_task);
    return task_next(frame);
}

int task_send(struct trap_frame *frame, unsigned long message) {
    unsigned int peer = 1 - current_task;
    if (receiving & (1U << peer)) {
        receiving &= ~(1U << peer);
        runnable |= 1U << peer;
        tasks[peer].registers[10] = message;
        frame->registers[10] = 0;
        return 1;
    }

    task_save(frame);
    messages[current_task] = message;
    sending |= 1U << current_task;
    runnable &= ~(1U << current_task);
    return task_next(frame);
}

int task_receive(struct trap_frame *frame) {
    unsigned int peer = 1 - current_task;
    if (sending & (1U << peer)) {
        sending &= ~(1U << peer);
        runnable |= 1U << peer;
        tasks[peer].registers[10] = 0;
        frame->registers[10] = messages[peer];
        return 1;
    }

    task_save(frame);
    receiving |= 1U << current_task;
    runnable &= ~(1U << current_task);
    return task_next(frame);
}
