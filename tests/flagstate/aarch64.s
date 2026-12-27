// Windows ARM64 leaf routines. C is inverted on subtraction for SBC.
.text
.globl combine
combine:
    eor x4, x2, #1
    lsl x4, x4, #29
    lsl x2, x2, #29
    msr nzcv, x2
    adcs x5, x0, x1
    mrs x6, nzcv
    stp x5, x6, [x3]
    msr nzcv, x4
    sbcs x5, x0, x1
    mrs x6, nzcv
    stp x5, x6, [x3, #16]
    msr nzcv, x2
    adcs w5, w0, w1
    mrs x6, nzcv
    stp x5, x6, [x3, #32]
    msr nzcv, x4
    sbcs w5, w0, w1
    mrs x6, nzcv
    stp x5, x6, [x3, #48]
    ret
.globl retain
retain:
    msr nzcv, x0
    .rept 1040
    nop
    .endr
    mrs x2, nzcv
    mov x3, #7
    csinc x4, xzr, x3, eq
    stp x2, x4, [x1]
    csinv w4, wzr, w3, eq
    csneg x5, xzr, x3, eq
    stp x4, x5, [x1, #16]
    adc x4, xzr, xzr
    sbc x5, xzr, xzr
    stp x4, x5, [x1, #32]
    mrs x2, nzcv
    str x2, [x1, #48]
    ret
