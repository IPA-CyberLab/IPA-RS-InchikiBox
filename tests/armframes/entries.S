.macro FRAME name, resume
.text
.p2align 4
.globl \name
\name:
#ifdef __aarch64__
    pacibsp
    stp x29, x30, [sp,#-16]!
    mov x29, sp
    mov x0, sp
    bl observe
#else
    subq $40, %rsp
    movq %rsp, %rcx
    callq observe
#endif
.globl \resume
\resume:
    nop
#ifdef __aarch64__
    ldp x29, x30, [sp],#16
    autibsp
#else
    addq $40, %rsp
#endif
    ret
.endm
FRAME packed, returned_p
end_p:
FRAME full, returned_f
end_f:
.section .xdata,"dr"
.p2align 2
common:
#ifdef __aarch64__
    .long 0x08600009
    .byte 0xe1, 0x81, 0xfc, 0xe4
#else
    .byte 1, 4, 1, 0, 4, 0x42, 0, 0
#endif
.section .pdata,"dr"
.p2align 2
    .rva packed
#ifdef __aarch64__
    .long 0x00c00025
    .rva full, common
#else
    .rva end_p, common
    .rva full, end_f, common
#endif
