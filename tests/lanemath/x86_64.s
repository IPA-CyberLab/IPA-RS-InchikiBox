.text
.globl transform
transform:
    lddqu 1(%rcx), %xmm2
    movdqa %xmm2, (%rdx)
    movddup 5(%rcx), %xmm2
    movdqa %xmm2, 16(%rdx)
    movsldup (%rcx), %xmm2
    movdqa %xmm2, 32(%rdx)
    movshdup 16(%rcx), %xmm2
    movdqa %xmm2, 48(%rdx)

    # Signed bytes keep every product and sum exact in both precisions.
    pmovsxbd (%rcx), %xmm0
    pmovsxbd 16(%rcx), %xmm1
    cvtdq2pd %xmm0, %xmm4
    cvtdq2pd %xmm1, %xmm5
    cvtdq2ps %xmm0, %xmm0
    cvtdq2ps %xmm1, %xmm1
    .macro pair op, a, b, convert, pos
    movdqa \a, %xmm2
    \op \b, %xmm2
    \convert %xmm2, %xmm2
    movdqa %xmm2, \pos(%rdx)
    .endm
    pair haddps, %xmm0, %xmm1, cvttps2dq, 64
    pair hsubps, %xmm0, %xmm1, cvttps2dq, 80
    pair addsubps, %xmm0, %xmm1, cvttps2dq, 96
    pair haddps, %xmm0, %xmm2, cvttps2dq, 112
    pair haddpd, %xmm4, %xmm5, cvttpd2dq, 128
    pair hsubpd, %xmm4, %xmm5, cvttpd2dq, 144
    pair addsubpd, %xmm4, %xmm5, cvttpd2dq, 160
    pair hsubpd, %xmm4, %xmm2, cvttpd2dq, 176

    .macro dot op, a, b, imm, convert, pos
    movdqa \a, %xmm2
    \op $\imm, \b, %xmm2
    \convert %xmm2, %xmm2
    movdqa %xmm2, \pos(%rdx)
    .endm
    dot dpps, %xmm0, %xmm1, 0xff, cvttps2dq, 192
    dot dpps, %xmm0, %xmm1, 0xf5, cvttps2dq, 208
    dot dpps, %xmm0, %xmm1, 0x9a, cvttps2dq, 224
    dot dpps, %xmm0, %xmm1, 0x38, cvttps2dq, 240
    dot dpps, %xmm0, %xmm1, 0x02, cvttps2dq, 256
    dot dpps, %xmm0, %xmm1, 0xf0, cvttps2dq, 272
    dot dppd, %xmm4, %xmm5, 0x33, cvttpd2dq, 288
    dot dppd, %xmm4, %xmm5, 0x12, cvttpd2dq, 304
    dot dppd, %xmm4, %xmm5, 0x21, cvttpd2dq, 320
    dot dppd, %xmm4, %xmm2, 0xf3, cvttpd2dq, 336
    dot dppd, %xmm4, %xmm5, 0x31, cvttpd2dq, 352
    ret
