# Windows x64, RCX points to A followed by B, RDX to the results.
# All inputs and outputs have 16-byte alignment. XMM0..2 are volatile.
.text
.globl transform
transform:
    movdqa 0(%rcx), %xmm0
    movdqa 16(%rcx), %xmm1
.macro pair name, off
    movdqa %xmm0, %xmm2
    \name %xmm1, %xmm2
    movdqa %xmm2, \off(%rdx)
.endm
    pair pshufb, 0
    pair phaddw, 16
    pair phaddd, 32
    pair phaddsw, 48
    pair pmaddubsw, 64
    pair phsubw, 80
    pair phsubd, 96
    pair phsubsw, 112
    pair psignb, 128
    pair psignw, 144
    pair psignd, 160
    pair pmulhrsw, 176
    pabsb 16(%rcx), %xmm2
    movdqa %xmm2, 192(%rdx)
    pabsw %xmm1, %xmm2
    movdqa %xmm2, 208(%rdx)
    pabsd %xmm1, %xmm2
    movdqa %xmm2, 224(%rdx)
.macro align n, off
    movdqa %xmm0, %xmm2
    palignr $\n, 16(%rcx), %xmm2
    movdqa %xmm2, \off(%rdx)
.endm
    align 0, 240
    align 7, 256
    align 15, 272
    align 16, 288
    align 17, 304
    align 31, 320
    align 32, 336
    align 255, 352
    ret
