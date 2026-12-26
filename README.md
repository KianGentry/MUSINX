![image](docs/musinx-logo-1.png "MUSINX")
---
A public domain microkernel.

Currently designed for RISC-V, architecture abstraction planned.

## Requirements

- CMake 3.20 or newer
- Clang and LLD with RISC-V support
- Ninja or Make
- QEMU with `qemu-system-riscv64` (to boot)

## Build / Boot

Configure and build the RV64 kernel:
```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/riscv64-clang.cmake
cmake --build build
```

The resulting image is `build/kernel.elf`.

To boot with QEMU:
```sh
cmake --build build --target qemu
```
Exit QEMU by pressing Ctrl+A then X.

To clean build outputs:
```sh
cmake --build build --target clean
```