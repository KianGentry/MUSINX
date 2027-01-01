#include "arch/riscv/riscv.h"
#include "trap.h"
#include "drivers/console.h"
#include "syscalls.h"
#include "arch/riscv/paging.h"
#include "arch/riscv/task.h"

#define USER_TEXT __attribute__((section(".user.text")))

extern char __user_stack_bottom[];
extern char __user_stack_top[];

static USER_TEXT void user_putchar(char character) {
    register unsigned long argument __asm__("a0") = character;
    register unsigned long number __asm__("a7") = SYSCALL_PUTCHAR;
    __asm__ volatile(
        "ecall" 
        : "+r"(argument)
        : "r"(number) 
        : "memory"
    );
}

static USER_TEXT void user_exit(void) {
    register unsigned long argument __asm__("a0") = 0;
    register unsigned long number __asm__("a7") = SYSCALL_EXIT;
    __asm__ volatile(
        "ecall"
        :
        : "r"(argument), "r"(number)
        : "memory"
    );
}

static USER_TEXT void user_yield(void) {
    register unsigned long argument __asm__("a0") = 0;
    register unsigned long number __asm__("a7") = SYSCALL_YIELD;
    __asm__ volatile(
        "ecall"
        : "+r"(argument)
        : "r"(number)
        : "memory"
    );
}

static USER_TEXT unsigned long user_send(unsigned long slot, unsigned long message) {
    register unsigned long slot_register __asm__("a0") = slot;
    register unsigned long message_register __asm__("a1") = message;
    register unsigned long number __asm__("a7") = SYSCALL_SEND;
    __asm__ volatile(
        "ecall"
        : "+r"(slot_register)
        : "r"(message_register), "r"(number)
        : "memory"
    );
    return slot_register;
}

static USER_TEXT unsigned long user_receive(unsigned long slot) {
    register unsigned long argument __asm__("a0") = slot;
    register unsigned long number __asm__("a7") = SYSCALL_RECEIVE;
    __asm__ volatile(
        "ecall"
        : "+r"(argument)
        : "r"(number)
        : "memory"
    );
    return argument;
}

static USER_TEXT long user_delegate(unsigned long source, unsigned long destination,
    unsigned long destination_slot, unsigned long rights) {
    register unsigned long source_register __asm__("a0") = source;
    register unsigned long destination_register __asm__("a1") = destination;
    register unsigned long slot_register __asm__("a2") = destination_slot;
    register unsigned long rights_register __asm__("a3") = rights;
    register unsigned long number __asm__("a7") = SYSCALL_DELEGATE;
    __asm__ volatile(
        "ecall"
        : "+r"(source_register)
        : "r"(destination_register), "r"(slot_register),
          "r"(rights_register), "r"(number)
        : "memory"
    );
    return (long)source_register;
}

static USER_TEXT long user_revoke(unsigned long task_capability,
    unsigned long capability_slot) {
    register unsigned long task_register __asm__("a0") = task_capability;
    register unsigned long slot_register __asm__("a1") = capability_slot;
    register unsigned long number __asm__("a7") = SYSCALL_REVOKE;
    __asm__ volatile(
        "ecall"
        : "+r"(task_register)
        : "r"(slot_register), "r"(number)
        : "memory"
    );
    return (long)task_register;
}

static USER_TEXT long user_receive_fault(unsigned long slot) {
    register unsigned long task __asm__("a0") = slot;
    register unsigned long cause __asm__("a1");
    register unsigned long program_counter __asm__("a2");
    register unsigned long value __asm__("a3");
    register unsigned long number __asm__("a7") = SYSCALL_FAULT;
    __asm__ volatile(
        "ecall"
        : "+r"(task), "=r"(cause), "=r"(program_counter), "=r"(value)
        : "r"(number)
        : "memory"
    );
    if (task == 0 && cause == 13 &&
        program_counter != 0 && value == (unsigned long)__user_stack_top) {
        return 0;
    }
    return -1;
}

static USER_TEXT void user_read_kernel_memory(void) {
    volatile unsigned long *kernel_word =
        (volatile unsigned long *)0x80200000UL;

    (void)*kernel_word;
}

static inline void enter_user_mode(void (*entry)(void)) {
    unsigned long status;
    extern char __kernel_stack_top[];

    __asm__ volatile("csrr %0, sstatus" : "=r"(status));

    // enter user mode with supervisor interrupts disabled
    status &= ~((1UL << 8) | (1UL << 1));

    __asm__ volatile(
        "csrw sstatus, %2\n"
        "csrw sscratch, %0\n"
        "mv sp, %1\n"
        "csrw sepc, %3\n"
        "sret"
        :
        : "r"(__kernel_stack_top), 
        "r"(__user_stack_top), 
        "r"(status), 
        "r"(entry)
        : "memory"
    );
    __builtin_unreachable();
}

static USER_TEXT void user_check_stack(unsigned long expected) {
    volatile unsigned long *marker = (volatile unsigned long *)__user_stack_bottom;
    if (*marker != expected) {
        user_putchar('!');
        user_read_kernel_memory();
    }
}

static USER_TEXT void user_first(void) {
    volatile unsigned long *marker = (volatile unsigned long *)__user_stack_bottom;
    *marker = 'A';
    user_check_stack('A');
    user_send(0, 'A');
    if (user_receive(0) != (unsigned long)-1 ||
        user_receive(2) != (unsigned long)-1 ||
        user_receive(CAP_COUNT) != (unsigned long)-1) {
        user_read_kernel_memory();
    }
    user_putchar((char)user_receive(1));
    user_putchar('\n');

    if (user_delegate(0, 2, 2, CAP_RIGHT_RECEIVE) != -1 ||
        user_delegate(0, 2, 2, CAP_RIGHT_SEND) != 0 ||
        user_delegate(0, 2, 2, CAP_RIGHT_SEND) != -1) {
        user_read_kernel_memory();
    }
    user_yield();
    if (user_revoke(2, 2) != 0 || user_revoke(2, 2) != -1) {
        user_read_kernel_memory();
    }

    volatile unsigned long *other_stack = (volatile unsigned long *)__user_stack_top;
    (void)*other_stack;
    user_putchar('!');
    user_exit();
}

static USER_TEXT void user_second(void) {
    volatile unsigned long *marker = (volatile unsigned long *)__user_stack_bottom;
    *marker = 'B';
    user_check_stack('B');
    user_putchar((char)user_receive(0));
    user_putchar((char)user_receive(1));
    user_putchar((char)user_receive(1));
    user_exit();
}

static USER_TEXT void user_third(void) {
    volatile unsigned long *marker = (volatile unsigned long *)__user_stack_bottom;
    *marker = 'C';
    user_check_stack('C');
    user_send(0, 'B');
    user_send(1, 'C');
    if (user_send(2, 'D') != 0) {
        user_read_kernel_memory();
    }
    if (user_send(2, 'E') != (unsigned long)-1) {
        user_read_kernel_memory();
    }
    if (user_receive_fault(3) != 0) {
        user_read_kernel_memory();
    }
    user_putchar('\n');
    user_putchar('F');
    user_putchar('\n');
    user_exit();
}

void kernel_main(void) {
    console_write("MUSINX\n");

    console_write("set trap\n");
    set_trap_vector(trap_vector);

    console_write("start paging\n");
    paging_init();
    task_init(user_second, user_third);

    console_write("entering user mode\n");
    enter_user_mode(user_first);
    console_write("returned from user mode\n");

    // sleep, wait for interrupt
    for (;;) {
        wfi();
    }
}