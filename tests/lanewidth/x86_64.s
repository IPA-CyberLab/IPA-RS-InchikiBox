# Volatile XMM0..3 only. Alternate register and memory forms. Both
# output halves are needed for tests of sign and zero extension.
.text
.globl transform
transform:
    movdqa 0(%rcx), %xmm0
    movdqa 16(%rcx), %xmm1
.macro widen ins, source, where
    \ins \source, %xmm3
    movdqa %xmm3, \where(%rdx)
.endm
    widen pmovsxbw, %xmm0, 0
    widen pmovsxbd, (%rcx), 16
    widen pmovsxbq, %xmm0, 32
    widen pmovsxwd, (%rcx), 48
    widen pmovsxwq, %xmm0, 64
    widen pmovsxdq, (%rcx), 80
    widen pmovzxbw, (%rcx), 96
    widen pmovzxbd, %xmm0, 112
    widen pmovzxbq, (%rcx), 128
    widen pmovzxwd, %xmm0, 144
    widen pmovzxwq, (%rcx), 160
    widen pmovzxdq, %xmm0, 176
.macro two ins, where
    movdqa %xmm0, %xmm2
    \ins %xmm1, %xmm2
    movdqa %xmm2, \where(%rdx)
.endm
    two packusdw, 192
    two packssdw, 208
    two packsswb, 224
    two packuswb, 240
    two pmulld, 256
    two pminsd, 272
    two pmaxsd, 288
    two pminud, 304
    two pmaxud, 320
    two pcmpeqq, 336
    two pmuldq, 352
    ret
