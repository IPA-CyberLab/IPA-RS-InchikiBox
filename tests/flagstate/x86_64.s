# Windows x64 leaf routines. Inspect RFLAGS before any compiler epilogue.
.text
.globl combine
combine:
    movq %rcx, %r10
    btq $0, %r8
    adcq %rdx, %r10
    pushfq
    popq %rax
    movq %r10, 0(%r9)
    movq %rax, 8(%r9)
    movq %rcx, %r10
    btq $0, %r8
    sbbq %rdx, %r10
    pushfq
    popq %rax
    movq %r10, 16(%r9)
    movq %rax, 24(%r9)
    movl %ecx, %r10d
    btq $0, %r8
    adcl %edx, %r10d
    pushfq
    popq %rax
    movq %r10, 32(%r9)
    movq %rax, 40(%r9)
    movl %ecx, %r10d
    btq $0, %r8
    sbbl %edx, %r10d
    pushfq
    popq %rax
    movq %r10, 48(%r9)
    movq %rax, 56(%r9)
    ret
.globl retain
retain:
    pushq %rcx
    popfq
    .rept 1040
    nop
    .endr
    pushfq
    popq %rax
    movq %rax, 0(%rdx)
    lahf
    movzbl %ah, %eax
    movq %rax, 8(%rdx)
    movl $0, %eax
    sahf
    pushfq
    popq %rax
    movq %rax, 16(%rdx)
    std
    stc
    pushfq
    popq %rax
    movq %rax, 24(%rdx)
    cld
    cmc
    pushfq
    popq %rax
    movq %rax, 32(%rdx)
    clc
    ret
