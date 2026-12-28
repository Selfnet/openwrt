/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Startup code of the LZMA kernel loader for Qualcomm IPQ40xx based boards
 *
 * The set/way cache maintenance is based on v7_flush_dcache_all() from
 * arch/arm/mm/cache-v7.S of the Linux kernel.
 */

	.syntax	unified
	.arm

/* Perform \op (c6: invalidate, c14: clean and invalidate) on the whole data cache by set/way, clobbers r0-r6, r9, r10 */
	.macro	dcache_setway, op
	dmb
	mrc	p15, 1, r0, c0, c0, 1		@ CLIDR
	mov	r3, r0, lsr #23
	ands	r3, r3, #7 << 1			@ LoC * 2
	beq	5f
	mov	r10, #0				@ cache level * 2
1:	add	r2, r10, r10, lsr #1		@ cache level * 3
	mov	r1, r0, lsr r2
	and	r1, r1, #7			@ cache type of this level
	cmp	r1, #2
	blt	4f				@ no data cache
	mcr	p15, 2, r10, c0, c0, 0		@ CSSELR
	isb
	mrc	p15, 1, r1, c0, c0, 0		@ CCSIDR
	and	r2, r1, #7
	add	r2, r2, #4			@ log2(line size)
	movw	r4, #0x3ff
	ands	r4, r4, r1, lsr #3		@ max way number
	clz	r5, r4				@ way shift
	movw	r6, #0x7fff
	and	r1, r6, r1, lsr #13		@ max set number
	mov	r6, #1
	movne	r4, r4, lsl r5
	movne	r6, r6, lsl r5
2:	mov	r9, r1
3:	mov	r5, r9, lsl r2
	orr	r5, r5, r4
	orr	r5, r5, r10
	mcr	p15, 0, r5, c7, \op, 2		@ DCISW / DCCISW
	subs	r9, r9, #1
	bge	3b
	subs	r4, r4, r6
	bcs	2b
4:	add	r10, r10, #2
	cmp	r3, r10
	bgt	1b
5:	mov	r10, #0
	mcr	p15, 2, r10, c0, c0, 0		@ CSSELR
	dsb
	isb
	.endm

	.section .text.head, "ax"
	.global	startup
startup:
	cpsid	aif

	/* Copy ourselves to the link address if loaded elsewhere */
	adr	r0, startup
	ldr	r1, =startup
	ldr	r2, =_code_end
	subs	r3, r0, r1
	beq	relocated
	sub	r2, r2, r1			@ image size
	bhi	2f

	/* Destination above source: copy backwards */
	add	r0, r0, r2
	add	r3, r1, r2
1:	ldr	r4, [r0, #-4]!
	str	r4, [r3, #-4]!
	cmp	r3, r1
	bhi	1b
	b	3f

2:	add	r3, r1, r2
1:	ldr	r4, [r0], #4
	str	r4, [r1], #4
	cmp	r1, r3
	blo	1b

3:	mov	r0, #0
	mcr	p15, 0, r0, c7, c5, 0		@ ICIALLU
	mcr	p15, 0, r0, c7, c5, 6		@ BPIALL
	dsb
	isb
	ldr	pc, =relocated

relocated:
	ldr	r0, =_bss_start
	ldr	r1, =_bss_end
	mov	r2, #0
1:	cmp	r0, r1
	strlo	r2, [r0], #4
	blo	1b

	ldr	sp, =_stack
	bl	loader_main
1:	b	1b

	.ltorg

	.text

/* void cache_on(void *ttb): enable MMU, I- and D-cache with the given flat translation table */
	.global	cache_on
cache_on:
	push	{r4-r10, lr}
	mov	r7, r0

	mrc	p15, 0, r0, c1, c0, 1		@ ACTLR
	tst	r0, #1 << 6
	orreq	r0, r0, #1 << 6			@ SMP, required for caching on Cortex-A7
	mcreq	p15, 0, r0, c1, c0, 1

	dcache_setway c6

	mov	r0, #0
	mcr	p15, 0, r0, c8, c7, 0		@ TLBIALL
	mcr	p15, 0, r0, c7, c5, 0		@ ICIALLU
	mcr	p15, 0, r0, c7, c5, 6		@ BPIALL
	mcr	p15, 0, r0, c2, c0, 2		@ TTBCR
	mcr	p15, 0, r7, c2, c0, 0		@ TTBR0
	mov	r0, #1				@ domain 0: client
	mcr	p15, 0, r0, c3, c0, 0		@ DACR
	dsb
	isb

	mrc	p15, 0, r0, c1, c0, 0		@ SCTLR
	bic	r0, r0, #3 << 28		@ TRE, AFE
	bic	r0, r0, #1 << 1			@ A
	orr	r0, r0, #1 << 0			@ M
	orr	r0, r0, #1 << 2			@ C
	orr	r0, r0, #1 << 11		@ Z
	orr	r0, r0, #1 << 12		@ I
	mcr	p15, 0, r0, c1, c0, 0
	isb

	pop	{r4-r10, pc}

/*
 * void boot_kernel(unsigned long entry, unsigned long dtb): write back and
 * disable the caches and the MMU without touching memory, then enter the
 * kernel according to the ARM boot protocol
 */
	.global	boot_kernel
boot_kernel:
	mov	r7, r0
	mov	r8, r1

	dcache_setway c14

	mrc	p15, 0, r0, c1, c0, 0		@ SCTLR
	bic	r0, r0, #1 << 0			@ M
	bic	r0, r0, #1 << 2			@ C
	bic	r0, r0, #1 << 12		@ I
	mcr	p15, 0, r0, c1, c0, 0
	isb

	dcache_setway c6

	mov	r0, #0
	mcr	p15, 0, r0, c8, c7, 0		@ TLBIALL
	mcr	p15, 0, r0, c7, c5, 0		@ ICIALLU
	mcr	p15, 0, r0, c7, c5, 6		@ BPIALL
	dsb
	isb

	mov	r0, #0
	mvn	r1, #0
	mov	r2, r8
	bx	r7
