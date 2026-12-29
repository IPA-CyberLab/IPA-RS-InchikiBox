.text
.macro fn name, value
.p2align 4
.globl \name
\name:
#ifdef __aarch64__
 mov w0, #\value
#else
 mov $\value, %eax
#endif
 ret
.endm
fn before, 11
.space 1024*1024
fn inside, 23
.space 6*1024*1024
fn far_inside, 47
.space 2*1024*1024
fn last, 63

.section .rdata,"dr"
.p2align 4
.globl payload
payload:
 .byte 23
 .space 19*1024*1024-2
 .byte 93
