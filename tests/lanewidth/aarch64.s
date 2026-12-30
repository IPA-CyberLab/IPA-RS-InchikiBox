// Windows ARM64. Produce the same 23 results from v0 and v1.
// The low half of each widening result feeds the next conversion.
.text
.globl transform
transform:
    ldp q0, q1, [x0]
    sxtl v2.8h, v0.8b
    sxtl v3.4s, v2.4h
    sxtl v4.2d, v3.2s
    stp q2, q3, [x1]
    str q4, [x1, #32]
    sxtl v2.4s, v0.4h
    sxtl v3.2d, v2.2s
    sxtl v4.2d, v0.2s
    stp q2, q3, [x1, #48]
    str q4, [x1, #80]
    uxtl v2.8h, v0.8b
    uxtl v3.4s, v2.4h
    uxtl v4.2d, v3.2s
    stp q2, q3, [x1, #96]
    str q4, [x1, #128]
    uxtl v2.4s, v0.4h
    uxtl v3.2d, v2.2s
    uxtl v4.2d, v0.2s
    stp q2, q3, [x1, #144]
    str q4, [x1, #176]
    sqxtun v2.4h, v0.4s
    sqxtun2 v2.8h, v1.4s
    sqxtn v3.4h, v0.4s
    sqxtn2 v3.8h, v1.4s
    stp q2, q3, [x1, #192]
    sqxtn v2.8b, v0.8h
    sqxtn2 v2.16b, v1.8h
    sqxtun v3.8b, v0.8h
    sqxtun2 v3.16b, v1.8h
    stp q2, q3, [x1, #224]
    mul v2.4s, v0.4s, v1.4s
    smin v3.4s, v0.4s, v1.4s
    stp q2, q3, [x1, #256]
    smax v2.4s, v0.4s, v1.4s
    umin v3.4s, v0.4s, v1.4s
    stp q2, q3, [x1, #288]
    umax v2.4s, v0.4s, v1.4s
    cmeq v3.2d, v0.2d, v1.2d
    stp q2, q3, [x1, #320]
    uzp1 v2.4s, v0.4s, v0.4s
    uzp1 v3.4s, v1.4s, v1.4s
    smull v2.2d, v2.2s, v3.2s
    str q2, [x1, #352]
    ret
