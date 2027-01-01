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
paging activation, capability-routed IPC output, supervisor fault delivery, and
kernel idle output.

The first task deliberately reads the physical stack address of the second.
Before that, the tasks use private capability slots and exchange `A`, `B` and
`C` through capability slots using blocking send and receive. The first task
also verifies rejection of wrong rights, empty slots and out-of-range slots.
It delegates an attenuated endpoint to the third task, rejects an
over-privileged and duplicate transfer, revokes the delegated slot, and checks
that a second send blocked on that slot wakes with `-1`.
The third task delivers `D`, then blocks sending `E`. The first task revokes
the delegated slot and deliberately faults by reading `0x80601000`. The
supervisor receives task ID `0`, cause `13`, the faulting program counter and
that fault value. It prints `F` only after validation. All remaining tasks
exit. The kernel reports that no tasks remain and waits indefinitely, so the
test expects QEMU to time out after five seconds. An early QEMU exit or
missing output fails the test. This checks task switching, both IPC wait
orders, endpoint addressing, capability delegation, blocked revocation,
supervisor fault delivery, isolation, containment and task exit, not
preemption or other hardware.

The `.bss` test boots a separate image that fills `.bss` with nonzero bytes,
enters the normal startup code, and checks that every byte is zero without
overwriting the next byte. It also checks an odd-sized region and `.sbss`.
