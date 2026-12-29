// Each frame makes one call and has private data after its handler RVA.
.macro FRAME name, target, marker, tag
.text
.p2align 4
.globl \name
\name:
#ifdef __aarch64__
    stp x29, x30, [sp,#-16]!
    mov x29, sp
    bl \target
    nop
    ldp x29, x30, [sp],#16
    ret
#else
    subq $40, %rsp
    callq \target
    nop
    addq $40, %rsp
    ret
#endif
end\@:
.section .xdata,"dr"
.p2align 2
data\@:
#ifdef __aarch64__
    .long 0x08700006
    .byte 0xe1, 0x81, 0xe4, 0xe3
#else
    .byte 9, 4, 1, 0, 4, 0x42, 0, 0
#endif
    .rva language
.globl \marker
\marker:
    .long \tag
.section .pdata,"dr"
.p2align 2
    .rva \name
#ifndef __aarch64__
    .rva end\@
#endif
    .rva data\@
.endm
FRAME outer, inner, outer_data, 3
FRAME inner, RaiseException, inner_data, 7
.text
.p2align 4
.globl language
language:
#ifdef __aarch64__
    b check_language
#else
    jmp check_language
#endif
end_language:
#ifndef __aarch64__
.section .xdata,"dr"
.p2align 2
leaf:
    .byte 1, 0, 0, 0
#endif
.section .pdata,"dr"
.p2align 2
    .rva language
#ifdef __aarch64__
    .long 5
#else
    .rva end_language
    .rva leaf
#endif
