// Each function allocates a real frame, then restores it and returns.
// Keep a padding gap outside each exclusive upper bound.
#ifndef __aarch64__
.section .xdata,"dr"
.p2align 2
allocation:
    .byte 1, 4, 1, 0, 4, 0x42, 0, 0
#endif
.text
.p2align 4
.globl leaves
leaves:
.macro ONE_ENTRY
entry_begin\@:
#ifdef __aarch64__
    sub sp, sp, #32
    nop
    add sp, sp, #32
    ret
entry_end\@:
    brk #0
#else
    subq $40, %rsp
    nop
    addq $40, %rsp
    ret
entry_end\@:
    .fill 6,1,0xcc
#endif
.section .pdata,"dr"
    .rva entry_begin\@
#ifdef __aarch64__
    .long 0x01000011
#else
    .rva entry_end\@
    .rva allocation
#endif
.text
.endm
.rept 24576
    ONE_ENTRY
.endr
