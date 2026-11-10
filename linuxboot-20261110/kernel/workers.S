	.section .rodata
	.balign 16
	.global worker_blob_a
	.global worker_blob_a_end
	.global worker_blob_b
	.global worker_blob_b_end

worker_blob_a:
	mov	$0, %eax
	lea	1f(%rip), %rdi
	syscall
2:
	mov	$1, %eax
	syscall
	cmp	$0, %rax
	je	2b
	cmp	$1, %rax
	je	3f
	cmp	$2, %rax
	je	4f
	cmp	$3, %rax
	je	5f
	cmp	$4, %rax
	je	6f
	jmp	2b
3:	/* peer read */
	movq	0x700000, %rbx
	jmp	7f
4:	/* peer write */
	movq	$0x41, 0x700000
	jmp	7f
5:	/* kernel read at linked kernel phys */
	movq	0x1000000, %rbx
	jmp	7f
6:	/* kernel write */
	movq	$0x41, 0x1000000
7:
	mov	$0, %eax
	lea	8f(%rip), %rdi
	syscall
	jmp	2b
1:
	.asciz	"A_ALIVE"
8:
	.asciz	"A_SHOULD_HAVE_FAULT"
	.balign 16
worker_blob_a_end:

worker_blob_b:
	mov	$0, %eax
	lea	1f(%rip), %rdi
	syscall
2:
	mov	$1, %eax
	syscall
	jmp	2b
1:
	.asciz	"B_ALIVE"
	.balign 16
worker_blob_b_end:
