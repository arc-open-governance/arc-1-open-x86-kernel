ENTRY(startup_32)
SECTIONS
{
	. = 0x01000000;
	kernel_text_start = .;
	.text.head : {
		*(.text.head)
	}
	.text : {
		*(.text .text.*)
	}
	. = ALIGN(4096);
	kernel_text_end = .;
	kernel_rodata_start = .;
	.rodata : {
		*(.rodata .rodata.*)
	}
	. = ALIGN(4096);
	kernel_rodata_end = .;
	kernel_data_start = .;
	.data : {
		*(.data .data.*)
	}
	. = ALIGN(4096);
	kernel_data_end = .;
	kernel_bss_start = .;
	.bss : {
		*(.bss .bss.*)
		*(COMMON)
	}
	. = ALIGN(4096);
	kernel_bss_end = .;
}
