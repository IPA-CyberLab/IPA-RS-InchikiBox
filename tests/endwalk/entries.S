.text
.p2align 4
.globl body, restore, leave, tail
first:
#ifdef __aarch64__
    stp x19, x20, [sp,#-16]!
body:
    nop
restore:
    ldp x19, x20, [sp],#16
leave:
    ret
#else
    pushq %r12
    subq $32, %rsp
body:
    nop
    addq $32, %rsp
restore:
    popq %r12
leave:
    ret
#endif
end_first:
.p2align 4
second:
#ifdef __aarch64__
    sub sp, sp, #16
    nop
    add sp, sp, #16
tail:
    br x16
#else
    subq $40, %rsp
    nop
    addq $40, %rsp
tail:
    jmpq *%rax
#endif
end_second:
#ifndef __aarch64__
.section .xdata,"dr"
.p2align 2
compact:
    .byte 2, 6, 4, 0, 3, 0x16, 0, 6, 6, 0x32, 2, 0xc0
explicit:
    .byte 2, 4, 3, 0, 1, 6, 2, 6, 4, 0x42, 0, 0
#endif
.section .pdata,"dr"
.p2align 2
    .rva first
#ifdef __aarch64__
    .long 0x00820011
    .rva second
    .long 0x00800011
#else
    .rva end_first, compact
    .rva second, end_second, explicit
#endif
