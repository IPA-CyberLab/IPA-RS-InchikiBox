// Use assembler space directives to bound the compiler's memory footprint.
// The data section is physically present in the file on both machines.
.section .payload,"dr"
.p2align 4
.globl payload
payload:
    .byte 17
    .space 8*1024*1024-2
    .byte 49,213
    .space 8*1024*1024-1
    .byte 77
    .space 1024*1024+128*1024-2
    .byte 31
