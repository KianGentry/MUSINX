#ifndef SYSCALLS_H
#define SYSCALLS_H

#define SYSCALL_PUTCHAR 1
#define SYSCALL_YIELD 2
#define SYSCALL_EXIT 3

long syscall_dispatch(unsigned long number, unsigned long argument);

#endif // SYSCALLS_H