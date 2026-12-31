.arch_extension crc
.text
.globl transform
transform:
    mov w2, wzr
    mov w3, #-1
    .set j, 0
    .rept 32
    ldrb w4, [x0, #j]
    crc32cb w2, w2, w4
    crc32cb w3, w3, w4
    str w2, [x1, #j*4]
    str w3, [x1, #128+j*4]
    .set j, j+1
    .endr
    mov w2, wzr
    .set j, 0
    .rept 16
    ldrh w4, [x0, #j*2]
    crc32ch w2, w2, w4
    str w2, [x1, #256+j*4]
    .set j, j+1
    .endr
    mov w2, wzr
    .set j, 0
    .rept 8
    ldr w4, [x0, #j*4]
    crc32cw w2, w2, w4
    str w2, [x1, #320+j*4]
    .set j, j+1
    .endr
    mov x3, #-1
    .set j, 0
    .rept 4
    ldr x4, [x0, #j*8]
    crc32cx w3, w3, x4
    str w3, [x1, #352+j*4]
    .set j, j+1
    .endr
    ret
