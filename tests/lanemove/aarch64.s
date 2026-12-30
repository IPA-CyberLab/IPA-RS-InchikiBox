.text
.globl transform
transform:
    ldp q0, q1, [x0]
    // Signed elements. The W forms zero the high half of X.
    smov w2, v0.b[3]
    smov w3, v0.b[15]
    stp x2, x3, [x1, #0]
    smov w2, v0.h[0]
    smov w3, v0.h[5]
    stp x2, x3, [x1, #16]
    smov x2, v0.b[13]
    smov x3, v0.b[4]
    stp x2, x3, [x1, #32]
    smov x2, v0.h[4]
    smov x3, v0.h[7]
    stp x2, x3, [x1, #48]
    smov x2, v0.s[1]
    smov x3, v0.s[3]
    stp x2, x3, [x1, #64]
    // Insert from memory.
    mov v2.16b, v0.16b
    mov v2.b[14], v1.b[10]
    str q2, [x1, #80]
    mov v2.16b, v0.16b
    mov v2.h[1], v1.h[3]
    str q2, [x1, #96]
    mov v2.16b, v0.16b
    mov v2.s[3], v1.s[1]
    str q2, [x1, #112]
    mov v2.16b, v0.16b
    mov v2.d[0], v1.d[1]
    str q2, [x1, #128]
    // Insert via a general-purpose register.
    mov v2.16b, v1.16b
    umov w2, v0.b[13]
    mov v2.b[0], w2
    str q2, [x1, #144]
    mov v2.16b, v1.16b
    umov w2, v0.h[1]
    mov v2.h[5], w2
    str q2, [x1, #160]
    mov v2.16b, v1.16b
    umov w2, v0.s[3]
    mov v2.s[0], w2
    str q2, [x1, #176]
    mov v2.16b, v1.16b
    umov x2, v0.d[0]
    mov v2.d[1], x2
    str q2, [x1, #192]
    // Store a single extracted element.
    mov v2.16b, v1.16b
    mov v2.b[15], v0.b[0]
    str q2, [x1, #208]
    mov v2.16b, v1.16b
    mov v2.h[3], v0.h[2]
    str q2, [x1, #224]
    mov v2.16b, v1.16b
    mov v2.s[1], v0.s[0]
    str q2, [x1, #240]
    mov v2.16b, v1.16b
    mov v2.d[0], v0.d[1]
    str q2, [x1, #256]
    // Transfer raw 32-bit fields, including NaN bit patterns.
    mov v2.16b, v0.16b
    mov v2.s[1], v1.s[2]
    mov v2.s[0], wzr
    mov v2.s[2], wzr
    str q2, [x1, #272]
    mov v2.16b, v0.16b
    mov v2.s[2], v1.s[3]
    mov v2.s[0], wzr
    mov v2.s[3], wzr
    str q2, [x1, #288]
    mov v2.16b, v1.16b
    mov v2.s[3], v0.s[2]
    str q2, [x1, #304]
    umov w2, v1.s[3]
    umov w3, v0.s[1]
    stp x2, x3, [x1, #320]
    mov v2.16b, v0.16b
    mov v2.s[3], v2.s[1]
    mov v2.s[1], wzr
    str q2, [x1, #336]
    mov v2.16b, v1.16b
    mov v2.s[1], v0.s[0]
    mov v2.s[3], wzr
    str q2, [x1, #352]
    ret
