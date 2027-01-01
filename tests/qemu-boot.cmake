execute_process(
    COMMAND qemu-system-riscv64 -machine virt -nographic -kernel "${KERNEL}"
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
    RESULT_VARIABLE result
    TIMEOUT 5
)

if(NOT result STREQUAL "Process terminated due to timeout")
    message(FATAL_ERROR "QEMU exited unexpectedly: ${result}\n${output}\n${error}")
endif()

string(REPLACE "\r\n" "\n" output "${output}")
set(remaining "${output}")
if(BSS_TEST)
    set(expected_output "bss: pass\n")
else()
    set(expected_output
        "MUSINX\n"
        "satp written\n"
        "entering user mode\nAC\n"
        "B"
        "kernel: task fault\n"
        "scause: 0x000000000000000d\n"
        "stval: 0x0000000080601000\n"
        "D"
        "kernel: no runnable tasks\n"
    )
endif()
foreach(expected IN LISTS expected_output)
    string(FIND "${remaining}" "${expected}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing or out-of-order QEMU output: ${expected}\n${output}\n${error}")
    endif()
    string(LENGTH "${expected}" length)
    math(EXPR next "${position} + ${length}")
    string(SUBSTRING "${remaining}" ${next} -1 remaining)
endforeach()
