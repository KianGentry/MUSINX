# Kernel design and interfaces

## Scope

MUSINX is an RV64 supervisor-mode prototype for QEMU `virt` and SBI firmware.
It demonstrates paging, three fixed cooperative user tasks, console output,
endpoint IPC and a protection fault. It has no preemption, dynamic task
lifecycle, allocator, timer or interrupt dispatch, device discovery, RV32 or
embedded board support. Physical hardware is not a supported target yet.

## Boot

1. Firmware enters [`_start`](../src/entry/loader.s). It clears `.bss`,
   sets the stack to `__kernel_stack_top` and clears `sscratch`, then calls
   `kernel_main`.
2. [`kernel_main`](../src/main.c) prints the banner, installs `trap_vector` in
   `stvec`, initializes paging, and sets up the user stack and `sepc`.
3. `sret` enters the first user task. The tasks check their stacks, exchange
   `A`, `B` and `C` through capability slots, then test delegation and
   revocation.
4. The first task revokes a blocked delegated send and reads `0x80601000`,
   the physical address of the second stack. This address is unmapped for
   user access. The kernel records the fault, stops the task and wakes its
   supervisor. The supervisor receives the task, cause, program counter and
   fault value in one trap return, validates them and prints `F`. The kernel
   waits when no tasks remain.

The entry code does not initialize `gp` or coordinate multiple harts. The
current boot relies on the firmware/loader environment and is not a general
multi-hart startup path.

## Memory

[linker.ld](../linker.ld) places the kernel at `0x80200000`, reserves a 4 KiB
kernel stack and an additional 16 KiB stack. It reserves one 4 KiB user text
page and three 4 KiB physical user stack pages. The additional kernel stack is
currently unused.
The linker checks that the kernel and user regions fit the fixed mappings.

[`paging_init`](../src/arch/riscv/paging.c) creates three Sv39 address spaces.
They share kernel and user text mappings, each has its own user stack mapping.

| Address range | Contents | Supervisor or user permissions |
| --- | --- | --- |
| `0x80200000` to `__kernel_rodata_start` | Kernel code | Supervisor read, execute |
| `__kernel_rodata_start` to `__kernel_data_start` | Kernel read-only data | Supervisor read |
| `__kernel_data_start` to `0x803fffff` | Kernel data, stacks and remaining region | Supervisor read, write |
| `0x80400000`-`0x80400fff` | User text | User read, execute |
| `0x80600000`-`0x80600fff` | Current task user stack | User read, write |

The linker aligns kernel code, read-only data and writable data to 4 KiB
boundaries. The first two ranges exclude their end addresses. All mappings use
4 KiB pages, user addresses outside the listed pages are unmapped. The first stack maps physical `0x80600000`, the second maps physical
`0x80601000`, and the third maps physical `0x80602000`.
Both appear at virtual `0x80600000` in their respective address spaces.
Switching `satp` is followed by `sfence.vma`.

## Tasks

[`task.c`](../src/arch/riscv/task.c) stores registers and the return address
for three fixed tasks. The first task starts directly, the others start when
first scheduled. A yield saves the current trap frame, selects the next
runnable task, restores its frame and activates its address space. Exit and
user page faults clear the current task from the runnable mask before
selecting another task. The tasks share read-only user code and have separate
writable stacks.

Scheduling is cooperative and single hart. Tasks cannot be created. A task
stops after `SYSCALL_EXIT` or a user page fault. The kernel halts when no
runnable tasks remain.

`SYSCALL_SEND` and `SYSCALL_RECEIVE` take an endpoint capability slot and
transfer one machine word. Each task has a fixed four-slot capability table.
The table contains typed endpoint and task capabilities. The kernel checks
capability type, rights and target liveness before resolving an internal task.
A call blocks if the endpoint target has not issued the opposite operation.
Invalid slots, wrong rights and stopped endpoints return `-1`. Tasks blocked
on a peer receive `-1` when that peer stops.

