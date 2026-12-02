.section .bootstrap.start,"ax"
.global _start
_start:
    mov.l main_addr, r0
    jmp @r0
    nop
    .align 2
main_addr:
    .long _cdz_bootstrap
load_addr:
    .long _start
