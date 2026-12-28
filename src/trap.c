#include "arch/riscv/riscv.h"
#include "trap.h"
#include "drivers/console.h"
#include "syscalls.h"
#include "arch/riscv/task.h"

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
        } else {
            frame->registers[10] = syscall_dispatch(number, argument);
        }
        return;
    }

    if (frame->scause == 12 || frame->scause == 13 || frame->scause == 15) {
        console_write("kernel: page fault\n");
        trap_unhandled(frame);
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