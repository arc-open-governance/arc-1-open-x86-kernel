	.section .text
	.code64

	.macro ISR_NOERR vec
	.global isr_\vec
isr_\vec:
	pushq	$0
	pushq	$\vec
	jmp	isr_common
	.endm

	.macro ISR_ERR vec
	.global isr_\vec
isr_\vec:
	pushq	$\vec
	jmp	isr_common
	.endm

	ISR_NOERR 0
	ISR_NOERR 1
	ISR_NOERR 2
	ISR_NOERR 3
	ISR_NOERR 4
	ISR_NOERR 5
	ISR_NOERR 6
	ISR_NOERR 7
	ISR_ERR 8
	ISR_NOERR 9
	ISR_ERR 10
	ISR_ERR 11
	ISR_ERR 12
	ISR_ERR 13
	ISR_ERR 14
	ISR_NOERR 15
	ISR_NOERR 16
	ISR_ERR 17
	ISR_NOERR 18
	ISR_NOERR 19
	ISR_NOERR 20
	ISR_NOERR 21
	ISR_NOERR 22
	ISR_NOERR 23
	ISR_NOERR 24
	ISR_NOERR 25
	ISR_NOERR 26
	ISR_NOERR 27
	ISR_NOERR 28
	ISR_NOERR 29
	ISR_NOERR 30
	ISR_NOERR 31
	ISR_NOERR 32

	.global isr_128
isr_128:
	pushq	$0
	pushq	$0x80
	jmp	isr_common

	.global isr_common
isr_common:
	pushq	%rax
	pushq	%rcx
	pushq	%rdx
	pushq	%rbx
	pushq	%rbp
	pushq	%rsi
	pushq	%rdi
	pushq	%r8
	pushq	%r9
	pushq	%r10
	pushq	%r11
	pushq	%r12
	pushq	%r13
	pushq	%r14
	pushq	%r15
	movq	%rsp, %rdi
	call	isr_dispatch
	popq	%r15
	popq	%r14
	popq	%r13
	popq	%r12
	popq	%r11
	popq	%r10
	popq	%r9
	popq	%r8
	popq	%rdi
	popq	%rsi
	popq	%rbp
	popq	%rbx
	popq	%rdx
	popq	%rcx
	popq	%rax
	addq	$16, %rsp
	iretq

	.section .data
	.align 8
saved_ursp:
	.quad 0
saved_urip:
	.quad 0
saved_rfl:
	.quad 0

	.section .text
	.global syscall_entry
	.global current_ptr
syscall_entry:
	cli
	movq	%rsp, saved_ursp(%rip)
	movq	%rcx, saved_urip(%rip)
	movq	%r11, saved_rfl(%rip)
	movq	%rdi, %rsi
	movq	%rax, %rdi
	movq	current_ptr(%rip), %r10
	movq	(%r10), %rsp
	movq	saved_urip(%rip), %rdx
	movq	saved_ursp(%rip), %rcx
	movq	saved_rfl(%rip), %r8
	call	syscall_c
	movq	saved_rfl(%rip), %r11
	movq	saved_urip(%rip), %rcx
	movq	saved_ursp(%rip), %rsp
	sysretq
