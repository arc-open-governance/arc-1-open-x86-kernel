/* 16-bit Linux boot-protocol setup.
 * linuxboot_dma enters at file +0x200 (short jump). Code after 0x2D0 would be
 * overwritten by the e820 table, so a tiny trampoline at 0x280 far-returns to
 * the real stub at 0xE00 (after 128*20-byte entries).
 */
	.code16
	.org	0x280
	.global	start_of_setup
start_of_setup:
	cli
	cld
	movb	$'S', %al
	outb	%al, $0xe9
	movw	%cs, %ax
	subw	$0x20, %ax
	pushw	%ax
	pushw	$0x0E00
	lretw

	.org	0xE00
real_setup:
	cli
	cld
	movw	%cs, %ax
	movw	%ax, %ds
	movw	%ax, %es
	xorl	%ebx, %ebx
	movw	$0x02D0, %di
	movb	$0, %ds:0x1E8
e820_loop:
	movl	$0x0000E820, %eax
	movl	$0x534D4150, %edx
	movl	$20, %ecx
	int	$0x15
	jc	e820_done
	cmpl	$0x534D4150, %eax
	jne	e820_done
	addw	$20, %di
	incb	%ds:0x1E8
	cmpb	$128, %ds:0x1E8
	jae	e820_done
	testl	%ebx, %ebx
	jnz	e820_loop
e820_done:
	movb	$'E', %al
	outb	%al, $0xe9
	movb	$0, %ds:0x1EF

	xorl	%ebp, %ebp
	movw	%ds, %bp
	shll	$4, %ebp

	movl	%ebp, %eax
	addl	$rm_gdt, %eax
	xorl	%esi, %esi
	movw	$(rm_gdt_ptr + 2), %si
	movl	%eax, (%si)
	xorl	%esi, %esi
	movw	$rm_gdt_ptr, %si
	lgdtl	(%si)

	movl	%ebp, %eax
	addl	$pm_start, %eax
	xorl	%esi, %esi
	movw	$pm_jmp, %si
	movl	%eax, (%si)
	movw	$0x08, 4(%si)
	movb	$'G', %al
	outb	%al, $0xe9

	movl	%cr0, %eax
	orl	$1, %eax
	movl	%eax, %cr0
	xorl	%esi, %esi
	movw	$pm_jmp, %si
	data32 ljmp *(%si)

	.code32
pm_start:
	movb	$'P', %al
	outb	%al, $0xe9
	movw	$0x10, %ax
	movw	%ax, %ds
	movw	%ax, %es
	movw	%ax, %ss
	movw	%ax, %fs
	movw	%ax, %gs
	movl	$0x8000, %esp

	movl	0x214(%ebp), %edi
	movl	0x1F4(%ebp), %ecx
	shll	$4, %ecx
	movl	$0x100000, %esi
	cmpl	$0x00800000, %ecx
	jbe	.Lszok
	movl	$0x00800000, %ecx
.Lszok:
	cmpl	$0x100000, %edi
	je	.Lnocopy
	testl	%edi, %edi
	jz	.Lnocopy
	pushl	%ebp
	rep	movsb
	popl	%ebp
.Lnocopy:
	movb	$'R', %al
	outb	%al, $0xe9
	movl	%ebp, %esi
	movl	0x214(%ebp), %eax
	jmpl	*%eax

	.align	4
pm_jmp:
	.long	0
	.word	0x08

	.align	8
rm_gdt:
	.quad	0
	.quad	0x00cf9a000000ffff
	.quad	0x00cf92000000ffff
rm_gdt_end:

	.align	4
rm_gdt_ptr:
	.word	rm_gdt_end - rm_gdt - 1
	.long	0
