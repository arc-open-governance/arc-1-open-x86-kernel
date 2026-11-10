/* Original ARC entry stubs. Public boot-protocol names startup_32 / startup_64
 * come from Documentation/arch/x86/boot.rst (64-bit entry is load+0x200).
 * No Linux head_64.S or fail0verflow thunk code is copied here.
 */
	.section .text.head, "ax", @progbits
	.code32
	.global startup_32
startup_32:
	cli
	cld
	movb	$'3', %al
	outb	%al, $0xe9
	movw	$0x3F8, %dx
	outb	%al, %dx
	movl	%esi, %ebp
	jmp	enter_long_mode_from32

	.balign	512
	/* 32-bit-safe prefix: a paging-off jump to load+0x200 cannot execute
	 * .code64 encodings. Detect CR0.PG first, then enter 64-bit body.
	 */
	.code32
	.global startup_64
startup_64:
	cli
	cld
	movb	$'6', %al
	outb	%al, $0xe9
	movl	%cr0, %eax
	testl	$(1 << 31), %eax
	jnz	startup_64_long
	movl	$neg_pg_msg, %esi
1:
	movb	(%esi), %al
	testb	%al, %al
	jz	2f
	movw	$0x3F8, %dx
	outb	%al, %dx
	incl	%esi
	jmp	1b
2:
	movb	$0x20, %al
	movw	$0xF4, %dx
	outb	%al, %dx
3:
	hlt
	jmp	3b
neg_pg_msg:
	.asciz	"ARC_NEG_ENTRY64_PAGING_OFF\n"

	.code64
startup_64_long:
	movq	%rsi, %r12
	movq	$64, %r13
	movq	%cr3, %r14
	leaq	bootstrap_stack_top(%rip), %rsp
	jmp	after_long_mode

	.code32
enter_long_mode_from32:
	/* Identity-map 0-1GiB with 2MiB pages at EARLY_PT_PHYS (0x11100000). */
	movl	$0x01100000, %ebx		/* PML4 */
	movl	$0x01101000, %ecx		/* PDPT */
	movl	$0x01102000, %edx		/* PD */
	/* clear 3 pages */
	movl	%ebx, %edi
	movl	$(4096 * 3 / 4), %eax
	xorl	%esi, %esi
1:
	movl	%esi, (%edi)
	addl	$4, %edi
	decl	%eax
	jnz	1b
	movl	%ecx, %eax
	orl	$0x3, %eax
	movl	%eax, (%ebx)
	movl	%edx, %eax
	orl	$0x3, %eax
	movl	%eax, (%ecx)
	movl	%edx, %edi
	xorl	%eax, %eax
	movl	$512, %ecx
2:
	movl	%eax, %esi
	orl	$0x83, %esi			/* P|RW|PS */
	movl	%esi, (%edi)
	movl	$0, 4(%edi)
	addl	$0x200000, %eax
	addl	$8, %edi
	loop	2b

	lgdt	early_gdt_ptr
	movl	$0x18, %eax
	movl	%eax, %ds
	movl	%eax, %es
	movl	%eax, %ss
	movl	%eax, %fs
	movl	%eax, %gs

	movl	%cr4, %eax
	orl	$(1 << 5), %eax			/* PAE */
	orl	$(1 << 7), %eax			/* PGE */
	movl	%eax, %cr4

	movl	$0xC0000080, %ecx		/* IA32_EFER */
	rdmsr
	orl	$(1 << 8), %eax			/* LME */
	orl	$(1 << 11), %eax		/* NXE */
	wrmsr

	movl	$0x01100000, %eax
	movl	%eax, %cr3

	movl	%cr0, %eax
	orl	$(1 << 31), %eax		/* PG */
	orl	$(1 << 16), %eax		/* WP */
	orl	$1, %eax			/* PE */
	movl	%eax, %cr0

	ljmpl	$0x10, $long_mode_landed

	.code64
long_mode_landed:
	movw	$0x18, %ax
	movw	%ax, %ds
	movw	%ax, %es
	movw	%ax, %ss
	movw	%ax, %fs
	movw	%ax, %gs
	movl	%ebp, %eax
	movq	%rax, %r12
	movq	$32, %r13
	xorq	%r14, %r14
	leaq	bootstrap_stack_top(%rip), %rsp
after_long_mode:
	/* Zero-initialized globals live in BSS; keep boot state in r12-r14. */
	leaq	kernel_bss_start(%rip), %rdi
	leaq	kernel_bss_end(%rip), %rcx
	xorl	%eax, %eax
	subq	%rdi, %rcx
	shrq	$3, %rcx
	rep	stosq
	movq	%r12, boot_params_phys(%rip)
	movb	%r13b, entry_kind(%rip)
	movq	%r14, inherited_cr3(%rip)
	sgdt	inherited_gdtr(%rip)
	call	kmain
3:
	cli
	hlt
	jmp	3b

	.section .rodata
	.align 8
early_gdt:
	.quad	0x0000000000000000
	.quad	0x0000000000000000
	.quad	0x00af9a000000ffff		/* 0x10: 64-bit kernel code */
	.quad	0x00cf92000000ffff		/* 0x18: kernel data */
early_gdt_end:
early_gdt_ptr:
	.word	early_gdt_end - early_gdt - 1
	.long	early_gdt
	.long	0

	.section .bss
	.align 16
bootstrap_stack:
	.skip	4096
	.global bootstrap_stack_top
bootstrap_stack_top:
