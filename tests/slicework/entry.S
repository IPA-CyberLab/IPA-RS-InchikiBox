.text
.globl spend
spend:
#ifdef __aarch64__
1:
    subs w0, w0, #1
    b.ne 1b
    ret
#else
    movl %ecx, %eax
1:
    decl %eax
    jne 1b
    retq
#endif
