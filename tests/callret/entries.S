.text
.p2align 4
.globl exercise, returning
// The external call follows the Windows ABI. Only this local pair agrees
// to consume two extra slots on x64. No host ABI is called by the test.
exercise:
#ifdef __aarch64__
    mov x10, x30
    mov x9, sp
    sub sp, sp, #32
    bl release
    add x11, sp, #32
    cmp x9, x11
    cset w0, eq
    mov sp, x9
    mov x30, x10
    ret
#else
    movq %rsp, %r11
    subq $56, %rsp
    callq release
    leaq 40(%rsp), %rax
    cmpq %r11, %rax
    sete %al
    movzbl %al, %eax
    movq %r11, %rsp
    retq
#endif
.p2align 4
release:
#ifdef __aarch64__
    sub sp, sp, #16
    nop
    add sp, sp, #16
returning:
    ret
#else
    subq $40, %rsp
    nop
    addq $40, %rsp
returning:
    retq $16
#endif
end_release:
#ifndef __aarch64__
.section .xdata,"dr"
.p2align 2
unwind:
    .byte 1, 4, 1, 0, 4, 0x42, 0, 0
#endif
.section .pdata,"dr"
.p2align 2
    .rva release
#ifdef __aarch64__
    .long 0x00800011
#else
    .rva end_release, unwind
#endif
