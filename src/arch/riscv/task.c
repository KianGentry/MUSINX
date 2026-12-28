#include "arch/riscv/task.h"
#include "arch/riscv/paging.h"

static struct trap_frame tasks[TASK_COUNT];
static unsigned int current_task;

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

    current_task = 1 - current_task;
    for (unsigned int i = 1; i < 32; i++) {
        frame->registers[i] = tasks[current_task].registers[i];
    }
    frame->sepc = tasks[current_task].sepc;
    paging_activate(current_task);
}
