#include "arch/riscv/task.h"
#include "arch/riscv/paging.h"

static struct trap_frame tasks[TASK_COUNT];
static unsigned int current_task;
static unsigned int runnable = (1U << TASK_COUNT) - 1;

static int task_next(struct trap_frame *frame) {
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
    for (unsigned int i = 1; i < 32; i++) {
        tasks[current_task].registers[i] = frame->registers[i];
    }
    tasks[current_task].sepc = frame->sepc;

    (void)task_next(frame);
}

int task_stop(struct trap_frame *frame) {
    runnable &= ~(1U << current_task);
    return task_next(frame);
}
