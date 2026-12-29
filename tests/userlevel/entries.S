.text
.p2align 4
.globl query, read_level, after
query:
#ifdef __aarch64__
    mov x16, #85
read_level:
    mrs x16, CurrentEL
after:
    mov x0, x16
    ret
#else
    movl $85, %eax
read_level:
    movl %cs, %eax
after:
    andl $3, %eax
    retq
#endif
