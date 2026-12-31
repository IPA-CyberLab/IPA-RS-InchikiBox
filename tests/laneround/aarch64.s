.text
.globl transform
transform:
    mrs x8, fpcr
    mrs x9, fpsr
    msr fpcr, xzr
    ldp q0, q1, [x0]

    // Insert the scalar result into a copy to retain the other lanes.
    .macro explicit op, offset
    \op v2.4s, v0.4s
    str q2, [x1, #\offset]
    \op v2.2d, v1.2d
    str q2, [x1, #64+\offset]
    mov v2.16b, v1.16b
    \op s3, s0
    mov v2.s[0], v3.s[0]
    str q2, [x1, #128+\offset]
    mov v2.16b, v0.16b
    \op d3, d1
    mov v2.d[0], v3.d[0]
    str q2, [x1, #192+\offset]
    .endm
    explicit frintn, 0
    explicit frintm, 16
    explicit frintp, 32
    explicit frintz, 48

    .macro setmode value
    mov w2, #\value
    msr fpcr, x2
    msr fpsr, xzr
    .endm
    // Normalize IOC and IXC to the bit positions used in the output.
    .macro flags offset
    mrs x3, fpsr
    and w4, w3, #1
    and w3, w3, #16
    orr w4, w4, w3, lsl #1
    str w4, [x1, #\offset]
    .endm
    setmode 0
    frintx v2.4s, v0.4s
    str q2, [x1, #256]
    flags 352
    setmode 0x800000
    frinti v2.2d, v1.2d
    str q2, [x1, #272]
    flags 356
    setmode 0x400000
    mov v2.16b, v1.16b
    frintx s3, s0
    mov v2.s[0], v3.s[0]
    str q2, [x1, #288]
    flags 360
    setmode 0xc00000
    mov v2.16b, v0.16b
    frintx d3, d1
    mov v2.d[0], v3.d[0]
    str q2, [x1, #304]
    flags 364

    setmode 0x1000000
    frintp v0.4s, v0.4s
    frintm v1.2d, v1.2d
    stp q0, q1, [x1, #320]
    msr fpcr, x8
    msr fpsr, x9
    ret
