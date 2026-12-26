cmake_minimum_required(VERSION 3.20)

project(MUSINX LANGUAGES C ASM)

# Clang does not generate dependency files for unpreprocessed .s sources.
set(CMAKE_DEPFILE_FLAGS_ASM "")

add_executable(kernel
    src/entry/loader.s
    src/entry/trap.s
    src/main.c
    src/trap.c
    src/drivers/console.c
    src/arch/riscv/riscv.c
    src/syscalls.c
    src/arch/riscv/paging.c
)

set_target_properties(kernel PROPERTIES
    SUFFIX ".elf"
    LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/linker.ld"
)

target_include_directories(kernel PRIVATE include)
target_compile_options(kernel PRIVATE
    -march=rv64imac
    -mabi=lp64
    $<$<COMPILE_LANGUAGE:C>:-mcmodel=medany;-ffreestanding;-fno-builtin;-fno-stack-protector;-nostdlib;-Wall;-Wextra;-Werror;-O2>
)
target_link_options(kernel PRIVATE
    -fuse-ld=lld
    -nostdlib
    "LINKER:-m,elf64lriscv"
    "LINKER:-T,${CMAKE_CURRENT_SOURCE_DIR}/linker.ld"
)

add_custom_target(qemu
    COMMAND qemu-system-riscv64 -machine virt -nographic -kernel $<TARGET_FILE:kernel>
    DEPENDS kernel
    USES_TERMINAL
)

enable_testing()
add_test(
    NAME qemu-boot
    COMMAND ${CMAKE_COMMAND}
        "-DKERNEL=$<TARGET_FILE:kernel>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/qemu-boot.cmake"
)
set_tests_properties(qemu-boot PROPERTIES TIMEOUT 15)

add_custom_target(check
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    DEPENDS kernel
    USES_TERMINAL
)
