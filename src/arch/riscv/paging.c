#include "arch/riscv/paging.h"
#include "arch/riscv/task.h"
#include "drivers/console.h"

#define PTE_V (1UL << 0)
#define PTE_R (1UL << 1)
#define PTE_W (1UL << 2)
#define PTE_X (1UL << 3)
#define PTE_U (1UL << 4)
#define PTE_A (1UL << 6)
#define PTE_D (1UL << 7)

#define SATP_MODE_SV39 (8UL << 60)
#define KERNEL_BASE 0x80200000UL
#define USER_TEXT_BASE 0x80400000UL
#define USER_STACK_BASE 0x80600000UL

static unsigned long root_table[TASK_COUNT][512] __attribute__((aligned(4096)));
static unsigned long level_one[TASK_COUNT][512] __attribute__((aligned(4096)));
static unsigned long kernel_table[512] __attribute__((aligned(4096)));
static unsigned long user_text_table[512] __attribute__((aligned(4096)));
static unsigned long user_stack_table[TASK_COUNT][512] __attribute__((aligned(4096)));

static unsigned long page_entry(unsigned long address) {
    return (address >> 12) << 10;
}

static unsigned long table_entry(unsigned long *table) {
    return ((unsigned long)table >> 12) << 10;
}

void paging_activate(unsigned int task) {
    unsigned long root = (unsigned long)root_table[task];
    unsigned long value = SATP_MODE_SV39 | (root >> 12);

    __asm__ volatile("csrw satp, %0\n"
        "sfence.vma\n"
        :
        : "r"(value)
        : "memory");
}

void paging_init(void) {
    extern char __kernel_rodata_start[];
    extern char __kernel_data_start[];
    const unsigned long kernel_text_perms = PTE_V | PTE_R | PTE_X | PTE_A;
    const unsigned long kernel_rodata_perms = PTE_V | PTE_R | PTE_A;
    const unsigned long kernel_data_perms = PTE_V | PTE_R | PTE_W | PTE_A | PTE_D;
    const unsigned long user_text_perms = PTE_V | PTE_R | PTE_X | PTE_U | PTE_A;
    const unsigned long user_stack_perms = PTE_V | PTE_R | PTE_W | PTE_U | PTE_A | PTE_D;

    // 0x80000000 in slot 2 in root table
    // each level one entry maps 2mib memory
    for (unsigned int task = 0; task < TASK_COUNT; task++) {
        root_table[task][2] = table_entry(level_one[task]) | PTE_V;
        level_one[task][1] = table_entry(kernel_table) | PTE_V;
        level_one[task][2] = table_entry(user_text_table) | PTE_V;
        level_one[task][3] = table_entry(user_stack_table[task]) | PTE_V;
        user_stack_table[task][0] = page_entry(USER_STACK_BASE + task * 4096UL) | user_stack_perms;
    }

    for (unsigned long i = 0; i < 512; i++) {
        unsigned long address = KERNEL_BASE + i * 4096;
        unsigned long permissions = kernel_data_perms;
        if (address < (unsigned long)__kernel_rodata_start) {
            permissions = kernel_text_perms;
        } else if (address < (unsigned long)__kernel_data_start) {
            permissions = kernel_rodata_perms;
        }
        kernel_table[i] = page_entry(address) | permissions;
    }

    user_text_table[0] = page_entry(USER_TEXT_BASE) | user_text_perms;
    console_write("paging tables set up\n");
    unsigned long root = (unsigned long)root_table[0];

    console_write("root[2]: ");
    console_write_hex(root_table[0][2]);
    console_write("root: ");
    console_write_hex(root);
    console_write("about to write satp\n");
    paging_activate(0);
    console_write("satp written\n");
}