.section .text.entry
.globl bss_test_start
bss_test_start:
    # Poison every byte and protect the first byte after the range.
    la t0, __bss_start
    la t1, __bss_end
    la t2, test_sbss_start
    bltu t2, t0, 3f
    la t2, test_sbss_end
    bltu t1, t2, 3f
    li t2, 0x5a
    sb t2, 0(t1)
1:
    bgeu t0, t1, 2f
    sb t2, 0(t0)
    addi t0, t0, 1
    j 1b
2:
    j _start

.globl kernel_main
kernel_main:
    la t0, __bss_start
    la t1, __bss_end
1:
    bgeu t0, t1, 2f
    lbu t2, 0(t0)
    bnez t2, 3f
    addi t0, t0, 1
    j 1b
2:
    lbu t2, 0(t1)
    li t3, 0x5a
    bne t2, t3, 3f
    la t0, bss_pass
    j 4f
3:
    la t0, bss_fail
4:
    lbu a0, 0(t0)
    beqz a0, 5f
    li a7, 1
    ecall
    addi t0, t0, 1
    j 4b
5:
    wfi
    j 5b

.section .rodata
bss_pass:
    .asciz "bss: pass\n"
bss_fail:
    .asciz "bss: fail\n"

# An odd-sized range exercises the final partial word and the .sbss input.
.section .bss,"aw",@nobits
    .space 4099
.section .sbss,"aw",@nobits
test_sbss_start:
    .space 2
test_sbss_end:
