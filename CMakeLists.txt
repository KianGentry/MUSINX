cmake_minimum_required(VERSION 3.20)

project(MUSINX LANGUAGES C ASM)

# Clang does not generate dependency files for unpreprocessed .s sources.
set(CMAKE_DEPFILE_FLAGS_ASM "")

add_library(kernel-options INTERFACE)
target_include_directories(kernel-options INTERFACE include)
target_compile_options(kernel-options INTERFACE
    -march=rv64imac
    -mabi=lp64
    $<$<COMPILE_LANGUAGE:C>:-mcmodel=medany;-ffreestanding;-fno-builtin;-fno-stack-protector;-nostdlib;-Wall;-Wextra;-Werror;-O2>
)
target_link_options(kernel-options INTERFACE
    -fuse-ld=lld
    -nostdlib
    "LINKER:-m,elf64lriscv"
    "LINKER:-T,${CMAKE_CURRENT_SOURCE_DIR}/linker.ld"
)

add_executable(kernel
    src/entry/loader.s
    src/entry/trap.s
    src/main.c
    src/trap.c
    src/drivers/console.c
    src/arch/riscv/riscv.c
    src/arch/riscv/task.c
    src/syscalls.c
    src/arch/riscv/paging.c
)
target_link_libraries(kernel PRIVATE kernel-options)
set_target_properties(kernel PROPERTIES
    SUFFIX ".elf"
    LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/linker.ld"
)

add_custom_target(qemu
    COMMAND qemu-system-riscv64 -machine virt -nographic -kernel $<TARGET_FILE:kernel>
    DEPENDS kernel
    USES_TERMINAL
)

enable_testing()
add_executable(bss-test EXCLUDE_FROM_ALL
    tests/bss-boot.s
    src/entry/loader.s
)
target_link_libraries(bss-test PRIVATE kernel-options)
target_link_options(bss-test PRIVATE "LINKER:-e,bss_test_start")
set_target_properties(bss-test PROPERTIES
    SUFFIX ".elf"
    LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/linker.ld"
)

add_test(
    NAME qemu-boot
    COMMAND ${CMAKE_COMMAND}
        "-DKERNEL=$<TARGET_FILE:kernel>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/qemu-boot.cmake"
)
add_test(
    NAME qemu-bss
    COMMAND ${CMAKE_COMMAND}
        "-DKERNEL=$<TARGET_FILE:bss-test>"
        -DBSS_TEST=ON
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/qemu-boot.cmake"
)
set_tests_properties(qemu-boot qemu-bss PROPERTIES TIMEOUT 15)

add_custom_target(check
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    DEPENDS kernel bss-test
    USES_TERMINAL
)
