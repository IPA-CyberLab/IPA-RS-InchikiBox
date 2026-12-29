.text
.globl move_pair
move_pair:
#ifdef __aarch64__
    ldp x2, x3, [x1]
    stp x2, x3, [x0]
    ret
#else
    movdqu (%rdx), %xmm0
    movdqu %xmm0, (%rcx)
    retq
#endif
