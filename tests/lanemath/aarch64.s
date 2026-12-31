.text
.globl transform
transform:
    ldur q2, [x0, #1]
    str q2, [x1, #0]
    ldur d2, [x0, #5]
    dup v2.2d, v2.d[0]
    str q2, [x1, #16]
    ldp q0, q1, [x0]
    trn1 v2.4s, v0.4s, v0.4s
    trn2 v3.4s, v1.4s, v1.4s
    stp q2, q3, [x1, #32]

    sshll v0.8h, v0.8b, #0
    sshll v1.8h, v1.8b, #0
    sshll v0.4s, v0.4h, #0
    sshll v1.4s, v1.4h, #0
    scvtf v0.4s, v0.4s
    scvtf v1.4s, v1.4s
    fcvtl v4.2d, v0.2s
    fcvtl v5.2d, v1.2s
    .macro single pos
    fcvtzs v2.4s, v2.4s
    str q2, [x1, #\pos]
    .endm
    .macro double pos
    fcvtzs v2.2d, v2.2d
    xtn v2.2s, v2.2d
    str q2, [x1, #\pos]
    .endm
    faddp v2.4s, v0.4s, v1.4s
    single 64
    uzp1 v2.4s, v0.4s, v1.4s
    uzp2 v3.4s, v0.4s, v1.4s
    fsub v2.4s, v2.4s, v3.4s
    single 80
    fsub v2.4s, v0.4s, v1.4s
    fadd v3.4s, v0.4s, v1.4s
    mov v2.s[1], v3.s[1]
    mov v2.s[3], v3.s[3]
    single 96
    faddp v2.4s, v0.4s, v0.4s
    single 112

    faddp v2.2d, v4.2d, v5.2d
    double 128
    uzp1 v2.2d, v4.2d, v5.2d
    uzp2 v3.2d, v4.2d, v5.2d
    fsub v2.2d, v2.2d, v3.2d
    double 144
    fsub v2.2d, v4.2d, v5.2d
    fadd v3.2d, v4.2d, v5.2d
    mov v2.d[1], v3.d[1]
    double 160
    uzp1 v2.2d, v4.2d, v4.2d
    uzp2 v3.2d, v4.2d, v4.2d
    fsub v2.2d, v2.2d, v3.2d
    double 176

    .macro mask32 bits
    .irp i,0,1,2,3
    .if ((\bits >> \i) & 1) == 0
    mov v2.s[\i], wzr
    .endif
    .endr
    .endm
    .macro dot32 input, output, pos
    fmul v2.4s, v0.4s, v1.4s
    mask32 \input
    faddp v2.4s, v2.4s, v2.4s
    faddp v2.4s, v2.4s, v2.4s
    mask32 \output
    single \pos
    .endm
    dot32 15, 15, 192
    dot32 15, 5, 208
    dot32 9, 10, 224
    dot32 3, 8, 240
    dot32 0, 2, 256
    dot32 15, 0, 272
    .macro mask64 bits
    .irp i,0,1
    .if ((\bits >> \i) & 1) == 0
    mov v2.d[\i], xzr
    .endif
    .endr
    .endm
    .macro dot64 src, input, output, pos
    fmul v2.2d, v4.2d, \src\().2d
    mask64 \input
    faddp v2.2d, v2.2d, v2.2d
    mask64 \output
    double \pos
    .endm
    dot64 v5, 3, 3, 288
    dot64 v5, 1, 2, 304
    dot64 v5, 2, 1, 320
    dot64 v4, 3, 3, 336
    dot64 v5, 3, 1, 352
    ret
