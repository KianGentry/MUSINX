OUTPUT_ARCH(riscv)
ENTRY(_start)

SECTIONS
{
	. = 0x80200000;

	.text : ALIGN(4) {
		KEEP(*(.text.entry))
		*(.text .text.*)
	}

	. = ALIGN(0x1000);
	__kernel_rodata_start = .;
	.rodata : {
		*(.rodata .rodata.* .srodata .srodata.*)
	}

	. = ALIGN(0x1000);
	__kernel_data_start = .;
	.data : {
		*(.data .data.* .sdata .sdata.*)
	}

	.bss : ALIGN(8) {
		__bss_start = .;
		*(.bss .bss.* .sbss .sbss.* COMMON)
		__bss_end = .;
	}

	. = ALIGN(16);
	__kernel_stack_bottom = .;
	. += 4096;
	__kernel_stack_top = .;

	. = ALIGN(16);
	__stack_bottom = .;
	. += 16384;
	__stack_top = .;

	. = ALIGN(0x200000);
	__user_text_start = .;

	.user.text : ALIGN(4) {
		*(.user.text)
	}

	__user_text_end = .;

	. = 0x80600000;
	__user_stack_bottom = .;
	. += 4096;
	__user_stack_top = .;
	__second_stack_bottom = .;
	. += 4096;
	__second_stack_top = .;
	__third_stack_bottom = .;
	. += 4096;
	__third_stack_top = .;

	ASSERT(__user_text_start == 0x80400000, "kernel exceeds its mapping")
	ASSERT(__user_text_end <= __user_text_start + 0x1000, "user text exceeds its mapping")
	ASSERT(__user_stack_bottom == 0x80600000, "user stack is outside its mapping")
	ASSERT(__user_stack_top - __user_stack_bottom == 0x1000, "user stack exceeds its mapping")
	ASSERT(__second_stack_bottom == 0x80601000, "second stack is outside its mapping")
	ASSERT(__second_stack_top - __second_stack_bottom == 0x1000, "second stack exceeds its mapping")
	ASSERT(__third_stack_bottom == 0x80602000, "third stack is outside its mapping")
	ASSERT(__third_stack_top - __third_stack_bottom == 0x1000, "third stack exceeds its mapping")

	/DISCARD/ : {
		*(.eh_frame .comment)
		*(.note .note.*)
	}
}
