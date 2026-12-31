.text
.globl transform
transform:
    # Save all MXCSR bits in caller-supplied shadow space.
    stmxcsr 8(%rsp)
    movl $0x1f80, 12(%rsp)
    ldmxcsr 12(%rsp)
    movdqa (%rcx), %xmm0
    movdqa 16(%rcx), %xmm1

    .macro explicit imm, offset
    roundps $\imm, %xmm0, %xmm2
    movdqa %xmm2, \offset(%rdx)
    roundpd $\imm, 16(%rcx), %xmm2
    movdqa %xmm2, 64+\offset(%rdx)
    movdqa %xmm1, %xmm2
    roundss $\imm, (%rcx), %xmm2
    movdqa %xmm2, 128+\offset(%rdx)
    movdqa %xmm0, %xmm2
    roundsd $\imm, %xmm1, %xmm2
    movdqa %xmm2, 192+\offset(%rdx)
    .endm
    explicit 8, 0
    explicit 9, 16
    explicit 10, 32
    explicit 11, 48

    .macro setmode value
    movl $\value, 12(%rsp)
    ldmxcsr 12(%rsp)
    .endm
    .macro flags offset
    stmxcsr 16(%rsp)
    movl 16(%rsp), %eax
    andl $63, %eax
    movl %eax, \offset(%rdx)
    .endm

    # Ask for the current mode with deliberately conflicting low bits.
    setmode 0x1f80
    roundps $7, (%rcx), %xmm2
    movdqa %xmm2, 256(%rdx)
    flags 352
    setmode 0x3f80
    roundpd $14, %xmm1, %xmm2
    movdqa %xmm2, 272(%rdx)
    flags 356
    setmode 0x5f80
    movdqa %xmm1, %xmm2
    roundss $4, %xmm0, %xmm2
    movdqa %xmm2, 288(%rdx)
    flags 360
    setmode 0x7f80
    movdqa %xmm0, %xmm2
    roundsd $5, 16(%rcx), %xmm2
    movdqa %xmm2, 304(%rdx)
    flags 364

    setmode 0x1fc0
    roundps $2, %xmm0, %xmm0
    roundpd $1, %xmm1, %xmm1
    movdqa %xmm0, 320(%rdx)
    movdqa %xmm1, 336(%rdx)
    ldmxcsr 8(%rsp)
    ret
