.text
.globl transform
transform:
    movntdqa (%rcx), %xmm1
    movntdqa 16(%rcx), %xmm2

    .macro select op, mask, pos
    movdqa %xmm1, %xmm3
    \op $\mask, %xmm2, %xmm3
    movdqa %xmm3, \pos(%rdx)
    .endm
    select blendps, 5, 0
    select blendps, 6, 16
    select blendpd, 1, 32
    select blendpd, 2, 48
    select pblendw, 0x55, 64
    select pblendw, 0xaa, 80
    select pblendw, 0x81, 96
    select pblendw, 0x3c, 112

    # Select by differing signs, then use the destination as the mask.
    movdqa %xmm1, %xmm0
    pxor %xmm2, %xmm0
    .macro variable op, pos
    movdqa %xmm1, %xmm3
    \op %xmm0, 16(%rcx), %xmm3
    movdqa %xmm3, \pos(%rdx)
    .endm
    variable pblendvb, 128
    variable blendvps, 144
    variable blendvpd, 160
    .macro alias op, pos
    movdqa %xmm1, %xmm0
    \op %xmm0, %xmm2, %xmm0
    movdqa %xmm0, \pos(%rdx)
    .endm
    alias pblendvb, 176
    alias blendvps, 192
    alias blendvpd, 208

    .irp mask,0,1,2,3,4,5,6,7
    select mpsadbw, \mask, 224+16*\mask
    .endr
    mpsadbw $0xf6, %xmm1, %xmm1
    movdqa %xmm1, 352(%rdx)
    ret