An endpoint capability with `CAP_RIGHT_DELEGATE` may be copied into an empty
destination slot. A task capability with `CAP_RIGHT_CONTROL` identifies the
destination task. Requested send, receive and delegation rights must be a
subset of the source rights. `SYSCALL_REVOKE` clears a controlled task's slot.
If that slot caused the task to block, the kernel wakes it with `-1`. There is
no task creation, copy argument support or recursive revocation yet.

Task capabilities may carry `CAP_RIGHT_FAULT`. `SYSCALL_FAULT` blocks until
the named task faults or returns an existing pending fault. It returns the
task ID, cause, program counter and fault value in `a0` through `a3`. The
kernel retains one fault record per task, so delivery needs no heap or queue.
The calling task is responsible for stop or future restart policy.

## Traps

[`trap_vector`](../src/entry/trap.s) uses `sscratch` to save the user stack
pointer. It temporarily routes entry faults to the supervisor handler, then
uses the fixed kernel stack to save the general registers and `sepc`, `scause`,
and `stval` in a 288-byte frame. It clears `sscratch`, restores the trap
vector, then calls `trap_handle`. Register slots follow their RISC-V register
numbers, slot zero is reserved. The handler may update saved `a0` or `sepc`
before the assembly restores registers and executes `sret`.

| `scause` | Behavior |
| --- | --- |
| 8 | Dispatch a user `ecall`; advance `sepc` by 4. |
| 3 | Report the breakpoint and wait. |
| 12, 13, 15 | Record the fault, stop the task, wake a fault waiter and schedule. |
| Other | Report `scause`, `sepc`, and `stval`, then wait. |

During supervisor execution `sscratch` is zero, supervisor and nested traps
print `kernel: supervisor trap` through SBI and halt without using the
interrupted stack. If printing faults, the kernel halts without further
diagnostics. Both compressed and uncompressed breakpoints stop the kernel.

## Syscalls and console

For a user `ecall`, `a7` holds the syscall number and `a0` holds its argument.
The return value replaces `a0`.

| Number | Call | Result |
| --- | --- | --- |
| 1 | `SYSCALL_PUTCHAR`: write the character in `a0` | `0` |
| 2 | `SYSCALL_YIELD`: switch to the other task | `0` when resumed |
| 3 | `SYSCALL_EXIT`: stop the calling task | Does not return |
| 4 | `SYSCALL_SEND`: send `a1` through capability slot `a0` | `0` after delivery, `-1` on error |
| 5 | `SYSCALL_RECEIVE`: receive through capability slot `a0` | Received word, `-1` on error |
| 6 | `SYSCALL_DELEGATE`: copy `a0` through task capability `a1` into slot `a2` with rights `a3` | `0`, or `-1` on error |
| 7 | `SYSCALL_REVOKE`: clear slot `a1` through task capability `a0` | `0`, or `-1` on error |
| 8 | `SYSCALL_FAULT`: receive a fault through task capability `a0` | Task, cause, PC and value in `a0` through `a3` |
| Other | Unknown syscall | `-1` |

[`syscall_dispatch`](../src/syscalls.c) sends characters to the legacy SBI
console putchar call; it does not propagate a firmware result.
[`console_write`](../src/drivers/console.c) writes a NUL-terminated string,
and `console_write_hex` writes a 16-digit hexadecimal value and newline.
Both use the same SBI console.

## Source map

| Path | Purpose |
| --- | --- |
| [src/entry/](../src/entry/) | Entry and trap assembly |
| [src/main.c](../src/main.c) | Kernel startup and user-mode demo |
| [src/trap.c](../src/trap.c), [include/trap.h](../include/trap.h) | Trap dispatch and frame layout |
| [src/syscalls.c](../src/syscalls.c), [include/syscalls.h](../include/syscalls.h) | Syscall dispatch and numbers |
| [src/arch/riscv/](../src/arch/riscv/), [include/arch/riscv/](../include/arch/riscv/) | Paging and RISC-V/SBI helpers |
| [src/drivers/](../src/drivers/), [include/drivers/](../include/drivers/) | Console output |
