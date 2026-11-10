ENTRY(loader_startup_32)
SECTIONS
{
	. = 0x00100000;
	.multiboot : { *(.multiboot) }
	.text.head : { *(.text.head) }
	.text : { *(.text .text.*) }
	.rodata : { *(.rodata .rodata.*) }
	.data : { *(.data .data.*) }
	.bss : { *(.bss .bss.*) *(COMMON) }
}
