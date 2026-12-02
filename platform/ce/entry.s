	.assume adl=1
	.section .text._main,"ax",@progbits
	.global _main
	.type _main,@function
_main:
	; Preserve the CRT/OS stack above the calculator's scratch-buffer region.
	; This private stack occupies unused scratch space, not the OS return frames.
	ld hl, 0
	add hl, sp
	ld (___cdz_os_sp), hl
	ld de, STACK_HIGH + 1
	or a, a
	sbc hl, de
	jr c, .L.unsafe_os_stack
	ld sp, STACK_HIGH + 1
	call _cdz_ce_main
	ld sp, (___cdz_os_sp)
	ret
.L.unsafe_os_stack:
	ld hl, 1
	ret
	.section .bss.___cdz_os_sp,"aw",@nobits
___cdz_os_sp:
	.space 3
