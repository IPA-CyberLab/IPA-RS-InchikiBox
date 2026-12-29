// Two equal-size leaf frames described by our own .xdata records.
// Neither entry is invoked. RtlVirtualUnwind visits the instruction
// following the prologue. The second ARM64 frame has an exact PC.
.macro FRAME name, marker
.text
.p2align 4
.globl \name
\name:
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
end\@:
.section .xdata,"dr"
.p2align 2
info\@:
#ifdef __aarch64__
    // 5 instructions, 1 epilogue sharing the alloc_s tail at index 1.
    .long 0x08600005
    .byte \marker, 1, 0xe4, 0xe3
#else
    .byte 1, 4, 1, 0, 4, 0x42, 0, 0
#endif
.section .pdata,"dr"
.p2align 2
    .rva \name
#ifndef __aarch64__
    .rva end\@
#endif
    .rva info\@
.endm
FRAME ordinary, 0xe3
FRAME exact, 0xec
