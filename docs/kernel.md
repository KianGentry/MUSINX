# Kernel design and interfaces

## Scope

MUSINX is an RV64 supervisor-mode prototype for QEMU `virt` and SBI firmware.
It demonstrates paging, a user-mode transition, a console syscall, and a
protection fault. It has no scheduler, IPC, task lifecycle, allocator, timer
or interrupt dispatch, device discovery, RV32 or embedded board support.
Physical hardware is not a supported target yet.

## Boot

1. Firmware enters [`_start`](../src/entry/loader.s). It clears `.bss`,
   sets the stack to `__kernel_stack_top` and clears `sscratch`, then calls
   `kernel_main`.
2. [`kernel_main`](../src/main.c) prints the banner, installs `trap_vector` in
   `stvec`, initializes paging, and sets up the user stack and `sepc`.
3. `sret` enters the user function. It prints `Hi` through three syscalls,
   then reads `0x80200000`, causing the expected load page fault.
4. The trap handler prints the fault and waits in a `wfi` loop. There is no
   return to the user function after that fault.

The entry code does not initialize `gp` or coordinate multiple harts. The
current boot relies on the firmware/loader environment and is not a general
multi-hart startup path.

## Memory

[linker.ld](../linker.ld) places the kernel at `0x80200000`, reserves a 4 KiB
kernel stack and an additional 16 KiB stack, and aligns user text and a 4 KiB
user stack to 2 MiB boundaries. The additional stack is currently unused.
The linker checks that the kernel and user regions fit the fixed mappings.

[`paging_init`](../src/arch/riscv/paging.c) installs Sv39 identity mappings
using one root table, one level-one table and three level-zero tables.

| Address range | Contents | Supervisor or user permissions |
| --- | --- | --- |
| `0x80200000` to `__kernel_rodata_start` | Kernel code | Supervisor read, execute |
| `__kernel_rodata_start` to `__kernel_data_start` | Kernel read-only data | Supervisor read |
| `__kernel_data_start` to `0x803fffff` | Kernel data, stacks and remaining region | Supervisor read, write |
| `0x80400000`-`0x80400fff` | User text | User read, execute |
| `0x80600000`-`0x80600fff` | User stack | User read, write |

The linker aligns kernel code, read-only data and writable data to 4 KiB
boundaries. The first two ranges exclude their end addresses. All mappings use
4 KiB pages, user addresses outside the listed pages are unmapped. There are no
per-task address spaces. After writing `satp`, the kernel executes `sfence.vma`.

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
| 12, 13, 15 | Print `kernel: page fault`, then report the trap and wait. |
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
