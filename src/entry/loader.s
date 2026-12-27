.section .text.entry

.globl _start
.type _start, @function

.extern kernel_main
.extern __kernel_stack_top

# set stack, jump to kernel_main
_start:
    la t0, __bss_start
    la t1, __bss_end
1:
    bgeu t0, t1, 2f
    sb zero, 0(t0)
    addi t0, t0, 1
    j 1b
2:
    # start at the top of stack
    la sp, __kernel_stack_top

    la t0, __kernel_stack_top
    csrw sscratch, t0

    # kernel.c
    call kernel_main

# if kernel_main returns
3:
    wfi
    # wait for interrupt in a loop
    j 3b

.size _start, . - _start