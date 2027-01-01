#ifndef SYSCALLS_H
#define SYSCALLS_H

#define SYSCALL_PUTCHAR 1
#define SYSCALL_YIELD 2
#define SYSCALL_EXIT 3
#define SYSCALL_SEND 4
#define SYSCALL_RECEIVE 5
#define SYSCALL_DELEGATE 6
#define SYSCALL_REVOKE 7
#define SYSCALL_FAULT 8

long syscall_dispatch(unsigned long number, unsigned long argument);

#endif // SYSCALLS_H