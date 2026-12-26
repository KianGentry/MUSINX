![image](docs/musinx-logo-1.png "MUSINX")
---
A public domain microkernel.

Currently designed for RISC-V, architecture abstraction planned.

## Requirements

- CMake 3.20 or newer
- Clang and LLD with RISC-V support
- Ninja or Make
- QEMU with `qemu-system-riscv64` (to boot and test)

## Build, boot and test

The helper configures CMake automatically and builds the RV64 kernel:
```sh
./musinx
```

The resulting image is `build/kernel.elf`.

To build and boot interactively with QEMU:
```sh
./musinx boot
```
Exit QEMU by pressing Ctrl+A then X.

To build and run the automated QEMU smoke test:
```sh
./musinx test
```
The test checks the boot messages, user-mode output, and expected page fault
when user code reads kernel memory. The current kernel waits forever after
reporting that fault, so the test stops QEMU after five seconds.

The equivalent CMake commands are:
```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/riscv64-clang.cmake
cmake --build build
cmake --build build --target qemu  # interactive boot
cmake --build build --target check # build and test
```

To clean build outputs:
```sh
cmake --build build --target clean
```