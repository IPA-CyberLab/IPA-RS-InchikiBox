.section .payload,"dr"
.p2align 4
.globl payload
payload:
 .byte 37
 .space 65536-2
 .byte 61,17
 .space 2*1024*1024-65536-1
 .byte 31
#ifdef LARGE_SERVICE
 .space 23*1024*1024+512*1024-2
#else
 .space 128*1024-2
#endif
 .byte 173
