/* 32-bit Multiboot vehicle that then performs the published Linux/x86
 * 32-bit (startup_32, paging off) or 64-bit (startup_64 via lretq,
 * paging on) handoff. Original code; not copied from Linux or ps4-kexec.
 */
	.section .multiboot, "a"
	.align 4
	.long 0x1BADB002
	.long 0x00000003
	.long -(0x1BADB002 + 0x00000003)

	.section .text.head, "ax", @progbits
	.code32

	.global loader_startup_32
loader_startup_32:
	cli
	cld
	pushl	%eax
	movb	$'L', %al
	outb	%al, $0xe9
	popl	%eax
	cmpl	$0x2BADB002, %eax
	jne	1f
	movl	%ebx, loader_mbi
	movl	$0, loader_bp
	movl	$0, loader_bp + 4
	jmp	2f
1:
	movl	%esi, loader_bp
	movl	$0, loader_bp + 4
	movl	$0, loader_mbi
2:
	movl	$loader_stack_top, %esp
	call	loader_main
3:
	cli
	hlt
	jmp	3b

	.global jump_to_startup32
jump_to_startup32:
	/* void jump_to_startup32(u32 pref, u32 bp) */
	movl	4(%esp), %eax
	movl	8(%esp), %esi
	jmpl	*%eax

	.global lretq_to_startup64
lretq_to_startup64:
	/* void lretq_to_startup64(u32 entry64, u32 bp, u32 pml4, u32 gdtr) */
	cli
	movl	4(%esp), %edi		/* entry64 */
	movl	8(%esp), %esi		/* bp */
	movl	12(%esp), %ebx		/* pml4 */
	movl	16(%esp), %eax		/* gdtr */
	lgdt	(%eax)
	movl	$0x18, %eax
	movl	%eax, %ds
	movl	%eax, %es
	movl	%eax, %ss
	movl	%ebx, %cr3
	movl	%cr4, %eax
	orl	$((1 << 5) | (1 << 7)), %eax
	movl	%eax, %cr4
	movl	$0xC0000080, %ecx
	rdmsr
	orl	$((1 << 8) | (1 << 11)), %eax
	wrmsr
	movl	%cr0, %eax
	orl	$((1 << 31) | (1 << 16) | 1), %eax
	movl	%eax, %cr0
	ljmpl	$0x10, $lm64

	.code64
lm64:
	movw	$0x18, %ax
	movw	%ax, %ds
	movw	%ax, %es
	movw	%ax, %ss
	movq	%rsi, %rsi
	movl	%edi, %eax
	pushq	$0x10
	pushq	%rax
	lretq

	.section .data
	.align 8
	.global loader_bp
loader_bp:
	.quad 0
	.global loader_mbi
loader_mbi:
	.long 0

	.section .bss
	.align 16
	.skip 4096
	.global loader_stack_top
loader_stack_top:
