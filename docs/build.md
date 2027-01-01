# Build, boot and test

## Requirements

- CMake 3.20 or newer, and Ninja or Make.
- Clang and LLD with RISC-V support.
- `qemu-system-riscv64` with firmware providing legacy SBI console output, for
  booting and testing.

The build targets `riscv64-unknown-elf`, `rv64imac`, and the `lp64` ABI. It
uses freestanding C, `-O2`, and [linker.ld](../linker.ld). The configured
runtime target is QEMU `virt` in supervisor mode, using its default firmware.

## Commands

Run from the repository root:

```sh
./musinx        # configure and build build/kernel.elf
./musinx build  # same as above
./musinx boot   # configure, build and run QEMU
./musinx test   # configure, build and run the smoke test
```

Exit interactive QEMU with `Ctrl+A`, then `X`.

The equivalent CMake commands are:

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/riscv64-clang.cmake
cmake --build build
cmake --build build --target qemu
cmake --build build --target check
ctest --test-dir build --output-on-failure
cmake --build build --target clean
```

`qemu` builds the kernel; `check` builds the kernel and test image before
running. `clean` removes generated build outputs; it does not remove the CMake
configuration. Run `check` before invoking `ctest` directly.

## Smoke test

[qemu-boot.cmake](../tests/qemu-boot.cmake) runs QEMU with `-machine virt`,
`-nographic`, and the built ELF. It checks, in order, for the kernel banner,
paging activation, `ACB` from blocking IPC between three user tasks, and a page
fault (`scause=13`, `stval=0x80601000`).

The first task deliberately reads the physical stack address of the second.
Before that, the tasks use private capability slots and exchange `A`, `B` and
`C` through capability slots using blocking send and receive. The first task
also verifies rejection of wrong rights, empty slots and out-of-range slots.
The first task faults after printing `C`. The handler stops that task, the
second task prints `B`, then the remaining tasks exit. The kernel reports that
no tasks remain and waits indefinitely, so the test expects QEMU to time out
after five seconds. An early QEMU exit or missing output fails the test. This
checks task switching, both IPC wait orders, endpoint addressing, isolation,
fault containment and task exit, not preemption or other hardware.

The `.bss` test boots a separate image that fills `.bss` with nonzero bytes,
enters the normal startup code, and checks that every byte is zero without
overwriting the next byte. It also checks an odd-sized region and `.sbss`.
