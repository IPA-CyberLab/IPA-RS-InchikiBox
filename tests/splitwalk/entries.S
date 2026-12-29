.text
.p2align 4
.globl last
#ifdef __aarch64__
last:
    stp x19, x20, [sp, #-16]!
    nop
    ldp x19, x20, [sp], #16
    ret
.section .pdata,"dr"
.p2align 2
    .rva last
    .long 0x00820011
#else
first:
    subq $40, %rsp
    jmp middle
end_first:
.p2align 4
middle:
    movq %rbx, 24(%rsp)
    nop
    jmp last
end_middle:
.p2align 4
last:
    nop
    movq 24(%rsp), %rbx
    addq $40, %rsp
    ret
end_last:
.section .xdata,"dr"
.p2align 2
first_info:
    .byte 1, 4, 1, 0, 4, 0x42, 0, 0
middle_info:
    .byte 0x21, 5, 2, 0, 5, 0x34, 3, 0
    .rva first, end_first, first_info
last_info:
    .byte 0x21, 0, 0, 0
    .rva middle, end_middle, middle_info
.section .pdata,"dr"
.p2align 2
    .rva first, end_first, first_info
    .rva middle, end_middle, middle_info
    .rva last, end_last, last_info
#endif
