// Windows ARM64, X0 points to A and B, X1 to the results.
.text
.globl transform
transform:
    ldp q0, q1, [x0]
    movi v2.16b, #0x8f
    and v2.16b, v1.16b, v2.16b
    tbl v2.16b, {v0.16b}, v2.16b
    str q2, [x1]
    addp v2.8h, v0.8h, v1.8h
    addp v3.4s, v0.4s, v1.4s
    stp q2, q3, [x1, #16]
    uzp1 v2.8h, v0.8h, v1.8h
    uzp2 v3.8h, v0.8h, v1.8h
    sqadd v4.8h, v2.8h, v3.8h
    str q4, [x1, #48]
    sub v4.8h, v2.8h, v3.8h
    str q4, [x1, #80]
    sqsub v4.8h, v2.8h, v3.8h
    str q4, [x1, #112]
    uzp1 v2.4s, v0.4s, v1.4s
    uzp2 v3.4s, v0.4s, v1.4s
    sub v4.4s, v2.4s, v3.4s
    str q4, [x1, #96]

    // A is unsigned here. Each signed product fits in 16 bits.
    uxtl v2.8h, v0.8b
    uxtl2 v3.8h, v0.16b
    sxtl v4.8h, v1.8b
    sxtl2 v5.8h, v1.16b
    mul v2.8h, v2.8h, v4.8h
    mul v3.8h, v3.8h, v5.8h
    uzp1 v4.8h, v2.8h, v3.8h
    uzp2 v5.8h, v2.8h, v3.8h
    sqadd v2.8h, v4.8h, v5.8h
    str q2, [x1, #64]

.macro sign shape, off
    cmlt v2.\shape, v1.\shape, #0
    cmgt v3.\shape, v1.\shape, #0
    sub v2.\shape, v2.\shape, v3.\shape
    mul v2.\shape, v0.\shape, v2.\shape
    str q2, [x1, #\off]
.endm
    sign 16b, 128
    sign 8h, 144
    sign 4s, 160

    // Only (-32768 * -32768) saturates on Arm. Convert that one lane
    // to the wrapping 16-bit result used by the other implementation.
    sqrdmulh v2.8h, v0.8h, v1.8h
    movi v3.8h, #0x80, lsl #8
    cmeq v4.8h, v0.8h, v3.8h
    cmeq v3.8h, v1.8h, v3.8h
    and v3.16b, v3.16b, v4.16b
    eor v2.16b, v2.16b, v3.16b
    str q2, [x1, #176]
    abs v2.16b, v1.16b
    abs v3.8h, v1.8h
    stp q2, q3, [x1, #192]
    abs v2.4s, v1.4s
    stp q2, q1, [x1, #224]
    ext v2.16b, v1.16b, v0.16b, #7
    ext v3.16b, v1.16b, v0.16b, #15
    stp q2, q3, [x1, #256]
    movi v4.16b, #0
    ext v2.16b, v0.16b, v4.16b, #1
    ext v3.16b, v0.16b, v4.16b, #15
    stp q0, q2, [x1, #288]
    stp q3, q4, [x1, #320]
    str q4, [x1, #352]
    ret
