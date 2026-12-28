.section .payload,"dr"
.p2align 4
.globl payload
payload:
 .byte 23
 .space 20*1024*1024-2
 .byte 47,167
 .space 5*1024*1024-1
 .byte 53
 .space 512*1024-2
 .byte 93
