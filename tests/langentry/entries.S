.text
.p2align 4
.globl region
region:
#ifdef __aarch64__
    sub sp, sp, #16
    nop
    nop
    add sp, sp, #16
    ret
#else
    subq $40, %rsp
    nop
    nop
    addq $40, %rsp
    ret
#endif
region_end:
.p2align 4
.globl language
language:
#ifdef __aarch64__
    mov w0, #1
    ret
#else
    movl $1, %eax
    ret
#endif
language_end:
.section .xdata,"dr"
.p2align 2
region_info:
#ifdef __aarch64__
    .long 0x08300005
    .byte 1, 0xe4, 0xe3, 0xe3
#else
    .byte 9, 4, 1, 0, 4, 0x42, 0, 0
#endif
    .rva language
.globl langData
langData:
    .long 0x49bc2317
#ifndef __aarch64__
language_info:
    .byte 1, 0, 0, 0
#endif
.section .pdata,"dr"
.p2align 2
    .rva region
#ifndef __aarch64__
    .rva region_end
#endif
    .rva region_info
    .rva language
#ifdef __aarch64__
    .long 9
#else
    .rva language_end
    .rva language_info
#endif
