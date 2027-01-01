#include "arch/riscv/riscv.h"
#include "trap.h"
#include "drivers/console.h"
#include "syscalls.h"
#include "arch/riscv/task.h"

static void halt_scheduler(void) {
    console_write("kernel: no runnable tasks\n");
    for (;;) {
        wfi();
    }
}

static void stop_task(struct trap_frame *frame) {
    if (task_stop(frame)) {
        return;
    }
    halt_scheduler();
}

void trap_handle(struct trap_frame *frame) {
/*
    console_write("trap scause: ");
    console_write_hex(frame->scause);
    console_write("sepc: ");
    console_write_hex(frame->sepc);
    console_write("\n");
*/
    if (frame->scause == 8) {
        unsigned long number = frame->registers[17]; // a7 is the 18th register (index 17)
        unsigned long argument = frame->registers[10]; // a0 is the 11th register (index 10)

        frame->sepc += 4; // advance past the ecall instruction
        if (number == SYSCALL_YIELD) {
            frame->registers[10] = 0;
            task_yield(frame);
        } else if (number == SYSCALL_EXIT) {
            stop_task(frame);
        } else if (number == SYSCALL_SEND) {
            if (!task_send(frame, (unsigned int)argument, frame->registers[11])) {
                halt_scheduler();
            }
        } else if (number == SYSCALL_RECEIVE) {
            if (!task_receive(frame, (unsigned int)argument)) {
                halt_scheduler();
            }
        } else if (number == SYSCALL_DELEGATE) {
            frame->registers[10] = (unsigned long)task_delegate(
                (unsigned int)argument,
                (unsigned int)frame->registers[11],
                (unsigned int)frame->registers[12],
                (unsigned int)frame->registers[13]);
        } else if (number == SYSCALL_REVOKE) {
            frame->registers[10] = (unsigned long)task_revoke(
                (unsigned int)argument, (unsigned int)frame->registers[11]);
        } else if (number == SYSCALL_FAULT) {
            if (!task_receive_fault(frame, (unsigned int)argument)) {
                halt_scheduler();
            }
        } else {
            frame->registers[10] = syscall_dispatch(number, argument);
        }
        return;
    }

    if (frame->scause == 12 || frame->scause == 13 || frame->scause == 15) {
        if (!task_fault(frame)) {
            halt_scheduler();
        }
        return;
    }

    trap_unhandled(frame);
}

void trap_unhandled(struct trap_frame *frame) {
    console_write("kernel: unexpected trap\n");
    console_write("scause: ");
    console_write_hex(frame->scause);
    console_write("sepc: ");
    console_write_hex(frame->sepc);
    console_write("stval: ");
    console_write_hex(frame->stval);

    for (;;) {
        wfi();
    }
}