.text
.globl transform
transform:
    movq %rcx, %r9
    movq %rdx, %r10
    movdqa (%r9), %xmm1
    movdqa 16(%r9), %xmm2
    movdqa %xmm1, %xmm3
    pcmpgtq %xmm2, %xmm3
    movdqa %xmm3, (%r10)

    # Return XMM0, ECX and status after each of two independent forms.
    .macro compare len, ctl, a, b, pos
    movl $\a, %eax
    movl $\b, %edx
    pcmp\len\()strm $\ctl, %xmm2, %xmm1
    pushfq
    popq %r8
    movdqa %xmm0, \pos(%r10)
    pcmp\len\()stri $\ctl, 16(%r9), %xmm1
    pushfq
    popq %r11
    andl $0x8d5, %r8d
    andl $0x8d5, %r11d
    movl %ecx, 16+\pos(%r10)
    movl %r8d, 20+\pos(%r10)
    movl %r11d, 24+\pos(%r10)
    movl $\ctl, 28+\pos(%r10)
    .endm
    compare i, 0x00, 0, 0, 16
    compare i, 0x46, 0, 0, 48
    compare i, 0x39, 0, 0, 80
    compare i, 0x0c, 0, 0, 112
    compare i, 0x71, 0, 0, 144
    compare e, 0x10, 3, -12, 176
    compare e, 0x27, -7, 8, 208
    compare e, 0x78, -16, 4, 240
    compare e, 0x4f, 3, -8, 272
    compare e, 0x09, 0, 4, 304
    compare e, 0x3c, -2147483648, 17, 336
    ret
