.text
.globl switch_stack
switch_stack:
#ifdef __aarch64__
    stp x19, x30, [sp, #-16]!
    mov x19, sp
    mov sp, x0
    bl inner
    mov sp, x19
    ldp x19, x30, [sp], #16
    ret
#else
    pushq %r12
    movq %rsp, %r12
    movq %rcx, %rsp
    subq $32, %rsp
    callq inner
    movq %r12, %rsp
    popq %r12
    retq
#endif
